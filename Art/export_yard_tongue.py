"""Blender -b Art/Nell-Night-Listening.blend --threads 2 --python-exit-code 1 -P Art/export_yard_tongue.py

NT01 uses NP01's compressed envelope and skull-local centimetres. The two
independent linear keys are exact, so a dense displacement cache is unnecessary.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_performance import SCENE, ROOT, PIVOT, FACE, AXES, FRAMES


def positions(verts, transform):
    matrix = np.asarray(FACE.matrix_world.inverted() @ transform)
    p = np.empty((len(verts), 3), '<f4')
    verts.foreach_get('co', p.ravel())
    return ((p @ matrix[:3, :3].T + matrix[:3, 3]) * AXES + PIVOT).astype('<f4')


def main():
    tongue = SCENE.objects['Nell · Tongue']
    mesh = tongue.data
    blocks = mesh.shape_keys.key_blocks
    names = ['Basis', 'Jaw following', 'Tongue tip']
    assert [b.name for b in blocks] == names
    assert all(b.relative_key == blocks[0] for b in blocks[1:])
    assert all(tongue.vertex_groups['head'].weight(i) == 1 for i in range(len(mesh.vertices)))
    # The UE component already inherits this rigid transform. Retain both
    # drivers, including Blender's quiet-speech adjustment to the jaw hinge.
    tongue.modifiers['Head motion'].show_viewport = False
    for ob in SCENE.objects:
        if ob != tongue and ob.type in {'MESH', 'CURVE', 'CURVES'}:
            ob.hide_viewport = True
    SCENE.frame_set(FRAMES.start)
    basis, jaw, tip = [positions(b.data, tongue.matrix_world) for b in blocks]
    jaw -= basis
    tip -= basis
    # Tessellate once, at the basis. Deforming quads can flip their diagonal.
    mesh.calc_loop_triangles()
    indices = np.empty(3 * len(mesh.loop_triangles), '<i4')
    mesh.loop_triangles.foreach_get('vertices', indices)
    assert (len(basis), len(indices), len(FRAMES)) == (1738, 10416, 192)
    keys = np.empty((len(FRAMES), 2), '<f4')
    worst = 0.
    for i, frame in enumerate(FRAMES):
        SCENE.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        evaluated = tongue.evaluated_get(graph)
        shaped = mesh.shape_keys.evaluated_get(graph).key_blocks
        keys[i] = [shaped[name].value for name in names[1:]]
        measured = positions(evaluated.data.vertices, evaluated.matrix_world)
        model = basis + jaw * keys[i, 0] + tip * keys[i, 1]
        error = float(np.linalg.norm(measured - model, axis=1).max())
        assert error < 0.0001, (frame, keys[i], error)
        worst = max(error, worst)
    assert np.isfinite(keys).all() and np.all((keys >= 0) & (keys <= 1))
    raw = struct.pack('<4s4i', b'NT01', len(basis), len(indices), FRAMES.start, len(keys))
    raw += b''.join(rows.tobytes() for rows in (indices, basis, jaw, tip, keys))
    if '--check' in sys.argv:
        data = (ROOT / 'nell_tongue.orra').read_bytes()
        assert struct.unpack_from('<I', data)[0] == len(raw) and zlib.decompress(data[4:]) == raw
    else:
        (ROOT / 'nell_tongue.orra').write_bytes(struct.pack('<I', len(raw)) + zlib.compress(raw, 9))
    print('NT01', len(raw), 'bytes, index CRC', zlib.crc32(indices.tobytes()),
          'key range', keys.min(0), keys.max(0), 'max posed error mm', 10 * worst)


if __name__ == '__main__':
    main()
