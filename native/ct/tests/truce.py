#!/usr/bin/env python3
"""Replay a new game from startup through Truce to the fair, with and without H.

Pass a native executable with the default English data. The script isolates
saves, checks draw transitions and compares the two output mixes exactly.
"""
from pathlib import Path
import filecmp
import os
import subprocess
import sys
import tempfile


def inputs(toggle):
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
    if toggle:
        for frame in (6060, 6180, 6190):
            press(frame, 'key=48')
    return ''.join(f'{frame} {item}\n' for frame, item in sorted(events.items()))


def check(exe):
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        mixes = []
        for toggle in (False, True):
            run = root / ('toggle' if toggle else 'original')
            run.mkdir()
            replay, mix = run / 'inputs.txt', run / 'mix.pcm'
            replay.write_text(inputs(toggle))
            cmd = [exe, '--headless', '--updates', '6450', '--input', str(replay), '--sound-heard', str(mix)]
            result = subprocess.run(cmd, env=dict(os.environ, PORT_SAVEDIR=str(run), CT_TRUCE_TRACE='1'),
                                    stderr=subprocess.PIPE, text=True, timeout=300)
            if result.returncode:
                raise SystemExit(result.stderr)
            seen = [line for line in result.stderr.splitlines() if line.startswith('truce:')]
            expected = ['truce: relief at 440 280', 'truce: original', 'truce: relief at 408 248'] if toggle else []
            if seen != expected:
                raise SystemExit(f'Expected {expected}, saw {seen}. Check the default language and settings.')
            if not mix.exists() or mix.stat().st_size < 20000000:
                raise SystemExit('Missing or truncated audio')
            mixes.append(mix)
        if not filecmp.cmp(*mixes, shallow=False):
            raise SystemExit('Audio changed when toggling the renderer')
        print('Truce OK: three switches in 6450 updates, identical stereo mixes')


if __name__ == '__main__':
    check(sys.argv[1])
