#!/usr/bin/env python3
"""Replay a new game from startup through the Fair or Marle’s return, with and without the view shortcuts.

Pass a native executable with the default English data. The script isolates
saves, checks draw transitions and compares the two output mixes exactly.
"""
from pathlib import Path
import argparse
import filecmp
import os
import subprocess
import tempfile


def inputs(toggle, guardia=False):
    events = {}

    def press(frame, item, release='', length=3):
        events[frame] = item
        events[frame + length] = release

    for frame in range(20, 3000, 20):
        press(frame, 'controller=0,1' if frame % 60 else 'controller=0,80', 'controller=0,0')
    for frame in range(3000, 4690, 19):
        press(frame, 'key=58')
    # Bedroom, stairs, introduction to Lucca and front door
    for frame, key, length in [(4700, '25', 68), (4768, '28', 56), (4824, '27', 60), (4976, '28', 28),
                               (5810, '28', 64), (5874, '25', 20), (5894, '28', 50)]:
        press(frame, 'key=' + key, length=length)
    for frame in list(range(5024, 5204, 20)) + list(range(5370, 5810, 20)):
        press(frame, 'key=58')
    events[5204] = 'controller=0,0'
    press(5292, 'controller=0,80')
    # Walk north, round the trees and enter the fair.
    for frame, key, length in [(6110, '26', 8), (6118, '25', 32), (6150, '26', 24), (6200, '26', 24),
                               (6224, '27', 16), (6240, '26', 8), (6260, '58', 3)]:
        press(frame, 'key=' + key, length=length)

    def walk(start, *moves):
        for direction, duration in moves:
            code = dict(left=25, up=26, right=27, down=28)[direction]
            press(start, f'key={code}', length=duration)
            start += duration

    def talk(start, duration, interval=21):
        for frame in range(start, start + duration, interval):
            press(frame, 'key=58')

    # Around the fountain and up the stairs. The timing here meets Marle
    # as she crosses under the bell.
    walk(6440, ('up', 135), ('left', 54), ('up', 120), ('right', 51), ('up', 200))
    walk(7042, ('up', 338))
    talk(7440, 150, 30)
    walk(7600, ('right', 80))
    press(7690, 'key=58')
    talk(7900, 481, 24)
    walk(8420, ('right', 90))
    press(8520, 'key=58')
    talk(8760, 361, 30)
    # Pick up the pendant, return it and accept the default name.
    walk(9200, ('right', 60), ('up', 80))
    press(9350, 'key=58')
    walk(9600, ('right', 50), ('up', 8))
    talk(9660, 300)
    walk(9990, ('down', 62), ('left', 46))
    talk(10100, 600)
    for frame in (10950, 11000, 11050):
        press(frame, 'controller=0,80', 'controller=0,0')
    talk(11120, 440)
    # Return to the lower square for news of Lucca's exhibit.
    walk(11600, ('down', 18), ('left', 78), ('down', 256), ('left', 46), ('down', 45))
    talk(12044, 350)
    walk(12500, ('up', 48), ('right', 46), ('up', 500))
    # Wait at the candy stand, then walk around it to the exhibit.
    talk(13120, 1200)
    walk(14350, ('down', 32), ('left', 19), ('up', 68), ('left', 45), ('up', 100))
    talk(14630, 1700)
    walk(16350, ('up', 47), ('left', 64), ('up', 52))
    talk(16530, 1320)
    # Try the Telepod, speak to Marle, then follow her through the Gate.
    walk(17900, ('right', 25), ('up', 49))
    talk(18000, 1500)
    walk(19610, ('down', 52), ('left', 64), ('down', 42))
    walk(19780, ('left', 40))
    talk(19830, 5800)
    walk(25800, ('left', 47), ('up', 88))
    talk(25960, 2000)
    if guardia:
        from guardia import after_gate
        after_gate(press)
    if toggle:
        # Hold R3 on the overworld and switch twice with H inside the fair.
        events[6059] = 'controller=0,0'
        for frame in (6060, 6100):
            press(frame, 'controller=0,200', 'controller=0,0', length=8)
        for frame in (7020, 7030):
            press(frame, 'key=48')
    return ''.join(f'{frame} {item}\n' for frame, item in sorted(events.items()))


