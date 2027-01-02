#!/usr/bin/env python3
"""Build a mobile visual atlas from a Linux Vulkan build and controller routes."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import time

import atlas_capture
import atlas_media


def rebuild(args):
    build = args.directory.resolve()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    replay = out / 'replay'
    images = out / 'media'
    game = build / 'game.dat'
    catalog = [sys.executable, Path(__file__).with_name('scene_catalog.py'), '--check']
    subprocess.run(catalog + ['--game', game], check=True)
    plan = atlas_media.capture_plan(args.plan, args.pre_gate)
    frames = atlas_capture.capture(build, replay, plan, args.jobs, args.previous, args.restore)
    (replay / 'frames.json').write_text(json.dumps(frames, indent=1) + '\n')
    atlas_media.library(images, game, replay, plan)
    world = atlas_capture.ROOT / 'world/build.py'
    command = [sys.executable, world, game, out, '--frames', replay/'frames.json', '--plan', args.plan]
    if args.publish_progress:
        command.append('--publish')
    subprocess.run(command, check=True)
    catalog.extend(['--world', out/'world.sqlite'])
    for name, options in [('index.html', ['--external']), ('offline.html', []), ('phone.html', ['--phone'])]:
        tmp = out / (name + '.partial')
        subprocess.run(catalog + ['--html', tmp, '--media', images] + options, check=True)
        tmp.replace(out / name)
    print(out / 'offline.html', flush=True)


def inputs(args):
    root = atlas_capture.ROOT
    paths = [root / '.beads/issues.jsonl', args.plan, args.directory / 'game.dat']
    for directory in ('src', 'shaders', 'tests', 'tools'):
        paths.extend(p for p in (root / 'native/ct' / directory).rglob('*')
                     if p.is_file() and p.suffix in ('.h', '.c', '.shade', '.py', '.html', '.json'))
    paths.extend(p for p in (root/'world').rglob('*') if p.suffix in ('.sql', '.json', '.py', '.html'))
    paths.extend([root/'docs/ct/scenes.csv', root/'docs/ct/fittings.csv'])
    return {p: p.stat().st_mtime_ns for p in paths}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='configured Linux Vulkan Ninja directory')
    parser.add_argument('output', type=Path, help='private output directory under build/')
    parser.add_argument('--previous', type=Path, help='compatible baseline build for three-way review')
    parser.add_argument('--plan', type=Path, default=atlas_media.PLAN)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--pre-gate', action='store_true', help='capture only the active 1000 AD review')
    parser.add_argument('--restore', action='store_true', help='check a quick save and load before each shot')
    parser.add_argument('--publish-progress', action='store_true', help='refresh the opening chart, plus the full game chart and public index for a complete run')
    parser.add_argument('--watch', action='store_true', help='rebuild after local edits')
    opts = parser.parse_args()
    while True:
        before = inputs(opts)
        rebuild(opts)
        if not opts.watch:
            break
        while before == inputs(opts):
            time.sleep(3)
