"""Build the atlas image library from a local conversion and verified replays.

All output belongs under build/. The map renderer is deliberately static. It
decodes the two base layers, never supplies missing art or claims a play route.
"""
import base64
from collections import defaultdict
import csv
import hashlib
import json
import re
from pathlib import Path
import struct
import subprocess

import numpy as np
from scene_catalog import tables, block, FITTINGS, ROOT, TABLE

PLAN = ROOT / 'native/ct/tests/atlas_views.json'


def pre_gate_keys():
    with TABLE.open(encoding='utf-8', newline='') as stream:
        return {row['scene'] for row in csv.DictReader(stream) if row['scope'] == 'Pre-Gate'}


def capture_plan(path=PLAN, pre_gate=False):
    plan = json.loads(path.read_text(encoding='utf-8'))
    if not pre_gate:
        return plan
    keys = pre_gate_keys()
    active = {}
    for route, shots in plan.items():
        subset = {t: shot for t, shot in shots.items() if shot['scene'] in keys}
        if subset:
            active[route] = subset
    if not active:
        raise ValueError('This plan has no pre-Gate comparisons')
    return active


def colour_table(data):
    words = np.frombuffer(data, dtype='<u2').astype('uint32')
    return (((words[:, None] >> [0, 5, 10]) & 31) * 255 // 31).astype('uint8')


def graphic_tiles(sections, name, sheets, first):
    pixels = np.zeros((1024, 8, 8), dtype='uint8')
    for n, sheet in enumerate(sheets):
        if sheet == (255 if first else 128):
            continue
        chunk = np.frombuffer(block(sections, name, sheet), dtype='uint8').reshape(-1, 8, 8)
        start = first + 128 * n
        size = min(len(chunk), 124 if first and n == 5 else 128)
        pixels[start:start + size] = chunk[:size]
    return pixels


def metatiles(raw, pixels):
    cells = np.frombuffer(raw, dtype=[('tile','<u2'),('pal','u1'),('high','u1'),('h','u1'),('v','u1')])
    indices = pixels[cells['tile']]
    for key, axis in [('h', 2), ('v', 1)]:
        flip = cells[key].astype(bool)
        indices[flip] = np.flip(indices[flip], axis=axis)
    ranks = 1 + 2 * cells['high'][:, None, None]
    result = np.where(indices, 16 * cells['pal'][:, None, None] + indices + 256 * ranks.astype('uint16'), 0)
    return result.reshape(-1, 2, 2, 8, 8).transpose(0, 1, 3, 2, 4).reshape(-1, 16, 16)


def raster(grid, tiles):
    h, w = grid.shape
    return tiles[grid].transpose(0, 2, 1, 3).reshape(h * 16, w * 16)


def composite(front, back, palette):
    # BG1 wins ties. A transparent cell contributes neither colour nor priority.
    win = np.where((front >> 8) >= (back >> 8), front, back)
    return palette[win & 127]


def fields(s):
    layouts = list(struct.iter_unpack('<4I10B4b3B3x', s['place_layouts', 0]))
    grids = np.frombuffer(s['layout_tiles', 0], dtype='<u2')
    lookup = {}
    for number, p in enumerate(struct.iter_unpack('<4B2H5Bx', s['place_records', 0])):
        _, ts, _, colours, layout, _, left, right, top, bottom, full = p
        if number >= 496 or ts == 255 or colours == 255:
            continue
        spec = layouts[layout]
        if ts not in lookup:
            sheets = s['ground_sheet_sets', 0][ts * 8:ts * 8 + 6]
            art = graphic_tiles(s, 'ground_sheets', sheets, 256)
            lookup[ts] = metatiles(block(s, 'place_tile_sets', ts), art)
        w, h = spec[4:6]
        if full:
            left, right, top, bottom = 0, w - 1, 0, h - 1
        right, bottom = min(w, right + 1), min(h, bottom + 1)
        if right <= left or bottom <= top:
            continue
        layers = []
        for i in (0, 1):
            width, height = spec[4 + 2*i:6 + 2*i]
            grid = grids[spec[i]:spec[i]+width*height].reshape(height, width)
            # Other-sized backgrounds wrap. This is the initial plane at zero drift.
            crop = grid[np.ix_(np.arange(top,bottom) % height, np.arange(left,right) % width)]
            layers.append(raster(crop, lookup[ts]))
        palette = np.zeros((8, 16, 3), dtype='uint8')
        palette[1:, 1:] = colour_table(s['place_colours', 0][210*colours:210*(colours+1)]).reshape(7, 15, 3)
        yield number, composite(*layers, palette.reshape(-1, 3)), left * 16, top * 16


def worlds(s):
    for i, world in enumerate(struct.iter_unpack('<22B3H', s['world_records', 0])):
        if 128 in (world[8], world[14], world[15]):
            continue
        pixels = graphic_tiles(s, 'world_tile_blocks', world[:7], 0)
        start = world[14] * 12288
        art = metatiles(s['world_big_tiles', 0][start:start+12288], pixels)
        start = world[15] * 12288
        grid = np.frombuffer(s['world_maps', 0], dtype='uint8', count=12288, offset=start).reshape(2, 64, 96)
        palette = np.zeros((128,3), dtype='uint8')
        colours = colour_table(block(s, 'world_colour_blocks', world[8]))[:128]
        palette[:len(colours)] = colours
        yield i+496, composite(raster(grid[0],art[:256]),raster(grid[1],art[256:]),palette), 0, 0


def ppm(rgb):
    h, w, _ = rgb.shape
    return f'P6\n{w} {h}\n255\n'.encode() + rgb.tobytes()


def encode(source, options):
    args = ['magick', '-limit', 'thread', '1', 'ppm:-', '-strip', *options.split()]
    return subprocess.check_output(args, input=source)


class Media:
    def __init__(self, path):
        self.path = path
        path.mkdir(parents=True, exist_ok=True)

    def store(self, pixels, options='-quality 84 webp:-'):
        digest = hashlib.sha256(options.encode() + pixels).hexdigest()[:20]
        name = digest + ('.png' if options.endswith('png24:-') else '.webp')
        target = self.path / name
        if not target.is_file():
            encoded = encode(pixels, options)
            temp = target.with_suffix('.partial')
            temp.write_bytes(encoded)
            temp.replace(target)
        return name

    def maps(self, game):
        return self.maps_from_sections(tables(game))

    def preview(self, rgb, thumbnail):
        options = '-resize 220x180> -quality 76 webp:-' if thumbnail else '-define webp:lossless=true webp:-'
        return self.store(ppm(rgb), options)

    def maps_from_sections(self, sections):
        maps, icons = {}, {}
        grouped = defaultdict(list)
        with FITTINGS.open(encoding='utf-8', newline='') as stream:
            for item in csv.DictReader(stream):
                grouped[item['scene']].append(item)
        for group in (fields, worlds):
            for number, rgb, left, top in group(sections):
                key = f'M{number:03}'
                h,w,_ = rgb.shape
                if rgb.any():
                    maps[key] = dict(src=self.preview(rgb, True),
                                     width=w, height=h, x=left, y=top)
                for f in grouped[key]:
                    x,y = int(f['x'])-left, int(f['y'])-top
                    dx,dy = int(f['width']), int(f['height'])
                    if x < 0 or y < 0 or x + dx > w or y + dy > h:
                        raise ValueError(f'Bad fitting window {key} {f["site"]}')
                    tile = rgb[y:y+dy,x:x+dx]
                    if tile.any():
                        icons['/'.join((key, f['feature'], f['site']))] = self.preview(tile, False)
        return dict(maps=maps, icons=icons)

    def artwork(self, raw, meta, phone=False):
        key = meta['scene']
        if not re.fullmatch(r'M[0-9]{3}|V[0-9]{3}\.[0-9]+', key):
            raise ValueError(f'Invalid scene key {key}')
        if key.startswith('V') and int(key[1:4]) != raw['field']:
            raise ValueError(f'Wrong view {key}')
        if raw['field'] != meta['field'] or (key.startswith('M') and key != f"M{raw['field']:03}"):
            raise ValueError(f'Wrong map {key}')
        if raw['brightness'] == 0:
            raise ValueError(f'Blank transition {key}')
        row = dict(raw, title=meta['title'], key=key)
        row.pop('previous')
        frame = f"{raw['index']:06}.ppm"
        arrays = {}
        for mode in ('original','current','previous'):
            if mode == 'previous' and not raw['previous']:
                continue
            pixels = (self.source / raw['route'] / mode / frame).read_bytes()
            if not pixels.startswith(b'P6\n800 600\n255\n') or len(pixels) != 1440015:
                raise ValueError(f'Bad capture resolution {key}')
            arrays[mode] = np.frombuffer(pixels, dtype='uint8', offset=15).reshape(-1, 3)
            row[mode] = self.store(pixels, '-resize 480x360 -quality 72 webp:-') if phone else self.store(pixels)
            if mode == 'current':
                row['thumb'] = self.store(pixels, '-resize 160x120 -quality 75 webp:-')
        if raw['mode'] != 'original':
            # Count changed output pixels before any WebP compression or phone resizing.
            for baseline in ('original', 'previous'):
                if baseline in arrays:
                    changed = (arrays[baseline] != arrays['current']).any(axis=1)
                    row[baseline + '_changed'] = int(changed.sum())
            plane = self.source / raw['route'] / 'current' / f"{raw['tick']}.ppm"
            data = plane.read_bytes()
            if not data.startswith(b'P6\n256 224\n255\n') or len(data) != 172047:
                raise ValueError(f'Bad diagnostic plane {key}')
            row['mask'] = self.store(data, 'png24:-')
        return row

    def captured(self, directory, plan, phone=False):
        self.source = directory
        frames = json.loads((directory/'frames.json').read_text())
        expected = {(k,t) for k,v in plan.items() for t in v}
        if len(frames) != len(expected) or {(r['route'], str(r['tick'])) for r in frames} != expected:
            raise ValueError('Replay output and shot plan differ')
        return [self.artwork(r, plan[r['route']][str(r['tick'])], phone) for r in frames]


def library(directory, game, replay, plan=PLAN):
    media = Media(directory)
    content = media.maps(game)
    shots = plan if isinstance(plan, dict) else capture_plan(plan)
    content['frames'] = media.captured(replay, shots)
    phone = dict(content, frames=media.captured(replay, shots, phone=True))
    (directory/'phone.json').write_text(json.dumps(phone, ensure_ascii=False), encoding='utf-8')
    (directory/'index.json').write_text(json.dumps(content, ensure_ascii=False), encoding='utf-8')
    return content


def attach(directory, external=False, phone=False):
    index = directory / ('phone.json' if phone else 'index.json')
    content = json.loads(index.read_text(encoding='utf-8'))
    assets = {}
    for group in [content['icons'].values(), (m['src'] for m in content['maps'].values()),
                  (v for r in content['frames'] for k,v in r.items()
                   if v and k in ('original','current','previous','mask','thumb'))]:
        for name in sorted(set(group)):
            path = directory / name
            if path.name != name or path.suffix not in ('.png','.webp') or not path.is_file():
                raise ValueError(f'Missing or invalid atlas file {name}')
            if external:
                assets[name] = directory.name + '/' + name
            else:
                assets[name] = 'data:image/' + path.suffix[1:] + ';base64,' + base64.b64encode(path.read_bytes()).decode()
    return dict(content, assets=assets)
