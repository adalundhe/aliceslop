#!/usr/bin/env python3
"""Measure facial light and colour in the paired raw Listening frames.

Run after Art/check_yard_topology.py and the Listening captures. For an
isolated comparison, pass one or more opening stills as positional args.
Use --movies to check the decoded reference, previous and current delivery.
Use the Night mesh for every region, including the Unreal samples. No
exposure adjustment, image registration or patch selection by colour.
The samples are projected points. Hair and other occluders can contribute.
"""
import argparse
import json
from pathlib import Path
import importlib.util
import subprocess

spec = importlib.util.spec_from_file_location('eyes', Path(__file__).with_name('check-nell-eyes.py'))
eyes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(eyes)
np = eyes.np
SAVED = eyes.GAME / 'Saved'
REF = SAVED / 'NellTopology'
REGIONS = ('forehead', 'cheeks', 'lower_cheeks', 'jawline', 'chin')


def read(path):
    # Compare at Blender's sampling density, before groom resolve and encode.
    raw = subprocess.check_output([
        'ffmpeg', '-nostdin', '-v', 'error', '-i', str(path), '-frames:v', '1',
        '-vf', 'scale=1008:1288:flags=bicubic:param0=0:param1=.46',
        '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-'])
    return np.frombuffer(raw, 'u1').reshape(1288, 1008, 3).astype('f')


def projected(frame):
    # Project a render-depsgraph sample in stage space. Reject rear points
    # when two parts of the sculpt fall into the same delivery pixel.
    eye, camera, focal = eyes.stage_camera()
    points = np.fromfile(REF / f'face{frame}_0.bin', '<f4').reshape(-1, 3)
    view = (points - eye) @ camera
    xy = view[:, 1:] / view[:, :1] * [focal, -focal] + [503.5, 643.5]
    pixels = np.rint(xy).astype(int)
    order = np.argsort(view[:, 0], kind='stable')
    _, first = np.unique(pixels[order], axis=0, return_index=True)
    front = order[first]
    return xy, pixels, front


def masks(frame):
    xy, pixels, front = projected(frame)
    def indices(name):
        return np.fromfile(REF / (name+'.ids'), '<u4')
    axis = np.median(xy[indices('nose'), 0])
    for name in REGIONS:
        x, y = pixels[np.intersect1d(front, indices(name))].T
        if name == 'forehead':
            # The sculpt continues underneath the fringe. Stay within
            # one half interocular width of the centre above the brows.
            lids = xy[indices('eyelids')]
            above = np.median(lids[:, 1])-y
            central = (abs(x-axis) < 18) & (above > 18) & (above < 35)
            x, y = x[central], y[central]
        if len(x) < 40 or min(x.min(), y.min()) < 4 or x.max() >= 1004 or y.max() >= 1284:
            raise ValueError(f'Invalid {name} projection at {frame}')
        for side, select in (('L', x < axis), ('R', x >= axis)):
            if np.count_nonzero(select) < 10:
                raise ValueError(f'Empty {name} {side} sample at {frame}')
            yield name+' '+side, x[select], y[select]


