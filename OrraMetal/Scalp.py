"""Derive Nell's contact shell from the evaluated, neutral Blender surfaces.

No poses, movies, capture flags or images enter this tool. Run from the
project root with Python and NumPy. The generated coefficients are geometry.
"""
from pathlib import Path
import argparse
import hashlib
import math
import struct
import zlib

import numpy as np

SOURCE = Path("AliceSlop/Content/Orra")
DEST = Path(__file__).parent / "Generated" / "NellScalpData.h"
ORIGIN = 1.
LOW_CM, HIGH_CM = 145.5, 164.5
COLUMNS, ROWS_PER_CM = 96, 4


def check(ok, why):
    if not ok:
        raise ValueError(why)


class Source:
    def __init__(self, name, skip):
        self.file = (SOURCE / f"{name}.orra").open("rb")
        self.file.seek(skip)
        self.stream = zlib.decompressobj()
        self.name = str(self.file.name)
        self.extra = b""

    def read(self, n):
        pieces = []
        while n:
            if not self.extra:
                chunk = self.file.read(65536)
                check(chunk, f"truncated {self.name}")
                self.extra = self.stream.decompress(chunk)
            take = min(len(self.extra), n)
            pieces.append(self.extra[:take])
            self.extra = self.extra[take:]
            n -= take
        return b"".join(pieces)

    def skip(self, n):
        while n:
            block = min(524288, n)
            self.read(block)
            n -= block

    def unpack(self, fmt):
        return struct.unpack(fmt, self.read(struct.calcsize(fmt)))

    def array(self, fmt, n):
        return np.frombuffer(self.read(np.dtype(fmt).itemsize * n), fmt)


def neutral():
    f = Source("nell_neutral", 4)
    check(f.unpack("<4s3I") == (b"NP01", 0, 1, 5), "missing neutral NP01")
    result = {}
    for mat in (11, 13, 14, 5, 12):
        n, active, m = f.unpack("<3I")
        check(active == 0 and 0 < m <= n < 500000, "unexpected neutral section")
        ids = f.array("<u4", m)
        check(ids.max() < n and len(np.unique(ids)) == m, "invalid neutral ids")
        rest = f.array("<f4", 3 * m).reshape(-1, 3)
        delta = f.array("<i2", 3 * m).reshape(-1, 3)
        if mat in (11, 13, 12):
            check(m == n, "missing contact geometry")
            bind = np.empty_like(rest)
            posed = np.empty_like(rest)
            bind[ids] = rest
            posed[ids] = rest + delta * .0005
            result[mat] = [bind, posed]
    f.file.close()
    # ORR2 carries the pre-fit skin key. Recover the same NP01 vertex as
    # Nell::readFace via NG03. The lip and globe already use NP01 keys.
    g = Source("nell_groom", 4)
    magic, parts, n, _ = g.unpack("<4s3I")
    check((magic, parts, n) == (b"NG03", 6, len(result[11][0])), "bad NG03 skin")
    result[11][0] = g.array("<f4", 3 * n).reshape(-1, 3)
    g.file.close()
    return result


