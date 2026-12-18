#!/usr/bin/env python3
"""Validate original dry RGB inputs and the native and side-by-side deliveries."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SAVED = ROOT / 'AliceSlop' / 'Saved'
PREVIEWS = ROOT / 'Previews'
# Blender label, Yard camera, first 24 Hz frame, count, width, height, x264 CRF.
TAKES = {
    'listening': ('Listening', 'Listening', 97, 192, 1008, 1288, 8),
    'hands': ('Glove', 'Hands', 1, 168, 1440, 1036, 10),
    'strands': ('Strands', 'Strands', 129, 52, 992, 1120, 7),
}


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def png(path, blender=False):
    with path.open('rb') as f:
        head = f.read(26)
        f.seek(-12, 2)
        end = f.read(12)
    require(head[:16] == b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR' and
            end == b'\0\0\0\0IEND\xaeB`\x82' and
            head[24] == 8 and head[25] in ((2,) if blender else (2, 6)),
            f'Missing complete RGB PNG in {path}')
    return struct.unpack('>II', head[16:24])


def yard_log(text, take, count):
    require('NELL_OCIO_READY Linear Rec.709 to sRGB / Nell AgX' in text
            and 'LogOpenColorIOShaderCompiler: Warning:' not in text,
            f'Missing or invalid Nell AgX shader in {take}')
    require(f'-Yard{take}' in text and '-YardFilm' in text and
            '-yardnightrain' not in text.lower() and '-yardreview' not in text.lower(),
            f'Expected dry production Yard{take} camera')
    require(re.findall(r'YARD_MOTION ([^\r\n]+)', text) == [f'live-course-v2 60 {count}'],
            f'Expected a complete 60 Hz Yard{take} capture')
    for field in ('VIEW', 'WATER'):
        rows = [row.split() for row in re.findall(fr'YARD_{field} ([^\r\n]*)', text)]
        require([row[0] if row else '' for row in rows] == list(map(str, range(count))),
                f'Missing, duplicate or unordered YARD_{field} frames in {take}')
        if field == 'WATER':
            for row in rows:
                require(len(row) == 6 and all(float(x) == 0 for x in row[1:]),
                        f'{take} frame {row[0]} is wet or missing weather evidence')
    # Unreal timestamps are UTC. Reject a stale prefix even if the PNG sizes
    # and last few frame times happen to agree with the new production log.
    start = re.search(r'\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):\d+\].*YARD_MOTION ', text)
    require(start, f'Missing dated YARD_MOTION record in {take}')
    return datetime.strptime(start[1], '%Y.%m.%d-%H.%M.%S').replace(tzinfo=timezone.utc).timestamp()


def inputs(shot, reference_only):
    ref, take, first, frames, w, h, crf = TAKES[shot]
    dry = SAVED / 'NellDry' / ref
    source = json.loads((dry / 'source.json').read_text())
    require(source['scene'] == ('Turn' if ref == 'Strands' else ref)
            and source['size'] == [w, h]
            and source['weather']['Rain'] == source['weather']['Coal smoke'] == 0
            and abs(source['weather']['Surface oil'] - .6) < 1e-5,
            f'Wrong dry Blender scene, size or weather in {dry}')
    # Selected Blender frames can be re-rendered out of order.
    earliest = (ROOT / 'Art' / 'nell_dry_reference.py').stat().st_mtime_ns
    for i in range(first, first + frames):
        path = dry / f'take{i:04d}.png'
        require(png(path, blender=True) == (w, h) and path.stat().st_mtime_ns >= earliest,
                f'Wrong dimensions or stale dry reference {path}')
    raw = (w, h)
    if not reference_only:
        folder = SAVED / f'OrraYard{take}'
        text = (SAVED / f'NellYard{take}.log').read_text(errors='replace')
        count = len(re.findall(r'YARD_VIEW ', text))
        require(count >= frames * 5 // 2, f'Too few Yard frames in {take}')
        last = int(yard_log(text, take, count) * 1e9)
        raw = png(folder / 'take0000.png')
        require(raw in ((w, h), (2*w, 2*h)), f'Unexpected {take} dimensions {raw}')
        for i in range(count):
            path = folder / f'take{i:04d}.png'
            stamp = path.stat().st_mtime_ns
            require(stamp >= last and png(path) == raw, f'Stale or inconsistent Yard frame {path}')
            last = stamp
    print(ref, take, first, frames, w, h, crf, *raw)


def settings(path, expected_comment=None):
    data = subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0',
        '-show_entries', 'stream=codec_name,profile,width,height,pix_fmt,color_range,color_space,'
        'color_transfer,color_primaries,r_frame_rate,avg_frame_rate,nb_frames:format_tags=comment',
        '-of', 'json', str(path)])
    info = json.loads(data)
    if expected_comment is not None:
        require(info.get('format', {}).get('tags', {}).get('comment') == expected_comment,
                f'{path.name} missing dry capture label')
    stream, = info['streams']
    with path.open('rb') as f:
        sei = re.search(rb'x264 - core [^\0]+?options: ([^\0]+)', f.read(1048576))
    require(sei, f'Missing x264 settings in {path.name}')
    options = dict(field.split('=', 1) for field in sei[1].decode().split() if '=' in field)
    for k in ('threads', 'lookahead_threads'):
        options.pop(k, None)
    return stream | options


def check(shot, ref, pair=None):
    label, _, _, frames, w, h, crf = TAKES[shot]
    # Captured x264 and stream fields from the original Night exports.
    # The encoder contract is independent of movie rotation and the raw
    # pairs are built solely from the two ungraded PNG sequences.
    spec = json.loads(Path(__file__).with_name('NellEncoding.json').read_text())[label]
    expected = spec['stream']
    original = PREVIEWS / f'Nell-Night-{label}.mp4'
    if original.exists():
        require(settings(original) == expected, f'Encoder contract changed in {original.name}')
    require((expected['width'], expected['height'], expected['nb_frames'], expected['r_frame_rate'],
             expected['avg_frame_rate'], float(expected['crf'])) == (w, h, str(frames), '24/1', '24/1', crf),
            f'Unexpected source encoder contract for {label}')
    for path, title in ((ref, f'Dry {label} Blender RGB 24'), (pair, f'Dry {label} Blender RGB 24 | Yard RGB 60')):
        if path is None:
            break
        if path == pair:
            expected.update(width=2*w, nb_frames=str(frames * 5 // 2),
                            r_frame_rate='60/1', avg_frame_rate='60/1')
        actual = settings(path, title)
        diff = {k: (expected.get(k), actual.get(k)) for k in set(expected) | set(actual)
                if expected.get(k) != actual.get(k)}
        require(not diff, f'{path.name} encoder differences {diff}')
        print(title, actual['width'], actual['height'], actual['nb_frames'], 'frames, CRF', actual['crf'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inputs', choices=TAKES, help='validate raw input files before encoding')
    parser.add_argument('--reference-only', action='store_true')
    parser.add_argument('--shot', choices=TAKES)
    parser.add_argument('files', type=Path, nargs='*', help='native dry movie and comparison to verify')
    args = parser.parse_args()
    if args.inputs:
        inputs(args.inputs, args.reference_only)
        return
    if args.files:
        if len(args.files) != (1 if args.reference_only else 2):
            parser.error('Supply native dry movie and comparison or --reference-only with native movie')
        shot = args.shot or next((name for name, (ref, *_) in TAKES.items()
                                  if args.files[0].name == f'Nell-Dry-{ref}.mp4'), None)
        if not shot:
            parser.error('Specify --shot for a custom filename')
        check(shot, *args.files)
    else:
        for shot in ([args.shot] if args.shot else TAKES):
            label = TAKES[shot][0]
            check(shot, PREVIEWS / f'Nell-Dry-{label}.mp4',
                  None if args.reference_only else PREVIEWS / f'Nell-{label}-Comparison.mp4')


if __name__ == '__main__':
    try:
        main()
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(str(exc))
