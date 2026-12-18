"""Blender -b Art/Nell-Night-Listening.blend --threads 2 --python-exit-code 1 -P Art/check_yard_jaw.py

Measure Blender's fully evaluated surfaces independently of the Yard data.
Reconstruct the expected full-weight pose using the shipped NP01, NC01,
NC02, stage and cervical tables. The .blend file is never saved.
"""
from pathlib import Path
import json
import re
import struct
import sys
import zlib

import bpy
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_admission_fit import coordinates
from nell_cervical import BASIS
from nell_tissue import SILL, ROOF

GAME = ART.parent / 'AliceSlop'
SCENE = bpy.context.scene
FACE = SCENE.objects['Nell | Face controls']
MESHES = [SCENE.objects['head · '+n] for n in ('Complexion', 'Vermilion')]
COUNTS = (95735, 68793)
FRAMES = (97, 140, 155, 180, 199)
IDS = ({25185: 'chin_front', 25755: 'chin_floor', 46042: 'jaw_minus_y', 10433: 'jaw_plus_y',
        59922: 'lower_cheek_minus_y', 24586: 'lower_cheek_plus_y'},
       {68626: 'corner_minus_y', 68718: 'corner_plus_y', 6072: 'lower_center', 28695: 'upper_center'})
MIRROR = np.diag([1., -1., 1.])
STAGE = MIRROR @ np.array(BASIS.to_matrix()).T
PIVOT = np.array([0., 0., 151.8])


def unpack(name, magic):
    data = (GAME / 'Content' / 'Orra' / ('nell_'+name+'.orra')).read_bytes()
    raw = zlib.decompress(data[4:])
    assert raw[:4] == magic and len(raw) == struct.unpack_from('<I', data)[0]
    return raw


def performance():
    raw = unpack('performance', b'NP01')
    first, count, sections = struct.unpack_from('<3i', raw, 4)
    assert (first, count, sections) == (97, 192, 5)
    p = 16
    for size in COUNTS:
        n, moving, fixed = struct.unpack_from('<3i', raw, p)
        assert n == size == moving + fixed
        p += 12
        order = np.frombuffer(raw, '<i4', n, p)
        source = np.argsort(order)
        assert np.array_equal(order[source], np.arange(n))
        rest = np.frombuffer(raw, '<f4', n*3, p+4*n).reshape(n, 3)
        p += 16*n
        hold = np.frombuffer(raw, '<i2', fixed*3, p).reshape(fixed, 3)
        p += 6*fixed
        keys = np.frombuffer(raw, '<i2', count*moving*3, p).reshape(count, moving, 3)
        p += 6*count*moving
        yield {f: (rest + .0005*np.vstack((keys[f-first], hold)))[source] for f in FRAMES}


def table(name):
    src = (GAME / 'Source' / 'AliceSlop' / ('OrraListening'+name+'.inl')).read_text()
    rows = [row for row in src.splitlines() if 'FQuat(' in row]
    assert len(rows) == 192
    out = {}
    for frame in FRAMES:
        def numbers(kind):
            return np.array([np.fromstring(s, sep=',') for s in
                             re.findall(kind+r'\(([^)]+)\)', rows[frame-97])])
        out[frame] = numbers('FQuat'), numbers('FVector')
    return out


def rotate(q, xyz):
    v = q[..., :3]
    return xyz + 2*np.cross(v, np.cross(v, xyz)+q[..., 3:]*xyz)


def neck_warp(points, weights, offset, spin, shift):
    # Each translation follows the net frame by that bone's relative
    # quaternion. This is a dual quaternion blend, evaluated in cm.
    assert spin.shape == (7, 4) and np.all(spin[:, 3] > 0)
    real = weights @ np.vstack((spin, [0., 0., 0., 1.]))
    dual = weights[:, :7] @ np.column_stack((shift*spin[:, 3:]+np.cross(shift, spin[:, :3]),
                                            -np.sum(shift*spin[:, :3], axis=1)))
    norm = np.linalg.norm(real, axis=1, keepdims=True)
    q, d = real/norm, dual/norm
    return (rotate(q, points+offset) + q[:, 3:]*d[:, :3] - d[:, 3:]*q[:, :3]
            + np.cross(q[:, :3], d[:, :3]))


def regions():
    # Stable membership from the unanimated sculpt in mm, before the
    # 32 mm Yard head drop. Regions overlap at their anatomical borders.
    x, y, z = coordinates(MESHES[0], FACE)[1].T
    w = abs(y)
    front = (x >= 0) & (z >= 1460) & (z <= 1555)
    skin = {'entire_skin': np.ones(len(x), bool), 'lower_face': front,
            'jawline': front & (z <= 1505+.4*w),
            'chin': front & (x >= 40) & (w <= 24) & (z <= 1514),
            'lower_cheeks': front & (x >= 10) & (w >= 18) & (z >= 1490)}
    x, y, z = coordinates(MESHES[1], FACE)[1].T
    sill, roof = (1520+np.interp(abs(y), np.arange(len(c)), c) for c in (SILL, ROOF))
    lips = {'entire_vermilion': np.ones(len(x), bool),
            'lip_seam': (z >= sill-1.5) & (z <= roof+1.5)}
    return skin, lips


