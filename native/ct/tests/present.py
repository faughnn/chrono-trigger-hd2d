#!/usr/bin/env python3
"""Replay the optional 1000 AD branches with ordinary English new-game inputs.

Run truce.py for the main route through the Gate. This test takes a separate
path from the title for each detour. No state files, warps or map writes.
"""
import argparse
import concurrent.futures
import os
from pathlib import Path
import subprocess
import tempfile

import truce

# Walk from Crono's front door. A letter gives the direction or button
# and a number the duration in updates. 'w' is idle and 't' taps confirm.
SOUTH = 'd16 l32 d24 l24 d8 '
BRIDGE = SOUTH + 'l24 d16 l72 d8 l32 d8 l8 '
PORRE = BRIDGE + 'd272 r16 d8 r8 d8 r8 d24 r16 d8 r8 d8 r8 d32 r8 d32 r8 d24 r8 d24 r8 d24 '
LAB = SOUTH + 'l24 d16 l16 d72 l16 d16 r8'
HALL = 'u48 r72 u130 w250 '
WOOD = 'd16 l32 d8 l80 u8 l32 u8 l8 u8 l8 u8'
FORK = 'u176 l96 d16 l16 d16 l80 u176 r96 u32 r48 u32 r16 u96 l64 u16 l48 u144 '
WEST = 'u28 l159 u7 l110 r40 d119 l200 u125 r51 u91 l160 w180'


def world(path, fields, detour=''):
    return 6110, path + ' w12 x3 w350 ' + detour, (496, *fields)


BRANCHES = {
    'truce-west': world('u8 l16 u8 l48', [16]),
    'truce-east': world('u8 l16 u8', [15]),
    # Cross the guest door, return down the same flight and leave
    # through the street entrance. Both directions exercise the rail.
    'truce-inn': world('d16 l32 d8', [12, 496], 'u32 r135 u164 r120 u127 l50 u128 w183 '
                       'd100 r70 d80 l118 d152 l48 d65 w320'),
    'truce-market': world('d8 l80', [17]),
    'truce-manor': world(SOUTH + 'l8', [13, 14], 'l75 u64 l140 d97 r60 u24 r80 w220'),
    'ferry': world('d16 l32 d24 r32 d8 r64 u8', [18, 496, 56], 'l32 u50 t800 w1600'),
    'lab-west': world(LAB, [4, 3, 10], HALL + 'u38 l56 u40 w190'),
    'lab-east': world(LAB, [4, 3, 9], HALL + 'u38 r56 u40 w190'),
    'lab-rear': world(LAB, [4, 3], HALL + 'u90 w240'),
    'castle': world(WOOD, [19, 496, 21, 496], FORK + 'r64 u16 r48 u48 r16 u50 w260 u64 x3 w240 u150 t1200'),
    'clearing': world(WOOD, [19, 20], FORK + 'r382 d8 r135 d6 r180 w210'),
    'zenan-north': world(BRIDGE + 'd96', [32]),
    'zenan-south': world(BRIDGE + 'd152', [32]),
    'porre-inn': world(PORRE + 'r64', [55], 'r170 u80 r112'),
    'porre-study': world(PORRE + 'r40 d8 r8 d32 l56 u8', [50], 'r240 u80 r160'),
    'porre-market': world(PORRE + 'r40 d8 r40', [54]),
    'snail-stop': world(PORRE + 'r40 d8 r8 d32 r48', [53]),
    'porre-manor': world(PORRE + 'r40 d8 r8 d32 l56 u8', [50, 51], 'l129 u63 r32 u60 w190'),
    'porre-residence': world(PORRE + 'r40 d8 r8 d56 l8', [52]),
    'porre-ticket': world(PORRE + 'r40 d8 r8 d56 r8 d64 l8', [56]),
    'west-stalls': (6720, 'l270 w30', (496, 5)),
    # Retrace the narrow path behind the balloon cart and cross in front.
    'cart': (6440, 'u180 r300 u26 r64 l64 d70 r64 l64 w24', (496, 5)),
    'tent': (6440, 'u180 r300 u26 r64 u100 w190', (496, 5, 434)),
    'gato': (11600, WEST, (496, 5, 439, 6)),
    'dance': (11600, 'r40 d100 r125 u136 r105 u116 r89 w140', (496, 5, 439, 7)),
}


def inputs(branch):
    start, path, _ = BRANCHES[branch]
    events = {}
    for line in truce.inputs(False).splitlines():
        tick, _, buttons = line.partition(' ')
        if int(tick) < start:
            events[int(tick)] = buttons
    keys = dict(l='25', u='26', r='27', d='28', x='58')
    tick = start
    for move in path.split():
        key, duration = move[0], int(move[1:])
        if key == 't':
            for at in range(tick, tick+duration-3, 21):
                events[at], events[at+3] = 'key=58', ''
        elif key != 'w':
            events[tick], events[tick+duration] = 'key=' + keys[key], ''
        tick += duration
    return ''.join(f'{at} {buttons}\n' for at, buttons in sorted(events.items())), tick


