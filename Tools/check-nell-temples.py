#!/usr/bin/env python3
"""Check NG03 temple coverage against the NP01 Listening scalp at frame 97.

Run python3 Tools/check-nell-temples.py. Uses NumPy, no editor or render.
Distances are signed horizontal ray lengths in mm, positive outside skin.
This measures the exported fit, not runtime simulation or pixel coverage.
"""
import os
from pathlib import Path
import struct
import sys
import zlib

try:
    import numpy as np
except ImportError:
    folder = Path('/Applications/Blender.app/Contents/Resources')
    python = next(folder.glob('*/python/bin/python3.*'), None)
    if not python or python.resolve() == Path(sys.executable).resolve():
        sys.exit('Requires NumPy, as shipped with Blender.')
    os.execv(str(python), [str(python), '-B', *sys.argv])

DATA = Path(__file__).resolve().parents[1] / 'AliceSlop/Content/Orra'


def require(ok, why):
    if not ok:
        raise ValueError(why)


def groom():
    raw = zlib.decompress((DATA/'nell_groom.orra').read_bytes()[4:])
    require(struct.unpack_from('<4sI', raw) == (b'NG03', 6), 'Expected six NG03 sections')
    off = 8
    for section in range(6):
        n, _ = struct.unpack_from('<II', raw, off)
        xyz = np.frombuffer(raw, '<f4', 3*n, off+8).reshape(n, 3)
        if section == 0:
            rest = xyz.copy()
        if section == 4:
            drape = n
        off += 8 + 30*n
    delta = np.frombuffer(raw, '<i2', 3*n, off-18*n).reshape(n, 3)
    crown = xyz + .0001*delta
    off += drape + n  # visibility masks
    curves, knots = struct.unpack_from('<II', raw, off)
    off += 8 + 8*curves + 36*knots  # skip drape
    curves, knots = struct.unpack_from('<II', raw, off)
    paths = np.frombuffer(raw, 'u1', curves*8, off+8).reshape(curves, 8)
    rows = np.frombuffer(raw, '<f4', knots*9, off+8+8*curves).reshape(knots, 9)
    # The open scalp sheets bind to two unique vertices per station, unlike
    # tubular locks. Reconstruct roots and the second station from NG03 weights.
    starts = np.cumsum(paths[:, 0], dtype=int) - paths[:, 0]
    ids = rows[starts, :4].view('<i4')
    sheet = (paths[:, 7] == 0) & (ids[:, :2] == ids[:, 2:]).all(axis=1)
    pair = rows[starts[sheet, None] + [0, 1]]
    bank = (crown[pair[:, :, :4].view('<i4')] * pair[:, :, 4:8, None]).sum(axis=2)
    off += 8 + 8*curves + 36*knots
    count, = struct.unpack_from('<I', raw, off)
    points = np.frombuffer(raw, '<f4', count*3, off+4).reshape(count, 3)
    # Skip simulated fibres and original central wisps. Accept older exports
    # here so that a missing bank reports both the contact and coverage gaps.
    feathers = points[762*28 + 526*9:].reshape(-1, 9, 3)
    return rest, bank, feathers[:, [0, -1]].copy()


