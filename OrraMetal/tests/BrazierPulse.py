"""Check the 12 Hz outlet against a held 8-phase traverse at 1280×720.

Use 80 advancing pictures at 60 fps. Each 40 pictures covers every
combination of the five service phases and eight jitter positions once.
The display RGB values are a relative signal, not radiometric power.
"""
import argparse
import cmath
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess


def warm_signal(directory, frames):
    rows = json.loads((directory / 'frames.json').read_bytes())['frames']
    if len(rows) != frames:
        raise ValueError('Expected a complete traverse take')
    for i, row in enumerate(rows):
        path = directory / f'{i:04d}.png'
        png = path.read_bytes()
        if [i, path.name, hashlib.sha256(png).hexdigest()] != row:
            raise ValueError(f'Missing or reordered picture {path}')
        if (int.from_bytes(png[16:20], 'big'), int.from_bytes(png[20:24], 'big')) != (1280, 720):
            raise ValueError('Expected 1280×720')
    # Read the plume and the fixed iron basket in a single decode.
    w, h = 70, 110
    data = subprocess.check_output(['ffmpeg', '-v', 'error', '-nostdin', '-threads', '1', '-i',
                                    str(directory / '%04d.png'), '-vf', f'crop={w}:{h}:46:214',
                                    '-frames:v', str(frames), '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-'])
    stride = 3 * w * h
    if len(data) != stride * frames:
        raise ValueError('Incomplete RGB stream')
    linear = [x / 12.92 if x <= .04045 else ((x + .055) / 1.055)**2.4 for x in (j/255 for j in range(256))]

    def sample(start, x, y, width, height):
        return sum(max(0., linear[data[j]] - linear[data[j+2]])
                   for r in range(y, y + height)
                   for j in range(start + 3*(r*w+x), start + 3*(r*w+x+width), 3))

    return [(sample(i, 0, 1, 69, 73), sample(i, 11, 83, 48, 27)) for i in range(0, len(data), stride)]


def check(held, advancing):
    reference = warm_signal(held, 8)
    actual = warm_signal(advancing, 80)
    if min(basket for _, basket in reference) < 20:
        raise ValueError('Missing the glowing coal control')
    for channel, name in enumerate(('plume', 'basket')):
        # Exclude ignition. Subtract the fixed scene at matching jitter.
        signal = [actual[i][channel] - reference[i % 8][channel] for i in range(40, 80)]
        phases = [statistics.fmean(signal[j::5]) for j in range(5)]
        amplitude = abs(sum(v * cmath.exp(-2j * math.pi * i/5) for i, v in enumerate(phases))) * .4
        mean = statistics.fmean(phases)
        print(name, 'mean', round(mean, 4), '12 Hz amplitude', round(amplitude, 4),
              'phase means', [round(v, 3) for v in phases])
        if channel == 0:
            if mean <= 0:
                raise ValueError('No lit plume above the held control')
            # Pulsation of half the steady signal is already objectionable.
            passed = amplitude < .5 * mean and min(phases) > 0
    return passed


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('held', type=Path)
    parser.add_argument('advancing', type=Path)
    args = parser.parse_args()
    if not check(args.held, args.advancing):
        raise SystemExit('Brazier pulses at the outlet service rate')
