"""Generate or verify the linear, periodic skin material used off Rest.

Use Blender's bundled Python and NumPy. Run this file with --verify to
check the packed rows. RG store signed surface slopes, B stores
a signed pigment perturbation and A stores isolated melanin coverage. No
skin colour, lighting, pose, image reprojection or ambient occlusion is baked.
The 180 mm / 2048 scale and height process match Night's Rest recipe.
NellDermalGrain.json describes the secondary field between cheek, ear and
nape in millimetres. Rest retains the authored nose and frontal cheeks.
"""
import argparse
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np


BASE = next(d for d in Path(__file__).resolve().parents if d.name == 'OrraMetal').parent
OUTPUT = BASE / 'Art/Surfaces/NellDermalGrain.png'
PROFILE = OUTPUT.with_suffix('.json')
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


def read_profile(path):
    def unique(d):
        require(len(d) == len(dict(d)), 'duplicate property')
        return dict(d)
    data = json.loads(path.read_text(), object_pairs_hook=unique)
    require(type(data) is dict and set(data) == {
        'schema_version', 'primary_clusters', 'radii_mm', 'accent_radii_mm',
        'accent_probability', 'satellite_scale', 'satellite_scatter_mm',
        'melanin', 'subsamples_per_axis'}, 'incorrect profile keys')
    for k, limit in (('schema_version', 1), ('primary_clusters', SIZE * SIZE),
                     ('subsamples_per_axis', 16)):
        require(type(data[k]) is int and 0 < data[k] <= limit, k)

    def scalar(x, maximum):
        return type(x) in (int, float) and math.isfinite(x) and 0. < x <= maximum
    for k in ('radii_mm', 'accent_radii_mm', 'melanin'):
        pair = data[k]
        require(type(pair) is list and len(pair) == 2 and
                all(scalar(x, 1. if k == 'melanin' else SPAN / 8) for x in pair) and
                pair[0] <= pair[1], k)
    for k in ('accent_probability', 'satellite_scale', 'satellite_scatter_mm'):
        require(scalar(data[k], SPAN / 2 if k == 'satellite_scatter_mm' else 1.), k)
    return data


def field(spec):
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
    # Each mark retains an independent centre, aspect and orientation. Integrate
    # coverage *before* mip generation. A smaller radius must not erase a
    # deposit between sample centres, or change the underlying slopes.
    n = spec['subsamples_per_axis']
    offsets = (np.arange(n, dtype='f') + .5) / n - .5
    for _ in range(spec['primary_clusters']):
        x, y = rng.uniform(0., SIZE, 2)
        for i in range(1 + int(rng.random() < .24) + int(rng.random() < .07)):
            accent = rng.random() <= spec['accent_probability']
            r = rng.uniform(*spec['accent_radii_mm' if accent else 'radii_mm'])
            if i:
                x, y = np.array([x, y]) + rng.normal(0., spec['satellite_scatter_mm'] / PITCH, 2)
                r *= spec['satellite_scale']
            aspect = rng.uniform(.49, 1.15)
            shear = rng.uniform(-.42, .42)
            pigment = rng.uniform(*spec['melanin'])
            size = math.ceil(2.65 * r / PITCH + 1.)
            reach = np.arange(-size, size + 1)
            dx, dy = math.floor(x) + reach, math.floor(y) + reach
            k = np.ix_(dy % SIZE, dx % SIZE)
            u = ((dx - x + .5).astype('f')[:, None] + offsets) * (PITCH / r)
            v = ((dy - y + .5).astype('f')[:, None] + offsets) * (PITCH / (r * aspect))
            u = u[None, :, None, :]
            v = v[:, None, :, None]
            edge = np.clip(.18 * grain[k] + .11 * fine[k], -.67, .67)
            dist = (u + v * shear) ** 2 + v * v + edge[:, :, None, None]
            mask = np.clip((1.64 - dist) / 1.23, 0., 1.)
            coverage = (mask ** 2 * (3. - 2. * mask)).mean(axis=(2, 3))
            melanin[k] = np.maximum(melanin[k], pigment * coverage)

    out = np.stack([128. + 384. * slope(1), 128. + 384. * slope(0),
                    128. + 1440. * light, 255. * melanin], axis=-1)
    require(np.isfinite(out).all(), 'nonfinite fields')
    packed = np.rint(out.clip(0., 255.)).astype('u1')
    for c in range(4):
        a = packed[..., c].astype('f')
        if c == 3:
            require(0. < np.count_nonzero(a) < a.size, 'empty or uniform pigment')
            require(a.max() <= math.ceil(255 * spec['melanin'][1]), 'pigment overshoot')
        else:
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
    raw = field(read_profile(PROFILE))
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
