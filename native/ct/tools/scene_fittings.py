"""Group static furniture candidates without writing source tiles to the tracker."""
from collections import defaultdict
from hashlib import sha256
import csv
import json
from pathlib import Path
import struct


TILE_LABELS = Path(__file__).resolve().parents[3] / 'world/chrono/tiles.json'


def tile_labels(singles=TILE_LABELS, families=TILE_LABELS.with_name('tile_families.json')):
    """Expand reviewed membership only. A neighbouring ID need not be related."""
    labels = {}
    def register(ts, tile, row):
        if (ts,tile) in labels or not all(row.get(k) for k in ('category','name','evidence')):
            raise ValueError(f'Conflicting or incomplete tile label {ts}/{tile}')
        labels[ts,tile] = row

    for row in json.loads(singles.read_text()):
        register(row['set'],row['id'],row)
    for ts, groups in json.loads(families.read_text()).items():
        for group in groups:
            if 'object' in group:
                raise ValueError('Declare standalone objects individually')
            for tile in group['ids']:
                register(int(ts),tile,group)
    return labels


def tile_objects():
    """Only explicit standalone objects qualify. Most labelled tiles are fragments."""
    return {key: r['object'] for key,r in tile_labels().items() if r.get('object')}


def placements(sections, fields, block, rooms, parts):
    layouts = list(struct.iter_unpack('<4I10B4b3B3x', sections['place_layouts', 0]))
    places = list(struct.iter_unpack('<4B2H5Bx', sections['place_records', 0]))
    tiles = [t for t, in struct.iter_unpack('<H', sections['layout_tiles', 0])]
    cells = {ts: block(sections, 'place_tile_sets', ts) for ts in range(64)}
    found = defaultdict(list)
    signatures = {}

    def add(field, kind, x, y, width, height, origin):
        src = fields[field]
        ts, layout = src['tileset'], layouts[src['layout_id']]
        left, right, top, bottom, full = places[field][6:]
        if full:
            left, right, top, bottom = 0, layout[4] - 1, 0, layout[5] - 1
        if not (x >= left * 16 and y >= top * 16 and x + width <= (right + 1) * 16
                and y + height <= (bottom + 1) * 16 and ts != 'None'):
            if origin == 'chest-table':
                return  # Keep the raw record count in the scene. No visible placement inferred.
            raise ValueError(f'Outside field {field} window at {x},{y}')
        if min(x, y) < 0 or min(width, height) <= 0 or any(n % 8 for n in (x, y, width, height)):
            raise ValueError(f'Invalid fitting bounds for {field}')
        # A conservative signature includes backing, priority, palette slots and flips.
        # The field palette itself is free to vary. Never match tile IDs across sets.
        stamp = sha256(f'{ts}/{kind}/{width}/{height}/'.encode())
        front = ''
        occupied = 0
        for layer in (0, 1):
            w, h = layout[4 + layer * 2:6 + layer * 2]
            if x + width > w * 16 or y + height > h * 16 or (layer and any(layout[i] for i in (11, 13, 14, 15))):
                if origin == 'chest-table':
                    stamp = None
                    break
                raise ValueError(f'Cannot align layers in {field}')
            for v in range(y, y + height, 8):
                for u in range(x, x + width, 8):
                    tile = tiles[layout[layer] + (v // 16) * w + u // 16]
                    offset = (tile * 4 + (v // 8 % 2) * 2 + u // 8 % 2) * 6
                    stamp.update(cells[ts][offset:offset + 6])
                    occupied += int(tile != 0)
            # Ignore a bare or nearly empty front. A match with a different
            # backing is a reuse lead and still needs an in-game comparison.
            if not layer and occupied * 2 >= width * height // 64:
                front = stamp.hexdigest()[:12]
                if signatures.setdefault(front, stamp.digest()) != stamp.digest():
                    raise ValueError('Foreground ID collision')
        code = stamp.hexdigest()[:12] if stamp else ''
        if code and signatures.setdefault(code, stamp.digest()) != stamp.digest():
            raise ValueError('Pattern ID collision')
        found[field].append(dict(feature=kind, x=x, y=y, width=width, height=height, front=front, pattern=code, origin=origin))

    for path, origin in [(rooms, 'room-plan'), (parts, 'authored')]:
        with path.open(encoding='utf-8', newline='') as stream:
            for row in csv.DictReader(stream):
                field = int(row['field'])
                src = fields[field]
                if origin == 'room-plan' and (src['layout_id'], src['tileset']) != (int(row['layout']), int(row['tileset'])):
                    raise ValueError(f'Stale room survey for field {field}')
                kind = row['candidate'].lower().replace('_', '-')
                source = 'market-plan' if kind in ('market-stall', 'balloon-cart', 'banquet') else origin
                add(field, kind, *(int(row[k]) for k in ('x', 'y', 'width', 'height')), source)
    singles = tile_objects()
    allowed = {ts for ts, _ in singles}
    for field in range(496):
        # A stall can contain a separate prop. Keep both records.
        _, ts, _, _, layout, _, left, right, top, bottom, full = places[field]
        if ts in allowed:
            plane = layouts[layout]
            w, h = plane[4:6]
            if full:
                left, right, top, bottom = 0, w - 1, 0, h - 1
            for y in range(top, min(h, bottom + 1)):
                for x in range(left, min(w, right + 1)):
                    tile = tiles[plane[0] + y * w + x]
                    if (ts, tile) in singles:
                        add(field, singles[ts, tile], x * 16, y * 16, 16, 16, 'tile-label')
        for x, y, *_ in struct.iter_unpack('<4B2H', block(sections, 'place_chests', field)):
            # A matching live room print and an interaction square
            # describe one fitting. Preserve its native provenance.
            same = next((f for f in found[field] if f['feature']=='chest'
                         and f['x']==x*16 and f['y']==y*16 and f['origin']=='room-plan'), None)
            if same:
                same['origin'] = 'chest-table'
            else:
                add(field, 'chest', x * 16, y * 16, 16, 16, 'chest-table')
    if not all(any(item['origin'] == source for group in found.values() for item in group)
               for source in ('authored', 'room-plan', 'market-plan')):
        raise ValueError('Missing fitting survey')
    return found


def inventory(issues):
    rows = []
    uses, sites, fronts = defaultdict(set), defaultdict(set), defaultdict(set)
    unique = set()
    for issue in issues:
        m = issue.get('metadata') or {}
        for item in m.get('fittings', []):
            src = m['source']
            site = f"L{src['layout_id']}-{item['x']}-{item['y']}-{item['width']}x{item['height']}"
            identity = (m['scene'], site, item['feature'])
            if identity in unique:
                raise ValueError(f'Duplicate placement {identity}')
            unique.add(identity)
            code = item['pattern']
            if item['front']:
                fronts[item['front']].add(m['scene'])
            if code:
                uses[code].add(m['scene'])
                sites[code].add(site)
            rows.append(dict(feature=item['feature'], family='ct-fit-' + item['feature'], front=item['front'],
                             front_scenes='', pattern=code, site=site, scene=m['scene'],
                             name=m['name'], bead=issue['id'], layout_id=src['layout_id'],
                             tileset=src['tileset'], palette=src['palette'], x=item['x'], y=item['y'],
                             width=item['width'], height=item['height'], origin=item['origin']))
    for row in rows:
        code = row['pattern']
        row['front_scenes'] = ' '.join(sorted(fronts[row['front']]))
        row.update(positions=len(sites[code]) if code else '', scenes=' '.join(sorted(uses[code])))
    return sorted(rows, key=lambda a: (a['feature'], a['front'], a['pattern'], a['scene'], a['y'], a['x']))