def triangles():
    parts = neutral()
    cast = Source("cast", 8)
    magic, count = cast.unpack("<4sI")
    check(magic == b"ORR2" and 0 < count < 32000, "missing ORR2")
    for _ in range(count):
        actor, part, n, flags = cast.unpack("<32s16sII")
        check(n % 3 == 0 and 0 < n < 16000000 and flags <= 3, "bad ORR2 section")
        if actor.rstrip(b"\0") != b"nell" or part.rstrip(b"\0") != b"head":
            cast.skip(n * 40 + (2 * n // 3 if flags & 1 else 0) + (8 * n if flags & 2 else 0))
            continue
        check(flags & 1, "missing cranial labels")
        xyz = cast.array("<f4", n * 10).reshape(-1, 3, 10)[:, :, :3]
        tags = cast.array("<u2", n // 3) & 255
        cast.file.close()
        break
    else:
        raise ValueError("missing Nell head")

    def key(points):
        return np.ascontiguousarray(points).view("V12").ravel()

    patches = []
    for material, (bind, at) in parts.items():
        labels, first = np.unique(key(bind), return_index=True)
        q = key(xyz[tags == material])
        pos = np.searchsorted(labels, q)
        check(len(q) and (pos < len(labels)).all() and (labels[pos] == q).all(),
              f"unbound head material {material}")
        p = at[first[pos]].reshape(-1, 3, 3)
        check(np.isfinite(p).all(), "nonfinite cranial geometry")
        patches.append(p)
    return np.concatenate(patches)


def rays(triangles, axis_cm, low, high, pitch, columns):
    """Height and azimuth rays through the triangles. Retain outermost intersection."""
    rows = round((high - low) / pitch) + 1
    field = np.zeros((rows, columns))
    xyz = triangles.astype("d") - [axis_cm, 0., low]
    start = np.arctan2(xyz[:, :, 1], xyz[:, :, 0]) * (columns / math.tau)
    # Unwrap around the first vertex, including triangles that straddle the rear.
    start -= columns * np.rint((start - start[:, :1]) / columns)
    lo, hi = start.min(axis=1), start.max(axis=1)
    check(np.isfinite(start).all(), "invalid ray target")
    for k in range(columns):
        index = k + np.rint((lo - k) / columns) * columns
        active = ((lo <= index + 1e-6) & (hi >= index - 1e-6)) | (hi - lo >= columns / 2)
        phi = k * math.tau / columns
        c, s = math.cos(phi), math.sin(phi)
        a, b, d = xyz[active].transpose(1, 2, 0)
        u, v = b-a, d-a
        # Solve [off-axis, height] for barycentric coordinates.
        x, y, z = [-s * p[0] + c * p[1] for p in (a, u, v)]
        det = y * v[2] - z * u[2]
        r0 = np.maximum(0, np.ceil(np.minimum(np.minimum(a[2], b[2]), d[2]) / pitch)).astype(int)
        r1 = np.minimum(rows-1, np.floor(np.maximum(np.maximum(a[2], b[2]), d[2]) / pitch)).astype(int)
        for j in range(max(0, int(np.max(r1-r0, initial=-1)) + 1)):
            r = r0 + j
            valid = (r <= r1) & (np.abs(det) > 1.e-12)
            h = r * pitch - a[2]
            scale = np.where(valid, det, 1.)
            t = (-x * v[2] - h * z) / scale
            w = (x * u[2] + h * y) / scale
            valid &= (t >= -1.e-6) & (w >= -1.e-6) & (t+w <= 1.000001)
            distance = c * (a[0] + u[0]*t + v[0]*w) + s * (a[1] + u[1]*t + v[1]*w)
            np.maximum.at(field[:, k], r[valid], distance[valid])
    check(np.isfinite(field).all(), "nonfinite cranial survey")
    return field


def bridge(raw, low_cm, pitch):
    # The oral opening in the neutral source is a few samples high.
    # Restrict closure to that measured region. A missing eye or a
    # truncated source elsewhere must not be converted into matter.
    field = raw.copy()
    z, k = np.where(field <= .1)
    yaw = np.minimum(k, field.shape[1]-k) * (360. / field.shape[1])
    check(np.all((yaw < 17) & (abs(low_cm + pitch*z - 149) < .25)),
          "missing cranial survey outside open mouth")
    for row, col in zip(z, k):
        valid = np.flatnonzero(raw[:, col] > .1)
        field[row, col] = np.interp(row, valid, raw[valid, col])
    return field


def cubic(a, b, c, d, f):
    return b + .5 * f * (c-a + f*(2*a-5*b+4*c-d + f*(3*(b-c)+d-a)))


def expansion(h, v, u, scale_v, scale_u):
    y = v / scale_v
    x = u / scale_u
    i, j = np.floor(y).astype(int), np.floor(x).astype(int)

    def at(row):
        y0 = np.clip(i+row, 0, len(h)-1)
        return cubic(*(h[y0, (j+k) % h.shape[1]] for k in (-1, 0, 1, 2)), x-j)

    return cubic(*(at(k) for k in (-1, 0, 1, 2)), y-i)


def raised(field, sv, su):
    # A taut strand spans a hollow such as the concha. Preserve high
    # features. Spread only a local ridge where an overhanging pocket
    # cannot be represented by a single radial function.
    z, x = np.indices(field.shape)
    a = np.minimum(x, field.shape[1]-x) * 360. / field.shape[1]
    h = LOW_CM + z / (sv*ROWS_PER_CM)
    ear = (a > 86.) & (a < 125.) & (h >= 149.) & (h <= 156.)
    skin = field.copy()
    for _ in range(3):
        across = np.maximum(np.roll(skin, 1, axis=1), np.roll(skin, -1, axis=1))
        up = np.maximum(np.vstack([skin[0], skin[:-1]]), np.vstack([skin[1:], skin[-1]]))
        ledge = np.maximum(across - .215, up - .248)
        skin[ear] = np.maximum(skin[ear], ledge[ear])
    coarse = skin[::sv, ::su].copy()
    # Fit the upper side of each cell. This preserves narrow peaks
    # without thickening smooth regions by a single worst-case margin.
    rows, cols = coarse.shape
    for _ in range(5):
        miss = (skin-expansion(coarse, z, x, sv, su)).clip(min=0)
        needed = np.zeros_like(coarse)
        for i in (0,1):
            for j in (0,1):
                weight = (1-np.abs(i - (z % sv)/sv)) * (1-np.abs(j - (x % su)/su))
                np.maximum.at(needed, (np.minimum(z//sv+i,rows-1), (x//su+j) % cols), miss*weight)
        coarse += .90 * needed
    check(np.all((coarse > .1) & (coarse < 15.9)), "cranial range")
    return np.rint(coarse*4096).astype(np.uint16)


def build():
    t = triangles()
    source = hashlib.sha256(t.tobytes()).hexdigest()
    full = rays(t, ORIGIN, LOW_CM, HIGH_CM, .125, 384)
    target = bridge(full, LOW_CM, .125)
    values = raised(target, 2, 4)
    return source, values


def header(source, values):
    n, w = values.shape
    check(n == round((HIGH_CM-LOW_CM)*ROWS_PER_CM)+1 and w == COLUMNS, "wrong grid")
    array = values.ravel()
    lines = [
        "#pragma once",
        "// Generated by Scalp.py. NP01 skin, lips and globes, cm / 4096.",
        f"// Evaluated triangle sha256 {source}",
        f"enum : unsigned {{ NellScalpColumns = {w}, NellScalpRows = {n} }};",
        "#ifdef __METAL_VERSION__",
        "constant",
        "#else",
        "inline constexpr",
        "#endif",
        "unsigned short NellScalpData[NellScalpRows * NellScalpColumns] = {",
    ]
    for i in range(0, len(array), 16):
        lines.append("\t"+", ".join(str(q) for q in array[i:i+16])+",")
    lines.append("};")
    return "\n".join(lines)+"\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    source, values = build()
    result = header(source, values)
    if args.check:
        check(DEST.is_file() and DEST.read_text() == result, f"stale {DEST}")
    else:
        DEST.parent.mkdir(exist_ok=True)
        DEST.write_text(result)
    print(f"Nell shell {values.shape}, {values.nbytes} bytes, source {source[:12]}")


if __name__ == "__main__":
    main()