def cheek_profile(frame, images):
    """Track the same skin from the window reflection to the far jaw.

    Pick strips in the opening camera using the eye axis as a ruler, then
    follow vertex IDs, independent of subsequent gaze or pixel brightness.
    Discard rear surfaces and repeated pixels at each destination pose.
    """
    xy, _, front = projected(0)
    pair = eyes.project()[0] + [eyes.X, eyes.Y]
    axis = pair[1] - pair[0]
    length = np.linalg.norm(axis)
    basis = np.array([axis, [-axis[1], axis[0]]]).T / length**2
    x, y = ((xy - pair[1]) @ basis).T
    # The hollow narrows inwards from the zygoma toward the chin.
    offset = x - (.36 - .55*(y-.64))
    near, down = ((xy - pair[0]) @ basis).T
    strips = {
        'lower lid': (abs(near)<.14) & (down>.11) & (down<.17),
        'cheek glint': (abs(near)<.11) & (down>.32) & (down<.40),
        'far crest': (abs(x-.10)<.09) & (y>.27) & (y<.39),
        'far hollow': (abs(offset)<.055) & (y>.63) & (y<1.02),
        'jaw return': (abs(offset-.145)<.055) & (y>.83) & (y<1.04),
    }
    _, pixels, visible = projected(frame)
    print('  Surface strips, mean Y and pixel RGB error against Blender')
    values = {}
    for name, mask in strips.items():
        ids = np.intersect1d(front[mask[front]], visible)
        if len(ids) < 8:
            print(f'    {name} obscured ({len(ids)} samples)')
            continue
        u, v = pixels[ids].T
        rgb = np.stack([im[v, u] for im in images])
        values[name] = (rgb @ [.2126, .7152, .0722]).mean(axis=1)
        err = abs(rgb - rgb[:1]).mean(axis=(1, 2))
        print(f'    {name:12s} {len(ids):3d}', '  '.join(
            f'{a:5.1f} ({b:.2f})' for a, b in zip(values[name], err)))
    if 'far crest' in values and 'far hollow' in values:
        print('    crest to hollow', (values['far crest'] - values['far hollow']).round(1))


def measure(img, x, y):
    rgb = img[y, x]
    luma = rgb @ [.2126, .7152, .0722]
    # Mid-scale chroma variation. Median suppresses edges but cannot
    # distinguish lighting, freckles and pigmentation on its own.
    def redness(i, j):
        p = img[j, i]
        return p[:, 0] - p[:, 1]
    around = sum(redness(x+i, y+j) for i, j in ((3, 0), (-3, 0), (0, 3), (0, -3))) / 4
    return [np.median(luma), np.median(redness(x, y)), np.median(abs(redness(x, y)-around))]


def delivery(frame):
    root = eyes.ROOT / 'Previews'
    def pair(folder):
        raw = subprocess.check_output([
            'ffmpeg', '-nostdin', '-v', 'error', '-ss', f'{int(frame)/60:.8f}',
            '-i', str(folder / 'Nell-Listening-Comparison.mp4'), '-frames:v', '1',
            '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-'])
        return np.split(np.frombuffer(raw, 'u1').reshape(1288, 2016, 3).astype('f'), 2, axis=1)
    reference, current = pair(root)
    old_reference, previous = pair(root / 'Reviews/Previous')
    if np.mean(abs(reference-old_reference)) > 1:
        raise ValueError(f'Blender side changed at f{frame}. Verify the frame clocks.')
    return reference, previous, current


def report(frame, paths):
    images = list(map(read, paths)) if paths else delivery(frame)
    print(f'Frame {frame}', ' '.join(p.name for p in paths) if paths else 'Blender, previous, current')
    print('                 median Y, R-G, local R-G deviation (8-bit, screen left / right)')
    results = []
    for name, x, y in masks(frame):
        rows = np.array([measure(img, x, y) for img in images])
        print(f'{name:16}', '   '.join('%5.1f %5.1f %5.2f' % tuple(row) for row in rows))
        # Also compare individual pixels. Identical regional medians can
        # conceal a bright spot next to an equally deep shadow.
        per_pixel = [abs(img[y, x]-images[0][y, x]).mean() for img in images[1:]]
        results.append(np.column_stack((abs(rows[1:]-rows[0]), per_pixel)))
    cheek_profile(frame, images)
    return np.mean(results, axis=0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--movies', action='store_true')
    parser.add_argument('opening', nargs='*', type=Path)
    args = parser.parse_args()
    if args.movies and args.opening:
        parser.error('Choose --movies or opening stills')
    frames = json.loads((REF / 'reference.json').read_text())['frames']
    scores = []
    for f, src in frames.items():
        if not float(src).is_integer() or (args.opening and int(f)):
            continue
        paths = args.opening or [SAVED / 'OrraYardListening' / f'take{int(f):04}.png']
        scores.append(report(f, [] if args.movies else
                             [SAVED / 'NellRain' / f'listening{int(src):04}.png', *paths]))
    print('Mean absolute difference from Blender across regions (Y, R-G, local variation, pixel RGB)',
          np.mean(scores, axis=0).round(2))
