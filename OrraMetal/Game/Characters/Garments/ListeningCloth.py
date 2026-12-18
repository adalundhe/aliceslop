"""Extend the original Listening yoke with the rest of the fitted coat and both sleeves.

Run in background on the original Nell-Night-Listening scene. Never save
the scene. Only the extra rows needed by the standalone game are written.
"""
from pathlib import Path
import sys
import struct
import zlib

import bpy
import numpy as np

BASE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(BASE / "Art"))
from export_yard_hands import cast
from export_yard_yoke import mesh, STAGE, SCENE, values


def sample(part, source, materials):
    points, tags = source
    sections = []
    for k, name in materials.items():
        ob = SCENE.objects[part + ' · ' + name]
        loops = values(ob.data.loops, 'vertex_index', dtype='i')
        corners = points[(tags & 255) == k, :3]
        assert len(loops) == len(corners) and len(np.unique(loops)) == len(ob.data.vertices)
        rest = np.empty((len(ob.data.vertices), 3), dtype='<f4')
        rest[loops] = corners
        assert np.array_equal(rest[loops], corners)
        ids = np.flatnonzero(rest[:, 2] < 117 if part == 'body' else rest[:, 2] > 115)
        if len(ids):
            sections.append((ob, rest[ids], ids))
    bind, first, index = np.unique(np.concatenate([s[1] for s in sections]), axis=0,
                                   return_index=True, return_inverse=True)
    return sections, bind, first, index.ravel()


def export():
    assert Path(bpy.data.filepath).name == 'Nell-Night-Listening.blend'
    assert SCENE.render.fps / SCENE.render.fps_base == 24
    arms = cast()
    fabric = {2: 'Jacquard', 3: 'Wine silk'}
    parts = [sample('body', mesh(), {**fabric, 4: 'Cotton lawn', 6: 'Kid leather',
                                     7: 'Patinated brass', 8: 'Moonstone'})]
    parts += [sample('arm' + s, arms[s], fabric) for s in 'LR']
    keep = {ob.name for group, *_ in parts for ob, _, _ in group}
    for ob in SCENE.objects:
        if ob.type in ('MESH', 'CURVE', 'CURVES') and ob.name not in keep:
            ob.hide_viewport = True
    n = [len(p[1]) for p in parts]
    print('Fitted sites', n, flush=True)
    assert n == [10904, 7663, 7663]
    raw = bytearray(struct.pack('<4s5I', b'OF01', 97, 192, *n))
    for _, bind, _, _ in parts:
        raw.extend(bind.astype('<f4').tobytes())
    worst = 0.
    for frame in range(97, 289):
        SCENE.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        for group, bind, first, index in parts:
            xyz = []
            for ob, _, ids in group:
                obj = ob.evaluated_get(graph)
                assert len(obj.data.vertices) == len(ob.data.vertices)
                m = 100. * STAGE @ np.asarray(obj.matrix_world)[:3]
                v = values(obj.data.vertices, 'co', 3)[ids]
                xyz.append(v @ m[:, :3].T + m[:, 3])
            xyz = np.concatenate(xyz)
            delta = np.rint((xyz[first] - bind) * 1000)
            assert np.isfinite(delta).all() and abs(delta).max() < 32767
            err = np.linalg.norm(xyz - (bind + .001 * delta)[index], axis=1).max()
            assert err < .005, (frame, err)
            worst = max(worst, err)
            raw.extend(delta.astype('<i2').tobytes())
        if frame % 48 == 0:
            print('Listening', frame, flush=True)
    path = BASE / 'OrraMetal' / 'Game' / 'Characters' / 'Garments' / 'ListeningCloth.orra'
    data = struct.pack('<I', len(raw)) + zlib.compress(raw, 6)
    if '--check' in sys.argv:
        assert path.read_bytes() == data
    else:
        path.with_suffix('.part').write_bytes(data)
        path.with_suffix('.part').replace(path)
    print(path, len(data), 'peak welded error mm', worst * 10, flush=True)


if __name__ == '__main__':
    export()
