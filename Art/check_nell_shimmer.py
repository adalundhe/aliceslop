r"""Read-only checks for Nell's wide listening shot, using NumPy and ffmpeg.

Run with Blender's standalone Python. Quote each glob, with the original first.
Run this command from the project root in a macOS shell.

    /Applications/Blender.app/Contents/Resources/*/python/bin/python3.* \
        Art/check_nell_shimmer.py 'AliceSlop/Saved/NellRain/BeforeCut/oldWide/listening*.png' \
        'AliceSlop/Saved/NellRain/listening*.png'

Default frames 248–255 are a quiet hold. Add --full for 97–288 and the hold.
Each PNG must end with a frame number and match the 1008 × 1288 framing at
an integer scale. A single glob prints the baseline without a comparison.

Y is display luma in 8-bit codes. Aligned is the mean absolute change between
successive frames after local translation compensation. Flicker is the mean
absolute aligned second difference divided by sqrt(6). Edge RMS estimates
spatial detail shared between adjacent frames. Compare lower change against
similar brightness and retained edge detail. Motion, occlusion and real light
changes can also contribute. The full shot includes a turn and blinks.
"""
import argparse
from glob import glob
import math
from pathlib import Path
import re
import shutil
import subprocess

import numpy as np


SIZE = (1008, 1288)
HOLD = range(248, 256)
FULL = range(97, 289)
# Rectangles use upper-left origins and exclusive right/bottom coordinates.
FIELD = (190, 60, 692, 295)
HEAD = (479, 107, 618, 250)
REGIONS = {
    'hair': [(499, 120, 596, 139), (484, 142, 510, 165), (585, 138, 616, 179)],
    'eyes': [(512, 170, 535, 194), (548, 167, 576, 192)],
    'skin': [(526, 149, 556, 166), (516, 194, 531, 211), (560, 193, 574, 208)],
    'lamp': [(231, 187, 264, 238)],
}
COLUMNS = ('Y', 'raw', 'aligned', 'p90', '>4 (%)', 'flicker', 'edge RMS')


def sequence(pattern, frames):
    paths = {}
    for filename in glob(pattern):
        path = Path(filename)
        match = re.search(r'(\d+)\.png$', path.name, re.IGNORECASE)
        if not match:
            continue
        number = int(match[1])
        if number in frames:
            if number in paths:
                raise ValueError(f'Ambiguous frame {number} in {pattern!r}. Narrow the glob.')
            paths[number] = path
    missing = [f for f in frames if f not in paths]
    if missing:
        raise ValueError(f'{pattern!r} is missing {len(missing)} frames, starting with {missing[0]}')
    return paths


