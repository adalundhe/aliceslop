#!/usr/bin/env python3
"""Sample hair detail in shot 1 of the 2560 × 1440, 60 Hz Yard Course.

Pass directories of takeNNNN.png or Course movies in comparison order.
By default read the original PNGs. Only five eight-frame windows are decoded
for measurement. Compare matching rows across takes. The camera orbits and
the light changes, so a walking row and a resting row are different views.

Y is Rec.709 luma from decoded RGB in 8-bit units. Raw and aligned report mean
absolute change before and after local motion compensation. Check registration
if aligned exceeds raw. Flicker is the aligned absolute second
difference divided by sqrt(6). Edge is the shared RMS gradient. Lower flicker
can accompany lost detail or darker hair. Changing light, occlusions, strand
deformation, tracking error and compression all contribute to this residual.
These samples cannot certify the whole shot. Recheck landmarks after reframing.
"""
import argparse
import json
import os
from pathlib import Path
import struct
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

SIZE = (2560, 1440)
COUNT = 8
# Route 8 starts moving at f118. Each tuple gives the first frame, view,
# approximate displacement across the window and patches at its first frame.
# Coordinates use the uncropped PNG. Keep away from the background, ear
# and collar. The portrait fringe deliberately includes skin between strands.
WINDOWS = (
    (3, 'rest-close', (0, -21), {
        'crown': (850, 385, 910, 411), 'temple': (1056, 474, 1096, 498),
        'fringe': (1044, 608, 1076, 648)}),
    (110, 'rest-wide', (2, 0), {
        'crown': (1140, 522, 1160, 532), 'temple': (1168, 538, 1182, 550),
        'length': (1190, 573, 1200, 593)}),
    (164, 'walk-front', (11, 4), {
        'crown': (1145, 532, 1165, 542), 'temple': (1168, 547, 1182, 559),
        'length': (1202, 584, 1212, 604)}),
    (245, 'walk-side', (-8, 4), {
        'crown': (1155, 536, 1175, 546), 'temple': (1181, 556, 1195, 568),
        'length': (1206, 597, 1216, 617)}),
    (295, 'walk-rear', (5, -3), {
        'crown': (1162, 536, 1182, 546), 'temple': (1188, 556, 1202, 568),
        'length': (1205, 604, 1215, 624)}),
)


def check_input(path):
    if path.is_dir():
        stamp = 0
        for start, *_ in WINDOWS:
            for i in range(start, start+COUNT):
                name = path/f'take{i:04d}.png'
                with name.open('rb') as f:
                    header = f.read(24)
                if (len(header) != 24 or header[:8] != b'\x89PNG\r\n\x1a\n' or
                        struct.unpack('>II', header[16:]) != SIZE):
                    raise ValueError(f'{name} must be a 2560 × 1440 PNG')
                new_stamp = name.stat().st_mtime_ns
                if new_stamp < stamp:
                    raise ValueError(f'{name} is older than the preceding sample. Check for mixed takes.')
                stamp = new_stamp
        return
    stream, = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_streams',
        '-of', 'json', str(path)]))['streams']
    if ((stream['width'], stream['height']) != SIZE or
            stream['r_frame_rate'] != '60/1' or stream['avg_frame_rate'] != '60/1' or
            int(stream.get('nb_frames', 0)) < 480):
        raise ValueError(f'{path} must start with the full 480-frame 2560 × 1440 Course shot at 60 Hz')


def decode(path, start, rect):
    x, y, w, h = rect
    source = (['-framerate', '60', '-start_number', str(start), '-start_number_range', '1',
               '-i', str(path/'take%04d.png')] if path.is_dir() else
              ['-ss', f'{start/60:.9f}', '-i', str(path)])
    data = subprocess.check_output([
        'ffmpeg', '-v', 'error', '-nostdin', '-xerror', '-threads', '1', '-filter_threads', '1',
        *source, '-frames:v', str(COUNT), '-vf', f'crop={w}:{h}:{x}:{y}',
        '-pix_fmt', 'rgb24', '-fps_mode', 'passthrough', '-f', 'rawvideo', '-'])
    if len(data) != COUNT*h*w*3:
        raise ValueError(f'{path} incomplete window starting at frame {start}')
    for rgb in np.frombuffer(data, np.uint8).reshape(COUNT, h, w, 3):
        rgb = rgb.astype(np.float32)
        raw = rgb @ np.array([.2126, .7152, .0722], np.float32)
        # Match check-nell-face-shimmer.py. Smooth only for motion estimation.
        smooth = raw
        for axis in (0, 1):
            smooth = (np.roll(smooth, -1, axis) + 2*smooth + np.roll(smooth, 1, axis)) * .25
        yield (raw, smooth), rgb[:, :, 0] - rgb[:, :, 2]


def analyse(path):
    check_input(path)
    print(path)
    print('  Frames   View        Patch          Y      raw  aligned  flicker     edge   worst frame')
    for start, view, (dx, dy), boxes in WINDOWS:
        # Even crops keep subsampled movie pixels registered with the PNG.
        rect = (800, 340, 340, 340) if view == 'rest-close' else (1100, 490, 180, 180)
        frames = list(decode(path, start, rect))
        for name, (l, t, r, b) in boxes.items():
            values = []
            for i, (frame, red_blue) in enumerate(frames):
                x = round(i*dx/(COUNT-1)) - rect[0]
                y = round(i*dy/(COUNT-1)) - rect[1]
                box = l+x, t+y, r+x, b+y
                if not (8 <= l+x < r+x <= rect[2]-8 and 8 <= t+y < b+y <= rect[3]-8):
                    raise ValueError(f'{name} exceeds the alignment margin at f{start+i}')
                # Reject obvious background or lost framing. This is a sanity
                # check on broad colour only, never a segmentation guarantee.
                if (np.median(night.sample(red_blue, box)) < 5 or
                        (name != 'fringe' and np.median(night.sample(frame[0], box)) > 75)):
                    raise ValueError(f'Check {name} framing or hair colour at f{start+i}')
                if 0 < i < COUNT-1:
                    values.append(night.measure(frames[i-1][0], frame, frames[i+1][0], [box], False))
            rows = np.array(values)
            peak = int(rows[:, 5].argmax())
            metrics = ''.join(f'{v:9.3f}' for v in rows.mean(axis=0)[[0, 1, 2, 5, 6]])
            print(f'  {start:03d}–{start+COUNT-1:03d}  {view:11} {name:7}{metrics}'
                  f'  {rows[peak, 5]:6.3f} f{start+1+peak}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('inputs', nargs='*', type=Path)
    args = parser.parse_args()
    print('Course shot 1  |  60 Hz  |  six centred triples per patch  |  worst by flicker')
    try:
        for path in args.inputs or [ROOT/'AliceSlop/Saved/OrraYardCourse']:
            analyse(path)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