def roads(log):
    """Flood only the active overworld, after scripts have switched exits on or off."""
    for snapshot in log.split('roads: ')[1:]:
        lines = snapshot.splitlines()
        start = tuple(map(int, lines[0].split()))
        grid = [row.split()[1] for row in lines if row.startswith('road: ')]
        todo, seen = [start], {start}
        for x, y in todo:
            for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
                i, j = (x+dx) % len(grid[0]), (y+dy) % len(grid)
                if (i, j) not in seen and grid[j][i] != '#':
                    todo.append((i, j))
                    seen.add((i, j))
        marked = {(x//2, y//2) for x, y in seen if grid[y][x] == 'x'}
        exits = {}
        for row in lines:
            if row.startswith('exit: '):
                x, y, place = map(int, row.split()[1:])
                if (x, y) in marked:
                    exits.setdefault((x, y), place)
        yield len(seen), set(exits.values())


# Minimum evidence from the English recording. Counts can increase as new
# families are recognised. Require the generator in every residential
# field, including the second use of the east layout and both ports.
RESIDENCES = {
    # field: (minimum placements, windows, lamps)
    1: (14, 1, 1),
    2: (7, 1, 1),
    3: (7, 0, 0),  # The rear scroll rectangle uses a different set below.
    4: (12, 0, 3),
    9: (8, 1, 0),
    10: (9, 1, 2),
    12: (27, 2, 6),
    13: (13, 3, 0),
    14: (6, 1, 2),
    15: (9, 2, 0),
    16: (11, 2, 0),
    17: (6, 0, 1),
    18: (15, 2, 1),
    50: (18, 3, 1),
    51: (5, 1, 1),
    52: (9, 2, 0),
    53: (11, 0, 2),
    54: (12, 1, 1),
    55: (15, 2, 3),
    56: (13, 2, 1),
}


def check_interiors(branch, expected, log):
    missing = set(expected) & RESIDENCES.keys()
    # Check the measured run again after the guest door changes.
    if 12 in missing:
        landings = [line for line in log.splitlines() if line.startswith('gallery: field 12 ')]
        if len(landings) < 2 or any(not line.endswith(' rise 48 run 64') for line in landings):
            raise ValueError(f'{branch} check the two-storey landing before and after the door opens')
    for line in log.splitlines():
        if not line.startswith('interior: field '):
            continue
        _, _, field, _, pieces, _, faces, _, windows, _, lamps = line.split()
        field = int(field)
        if int(pieces) <= 0 or int(faces) <= 0:
            raise ValueError(f'{branch} empty interior in {line}')
        if field in RESIDENCES:
            minimum, panes, lights = RESIDENCES[field]
            if field == 3 and int(windows) == 2:
                minimum, panes = 11, 2
            if int(pieces) < minimum or int(windows) != panes or int(lamps) != lights:
                raise ValueError(f'{branch} check the fittings and light sources in {line}')
            missing.discard(field)
    if missing:
        raise ValueError(f'{branch} missing tile-built interiors {missing}')


def check_ferry_visibility(frames):
    # English new game, default controls, no run-ahead. Also catch a frame
    # that vanishes from the trace when the layer selector regresses.
    for leg, start, end in [('walk to the port', 5942, 6322), ('ferry crossing', 6843, 8556)]:
        levels = set()
        for tick in range(start, end+1):
            if tick not in frames:
                raise ValueError(f'Missing visible world update {tick} during {leg} on M496')
            levels.add(frames[tick])
        if levels != set(range(1, 16)):
            raise ValueError(f'Incomplete fade during {leg} on M496')


def check_trace(branch, log):
    covered = {1, *(place for _, _, path in BRANCHES.values() for place in path)}
    for size, exits in roads(log):
        if exits - covered:
            raise ValueError(f'{branch} needs routes to {exits-covered} from {size} walkable points')
    route, fields, visible = [], set(), {}
    for line in log.splitlines():
        if line.startswith('route: '):
            place = int(line.split()[1])
            if not route or place != route[-1]:
                route.append(place)
        elif line.startswith('truce: field '):
            fields.add(int(line.split()[-1]))
        elif line.startswith('world: '):
            _, tick, brightness, active = line.split()
            if active != '1':
                raise ValueError(f'{branch} reverted to the original map on M496 at update {tick}')
            visible[int(tick)] = int(brightness)
        elif line.startswith('survey: field '):
            data = line.split()
            if int(data[2]) not in (19, 20, 32) and int(data[6]) == 0:
                raise ValueError(f'{branch} has no supported wall measurement in {line}')
    expected = (2, 1, *BRANCHES[branch][2])
    if tuple(route[-len(expected):]) != expected:
        raise ValueError(f'{branch} expected {expected}, reached {route}')
    missing = set(expected) - fields - {496}
    if missing:
        raise ValueError(f'{branch} missing enhanced fields {missing}')
    # A fallback also draws an enhanced field. Check the generator separately.
    check_interiors(branch, expected, log)
    if branch == 'ferry':
        check_ferry_visibility(visible)
    if set(visible.values()) != set(range(1, 16)):
        raise ValueError(f'{branch} missing overworld fade levels')
    print(f'{branch} OK {expected}, {len(visible)} visible world frames', flush=True)


def check(exe, branch):
    with tempfile.TemporaryDirectory() as root:
        events, duration = inputs(branch)
        replay = Path(root) / 'inputs.txt'
        replay.write_text(events)
        env = dict(os.environ, PORT_SAVEDIR=root, CT_TRUCE_TRACE='1', CT_TRUCE_ROADS='1')
        env.pop('CT_TRUCE_ORIGINAL', None)
        env.pop('CT_TRUCE_REFERENCE', None)
        run = subprocess.run([exe, '--headless', '--ahead', '0', '--input', str(replay),
                              '--updates', str(duration)], env=env, stderr=subprocess.PIPE, text=True, timeout=1800)
        if run.returncode:
            raise RuntimeError(run.stderr[-2000:])
        check_trace(branch, run.stderr)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe')
    parser.add_argument('--branch', action='append', choices=BRANCHES)
    parser.add_argument('--jobs', type=int, default=1)
    args = parser.parse_args()
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(lambda name: check(args.exe, name), args.branch or BRANCHES))
