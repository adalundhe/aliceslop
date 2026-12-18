#!/usr/bin/env python3
"""Synthetic RGB24 tests for the Yard resolver.

    python3 Tools/check-nell-resolve.py
    python3 Tools/check-nell-resolve.py --source /tmp/candidate.cpp

The default also tests the published PNG sequence wrapper. A named C++
source is tested directly without ffmpeg or changes to the working tree.
"""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib


TOOLS = Path(__file__).resolve().parent


def check(test, message):
    if not test:
        raise ValueError(message)


def tiny_png(value):
    def chunk(kind, blob):
        return struct.pack('>I', len(blob))+kind+blob+struct.pack('>I', zlib.crc32(kind+blob))
    scanline = b'\0'+bytes([value])*96
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', struct.pack('>2I5B',32,32,8,2,0,0,0))+
            chunk(b'IDAT', zlib.compress(scanline*32))+chunk(b'IEND', b''))


def reject(cmd, diagnostic, data=b''):
    result = subprocess.run(cmd, input=data, capture_output=True)
    check(result.returncode != 0 and diagnostic in result.stderr,
          f'Expected {diagnostic!r}, got {result.stderr[-320:]!r}')


def run(directory, exe):
    groom = directory/'groom'
    groom.mkdir()
    topology = groom/'topology.bin'
    topology.write_bytes(struct.pack('<8i',0,1,2,1,3,4,5,0))
    projection = struct.pack('<18f',0,0,1,30,0,1,0,30,1,10,4,.8,20,4,.8,10,14,.8)
    for index, level in enumerate((64,84,64)):
        (groom/f'projection{index:04d}.bin').write_bytes(projection)
        (directory/f'take{index:04d}.png').write_bytes(tiny_png(level))
    cli = [TOOLS/'nell-yard-resolve.sh',directory,'32','32','3']
    rgb = subprocess.check_output(cli)
    check(len(rgb)==32*32*3*3, 'Expected 3 RGB frames')
    def sample(frame,x,y):
        return rgb[3*(frame*1024+y*32+x)]
    check(64<sample(0,5,5)<84 and 64<sample(1,5,5)<84,'Temporal sampling missing')
    check(sample(1,12,6)==84,'Skin must occlude hair')
    check(sample(1,23,23)==84,'Background changed')

    reject(cli[:-1]+['2'], b'stale sequence')
    reject(cli[:-1]+['4'], b'incomplete')
    reject(cli[:2]+['33','32','3'], b'dimensions')
    cmd = [exe,groom,'0','2','32','32']
    reject(cmd,b'Short RGB input',rgb[:-3])
    reject(cmd,b'extra RGB input',rgb+b'err')

    # The middle frame has a second lock 25 mm closer to the camera.
    # It must not contribute to the uncovered first frame at this pixel.
    topology.write_bytes(struct.pack('<8i',0,1,2,1,3,4,5,1))
    middle = groom/'projection0001.bin'
    middle.write_bytes(struct.pack('<18f',0,0,1,30,0,1,0,30,1,0,0,.975,30,0,.975,0,30,.975))
    out = subprocess.check_output(cmd,input=rgb)
    check(out[3*(5*32+5)]==sample(0,5,5), 'Depth rejection missing')
    # Even at one tenth of a millimetre separation, a second lock with
    # different vertex IDs may never enter the first lock's colour history.
    middle.write_bytes(struct.pack('<18f',0,0,1,30,0,1,0,30,1,0,0,.9999,30,0,.9999,0,30,.9999))
    out = subprocess.check_output(cmd,input=rgb)
    check(out[3*(5*32+5)]==sample(0,5,5), 'Nearby lock contaminated history')
    middle.write_bytes(struct.pack('<f',float('nan'))+projection[4:])
    reject(cmd,b'Invalid camera projection',rgb)
    print('Synthetic RGB, projection, occlusion and invalid-input checks passed.')