UPDATES = 28200
RETURN = 179000


def check_route(route, guardia):
    checkpoints = [(439, 6), (439, 8), (8, 10), (8, 12), (113, 12)]
    if guardia:
        checkpoints += [(112, 12), (497, 12), (119, 12), (120, 15), (468, 15),
                        (122, 15), (122, 16), (120, 18), (119, 18), (129, 18), (129, 21),
                        (130, 21), (131, 21), (132, 21), (198, 21), (198, 27),
                        (120, 28), (468, 28), (122, 28), (122, 33)]
    # Consume the trace in order to distinguish revisits to the same map.
    steps = ((int(line.split()[1]), int(line.split()[2])) for line in route)
    for checkpoint in checkpoints:
        if checkpoint not in steps:
            raise SystemExit(f'Missing {checkpoint} in {route}. Check language and input settings.')


def check(exe, guardia=False):
    updates = RETURN if guardia else UPDATES
    locations = [2, 1, 5, 439, 8]
    if guardia:
        locations += [113, 112, 119, 120, 468, 122, 129, 130, 131, 132, 198]
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        mixes, routes = [], []
        for enhanced in (False, True):
            run = root / ('enhanced' if enhanced else 'original')
            run.mkdir()
            replay, mix = run / 'inputs.txt', run / 'mix.pcm'
            replay.write_text(inputs(enhanced, guardia))
            env = dict(os.environ, PORT_SAVEDIR=str(run), CT_TRUCE_TRACE='1')
            env.pop('CT_TRUCE_ORIGINAL', None)
            if not enhanced:
                env['CT_TRUCE_ORIGINAL'] = '1'
            cmd = [exe, '--headless', '--updates', str(updates), '--input', str(replay), '--sound-heard', str(mix)]
            if guardia:
                cmd.extend(['--ahead', '0'])
            result = subprocess.run(cmd, env=env, stderr=subprocess.PIPE, text=True, timeout=5400 if guardia else 900)
            if result.returncode:
                raise SystemExit(result.stderr)
            seen = [line for line in result.stderr.splitlines() if line.startswith('truce:')]
            route = [line for line in result.stderr.splitlines() if line.startswith('route:')]
            check_route(route, guardia)
            routes.append(route)
            if enhanced:
                for location in locations:
                    if f'truce: field {location}' not in seen:
                        raise SystemExit(f'Missing field {location} in {seen}')
                if guardia:
                    road = seen[seen.index('truce: field 112') + 1:seen.index('truce: field 119')]
                    if not any(line.startswith('truce: relief at ') for line in road):
                        raise SystemExit('Missing 600 AD overworld between the canyon and the forest')
                if seen.count('truce: original') != 2 or seen.count('truce: relief at 440 280') != 2:
                    raise SystemExit(f'Unexpected mode changes in {seen}')
                if not seen[0].startswith('truce: relief at 504 '):
                    raise SystemExit(f'No opening panorama in {seen}')
            elif seen:
                raise SystemExit(f'Unexpected drawing in original mode: {seen}')
            if not mix.exists() or abs(mix.stat().st_size - updates * 800 * 4) > 4096:
                raise SystemExit('Missing or truncated audio')
            mixes.append(mix)
        if routes[0] != routes[1]:
            raise SystemExit(f'Story timing changed: {routes}')
        if not filecmp.cmp(*mixes, shallow=False):
            raise SystemExit('Audio changed when toggling the renderer')
        end = 'Marle’s return' if guardia else 'the Gate'
        print(f'Truce OK through {end} at {updates} updates, identical story timing and stereo mixes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe')
    parser.add_argument('--guardia', action='store_true', help='continue through the Cathedral rescue')
    args = parser.parse_args()
    check(args.exe, args.guardia)
