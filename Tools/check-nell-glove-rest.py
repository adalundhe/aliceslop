#!/usr/bin/env python3
"""Verify GR01 against NH01 without Blender. Compare to the live charts with
Art/export_glove_rest.py -- --check in a saved Night scene.
"""
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1] / 'AliceSlop/Content/Orra'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(name, magic):
    file = (ROOT/f'nell_{name}.orra').read_bytes()
    raw = zlib.decompress(file[4:])
    require(len(raw) == struct.unpack_from('<I', file)[0] and raw[:4] == magic, name+' header')
    return memoryview(raw)


def check():
    hands = load('hands', b'NH01')
    rest = load('glove_rest', b'GR01')
    hp = rp = 4
    for side in 'LR':
        _, n, faces = struct.unpack_from('<III', hands, hp)
        count, topology, chart = struct.unpack_from('<III', rest, rp)
        require(n == 89465 and count == faces*3 - 120180 == 411960, side+' unexpected corner layout')
        hp += 12 + n*21
        rp += 12
        indices = hands[hp+120180*4:hp+faces*12]
        uv = rest[rp:rp+count*8]
        require(zlib.crc32(indices) == topology, side+' GR01 triangle order differs from NH01')
        require(zlib.crc32(uv) == chart, side+' GR01 UV checksum mismatch')
        seams = set()
        sources = set()
        caps = 0
        # A single skinning index may have multiple Rest values where a
        # sleeve wraps. Verify the seam copies independently of CRCs.
        for tri, coords in zip(struct.iter_unpack('<3I', indices), struct.iter_unpack('<6f', uv)):
            a, b, c, d, e, f = coords
            for row, x, y in zip(tri, (a, c, e), (b, d, f)):
                require(0. <= x <= 1. and 0. <= y <= 1., side+' invalid glove UV')
                sources.add(row)
                seams.add((row, x, y))
            if (c-a)*(f-b) == (d-b)*(e-a):
                # The two end polygons on Fitted palm are planar caps
                # whose corners all share V=0 or V=1 in the source.
                require(min(tri) >= 70105 and b == d == f and b in (0., 1.), side+' collapsed Rest face')
                caps += 1
        require(sources == set(range(20215, n)), side+' glove source coverage changed')
        require(len(seams) == 71255 and caps == 316, side+' seam splits or palm caps changed')
        print(f'{side} {count} corners, {len(sources)} source rows, {len(seams)} chart rows, '
              f'{caps} cap triangles, NH01 {topology:08x}, GR01 {chart:08x}')
        hp += faces*14
        rp += count*8
    require(hp == len(hands) and rp == len(rest), 'truncated or trailing chart data')


if __name__ == '__main__':
    check()
