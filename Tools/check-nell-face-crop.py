#!/usr/bin/env python3
"""Check the straight Unreal face crop against the rendered eye and cheek pixels.

The ProRes encoder takes 10-bit 4:4:4 samples. A decoder can report 12-bit
output. Compare RGB in 8-bit display values after Rec.709 matrix conversion.
Run after publishing Listening and before starting a new capture.
"""
import argparse
import json
from pathlib import Path
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'AliceSlop/Saved/OrraYardListening'


def inspect(path):
    stream, = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_streams',
        '-of', 'json', str(path)]))['streams']
    expected = dict(codec_name='prores', width=448, height=512, color_space='bt709',
                    nb_frames='480', r_frame_rate='60/1')
    if any(stream.get(k) != v for k, v in expected.items()) or stream.get('pix_fmt') not in (
            'yuv444p10le', 'yuv444p12le'):
        raise ValueError('Expected native Listening ProRes 4:4:4 at 60 Hz')
    for frame in (0, 170, 220, 255, 440, 479):
        def rgb(file, crop, seek=()):
            return subprocess.check_output([
                'ffmpeg', '-nostdin', '-v', 'error', *seek, '-i', str(file),
                '-vf', crop+',format=rgb24', '-frames:v', '1', '-f', 'rawvideo', '-'])
        raw = rgb(SOURCE / f'take{frame:04d}.png', 'crop=160:172:1018:278')
        movie = rgb(path, 'crop=160:172:146:118,scale=in_color_matrix=bt709:in_range=tv:flags=accurate_rnd+full_chroma_int',
                    ['-ss', f'{frame/60:.8f}'])
        if len(raw) != 160*172*3 or len(movie) != len(raw):
            raise ValueError(f'Missing frame {frame}')
        delta = sorted(abs(a-b) for a, b in zip(raw, movie))
        mean, p99 = statistics.mean(delta), delta[len(delta)*99//100]
        print(f'f{frame} mean {mean:.3f}, p99 {p99}, peak {delta[-1]} / 255')
        if mean > 2 or p99 > 8:
            raise ValueError(f'Excess eye and cheek error at frame {frame}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', nargs='?', type=Path, default=ROOT / 'Previews/Nell-Yard-Face.mov')
    inspect(parser.parse_args().path)