def read_luma(path):
    with path.open('rb') as file:
        header = file.read(24)
    if len(header) != 24 or header[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError(f'Invalid PNG header in {path}')
    w, h = (int.from_bytes(header[i:i+4], 'big') for i in (16, 20))
    scale = w // SIZE[0]
    if scale < 1 or (w, h) != (SIZE[0] * scale, SIZE[1] * scale):
        raise ValueError(f'{path} is {w} × {h}. Expected 1008 × 1288 or an integer multiple.')

    rgb = subprocess.check_output([
        'ffmpeg', '-v', 'error', '-nostdin', '-threads', '1', '-i', str(path.resolve()),
        '-frames:v', '1', '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-',
    ])
    x, y, right, bottom = FIELD
    image = np.frombuffer(rgb, np.uint8).reshape(h, w, 3)
    field = image[y*scale:bottom*scale, x*scale:right*scale]
    luma = field.astype(np.float32) @ np.array([.2126, .7152, .0722], np.float32)
    # Use the same pixel footprint at all sample densities.
    return luma.reshape(bottom-y, scale, right-x, scale).mean(axis=(1, 3))


def local_box(box, offset):
    x, y, right, bottom = box
    dx, dy = offset[0] - FIELD[0], offset[1] - FIELD[1]
    return x+dx, y+dy, right+dx, bottom+dy


def head_location(reference, current):
    """Match the head to frame 97 during the turn using a coarse-to-fine search."""
    x, y, right, bottom = local_box(HEAD, (0, 0))
    target = reference[y:bottom:4, x:right:4]

    def cost(offset):
        u, v = offset
        return np.mean(np.abs(target - current[y+v:bottom+v:4, x+u:right+u:4]))

    coarse = ((i, j) for i in range(-28, 33, 4) for j in range(-12, 13, 4))
    u, v = min(coarse, key=cost)
    return min(((u+i, v+j) for i in range(-3, 4) for j in range(-3, 4)), key=cost)


def frame(path):
    """Keep unfiltered values for measurement. Smooth only the alignment input."""
    raw = read_luma(path)
    smooth = raw
    for axis in (1, 0):
        smooth = (np.roll(smooth, -1, axis) + np.roll(smooth, 1, axis) + 2*smooth) * .25
    return raw, smooth


def cubic(t):
    """Catmull-Rom weights for four neighbouring samples."""
    return (-.5*t*(1-t)**2, 1-2.5*t*t+1.5*t**3, .5*t+2*t*t-1.5*t**3, -.5*t*t*(1-t))


def sample(image, box, dx=0., dy=0.):
    x, y, right, bottom = box
    if dx == dy == 0:
        return image[y:bottom, x:right]
    u, v = math.floor(dx), math.floor(dy)
    rows = sum(k * image[y+v-1:bottom+v+2, x+u+i:right+u+i]
               for i, k in enumerate(cubic(dx-u), -1))
    return sum(k * rows[i:i+bottom-y] for i, k in enumerate(cubic(dy-v)))


def translation(a, b, box):
    """Robust iterative Lucas-Kanade estimate of local motion in pixels."""
    target = sample(a, box)
    gy, gx = np.gradient(target)
    u = v = 0.
    for _ in range(6):
        other = sample(b, box, u, v)
        dy, dx = np.gradient(other)
        x, y = .5*(gx+dx), .5*(gy+dy)
        error = other - target
        weight = 1 / (1 + (error/4)**2)
        xx, yy = (weight*x*x).sum() + .01, (weight*y*y).sum() + .01
        xy = (weight*x*y).sum()
        ex, ey = (weight*x*error).sum(), (weight*y*error).sum()
        determinant = xx*yy - xy*xy
        du = float((xy*ey - yy*ex) / determinant)
        dv = float((xy*ex - xx*ey) / determinant)
        u += min(1., max(-1., du))
        v += min(1., max(-1., dv))
        if du*du + dv*dv < 1e-6:
            break
    return u, v


def measure(previous, current, following, boxes, fixed):
    a, a_smooth = current
    b, b_smooth = following
    patches = []
    for box in boxes:
        x, y = (0., 0.) if fixed else translation(a_smooth, b_smooth, box)
        raw = sample(a, box)
        # Sample symmetrically around the midpoint for equal interpolation.
        left = sample(a, box, -.5*x, -.5*y)
        right = sample(b, box, .5*x, .5*y)
        # Correlated gradient energy suppresses the contribution of random grain.
        common = sum(g*h for g, h in zip(np.gradient(left), np.gradient(right)))
        values = [raw, abs(sample(b, box)-raw), abs(right-left), common]
        if previous:
            prev, prev_smooth = previous
            back = (0., 0.) if fixed else translation(a_smooth, prev_smooth, box)
            second = sample(prev, box, *back) + sample(b, box, x, y) - 2*raw
            values.append(abs(second) / math.sqrt(6))
        patches.append(np.stack([v.ravel() for v in values]))

    luma, raw, aligned, common, *second = np.hstack(patches)
    return (luma.mean(), raw.mean(), aligned.mean(), np.percentile(aligned, 90),
            100*np.mean(aligned > 4), second[0].mean() if second else np.nan,
            math.sqrt(max(0, common.mean())))


def analyse(paths, frames, reference):
    """Keep three frames in memory, even when checking the entire shot."""
    records = {}
    previous = None
    current = frame(paths[frames.start])
    for n in frames[:-1]:
        following = frame(paths[n+1])
        # The head in the quiet hold is 13 px right and 3 px down from frame 97.
        # Lock the region bounds here so a hold-only check needs no other PNGs.
        offset = (13, 3) if n in HOLD else head_location(reference, current[1])
        motion = translation(current[1], following[1], local_box(HEAD, offset))
        row = {'speed': math.hypot(*motion)}
        for region, patches in REGIONS.items():
            fixed = region == 'lamp'
            boxes = [local_box(box, (0, 0) if fixed else offset) for box in patches]
            row[region] = measure(previous, current, following, boxes, fixed)
        records[n] = row
        previous, current = current, following
    return records


def report(records, frames, baseline=None):
    rows = [records[n] for n in frames[:-1]]
    speeds = [r['speed'] for r in rows]
    print(f'  {frames.start}–{frames[-1]}  head speed (px/frame)   '
          f'mean {np.mean(speeds):.3f}   p90 {np.percentile(speeds, 90):.3f}   peak {max(speeds):.3f}')
    heading = ''.join(f'{name:>10}' for name in COLUMNS)
    print(f'  {"Region":<7}{heading}' + ('  aligned vs first' if baseline else ''))
    results = {}
    for region in REGIONS:
        values = np.array([r[region] for r in rows])
        # The first triple would cross the selected window's leading boundary.
        values[0, COLUMNS.index('flicker')] = np.nan
        means = np.nanmean(values, axis=0)
        change = ''
        results[region] = means[COLUMNS.index('aligned')]
        if baseline and baseline[region] > 0:
            change = f'{results[region]/baseline[region]-1:+13.1%}'
        print(f'  {region:<7}' + ''.join(f'{v:10.3f}' for v in means) + change)
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('globs', nargs='+', help='quoted PNG sequence globs, original first')
    parser.add_argument('--full', action='store_true', help='also measure frames 97–288')
    args = parser.parse_args()
    if not shutil.which('ffmpeg'):
        parser.error('ffmpeg must be on PATH')
    frames = FULL if args.full else HOLD
    try:
        sequences = [sequence(g, frames) for g in args.globs]
        reference = frame(sequences[0][FULL.start])[1] if args.full else None
        baselines = {}
        for pattern, paths in zip(args.globs, sequences):
            print(pattern, flush=True)
            rows = analyse(paths, frames, reference)
            for window in ([HOLD, FULL] if args.full else [HOLD]):
                result = report(rows, window, baselines.get(window))
                baselines.setdefault(window, result)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
