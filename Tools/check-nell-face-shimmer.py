#!/usr/bin/env python3
"""Measure hair shimmer on the original 60 Hz Listening face crop.

Compares the previous publication when present, or accepts paths in order.
Y and differences are Rec.709 display luma in full-range 8-bit units.
Flicker is the mean absolute motion-compensated second difference / sqrt(6).
Edge is the RMS gradient shared by successive aligned patches. Compare it
and brightness alongside flicker, since softer or darker hair can score lower.
Real changes in illumination or occlusion also contribute to the residual.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

try:
    import numpy as np
except ImportError:
    binary = next(Path('/Applications/Blender.app/Contents/Resources').glob('*/python/bin/python3.*'), None)
    if not binary or binary.resolve() == Path(sys.executable).resolve():
        raise
    os.execv(str(binary), [str(binary), '-B', *sys.argv])

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'Art'))
import check_nell_shimmer as night

W, H, N = 448, 512, 480
# Sparse anchors measured on the native crop. Columns give frame, crown top,
# forehead apex x/y, left edge and top of the brooch. Only the hair *inside*
# those landmarks is sampled. Keep identical windows across publications.
MARKS = np.array([
    (0,   46, 211, 118,  79, 173),
    (45,  46, 213, 119,  81, 174),
    (90,  45, 212, 117,  81, 172),
    (145, 45, 211, 116,  79, 172),
    (160, 45, 216, 115,  85, 167),
    (180, 45, 229, 119,  90, 167),
    (200, 47, 231, 124,  91, 169),
    (225, 50, 236, 129,  98, 174),
    (250, 50, 238, 130, 103, 177),
    (280, 48, 236, 126, 101, 178),
    (330, 47, 232, 124,  97, 179),
    (395, 47, 231, 125,  97, 179),
    (479, 48, 231, 126,  97, 180),
]).T


def boxes(i):
    top, x, y, pin_x, pin_y = (round(np.interp(i, MARKS[0], a)) for a in MARKS[1:])
    regions = {
        'crown': (x-31, top+18, x+30, top+40),
        'temple': (pin_x+35, pin_y-49, pin_x+59, pin_y-22),
        'hairline': (x-33, y-24, x+13, y-11),
    }
    # Six one-pixel alignment steps plus two pixels of cubic support.
    for name, (l, t, r, b) in regions.items():
        if not (8 <= l < r <= W-8 and 8 <= t < b <= H-8):
            raise ValueError(f'Frame {i} {name} exceeds the crop with alignment margin')
    return regions


def decode(path):
    stream, = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_streams',
        '-of', 'json', str(path)]))['streams']
    expected = dict(codec_name='prores', width=W, height=H, color_space='bt709',
                    color_range='tv', nb_frames=str(N), r_frame_rate='60/1', avg_frame_rate='60/1')
    depth = {'yuv444p10le': 10, 'yuv444p12le': 12}.get(stream['pix_fmt'])
    if not depth or any(stream.get(k) != v for k, v in expected.items()):
        raise ValueError(f'{path} must be the native 448×512 BT.709 4:4:4 ProRes crop, 480 frames at 60 Hz')
    # Read Y directly at the decoder's bit depth. No RGB quantization,
    # spatial filtering or frame selection before the measurements.
    cmd = ['ffmpeg', '-nostdin', '-v', 'error', '-xerror', '-threads', '2', '-i', str(path),
           '-vf', 'extractplanes=y', '-pix_fmt', f'gray{depth}le', '-fps_mode', 'passthrough',
           '-f', 'rawvideo', '-']
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as proc:
        for i in range(N):
            buf = proc.stdout.read(W*H*2)
            if len(buf) != W*H*2:
                raise ValueError(f'{path} short decode at frame {i}')
            codes = np.frombuffer(buf, '<u2').reshape(H, W)
            raw = (codes.astype('f') / (1 << (depth-8)) - 16) * (255/219)
            smooth = raw
            for axis in (0, 1):
                smooth = (np.roll(smooth, -1, axis) + 2*smooth + np.roll(smooth, 1, axis)) * .25
            yield raw, smooth
        if proc.stdout.read(1) or proc.wait():
            raise ValueError(f'{path} unexpected extra frames or decode failure')


def analyse(path):
    frames = decode(path)
    previous, current = None, next(frames)
    rows = {}
    # Score every adjacent pair and every centred triple once. Attribute
    # triples to the centre frame, pairs to the first frame of each pair.
    for i, following in enumerate(frames):
        phase = 'turn' if 145 <= i < 320 else 'hold'
        for name, box in boxes(i).items():
            values = night.measure(previous, current, following, [box], False)
            rows.setdefault((phase, name), []).append(values)
        previous, current = current, following
    return {key: np.nanmean(values, axis=0)[[0, 2, 5, 6]] for key, values in rows.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('movies', nargs='*', type=Path)
    args = parser.parse_args()
    current = ROOT/'Previews/Nell-Yard-Face.mov'
    prior = current.parent/'Reviews/Previous'/current.name
    paths = args.movies or ([prior, current] if prior.exists() else [current])
    print('Native 60 Hz  |  hold f0–144 and f320–479  |  turn f145–319  |  479 pairs, 478 triples')
    results = []
    for i, path in enumerate(paths, 1):
        print(f'[{i}] {path}', flush=True)
        results.append(analyse(path))
    width = 8*len(results)
    print('Phase  Patch   ' + ''.join(f'{n:>{width}}' for n in ('Y', 'aligned', 'flicker', 'edge')))
    for key in results[0]:
        print(f'{key[0]:6} {key[1]:8}' + ''.join(
            '/'.join(f'{v:7.3f}' for v in row).rjust(width) for row in zip(*(r[key] for r in results))))


if __name__ == '__main__':
    main()
