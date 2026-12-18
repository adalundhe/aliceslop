"""Blender -b Art/Nell-Night-Glove.blend --disable-autoexec --python-exit-code 1 -P Art/export_glove_rest.py

Append -- --check to compare the asset with Glove or Listening, read-only.
GR01 is a u32 byte count and a zlib stream. After the four-byte magic,
each hand (L, R) has three little-endian uint32s (corner count, CRC32 of
NH01 vertex indices, CRC32 of UVs) then that many little-endian float2s.
The UVs follow the leather triangle corners immediately after HC01.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np


ROOT = Path(__file__).resolve().parents[1] / 'AliceSlop/Content/Orra'
TARGET = ROOT / 'nell_glove_rest.orra'


def read(array, key, width, dtype):
    values = np.empty((len(array), width), dtype=dtype)
    array.foreach_get(key, values.ravel())
    return values


def chart(side, vertices):
    # Reuse the NH01 triangulation and its source vertex numbering. Only
    # the loop attributes split at the seam, preserving NG01 skin weights.
    corner, base = 0, 0
    result = []
    for part in ('Skin', 'Leather fingers', 'Fitted palm'):
        obj = bpy.context.scene.objects[f'arm{side} · {part}']
        mesh = obj.data
        mesh.calc_loop_triangles()
        ids = read(mesh.loop_triangles, 'vertices', 3, '<i4').ravel() + base
        assert np.array_equal(ids, vertices[corner:corner + ids.size]), (obj.name, 'NH01 topology')
        base += len(mesh.vertices)
        corner += ids.size
        if part == 'Skin':
            assert (corner, base) == (120180, 20215), 'unexpected HC01 boundary'
            continue
        assert obj.active_material.name == 'Nell · Glove seams', obj.name
        layer = mesh.uv_layers['Rest']
        assert layer.active_render, (obj.name, 'inactive Rest chart')
        loops = read(mesh.loop_triangles, 'loops', 3, '<i4').ravel()
        uv = read(layer.data, 'uv', 2, '<f4')[loops]
        uv[:, 1] = 1. - uv[:, 1]
        assert np.isfinite(uv).all() and uv.min() >= 0. and uv.max() <= 1.
        result.append(uv)
    assert base == 89465 and corner == vertices.size
    data = np.concatenate(result).astype('<f4', copy=False)
    indices = vertices[120180:]
    assert len(data) == len(indices) == 411960
    index_crc = zlib.crc32(indices)
    chart_crc = zlib.crc32(data)
    print(f'GR01 {side} {len(data)} corners, NH01 {index_crc:08x}, Rest {chart_crc:08x}')
    return struct.pack('<III', len(data), index_crc, chart_crc) + data.tobytes()


def export(check):
    mesh = (ROOT / 'nell_hands.orra').read_bytes()
    raw = zlib.decompress(mesh[4:])
    assert raw[:4] == b'NH01' and len(raw) == struct.unpack_from('<I', mesh)[0]
    sections = [b'GR01']
    offset = 4
    for side in 'LR':
        _, n, faces = struct.unpack_from('<III', raw, offset)
        offset += 12 + 21*n
        vertices = np.frombuffer(raw, '<i4', 3*faces, offset)
        tags = np.frombuffer(raw, '<u2', faces, offset + 12*faces)
        assert np.array_equal((tags & 255) == 6, np.arange(faces) >= 120180//3)
        sections.append(chart(side, vertices))
        offset += faces*14
    assert offset == len(raw)
    data = b''.join(sections)
    if check:
        saved = TARGET.read_bytes()
        assert struct.unpack_from('<I', saved)[0] == len(data) and zlib.decompress(saved[4:]) == data
        print('Matched both glove charts in', bpy.data.filepath)
    else:
        packed = struct.pack('<I', len(data)) + zlib.compress(data, 6)
        TARGET.write_bytes(packed)
        print('Saved', TARGET, len(packed), 'bytes')


if __name__ == '__main__':
    export('--check' in sys.argv)
