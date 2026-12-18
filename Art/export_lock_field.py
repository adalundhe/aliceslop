"""Blender -b Art/Nell-Night-Turn.blend --disable-autoexec --python-exit-code 1 -P Art/export_lock_field.py

Append -- --check to compare the saved NL01 against the scene read-only.
After decompression, each of the two NG03 Chestnut layers follows the
magic as a little-endian uint32 vertex count and that many float3 values.
"""
from pathlib import Path
import struct
import sys
import zlib

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_groom import ROOT, SCENE, head, values
from nell_fibre_finish import FIELD

TARGET = ROOT / 'nell_lock_field.orra'


def unpack(path):
    packet = path.read_bytes()
    raw = zlib.decompress(packet[4:])
    assert len(raw) == struct.unpack_from('<I', packet)[0], path
    return raw


def export():
    points, tags, _ = head()
    kind = tags & 255
    layers = [('Chestnut', 180487, (kind == 14) | ((kind == 10) & (tags != 266))),
              ('Chestnut.001', 416322, tags == 266)]
    groom = unpack(ROOT / 'nell_groom.orra')
    assert struct.unpack_from('<4sI', groom) == (b'NG03', 6)
    offset = 8
    for _ in range(4):
        offset += 8 + 30 * struct.unpack_from('<I', groom, offset)[0]
    raw = bytearray(b'NL01')
    for name, expected, keep in layers:
        mesh = SCENE.objects['head · ' + name].data
        count, corners = struct.unpack_from('<II', groom, offset)
        assert count == len(mesh.vertices) == expected
        ids = values(mesh.loops, 'vertex_index', dtype='i')
        assert corners == len(ids) == np.count_nonzero(keep)
        # fitted() serializes vertices in first-use order. Check every
        # repeated triangle corner against the actual NG03 rest stream.
        _, first = np.unique(ids, return_index=True)
        assert len(first) == count and np.all(np.diff(first) > 0)
        rest = np.frombuffer(groom, '<f4', 3 * count, offset + 8).reshape(count, 3)
        assert np.array_equal(rest[ids], points[keep, :3]), (name, 'NG03 order')
        offset += 8 + 30 * count

        # Preserve the shader coordinates including the phase per fibre
        # and zero islands. These are neither positions nor directions.
        attr = mesh.attributes[FIELD]
        assert (attr.domain, attr.data_type, len(attr.data)) == ('POINT', 'FLOAT_VECTOR', count)
        field = values(attr.data, 'vector', 3).astype('<f4', copy=False)
        assert np.isfinite(field).all() and np.ptp(field, axis=0).min() > 0
        payload = field.tobytes()
        raw.extend(struct.pack('<I', count))
        raw.extend(payload)
        print(name, count, 'CRC32 %08x' % zlib.crc32(payload),
              'zero rows', np.count_nonzero(~field.any(axis=1)),
              'min, median, max', np.percentile(field, [0, 50, 100], axis=0))
    if '--check' not in sys.argv:
        TARGET.write_bytes(struct.pack('<I', len(raw)) + zlib.compress(raw, 4))
    assert unpack(TARGET) == raw, 'NL01 differs from Blender'
    print('NL01', len(raw), 'bytes, CRC32 %08x' % zlib.crc32(raw), TARGET.stat().st_size, 'packed')


if __name__ == '__main__':
    export()