def blender_points():
    graph = bpy.context.evaluated_depsgraph_get()
    body = SCENE.objects['Nell · Performance'].evaluated_get(graph)
    head = body.pose.bones['head']
    skull = (body.matrix_world @ head.matrix @ head.bone.matrix_local.inverted()
             @ body.matrix_world.inverted() @ FACE.evaluated_get(graph).matrix_world)
    for obj, count in zip(MESHES, COUNTS):
        ob = obj.evaluated_get(graph)
        assert len(ob.data.vertices) == count
        local = np.empty((count, 3), 'f')
        ob.data.vertices.foreach_get('co', local.ravel())
        world = np.asarray(ob.matrix_world)
        world_points = local @ world[:3, :3].T + world[:3, 3]
        to_skull = np.linalg.inv(np.array(skull))
        relative = world_points @ to_skull[:3, :3].T + to_skull[:3, 3]
        yield relative @ MIRROR*100.+PIVOT, world_points @ STAGE.T*100.


def summary(mm, ids):
    d = mm[ids]
    return dict(rms=round(float(np.sqrt(np.mean(d*d))), 7), p99=round(float(np.percentile(d, 99)), 7),
                peak=round(float(d.max()), 7), peak_id=int(ids[d.argmax()]))


def mm(a, b):
    return 10.*np.linalg.norm(a-b, axis=1)


def export():
    assert Path(bpy.data.filepath).name == 'Nell-Night-Listening.blend'
    tracks = tuple(performance())
    stage, cervical = table('Stage'), table('Cervical')
    n = COUNTS[0]
    neck = unpack('neck', b'NC01')
    assert struct.unpack_from('<3i', neck, 4) == (n, 8, 512)
    weights = np.frombuffer(neck, '<u2', n*8, 16+12*n).reshape(n, 8)/512.
    assert np.all(weights.sum(axis=1) == 1.)
    restore = unpack('cervical', b'NC02')
    assert struct.unpack_from('<i', restore, 4)[0] == n
    offset = np.frombuffer(restore, '<f4', n*3, 8).reshape(n, 3)
    pairs = np.empty(COUNTS[1], 'i')
    MESHES[1].data.attributes['Shared lip edge'].data.foreach_get('value', pairs)
    edge = np.flatnonzero(pairs >= 0)
    assert len(edge) > 1000 and np.max(pairs) < n
    areas = regions()
    areas[0]['flexible_lower_face'] = areas[0]['lower_face'] & (weights[:, 7] < 1.)
    areas[1]['shared_edge'] = pairs >= 0
    report = dict(source=Path(bpy.data.filepath).name, pivot_cm=PIVOT.tolist(),
                  frame_space='Actor cm relative to root. Local cm relative to posed skull plus pivot.',
                  labels=dict(zip(COUNTS, IDS)), frames={})
    first = {}
    for frame in FRAMES:
        SCENE.frame_set(frame)
        actual = tuple(blender_points())
        q, p = stage[frame]
        expected = [neck_warp(tracks[0][frame], weights, offset, *cervical[frame]), tracks[1][frame]]
        metrics, landmarks = {}, {}
        for i, count in enumerate(COUNTS):
            local, actor = actual[i]
            first.setdefault(i, local)
            fit = expected[i]
            posed = rotate(q[0], fit-PIVOT)+p[0]
            arrays = dict(local_cm=local, actor_cm=actor, expected_local_cm=fit, expected_actor_cm=posed)
            landmarks[count] = {v: {key: a[v].round(7).tolist() for key, a in arrays.items()} for v in IDS[i]}
            error, delta = mm(actor, posed), mm(local, first[i])
            for label, mask in areas[i].items():
                ids = np.flatnonzero(mask)
                peak = summary(error, ids)
                metrics[label] = dict(rows=len(ids), error_mm=peak, motion_from_97_mm=summary(delta, ids),
                                      worst_actor_cm=actor[peak['peak_id']].round(7).tolist())
        b = summary(mm(actual[1][0][edge], actual[0][0][pairs[edge]]), np.arange(len(edge)))
        e = summary(mm(expected[1][edge], expected[0][pairs[edge]]), np.arange(len(edge)))
        for match in (b, e):
            match['peak_id'] = int(edge[match['peak_id']])
            match['skin_id'] = int(pairs[match['peak_id']])
        report['frames'][frame] = dict(landmarks=landmarks, regions=metrics,
                                       boundary_gap_mm=dict(blender=b, expected=e))
        print(frame, {k: m['error_mm']['peak'] for k, m in metrics.items()}, 'edge', b['peak'], e['peak'], flush=True)
        # Reject a stale pose table or a slipped lip boundary before
        # replacing the checked-in reference with a mismatched take.
        assert metrics['entire_skin']['error_mm']['peak'] < .2
        assert metrics['entire_vermilion']['error_mm']['peak'] < .015
        assert b['peak'] < .002 and e['peak'] < .01
    path = ART / 'Anatomy' / 'NellJaw.json'
    path.write_text(json.dumps(report, indent=2, allow_nan=False)+'\n')


if __name__ == '__main__':
    export()
