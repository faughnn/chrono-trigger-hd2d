"""Chrono Trigger adapter for the local world index. No access to the game at runtime."""
import hashlib
import json
from pathlib import Path
import struct
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parents[1] / 'native/ct/tools'
sys.path.insert(0, str(TOOLS))
import atlas_media as media
import scene_catalog as catalog
from scene_fittings import tile_labels


def map_digest(sections):
    """Check all the inputs for the private grids and previews, independent of scripts."""
    digest = hashlib.sha256()
    for name in ('place_records', 'place_layouts', 'layout_tiles', 'layout_ground', 'ground_kinds',
                 'place_tile_sets', 'place_over_sets', 'ground_sheet_sets', 'ground_sheets',
                 'place_colours', 'place_moving_tiles', 'world_records', 'world_maps',
                 'world_big_tiles', 'world_tile_blocks', 'world_colour_blocks'):
        for key in (name, name + '.starts'):
            if key != name and (key, 0) not in sections:
                continue
            data = sections[key, 0]
            digest.update(key.encode() + struct.pack('<I', len(data)))
            digest.update(data)
    return digest.hexdigest()


def closed(kind):
    """Only flag a whole square if every ground selected by its shape is closed."""
    a = kind[6:8] == (0, 0)
    b = kind[8:10] == (0, 0)
    if kind[0] == 1:
        return b
    return a and b if 2 <= kind[0] <= 29 else a


def matrix(numbers, spec, layer):
    w, h = spec[4 + layer * 2:6 + layer * 2]
    return numbers[spec[layer]:spec[layer] + w * h].reshape(h, w)