def scalp(rest):
    # NP01 puts fixed deltas before the first moving sample, in bind-index order.
    n = len(rest)
    packed = (DATA/'nell_performance.orra').read_bytes()
    raw = zlib.decompressobj().decompress(memoryview(packed)[4:], 28+22*n)
    tag, frame, _, _, size, active, fixed = struct.unpack_from('<4s6I', raw)
    require((tag, frame, size, active+fixed) == (b'NP01', 97, n, n), 'Incompatible NP01 skin')
    order = np.frombuffer(raw, '<i4', n, 28)
    bind = np.frombuffer(raw, '<f4', 3*n, 28+4*n).reshape(n, 3)
    delta = np.frombuffer(raw, '<i2', 3*n, 28+16*n).reshape(n, 3)
    skin = (bind + .0005*np.roll(delta, -fixed, axis=0))[np.argsort(order)]
    raw = (DATA/'cast.orra').read_bytes()
    if raw[:4] == b'ORZ1':
        raw = zlib.decompress(raw[8:])
    off = 8
    for _ in range(struct.unpack_from('<I', raw, 4)[0]):
        actor, part, count, flags = struct.unpack_from('<32s16sII', raw, off)
        off += 56
        if actor.rstrip(b'\0') == b'nell' and part.rstrip(b'\0') == b'head':
            tags = np.frombuffer(raw, '<u2', count//3, off+40*count)
            xyz = np.frombuffer(raw, '<f4', count*10, off).reshape(count, 10)
            corners = xyz[((tags & 255) == 11).repeat(3), :3]
            _, first, inverse = np.unique(np.vstack((rest, corners)), axis=0,
                                          return_index=True, return_inverse=True)
            require(first.max() < n, 'Cast complexion corners missing in NG03')
            return skin[first[inverse.ravel()[n:]]].reshape(-1, 3, 3)
        off += 40*count + (2*(count//3) if flags & 1 else 0) + (8*count if flags & 2 else 0)
    raise ValueError('Missing Nell head')


def clearance(points, triangles):
    """Intersect each horizontal radial ray with the outermost scalp triangle."""
    a, b, c = triangles.transpose(1, 0, 2)
    ab, ac = b-a, c-a
    out = []
    for batch in np.array_split(points, (len(points)+31)//32):
        ray = batch[:, :2] / np.linalg.norm(batch[:, :2], axis=1, keepdims=True)
        across = ray[:, ::-1] * [-1., 1.]
        # Project onto the plane perpendicular to each ray for barycentrics.
        u, v = across @ ab[:, :2].T, across @ ac[:, :2].T
        x, z = -across @ a[:, :2].T, batch[:, 2, None]-a[:, 2]
        det = u*ac[:, 2] - v*ab[:, 2]
        det[abs(det) < 1.e-12] = np.nan
        s = (x*ac[:, 2] - z*v)/det
        t = (z*u - x*ab[:, 2])/det
        hit = (s >= 0) & (t >= 0) & (s+t <= 1)
        r = ray @ a[:, :2].T + s*(ray @ ab[:, :2].T) + t*(ray @ ac[:, :2].T)
        out.extend(10*(np.linalg.norm(batch[:, :2], axis=1) - np.where(hit, r, -np.inf).max(axis=1)))
    return np.asarray(out)


def main():
    rest, bank, feathers = groom()
    tris = scalp(rest)
    failures = []
    for side in (-1, 1):
        area = tris[((tris[:, :, 0] > 0) & (tris[:, :, 1]*side > 2) & (tris[:, :, 2] > 153)).any(1)]
        for label, strands in [('bank', bank), ('feather', feathers)]:
            x, y, z = strands[:, 0].T
            width = 10*side*y
            pick = (x > 2) & (z > 154) & (z < 161) & (width >= 45) & (width < 60)
            name = f'UE Y{side:+} {label}'
            bins = np.histogram(width[pick], np.arange(45, 61, 3))[0]
            print(f'{name} roots per 3 mm from 45 to 60 mm {bins.tolist()}')
            if bins.min() < 10:
                failures.append(name+' sparse or missing temple strip')
            if not pick.any():
                continue
            root, end = clearance(strands[pick].reshape(-1, 3), area).reshape(-1, 2).T
            print(f'  seated {(root <= 0).sum()}/{len(root)}, root mm {root.min():.3f} to '
                  f'{root.max():.3f}, minimum emergence {end.min():.3f} mm')
            # Allow 0.02 mm for fitting and quantization around the surface.
            if not np.all((root >= -.5) & (root <= .02)):
                failures.append(name+' floating or buried roots')
            if not np.all(np.isfinite(end) & (end > .1)):
                failures.append(name+' strands never emerge or miss the scalp')
    if failures:
        sys.exit('\n'.join(failures))


if __name__ == '__main__':
    main()
