#!/usr/bin/env python3
"""Replay ordinary controller inputs and read back paired Vulkan frames."""
import argparse
import concurrent.futures
import filecmp
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
TESTS = ROOT / 'native/ct/tests'
sys.path.insert(0, str(TESTS))
import present
import truce

# Native engine hooks are private to the instrumented build. Leave the
# dependency checkout, installed executable, shaders and normal loop intact.
HOOK = """
extern void atlas_log(int tick, const char *path);
extern void atlas_restore(void);
static int atlas_selected(uint64_t tick) {
    static const char *next;
    static uint64_t target;
    if (!next) next=getenv("ATLAS_TICKS");
    while (target<tick && next && *next) {
        target=strtoull(next,NULL,10);
        next=strchr(next,',');
        if (next) next++;
        else next="";
    }
    return tick==target;
}
"""
WORLD = """
#include "video/truce.c"
bool atlas_world(int x, int y, float *height) {
    if (!active) return false;
    *height=terrain(focus_x-128+x,focus_y-112+y);
    return true;
}
"""


def hook(src, before, after):
    if src.count(before) != 1:
        raise ValueError(f'NativeSHVC changed near {before!r}. Check the headless loop.')
    return src.replace(before, after)


def build(directory, probe=TESTS / "atlas_probe.c"):
    directory = directory.resolve()
    subprocess.run(['cmake', '--build', directory, '--target', 'ct'], check=True)
    lines = subprocess.check_output(['ninja', '-t', 'commands', 'ct'], text=True, cwd=directory).splitlines()
    out = directory / probe.stem.replace('_', '-')
    out.mkdir(exist_ok=True)
    link = shlex.split(next(cmd for cmd in lines if ' -o ct ' in cmd))
    link = link[link.index('&&') + 1:] if link[0] == ':' else link
    link = [x for x in link[:link.index('&&')] if not x.startswith('--dependency-file=') and x != '-Xlinker']
    link[link.index('ct')] = str(out / 'ct')

    def compile_copy(name, file):
        args = shlex.split(next(cmd for cmd in lines if cmd.endswith('/' + name + '.c') and ' -c ' in cmd))
        source = Path(args[-1])
        obj = args[args.index('-o') + 1]
        if name == 'loop':
            code = hook(source.read_text(), 'static void run_headless(void)', HOOK + 'static void run_headless(void)')
            code = hook(code, 'while (!ended() && wait_for_render()) {',
                        'while (!ended()) {\n        if (atlas_selected(updates+1)) {\n'
                        '            if (!wait_for_render()) break;\n'
                        '            if (getenv("ATLAS_RESTORE")) atlas_restore();\n        }')
            code = hook(code, '        one_draw(0);\n    }',
                        '        if (atlas_selected(updates)) { one_draw(0); atlas_log(updates,shots_dir); }\n    }')
            code = hook(code, '    return d;\n}', '    d.width=800; d.height=600; return d;\n}')
            file = out / 'loop.c'
            file.write_text(code)
        target = out / (name + '.o')
        subprocess.run(args[:args.index('-MD')] + ['-c', file, '-o', target], cwd=directory, check=True)
        if name == 'loop':
            link.insert(link.index('-o'), str(target))
        else:
            link[link.index(obj)] = str(target)

    (out / 'world.c').write_text(WORLD)
    compile_copy('loop', None)
    compile_copy('fair', probe)
    compile_copy('village', TESTS / 'atlas_market.c')
    compile_copy('truce', out / 'world.c')
    subprocess.run(link, cwd=directory, check=True)
    return out / 'ct'


def replay(binary, destination, route, ticks, mode):
    folder = destination / route / mode
    folder.mkdir(parents=True, exist_ok=True)
    buttons = (truce.inputs(False, route == 'guardia') if route in ('opening', 'guardia')
               else present.inputs(route)[0])
    recording = folder / 'input.txt'
    recording.write_text(buttons)
    with tempfile.TemporaryDirectory() as saves:
        env = dict(os.environ, PORT_SAVEDIR=saves, PORT_RESDIR=str(binary.parents[1]),
                   CT_TRUCE_TRACE='1', RR_SIZE='800x600', ATLAS_TICKS=','.join(map(str, ticks)), LP_NUM_THREADS='2')
        for key in ('CT_TRUCE_ORIGINAL', 'CT_TRUCE_REFERENCE', 'RR_DRAWS', 'ATLAS_RESTORE'):
            env.pop(key, None)
        if mode == 'restored':
            env['ATLAS_RESTORE'] = '1'
        if mode == 'original':
            env['CT_TRUCE_ORIGINAL'] = '1'
        log = folder / 'trace.log'
        with log.open('w') as stream:
            subprocess.run([binary, '--headless', '--ahead', '0', '--input', recording, '--updates',
                            str(ticks[-1] + 1), '--shots', folder], env=env, stdout=stream, stderr=stream, check=True)
    lines = log.read_text().splitlines()
    if mode == 'restored' and lines.count('atlas restored') != len(ticks):
        raise ValueError(f'Incomplete restore test at {log}')
    entries = [json.loads(line[7:]) for line in lines if line.startswith('atlas: ')]
    if [r['tick'] for r in entries] != ticks:
        raise ValueError(f'Incomplete trace at {log}')
    for i, record in enumerate(entries):
        if not (folder / f'{i:06}.ppm').is_file():
            raise ValueError(f'Missing frame {i} at {log}')
    return entries, [line for line in lines if line.startswith('route: ')]


