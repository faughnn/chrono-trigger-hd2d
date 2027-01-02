#!/usr/bin/env python3
"""Build a read-only review index from Beads. Optionally audit against local CTDATA."""
import argparse
import csv
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
from collections import Counter
from copy import deepcopy
from datetime import datetime, timezone

import scene_features as features
import scene_fittings

ROOT = Path(__file__).resolve().parents[3]
SNAPSHOT = ROOT / '.beads/issues.jsonl'
TABLE = ROOT / 'docs/ct/scenes.csv'
FITTINGS = TABLE.with_name('fittings.csv')
IMPACT = TABLE.with_name('feature-index.csv')
WEIGHTS = dict(layout=25, art=25, structure=10, objects=5, light=10, focus=10, play=15)
CHECKS = ('route_ok', 'frames_ok', 'visual_ok', 'play_ok', 'restore_ok', 'blocker_free')
FACTS = ('layout_id', 'tileset', 'palette', 'size', 'layers', 'scroll', 'script', 'scripts_available',
         'objects_in_script', 'exits', 'exit_targets', 'event_targets', 'chests', 'battle_calls',
         'map_copies', 'program_calls', 'warnings')
BASE = {'Field': 496, 'World': 8, 'Alias': 7, 'Reserved': 1, 'Program': 16, 'Tunnel': 4}
AUX = ('Alias', 'Reserved', 'Interface', 'Overlay', 'Movie')


def tables(path):
    raw = path.read_bytes()
    magic, version, _, count, length = struct.unpack_from('<8s4I', raw)
    if magic != b'CTDATA\0\0' or version != 2 or length != len(raw):
        raise ValueError('Expected the converted CTDATA v2 game.dat')
    sections = {}
    for i in range(count):
        name, language, _, _, offset, size = struct.unpack_from('<40s5I', raw, 24 + i * 60)
        if offset + size > length:
            raise ValueError('Section outside game.dat')
        sections[name.rstrip(b'\0').decode(), language] = memoryview(raw)[offset:offset + size]
    return sections


def block(sections, name, number, language=0):
    offsets = sections[name + '.starts', language]
    start, end = struct.unpack_from('<II', offsets, number * 4)
    return sections[name, language][start:end]


def numbers(values):
    return ' '.join(map(str, sorted(set(values))))


def script_facts(us, jp):
    # Reuse the converter's command traversal. Bytes in operands are not commands.
    from convert.field_scripts import commands_of
    data = {'scripts_available': ' '.join(k for k, v in [('EN', us), ('JP', jp)] if v) or 'None'}
    if not us:
        return dict(data, warnings='No English script')
    code = us[1:]
    targets, programs, flags = set(), set(), set()
    commands = Counter()
    for pos in commands_of(code, us[0]):
        op = code[pos]
        commands[op] += 1
        if op in (0xDF, 0xE0, 0xE1):
            targets.add(struct.unpack_from('<H', code, pos + 1)[0] & 511)
        elif op == 0xE2:
            flags.add('Variable destination')
        elif op == 0xFF and code[pos + 1] < 0x90:
            programs.add(f'{code[pos + 1]:02X}')
        elif 0x4A <= op <= 0x4E and code[pos + 1] == 16:
            flags.add('Scroll limits written')
    return dict(data, objects_in_script=us[0], event_targets=numbers(targets),
                program_calls=numbers(programs), battle_calls=commands[0xD8],
                map_copies=commands[0xE4] + commands[0xE5], warnings=', '.join(sorted(flags)))


