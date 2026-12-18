"""Export in this order, without modifying either .blend file.

Blender -b Art/Nell-Night-Listening.blend --threads 2 --python-exit-code 1 -P Art/export_yard_cervical.py
Blender -b Art/Nell-Night-Turn.blend --threads 2 --python-exit-code 1 -P Art/export_yard_cervical.py

The face performance (NP01) subtracts a weighted displacement from Basis.
NC02 restores it in original Complexion vertex order, before skinning.
NC01 supplies the weights in neck, cervical.06 to .01, head order.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_performance import AXES, FACE, PIVOT, ROOT, SCENE, STEP, Section, groom_fits, head
from export_yard_groom import values
from nell_cervical import SEGMENTS

CPP = ROOT.parents[1] / 'Source' / 'AliceSlop'
NAMES = SEGMENTS[:-1] + ['head']
OFFSET = ROOT / 'nell_cervical.orra'
CONVERT = np.diag([*AXES, 1.])
CONVERT[:3, 3] = PIVOT


def decode(path, magic):
    packed = path.read_bytes()
    raw = zlib.decompress(packed[4:])
    assert len(raw) == struct.unpack_from('<I', packed)[0] and raw[:4] == magic
    return raw


def binding(skin, turning):
    n = skin.size
    assert n == 95735 and np.array_equal(skin.index, np.arange(n))
    data = decode(ROOT / 'nell_neck.orra', b'NC01')
    assert struct.unpack_from('<3i', data, 4) == (n, 8, 512)
    assert np.array_equal(skin.bind, np.frombuffer(data, '<f4', n*3, 16).reshape(n, 3))
    w = np.frombuffer(data, '<u2', n*8, 16+12*n).reshape(n, 8)/512.
    assert np.all(w.sum(1) == 1.)
    offset = skin.neck_offset.astype('<f4')
    raw = struct.pack('<4si', b'NC02', n) + offset.tobytes()
    if not turning:
        OFFSET.write_bytes(struct.pack('<I', len(raw)) + zlib.compress(raw, 6))
    stored = decode(OFFSET, b'NC02')
    assert struct.unpack_from('<i', stored, 4)[0] == n
    restore = np.frombuffer(stored, '<f4', n*3, 8).reshape(n, 3)
    assert np.max(abs(restore-offset)) < .0001
    print('NC02 peak restored cm', np.linalg.norm(restore, axis=1).max(), flush=True)
    return w, restore


def performance():
    # Decode the actual quantized NP01, including its moving/static permutation.
    raw = decode(ROOT / 'nell_performance.orra', b'NP01')
    start, count, sections, n, active, fixed = struct.unpack_from('<6i', raw, 4)
    assert (start, count, sections, n) == (97, 192, 5, 95735) and active+fixed == n
    order = np.frombuffer(raw, '<i4', n, 28)
    rest = np.frombuffer(raw, '<f4', n*3, 28+4*n).reshape(n, 3)
    flat = np.frombuffer(raw, '<i2', fixed*3, 28+16*n).reshape(fixed, 3)
    moving = np.frombuffer(raw, '<i2', count*active*3, 28+16*n+6*fixed).reshape(count, active, 3)
    reverse = np.argsort(order)
    return lambda f: (rest + np.vstack((moving[f-start], flat))*STEP)[reverse]


def matrices(obj, body):
    # Object-local rest -> bone deformation -> object-local posed. The stage
    # camera never participates. Remove the posed head before changing units.
    mesh = np.asarray(obj.matrix_world)
    face = np.asarray(FACE.matrix_world)
    base = np.linalg.inv(mesh) @ np.asarray(body.matrix_world)
    bind = CONVERT @ np.linalg.inv(face) @ mesh
    pose = [body.pose.bones[name] for name in NAMES]
    deform = base @ np.array([np.asarray(b.matrix) @ np.linalg.inv(np.asarray(b.bone.matrix_local))
                              for b in pose]) @ np.linalg.inv(base)
    to_skull = bind @ np.linalg.inv(deform[-1])
    maps = to_skull @ deform[:-1] @ np.linalg.inv(bind)
    # Project small single-precision basis errors onto SO(3).
    u, s, v = np.linalg.svd(maps[:, :3, :3])
    rot = u @ v
    assert np.max(abs(s-1)) < .00003 and np.all(np.linalg.det(rot) > .99999)
    # All seven motions stay in the hemisphere of the rigid head.
    w = .5*np.sqrt(1.+np.trace(rot, axis1=1, axis2=2))
    assert w.min() > .7
    xyz = (rot[:, [2, 0, 1], [1, 2, 0]]-rot[:, [1, 2, 0], [2, 0, 1]])/(4*w[:, None])
    spin = np.column_stack((xyz, w)).round(11)
    shift = maps[:, :3, 3].round(8)
    return spin, shift, to_skull


def warp(points, weights, spin, shift):
    # Dual quaternion blend using the exact coefficients written to C++.
    real = weights[:, :7] @ spin
    real[:, 3] += weights[:, 7]
    dual = weights[:, :7] @ np.column_stack((shift*spin[:, 3:] + np.cross(shift, spin[:, :3]),
                                             -np.sum(shift*spin[:, :3], axis=1)))
    r, w = real[:, :3], real[:, 3:]
    d, t = dual[:, :3], dual[:, 3:]
    rotate = 2.*np.cross(r, np.cross(r, points)+w*points)
    translate = w*d-t*r+np.cross(r, d)
    return points + (rotate+translate)/np.sum(real*real, axis=1, keepdims=True)


def evaluate(skin, to_skull, spin, shift, w, restore, sample):
    # Compare with the real, modifier-evaluated skin on the posed figure,
    # including every vertex with nonzero cervical weight.
    obj = skin.obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    active = w[:, 7] < 1.
    points = values(obj.data.vertices, 'co', 3)[active]
    actual = points @ to_skull[:3, :3].T + to_skull[:3, 3]
    def residual(offset):
        fit = warp((sample+offset)[active], w[active], spin, shift)
        errors = 10.*np.linalg.norm(fit-actual, axis=1)
        return np.array([np.sqrt(np.mean(errors**2)), np.max(errors)])
    return len(points), residual(restore), residual(0.)


def export():
    name = Path(bpy.data.filepath).stem
    assert name in ('Nell-Night-Listening', 'Nell-Night-Turn')
    turning = name.endswith('Turn')
    label = 'Turn' if turning else 'Listening'
    frames = range(129, 237) if turning else range(97, 289)
    tests = {129, 145, 157, 176, 192, 207, 226, 236} if turning else {97, 120, 149, 166, 192, 205, 242, 288}
    points, tags, _ = head()
    skin = Section('Complexion', points, tags, (tags & 255) == 11, groom_fits())
    assert skin.body.show_viewport and skin.body.use_deform_preserve_volume
    w, restore = binding(skin, turning)
    sample = performance()
    rows, report = [], []
    for frame in frames:
        SCENE.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        spin, shift, to_skull = matrices(skin.obj.evaluated_get(graph), skin.body.object.evaluated_get(graph))
        rotations = ','.join('FQuat(%.11f,%.11f,%.11f,%.11f)' % tuple(v) for v in spin)
        offsets = ','.join('FVector(%.8f,%.8f,%.8f)' % tuple(v) for v in shift)
        rows.append('    {{'+rotations+'},{'+offsets+'}},')
        if frame in tests:
            n, err, old = evaluate(skin, to_skull, spin, shift, w, restore, sample(frame))
            line = '// f%d   %.6f / %.6f   %.6f / %.6f' % (frame, *err, *old)
            print(label, n, line, flush=True)
            # Turn reuses the Listening NP01 shape samples, so its live
            # soft tissue differs slightly even with matching bone poses.
            limit_mm = (.25, 1.) if turning else (.025, .2)
            assert np.all(err < limit_mm), line
            report.append(line)
    prefix = ['// Generated by Art/export_yard_cervical.py. Offsets in skull space, cm.',
              '// NP01 against %d posed neck vertices, RMS / max mm with NC02 then without.' % n]
    data = prefix + report + ['inline const FFrame '+label+'[] = {'] + rows + ['};', '']
    (CPP/('Orra'+label+'Cervical.inl')).write_text('\n'.join(data))


if __name__ == '__main__':
    export()