def verify(a, b):
    keys = ('tick', 'field', 'story', 'scroll', 'dialogue', 'brightness', 'layers', 'margins')
    if a[1] != b[1] or len(a[0]) != len(b[0]):
        raise ValueError('Replay routes or frame counts differ')
    for first, second in zip(a[0], b[0]):
        if any(first[k] != second[k] for k in keys) or first['margins'] != [0, 0]:
            raise ValueError(f'Unmatched state {first} / {second}')


def verify_room(frame, path):
    # The probe writes signed support + 64 in green and the solid wall mask
    # in blue. Check every sampled wall, including the foreground.
    cap = frame['cap']
    if (frame['mode'] != 'room' or not frame['span'] or frame['ceiling'] < frame['span']
            or cap != frame['ceiling'] + frame['rise']):
        raise ValueError(f'Bad room height or fallback at {path}')
    data = path.read_bytes()
    if not data.startswith(b'P6\n256 224\n255\n') or len(data) != 172047:
        raise ValueError(f'Bad diagnostic plane at {path}')
    mask = data[17::3]
    if not any(mask) or any(z != cap + 64 for z, wall in zip(data[16::3], mask) if wall):
        raise ValueError(f'Empty or uneven wall cap at {path}')


def verify_restored(folder, current, restored):
    verify(current, restored)
    if current[0] != restored[0]:
        raise ValueError(f'Restored actor or geometry changed at {folder}')
    for i, frame in enumerate(current[0]):
        files = [f'{i:06}.ppm']
        if frame['mode'] != 'original':
            files.append(f"{frame['tick']}.ppm")
        for name in files:
            if not filecmp.cmp(folder/'current'/name, folder/'restored'/name, shallow=False):
                raise ValueError(f'Restored pixels changed at {folder} update {frame["tick"]}')


def capture(directory, dest, plan, jobs=2, previous=None, restore=False):
    binary = build(directory)
    prior = build(previous) if previous else None
    if prior and not filecmp.cmp(directory/'game.dat', previous/'game.dat', shallow=False):
        raise ValueError('Previous and current builds have different converted game data')

    def run(route):
        ticks = sorted(map(int, plan[route]))
        if not ticks or ticks[0] <= 0 or len(set(ticks)) != len(ticks):
            raise ValueError(f'Invalid update list for {route}')
        a = replay(binary, dest, route, ticks, 'original')
        b = replay(binary, dest, route, ticks, 'current')
        verify(a, b)
        if restore:
            verify_restored(dest/route, b, replay(binary, dest, route, ticks, 'restored'))
        if prior:
            verify(a, replay(prior, dest, route, ticks, 'previous'))
        frames = []
        for i, r in enumerate(b[0]):
            if r['field'] != plan[route][str(r['tick'])]['field']:
                raise ValueError(f"{route} has wrong field at {r['tick']}: {r['field']}")
            if r['field'] in present.RESIDENCES:
                verify_room(r, dest/route/'current'/f"{r['tick']}.ppm")
            frames.append(dict(r, index=i, route=route, previous=bool(prior)))
        print(route, len(frames), 'matched', flush=True)
        return frames

    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        return [r for result in pool.map(run, plan) for r in result]


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('directory', type=Path)
    args.add_argument('output', type=Path)
    args.add_argument('--previous', type=Path)
    args.add_argument('--jobs', type=int, default=2)
    args.add_argument('--plan', type=Path, default=TESTS/'atlas_views.json')
    args.add_argument('--restore', action='store_true', help='repeat with a quick save and load before each shot')
    opts = args.parse_args()
    frames = capture(opts.directory, opts.output, json.loads(opts.plan.read_text()), opts.jobs, opts.previous, opts.restore)
    (opts.output/'frames.json').write_text(json.dumps(frames, indent=1) + '\n')
