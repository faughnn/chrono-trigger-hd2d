"""Check the native output mix offline. Never retain the recorded samples."""
import array
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def check(executable):
    with tempfile.TemporaryDirectory() as tmp:
        pcm = Path(tmp) / 'mix.pcm'
        subprocess.run([executable, '--headless', '--updates', '1200', '--sound-heard', str(pcm)],
                       check=True, timeout=180, env=dict(os.environ, PORT_SAVEDIR=tmp))
        samples = array.array('h', pcm.read_bytes())
        if len(samples) < 19 * 48000 * 2 or len(samples) % 2:
            raise SystemExit('Expected 20 seconds of stereo output')
        peaks = [max(map(abs, samples[i::2])) for i in range(2)]
        if min(peaks) < 64:
            raise SystemExit(f'Silent channel in output mix, peaks {peaks}')
        print(f'48 kHz stereo mix OK, {len(samples) // 2} frames, L/R peaks {peaks}')


if __name__ == '__main__':
    check(sys.argv[1])
