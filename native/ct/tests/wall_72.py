#!/usr/bin/env python3
"""Compare original, measured and fixed-height residential scenes on Linux Vulkan."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import atlas_capture as atlas
import present


def routes():
    plan = json.loads((atlas.TESTS/'atlas_views.json').read_text())
    selected = {}
    fields = set()
    for name, shots in plan.items():
        rooms = {int(t): s for t,s in shots.items() if s['field'] in present.RESIDENCES}
        if rooms:
            selected[name] = rooms
            fields.update(s['field'] for s in rooms.values())
    if fields != set(present.RESIDENCES):
        raise ValueError(f'Check missing residential fields: {set(present.RESIDENCES)-fields}')
    return selected


def pixels(path, width=800, height=600):
    header = f'P6\n{width} {height}\n255\n'.encode()
    with path.open('rb') as f:
        if f.read(len(header)) != header:
            raise ValueError(f'Unexpected frame size at {path}')
        return np.fromfile(f, dtype='uint8').reshape(height, width, 3)


def check_planes(path, tick, before, after):
    # atlas_probe writes layer priority, support + 64 and a solid-cap mask.
    a,b = [pixels(path/mode/f'{tick}.ppm', 256, 224) for mode in ('current','fixed72')]
    cap = a[:,:,2] != 0
    if not cap.any() or not np.array_equal(a[:,:,2], b[:,:,2]):
        raise ValueError(f'Changed or empty wall mask at {path} {tick}')
    if not np.array_equal(a[:,:,0], b[:,:,0]) or not np.array_equal(a[~cap,1], b[~cap,1]):
        raise ValueError(f'Changed priority or supporting floor at {path} {tick}')
    if np.any(a[cap,1] != before+64) or np.any(b[cap,1] != after+64):
        raise ValueError(f'Inconsistent cap elevation at {path} {tick}')
    return int(cap.sum())


def compare(route, shots, runs, output):
    original, measured, fixed = runs
    atlas.verify(original, measured)
    atlas.verify(measured, fixed)
    rows = []
    for index,(a,b) in enumerate(zip(measured[0], fixed[0])):
        tick = a['tick']
        meta = shots[tick]
        if (a['field'] != meta['field'] or a['mode'] != 'room' or b['mode'] != 'room' or
                original[0][index]['mode'] != 'original' or not a['brightness'] or not a['span']):
            raise ValueError(f'Unexpected presentation at {route} {tick}')
        if any(a[k] != b[k] for k in ('span','actors','boxes')):
            raise ValueError(f'Changed source evidence at {route} {tick}')
        # A raised deck contributes to the outer cap independently of the wall.
        deck = 48 if a['field'] == 12 else 0
        if b['cap'] != 72+deck:
            raise ValueError(f"Unexpected cap {b['cap']} at {route} {tick}")
        path = output/route
        samples = check_planes(path, tick, a['cap'], b['cap'])
        name = f'{index:06}.ppm'
        current = pixels(path/'current'/name)
        trial = pixels(path/'fixed72'/name)
        changed = int((current != trial).any(axis=2).sum())
        if a['cap'] == b['cap'] and changed:
            raise ValueError(f'Control frame changed at {route} {tick}')
        rows.append(dict(meta, route=route, tick=tick, index=index, span=a['span'],
                         current=a['cap'], fixed=b['cap'], deck=deck, changed=changed, samples=samples))
    return rows


def capture(build, output, jobs):
    binary = atlas.build(build)

    def run(pair):
        route, shots = pair
        runs = [atlas.replay(binary, output, route, sorted(shots), mode)
                for mode in ('original','current','fixed72')]
        rows = compare(route, shots, runs, output)
        print(route, len(rows), 'matched', flush=True)
        return rows

    with ThreadPoolExecutor(jobs) as pool:
        rows = [r for result in pool.map(run, routes().items()) for r in result]
    (output/'walls.json').write_text(json.dumps(rows, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
    print(len(rows), 'matched triples,', sum(r['changed'] > 0 for r in rows), 'changed views')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--jobs', type=int, default=3)
    args = parser.parse_args()
    capture(args.build, args.output, args.jobs)