def scan_sections(s):
    """Stable identifiers and counts only. No art, text, script bytes or saves."""
    places = list(struct.iter_unpack('<4B2H5Bx', s['place_records', 0]))
    layouts = list(struct.iter_unpack('<4I10B4b3B3x', s['place_layouts', 0]))
    worlds = list(struct.iter_unpack('<22B3H', s['world_records', 0]))
    world_exits = list(struct.iter_unpack('<4BH3Bx', s['world_exits', 0]))
    if (len(places), len(layouts), len(worlds)) != (512, 201, 8):
        raise ValueError('Place or world table sizes changed')
    records = {}
    for field, p in enumerate(places[:496]):
        _, tiles, _, palette, layout, script, left, right, top, bottom, full = p
        shape = layouts[layout]
        exits = list(struct.iter_unpack('<4BH4B', block(s, 'place_exits', field)))
        info = script_facts(*(block(s, 'place_scripts', script, lang) for lang in (1, 2)))
        records[field] = dict(info, layout_id=layout, tileset=tiles if tiles != 255 else 'None',
                              palette=palette, size=f'{shape[4]}x{shape[5]}', layers=2 + shape[10],
                              scroll='Full' if full else f'x{left}..{right} y{top}..{bottom}',
                              script=script, exits=len(exits), exit_targets=numbers(e[4] for e in exits),
                              chests=len(block(s, 'place_chests', field)) // 8)
    for i, world in enumerate(worlds):
        start = world[22]
        exits = world_exits[start:start + world[19]]
        events = sum(e[4] == 511 for e in exits)
        records[496 + i] = dict(layout_id=f'W{world[15]}', palette=world[8], size='96x64 big',
                                exits=len(exits), exit_targets=numbers(e[4] for e in exits if e[4] != 511),
                                warnings=f'{events} script exits' if events else '')
    return records


def assess(issue):
    """A completed task and a complete scorecard are separate requirements."""
    m = issue['metadata']
    marks = [m.get(k) for k in WEIGHTS]
    for mark, limit in zip(marks, WEIGHTS.values()):
        if mark is not None and (type(mark) not in (int, float) or mark not in (0, limit / 2, limit)):
            raise ValueError(f"{issue['id']} needs zero, half or full credit in each category")
    for key in (*CHECKS, 'excluded'):
        if key in m and type(m[key]) is not bool:
            raise ValueError(f"{issue['id']} needs a boolean for {key}")
    closed = issue['status'] == 'closed'
    excluded = m.get('excluded') is True
    if excluded or m['kind'] in AUX:
        if any(v is not None for v in marks) or (closed and not m.get('evidence')):
            raise ValueError(f"{issue['id']} needs evidence for closure and no numerical score")
        return '', ('Excluded' if excluded else 'Checked') if closed else 'Audit'
    total = sum(marks) if None not in marks else ''
    complete = (total != '' and total >= 90 and all(m.get(k) for k in CHECKS)
                and all(str(m.get(k) or '').strip() for k in ('revision', 'route', 'evidence', 'findings')))
    if closed and not complete:
        raise ValueError(f"{issue['id']} closed without complete sign-off")
    if closed:
        return total, 'Approved'
    if total != '':
        return total, 'Provisional'
    return '', 'Partial' if any(v is not None for v in marks) else 'Unscored'


def index(issues, records=None):
    ids, scenes, rows = set(), set(), []
    for issue in issues:
        if issue.get('_type', 'issue') != 'issue':
            continue
        if issue['id'] in ids:
            raise ValueError('Duplicate issue ' + issue['id'])
        ids.add(issue['id'])
        m = issue.get('metadata') or {}
        if 'scene' not in m:
            if 'scene' in issue.get('labels', []):
                raise ValueError('Missing scene key on ' + issue['id'])
            continue
        key = m['scene']
        if not re.fullmatch(r'[A-Z][A-Z0-9.-]*', key):
            raise ValueError('Unsafe scene key ' + key)
        if key in scenes or 'scene' not in issue['labels']:
            raise ValueError('Duplicate scene or missing scene label ' + key)
        scenes.add(key)
        kind, field = m['kind'], m.get('field', '')
        if kind in ('Field', 'World', 'Reserved', 'Alias'):
            expected = ('Field' if field < 496 else 'World' if field < 504 else
                        'Alias' if field < 511 else 'Reserved')
            if kind != expected or key != f'M{field:03}':
                raise ValueError('Incorrect map key ' + key)
            if records and field < 504 and records[field] != m.get('source'):
                raise ValueError(f"{key} source changed, recheck {issue['id']}")
        required_labels = features.labels(m)
        if required_labels != {v for v in issue['labels'] if v.startswith(('feat-', 'tech-', 'front-'))}:
            raise ValueError(f"{issue['id']} needs a feature label refresh")
        total, result = assess(issue)
        tags, rules = features.associations(m)
        def counts(key):
            return ' '.join(f'{name}={value}' for name, value in sorted(m.get(key, {}).items()))
        parent = next((d['depends_on_id'] for d in issue.get('dependencies', [])
                       if d['type'] == 'parent-child'), '')
        row = dict(scene=key, name=m['name'], kind=kind, field=field, scope=m['scope'],
                   bead=issue['id'], status=issue['status'], review=result, total=total,
                   features=' '.join(tags), techniques=' '.join(rules), observed=' '.join(m.get('observed', [])),
                   candidates=counts('candidates'), signals=counts('signals'),
                   **{k: m.get(k, '') for k in WEIGHTS}, **{k: m.get(k, '') for k in CHECKS},
                   route=m.get('route', ''), revision=m.get('revision', ''), evidence=m.get('evidence', ''),
                   findings=m.get('findings', ''), task=issue['title'], parent=parent,
                   **{k: m.get('source', {}).get(k, '') for k in FACTS})
        rows.append(row)
    by_id = {row['bead']: row for row in rows}
    for row in rows:
        if row['kind'] == 'View':
            parent = by_id.get(row['parent'])
            if not parent or parent['kind'] not in ('Field', 'World') or parent['field'] != row['field']:
                raise ValueError('Missing field parent for ' + row['bead'])
            if parent['review'] == 'Approved' and row['review'] not in ('Approved', 'Excluded'):
                raise ValueError('Open view under approved field ' + row['bead'])
        if row['parent'] and row['parent'] not in ids:
            raise ValueError('Missing parent for ' + row['bead'])
    required = {f'M{i:03}' for i in range(512)} | {f'P{i:02}' for i in range(16)} | {f'T{i}' for i in range(4)}
    if required - scenes:
        raise ValueError('Missing scenes ' + ', '.join(sorted(required - scenes)))
    counts = Counter(r['kind'] for r in rows)
    if any(counts[k] != n for k, n in BASE.items()):
        raise ValueError('Missing or extra base records')
    if not {r['scene'] for r in rows if r['kind'] == 'Program'} == {f'P{i:02}' for i in range(16)}:
        raise ValueError('Wrong program keys')
    if not {r['scene'] for r in rows if r['kind'] == 'Tunnel'} == {f'T{i}' for i in range(4)}:
        raise ValueError('Wrong tunnel keys')
    return sorted(rows, key=lambda row: row['scene'])


def spreadsheet(rows):
    out = io.StringIO(newline='')
    writer = csv.DictWriter(out, fieldnames=rows[0].keys(), lineterminator='\n')
    writer.writeheader()
    for row in rows:
        # Keep free-form review notes literal in spreadsheet programs.
        writer.writerow({k: "'" + v if isinstance(v, str) and re.match(r'^\s*[=+@-]', v) else v
                         for k, v in row.items()})
    return out.getvalue()


def impact(rows):
    result = []
    for key, prefix in [('features', 'feat-'), ('techniques', 'tech-')]:
        for label in sorted({s for row in rows for s in row[key].split()}):
            affected = [row for row in rows if label in row[key].split()]
            rules = sorted(features.BY_FEATURE[label]) if key == 'features' else [label]
            result.append(dict(label=prefix + label, techniques=' '.join(rules),
                               checks=' '.join(features.RULES[r][0] for r in rules),
                               count=len(affected), fields=sum(r['kind'] == 'Field' for r in affected),
                               pre_gate=' '.join(r['scene'] for r in affected if r['scope'] == 'Pre-Gate'),
                               scenes=' '.join(r['scene'] for r in affected),
                               beads=' '.join(r['bead'] for r in affected)))
    return result


def read_live():
    raw = subprocess.check_output(['bd', 'export'], cwd=ROOT).decode()
    return raw, [json.loads(line) for line in raw.splitlines()]


def sync(issues, updated):
    """Only import the changed issues. Respect Beads' timestamp guard on concurrent edits."""
    changes, obsolete = [], []
    now = datetime.now(timezone.utc).replace(microsecond=0)
    for old, new in zip(issues, updated):
        if old == new:
            continue
        if datetime.fromisoformat(old['updated_at'].replace('Z', '+00:00')) >= now:
            raise SystemExit('A scene just changed. Retry after the current second.')
        new['updated_at'] = now.isoformat().replace('+00:00', 'Z')
        changes.append(json.dumps(new))
        removed = set(old['labels']) - set(new['labels'])
        if removed:
            obsolete.append((new['id'], sorted(removed)))
    if changes:
        subprocess.run(['bd', 'import', '-'], input='\n'.join(changes) + '\n', cwd=ROOT, text=True, check=True)
        for bead, labels in obsolete:
            subprocess.run(['bd', 'update', bead, '--remove-label', ','.join(labels)], cwd=ROOT, check=True)
    data, live = read_live()
    lookup = {i['id']: i for i in live}
    for item in updated:
        if 'scene' in item.get('labels', []) and lookup[item['id']].get('metadata') != item['metadata']:
            raise SystemExit('Concurrent change in ' + item['id'] + '. Re-run the refresh.')
    return data, live


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--export', action='store_true', help='read local bd and export the tracked snapshot')
    modes.add_argument('--check', action='store_true', help='check tracked snapshot and CSVs without edits')
    modes.add_argument('--refresh', action='store_true', help='update derived evidence and labels in local bd, then export')
    parser.add_argument('--game', type=Path, help='verify map facts against local EN and JP game.dat')
    parser.add_argument('--rooms', type=Path, help='room_survey.csv from the same game.dat')
    parser.add_argument('--parts', type=Path, help='authored part CSV from scene_fittings.c')
    parser.add_argument('--html', type=Path, help='write a standalone mobile checklist')
    parser.add_argument('--world', type=Path, help='include the shared or illustrated world index')
    parser.add_argument('--media', type=Path, help='include the local atlas image library')
    parser.add_argument('--external', action='store_true', help='load images from a sibling directory')
    parser.add_argument('--phone', action='store_true', help='use smaller comparison images')
    args = parser.parse_args()
    if args.world and not args.html:
        parser.error('--world requires --html')
    if args.phone and not args.media:
        parser.error('--phone requires --media')
    if args.media and not args.html:
        parser.error('--media requires --html')
    if args.external and (not args.media or args.media.resolve().parent != args.html.resolve().parent):
        parser.error('--external requires --media next to the HTML file')
    if (args.rooms or args.parts) and not (args.rooms and args.parts and args.game):
        parser.error('Supply --game, --rooms and --parts together to check furniture')
    if args.refresh and args.game and not args.rooms:
        parser.error('A map refresh also needs --rooms and --parts')
    if args.export or args.refresh:
        data, issues = read_live()
    else:
        data = SNAPSHOT.read_text(encoding='utf-8')
        issues = [json.loads(line) for line in data.splitlines()]
    records = signals = fittings = None
    if args.game:
        sections = tables(args.game)
        records = scan_sections(sections)
        signals = features.survey(sections, records, block)
        if args.rooms:
            fittings = scene_fittings.placements(sections, records, block, args.rooms, args.parts)
    if args.refresh or args.game:
        updated = deepcopy(issues)
        features.refresh(updated, records, signals, fittings)
        index(updated, records)
        if args.refresh:
            data, issues = sync(issues, updated)
        elif issues != updated:
            raise SystemExit('Stale derived metadata. Inspect the survey and run --refresh.')
    rows = index(issues, records)
    placements = scene_fittings.inventory(issues)
    family_ids = {i['id'] for i in issues if i.get('issue_type') == 'task'}
    missing = {f['family'] for f in placements} - family_ids
    if missing:
        raise SystemExit('Add missing fitting Beads ' + ', '.join(sorted(missing)))
    lookup = impact(rows)
    outputs = {TABLE: spreadsheet(rows), FITTINGS: spreadsheet(placements), IMPACT: spreadsheet(lookup)}
    if args.check:
        for path, contents in outputs.items():
            if path.read_text(encoding='utf-8') != contents:
                raise SystemExit('Stale ' + path.name)
    else:
        if args.export or args.refresh:
            SNAPSHOT.write_bytes(data.encode())
        for path, contents in outputs.items():
            path.write_bytes(contents.encode())
    if args.html:
        template = Path(__file__).with_name('scene_catalog.html').read_text(encoding='utf-8')
        payload = dict(rows=rows, placements=placements, rules=features.RULES, weights=WEIGHTS)
        if args.media:
            from atlas_media import attach
            payload['media'] = attach(args.media, args.external, args.phone)
            keys = {r['scene']: r['field'] for r in rows}
            for frame in payload['media']['frames']:
                if keys.get(frame['key']) != frame['field']:
                    raise ValueError(f"Missing or mismatched scene {frame['key']}")
        if args.world:
            directory = ROOT / 'world'
            sys.path.insert(0, str(directory))
            from export import read
            from shared import fingerprint
            payload['world'] = read(args.world, fingerprint())
            template = template.replace('<!--WORLD-->', (directory/'browser.html').read_text(encoding='utf-8'))
        text = json.dumps(payload, ensure_ascii=False, separators=(',', ':')).replace('<', r'\u003c')
        args.html.write_text(template.replace('/*SCENES*/', text), encoding='utf-8')
    print(len(rows), 'scene issues,', len(placements), 'fitting records')
    for key in ('kind', 'scope', 'review', 'total'):
        print(key, dict(Counter(r[key] for r in rows)))


if __name__ == '__main__':
    main()
