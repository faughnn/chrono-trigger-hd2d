"""Build the private world database and optional public index and charts."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sqlite3
import tempfile

import catalog
from chrono import rules
from chrono.source import Source, catalog as beads, map_digest, media, room_names
import discovery
import metrics
import shared

HERE = Path(__file__).resolve().parent
PUBLIC = HERE.parent / 'docs/ct'


def populate(db, game, plan, frames):
    db.executescript(shared.SCHEMA + shared.PRIVATE)
    source = Source(game)
    issues = [json.loads(line) for line in beads.SNAPSHOT.read_text().splitlines()]
    records = beads.index(issues, beads.scan_sections(source.data))
    placements = beads.scene_fittings.inventory(issues)
    for table, rows in ((beads.TABLE, records), (beads.FITTINGS, placements)):
        if beads.spreadsheet(rows) != table.read_text():
            raise ValueError(f'Stale {table.name}. Refresh the Beads export.')
    db.executemany('INSERT INTO metadata VALUES (?,?)', [
        ('source', sha256(game.read_bytes()).hexdigest()), ('catalog', shared.fingerprint()),
        ('map_source', map_digest(source.data))])
    catalog.insert_scenes(db, records, source.names, beads.WEIGHTS, beads.CHECKS)
    source.fields(db)
    source.worlds(db)
    rules.definitions(db, source.names)
    catalog.objects(db, source.names, placements, rules.support)
    active = {r['scene'] for r in records if r['scope']=='Pre-Gate'}
    previews = discovery.scan(db, source, 'Pre-Gate', active)
    db.executemany('INSERT INTO sample_sites VALUES (?,?,?,?,?)', (
        (*key, scene, x, y) for key, sites in previews.items() for scene, x, y in sites))
    discovery.scan(db, source, 'All', set(source.fronts))
    rules.evidence(db, plan, frames, source.names['reviews'], room_names())
    metrics.measure(db)
    catalog.validate(db)
    return source


def publication_scopes(plan, frames):
    def keys(shots):
        return {(r, int(t), s['scene'], s['field']) for r, group in shots.items()
                for t, s in group.items()}

    opening = keys(media.capture_plan(pre_gate=True))
    full = keys(media.capture_plan())
    observed = set()
    for f in frames:
        route, tick = f['route'], f['tick']
        key = route, tick, plan[route][str(tick)]['scene'], f['field']
        if not f['brightness'] or 'market' not in f or (key not in opening and 'authored' not in f):
            raise ValueError('Public coverage requires lit frames with current probes')
        observed.add(key)
    if observed == full:
        return ('Pre-Gate', 'All')
    if observed == opening:
        return ('Pre-Gate',)
    raise ValueError('Public coverage requires the complete opening or full replay plan')


def build(game, out, frames, plan, publish=False):
    if publish:
        import progress
        scopes = publication_scopes(plan, frames)
    out.mkdir(parents=True, exist_ok=True)
    target = out/'world.sqlite'
    with tempfile.TemporaryDirectory(dir=out) as folder:
        temp = Path(folder)/'world.sqlite'
        db = sqlite3.connect(temp)
        try:
            source = populate(db, game, plan, frames)
            from export import store
            store(db, source)
            totals = metrics.summary(db)
            sampled = metrics.sampled_maps(db)
            db.commit()
            print('Before the First Time Jump', totals['Pre-Gate'])
            print('Full Game', totals['All'])
            print('Sampled maps', sampled)
        finally:
            db.close()
        temp.replace(target)
    if publish:
        if 'All' in scopes:
            shared.publish(target)
        for scope in scopes:
            progress.publish(scope, totals[scope], sampled[scope], PUBLIC)
            print('Published', progress.REPORTS[scope][0])
    print(target)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--frames', type=Path, help='verified Atlas replay/frames.json')
    parser.add_argument('--plan', type=Path, default=media.PLAN)
    parser.add_argument('--publish', action='store_true', help='refresh charts and publish the artwork-free index for a full replay plan')
    args = parser.parse_args()
    frames = json.loads(args.frames.read_text()) if args.frames else []
    build(args.game, args.output, frames, media.capture_plan(args.plan), args.publish)