def tiles(db, key, kind, raw, labels=None, pixels=None, moving=()):
    db.execute('INSERT INTO tilesets VALUES (?,?)', (key, kind))
    for n in range(len(raw) // 24):
        cells = raw[n * 24:n * 24 + 24]
        parts = list(struct.iter_unpack('<H4B', cells))
        label = (labels or {}).get((key, n), {})
        signature = hashlib.sha256(cells).hexdigest()
        ink = int(np.count_nonzero(pixels[n])) if pixels is not None else None
        db.execute('INSERT INTO tiles VALUES (?,?,?,?,?,?,?,?,?)', (
            key, n, signature, ink, sum(c[2] for c in parts), int(any(c[0] in moving for c in parts)),
            label.get('name'), label.get('category'), label.get('evidence')))


def layer(db, scene, number, plane, ts, grid, bounds=None, ground=None):
    if not db.execute('SELECT 1 FROM planes WHERE id=?', (plane,)).fetchone():
        h, w = grid.shape
        db.execute('INSERT INTO planes VALUES (?,?,?)', (plane, w, h))
        db.executemany('INSERT INTO cells VALUES (?,?,?,?,?)', (
            (plane, x, y, int(v), int(ground[y, x]) if ground is not None else None)
            for y, row in enumerate(grid) for x, v in enumerate(row)))
    db.execute('INSERT INTO layers VALUES (?,?,?,?,?)', (scene, number, plane, ts, bounds is not None))
    counts = np.bincount(grid.ravel())
    if bounds is not None:
        x, y, right, bottom = bounds
        window = np.bincount(grid[y:bottom, x:right].ravel(), minlength=len(counts))
    db.executemany('INSERT INTO tile_usage VALUES (?,?,?,?,?,?)', (
        (scene, number, ts, v, int(c), None if bounds is None else int(window[v]))
        for v, c in enumerate(counts) if c))


class Source:
    def __init__(self, path=None, *, sections=None):
        self.data = catalog.tables(path) if sections is None else sections
        self.art = {}
        self.fronts = {}
        self.names = json.loads((HERE / 'catalog.json').read_text())
        self.labels = {(f'F{ts}', tile): spec for (ts,tile),spec in tile_labels().items()}

    def fields(self, db):
        s = self.data
        layouts = list(struct.iter_unpack('<4I10B4b3B3x', s['place_layouts', 0]))
        grids = np.frombuffer(s['layout_tiles', 0], dtype='<u2')
        ground = np.frombuffer(s['layout_ground', 0], dtype='<u2')
        kinds = list(struct.iter_unpack('<12B', s['ground_kinds', 0]))
        db.executemany('INSERT INTO ground_types VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?)',
                       ((i, *k, closed(k)) for i, k in enumerate(kinds)))
        records = list(struct.iter_unpack('<4B2H5Bx', s['place_records', 0]))
        overlays = set()
        for n, (_, ts, over, pal, layout, _, left, right, top, bottom, full) in enumerate(records[:496]):
            if ts == 255:
                continue
            scene, key = f'M{n:03}', f'F{ts}'
            spec = layouts[layout]
            if key not in self.art:
                sheets = s['ground_sheet_sets', 0][ts * 8:ts * 8 + 6]
                raw = catalog.block(s, 'place_tile_sets', ts)
                art = media.metatiles(raw, media.graphic_tiles(s, 'ground_sheets', sheets, 256))
                moving = set()
                for i in range(12):
                    start, = struct.unpack_from('<H', s['place_moving_tiles', 0], (ts * 12 + i) * 34)
                    if start != 65535:
                        moving.update(range(start, start + 4))
                tiles(db, key, 'field', raw, self.labels, art, moving)
                self.art[key] = art
            w, h = spec[4:6]
            bounds = (0, 0, w, h) if full else (left, top, min(w, right + 1), min(h, bottom + 1))
            front, back = (matrix(grids, spec, i) for i in range(2))
            levels = ground[spec[3]:spec[3] + w*h].reshape(h, w)
            same = front.shape == back.shape and not any(spec[i] for i in (11, 13, 14, 15))
            layer(db, scene, 1, f'L{layout}.1', key, front, bounds, levels)
            layer(db, scene, 2, f'L{layout}.2', key, back, bounds if same else None)
            self.fronts[scene] = (layout, key, pal, bounds, front, back if same else None, levels)
            if spec[10] and over != 255:
                if over not in overlays:
                    tiles(db, f'O{over}', 'overlay', catalog.block(s, 'place_over_sets', over))
                    overlays.add(over)
                layer(db, scene, 3, f'L{layout}.3', f'O{over}', matrix(grids, spec, 2))
        # Layer three may retain prior graphics. A missing set has no independent artwork.
        if set(self.labels) - set(db.execute('SELECT tileset,tile FROM tiles')):
            raise ValueError('Label without a source tile')

    def worlds(self, db):
        s = self.data
        seen = set()
        for i, record in enumerate(struct.iter_unpack('<22B3H', s['world_records', 0])):
            big, layout = record[14:16]
            if 128 in (big, layout):
                continue
            grid = np.frombuffer(s['world_maps', 0], dtype='uint8', count=12288,
                                 offset=layout*12288).reshape(2, 64, 96)
            for n in (0, 1):
                key = f'W{big}.{n+1}'
                if key not in seen:
                    start = (big*2+n)*6144
                    tiles(db, key, 'world', s['world_big_tiles', 0][start:start+6144])
                    seen.add(key)
                layer(db, f'M{496+i}', n+1, f'W{layout}.{n+1}', key, grid[n], (0, 0, 96, 64))

    def palette(self, scene):
        pal = self.fronts[scene][2]
        colours = np.zeros((8, 16, 3), dtype='uint8')
        if pal != 255:
            colours[1:, 1:] = media.colour_table(
                self.data['place_colours', 0][210*pal:210*(pal+1)]).reshape(7, 15, 3)
        return colours.reshape(128, 3)

    def crop(self, scene, x, y):
        """Decode a centred five-tile neighbourhood inside the initial window."""
        _, key, _, bounds, fg, bg, _ = self.fronts[scene]
        i, j, right, bottom = bounds
        l, r = max(i, x-2), min(right, x+3)
        t, b = max(j, y-2), min(bottom, y+3)
        a = media.raster(fg[t:b, l:r], self.art[key])
        lower = media.raster(bg[t:b, l:r], self.art[key]) if bg is not None else np.zeros_like(a)
        result = np.zeros((80, 80, 3), dtype='uint8')
        result[(t-y+2)*16:(b-y+2)*16, (l-x+2)*16:(r-x+2)*16] = media.composite(a, lower, self.palette(scene))
        return result


def room_names():
    # Keep the instrumented room plan and semantic family names in sync.
    text = (TOOLS.parent / 'src/video/interior.h').read_text()
    names = text.split('typedef enum RoomKind {', 1)[1].split('KINDS', 1)[0].split(',')
    return [s.strip().lower().replace('_', '-') for s in names if s.strip()]