def moving_lock(directory, exe):
    # Integer-aligned, flat quads have an exact independent RGB oracle.
    # The lock travels farther than its highlight width in every frame.
    # Nineteen frames exercise both clipped history and the complete window.
    width, height, count = 80, 40, 19
    flash = count//2
    background, hair, hot = (5, 8, 12), (29, 21, 17), (235, 196, 127)
    directory.mkdir()
    topology = directory/'topology.bin'
    sequence = bytearray()
    probes = []
    for f in range(count):
        pixels = bytearray(bytes(background)*(width*height))
        vertices, triangles = [], []
        x = 6+f

        def paint(u, v, rgb):
            i = 3*(v*width+u)
            pixels[i:i+3] = bytes(rgb)

        def quad(left, top, right, bottom, depth, material, rgb):
            k = len(vertices)
            vertices.extend([(left, top, depth), (right, top, depth),
                             (right, bottom, depth), (left, bottom, depth)])
            triangles.extend([(k,k+1,k+2,material), (k,k+2,k+3,material)])
            for v in range(top,bottom+1):
                for u in range(left,right+1):
                    paint(u, v, rgb)

        quad(x, 6, x+24, 31, 1., 1, hair)
        quad(66, 7, 70, 15, .97, 5, hair)  # isolated filament
        # A second hair surface passes 25 mm in front. Its colour is
        # deliberately close enough that colour rejection cannot hide a
        # missing depth test. Uncovered hair must stay clean on both sides.
        front = x+13 if 7 <= f <= 11 else 56
        quad(front, 19, front+5, 24, .975, 1, (55, 40, 30))
        changing = (191, 151, 125) if f%2 else (93, 72, 61)
        quad(x+2, 18, x+7, 23, .8, 0, changing)
        quad(x+18, 14, x+21, 17, .8, 3, changing)
        paint(x+19, 12, changing)  # projected hair inside eye protection
        paint(74, 34, changing)    # background away from every guide
        paint(x+5, 10, hot)        # true one-pixel highlight attached to lock
        paint(x+5, 4, hot)         # same attachment outside the opaque guide
        for label, u, v in [('hair', x+12, 10), ('rim', x+12, 4), ('fibre', 68, 11)]:
            if f == flash:
                paint(u, v, hot)
            probes.append((label, f, u, v, background if label == 'rim' else hair))
        if f == 0:
            topology.write_bytes(b''.join(struct.pack('<4i', *t) for t in triangles))
        (directory/f'projection{f:04d}.bin').write_bytes(
            b''.join(struct.pack('<3f', *p) for p in vertices))
        sequence.extend(pixels)

    cmd = [exe, directory, '0', str(count-1), str(width), str(height)]
    result = subprocess.run(cmd, input=sequence, capture_output=True)
    check(result.returncode == 0, result.stderr[-320:])
    out = result.stdout
    check(len(out) == len(sequence), 'RGB frame count changed')
    worst = {}
    for label, f, u, v, reference in probes:
        i = 3*((f*height+v)*width+u)
        error = max(abs(a-b) for a,b in zip(out[i:i+3], reference))
        worst[label] = max(worst.get(label, 0), error)
        check(error <= 4, f'{label} flash or trail at f{f} ({u},{v}), {tuple(out[i:i+3])} vs {reference}')
        # Exempt just these three trajectories. Every other RGB byte must
        # remain exact, including both moving highlights and adjacent pixels.
        sequence[i:i+3] = out[i:i+3]
    if out != sequence:
        i = next(j for j,(a,b) in enumerate(zip(out, sequence)) if a != b)
        f, p = divmod(i//3, width*height)
        v, u = divmod(p, width)
        raise ValueError(f'changed clean pixel f{f} ({u},{v}) channel {i%3}: {sequence[i]} -> {out[i]}')

    reject(cmd, b'Short RGB input', out[:-1])
    reject(cmd, b'extra RGB input', out+b'x')
    middle = directory/f'projection{flash:04d}.bin'
    position = middle.read_bytes()
    for z in (float('nan'), 0., -1.):
        middle.write_bytes(position[:8]+struct.pack('<f', z)+position[12:])
        reject(cmd, b'Invalid camera projection', out)
    middle.write_bytes(position[:-12])
    reject(cmd, b'Vertex count changed', out)
    middle.write_bytes(position)
    topology.write_bytes(struct.pack('<4i', 0, 1, 2, 6))
    reject(cmd, b'Unknown surface', out)
    topology.write_bytes(struct.pack('<4i', 0, 1, 300, 1))
    reject(cmd, b'Mismatched topology', out)
    print('Tracked highlights, occlusion, protected eyes, skin and invalid data passed. '
          f'Peak flash/trail errors in RGB8 {worst}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, help='Compile this resolver directly, skip PNG wrapper')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as root:
        directory = Path(root)
        exe = directory/'reader'
        source = args.source or TOOLS.parent/'Art/nell_groom_resolve.cpp'
        subprocess.run(['clang++','-std=c++17','-O3',source,'-o',exe],check=True)
        moving_lock(directory/'locks', exe)
        if not args.source:
            run(directory, exe)
