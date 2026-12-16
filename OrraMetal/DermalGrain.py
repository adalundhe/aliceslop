"""Generate or verify the linear, periodic skin material used off Rest.

Run with Blender's bundled Python and NumPy, e.g. python3 -B
OrraMetal/DermalGrain.py --verify. RG store signed surface slopes, B stores
a signed pigment perturbation and A stores isolated melanin coverage. No
skin colour, lighting, pose, image reprojection or ambient occlusion is baked.
The 180 mm / 2048 scale, height process and pigment scales are shared with
Night's Rest recipe. This field has no brows, cosmetics or expression lines.
"""
import argparse
from pathlib import Path
import struct
import zlib

import numpy as np


OUTPUT = Path(__file__).resolve().parents[1] / 'Art/Surfaces/NellDermalGrain.png'
SIZE = 2048
SPAN = 180.
PITCH = SPAN / SIZE


def require(condition, message):
    if not condition:
        raise ValueError('Dermal grain: ' + message)


def pack(field):
    def chunk(name, payload):
        data = name + payload
        return struct.pack('>I', len(payload)) + data + struct.pack('>I', zlib.crc32(data))

    require(field.shape == (SIZE, SIZE, 4) and field.dtype == np.uint8, 'RGBA8')
    scan = np.pad(field.reshape(SIZE, 4 * SIZE), ((0, 0), (1, 0)))
    header = struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header)
            + chunk(b'IDAT', zlib.compress(scan.tobytes(), 5)) + chunk(b'IEND', b''))


def field():
    rng = np.random.default_rng(85803)
    samples = np.arange(SIZE, dtype='f') + .5

    def noise(width_mm):
        count = round(SPAN / width_mm)
        grid = rng.standard_normal((count, count), dtype='f')
        # Keep both the value and first difference periodic at the seam.
        p = samples * (count / SIZE)
        i = p.astype('i')
        j = (i + 1) % count
        v = p - i.astype('f')
        v *= v * (3. - 2. * v)
        u = grid[:, i] * (1. - v) + grid[:, j] * v
        return (u[i, :] * (1. - v[:, None]) + u[j, :] * v[:, None]) * 1.31

    fine, grain, medium, mottling, organic = map(noise, (.14, .33, 1.52, 3.5, 8.))
    pore = np.clip((noise(.23) - 1.23) * .96, 0., 1.)
    # Height is in millimetres. Never difference across a depth discontinuity.
    height = (.0031 * fine + .0048 * grain + .0055 * noise(.8)
              + .011 * mottling - .016 * pore)
    def slope(axis):
        return (np.roll(height, 1, axis) - np.roll(height, -1, axis)) / (2 * PITCH)

    # Signed local lightness, separated from brown pigment and the coarser
    # spatial blood and oil estimates already registered to the mesh.
    light = (.72 * organic + 1.42 * mottling + 2.32 * medium + 2.57 * grain
             + 1.95 * fine - 3.4 * pore) / 255.
    melanin = np.zeros_like(fine)
    # Independent clusters taper out into small, sparse satellites. A wrapping
    # elliptical support gives every last cell a real neighbourhood.
    reach = np.arange(-26, 27)
    for _ in range(2860):
        x, y = rng.uniform(0., SIZE, 2)
        for i in range(1 + int(rng.random() < .24) + int(rng.random() < .07)):
            r = rng.uniform(.105, .57) if rng.random() > .086 else rng.uniform(.38, .92)
            if i:
                x, y = np.array([x, y]) + rng.normal(0., 2.3 / PITCH, 2)
                r *= .56
            dx, dy = int(x) + reach, int(y) + reach
            u = ((dx - x + .5) * PITCH / r).astype('f')[None, :]
            v = ((dy - y + .5) * PITCH / (r * rng.uniform(.49, 1.15))).astype('f')[:, None]
            k = np.ix_(dy % SIZE, dx % SIZE)
            dist = (u + v * rng.uniform(-.42, .42)) ** 2 + v * v + .18 * grain[k] + .11 * fine[k]
            mask = np.clip((1.54 - dist) / .96, 0., 1.)
            melanin[k] = np.maximum(melanin[k], rng.uniform(.115, .58) * mask ** 2 * (3. - 2. * mask))

    out = np.stack([128. + 384. * slope(1), 128. + 384. * slope(0),
                    128. + 1440. * light, 255. * melanin], axis=-1)
    require(np.isfinite(out).all(), 'nonfinite fields')
    packed = np.rint(out.clip(0., 255.)).astype('u1')
    for c in range(4):
        a = packed[..., c].astype('f')
        require(a.std() > 4., 'missing variation')
        require((a >= 255.).mean() < .002, 'high saturation')
        require((a <= 0.).mean() < .002 or c == 3, 'low saturation')
        for axis in (0, 1):
            edge = np.abs(np.take(a, 0, axis) - np.take(a, -1, axis)).mean()
            mid = np.abs(np.diff(a, axis=axis)).mean()
            require(edge < 1.6 * mid + .5, 'visible wrap discontinuity')
        print('channel', c, 'mean, sd, tails', a.mean(), a.std(), np.percentile(a, [.1, 99.9]))
    return packed


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--verify', action='store_true')
    args = p.parse_args()
    raw = field()
    if args.verify:
        # Deflate output may change across Blender builds. Check bytes of
        # the uncompressed rows and inspect in-memory Metal values separately.
        payload = OUTPUT.read_bytes()
        require(payload[:33] == pack(raw)[:33], 'missing or malformed header')
        offset = 33
        compressed = bytearray()
        while offset < len(payload):
            n, kind = struct.unpack_from('>I4s', payload, offset)
            data = payload[offset + 8:offset + 8 + n]
            require(len(data) == n and zlib.crc32(kind + data) ==
                    struct.unpack_from('>I', payload, offset + 8 + n)[0], 'corrupt chunk')
            if kind == b'IDAT':
                compressed.extend(data)
            offset += n + 12
            if kind == b'IEND':
                break
        require(kind == b'IEND' and offset == len(payload), 'end of texture')
        require(zlib.decompress(compressed) == np.pad(raw.reshape(SIZE, 4 * SIZE),
                                                     ((0, 0), (1, 0))).tobytes(), 'source mismatch')
    else:
        OUTPUT.write_bytes(pack(raw))
    print('Verified' if args.verify else 'Generated', OUTPUT)


if __name__ == '__main__':
    main()
