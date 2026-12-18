"""Blender -b Art/Nell-Night-Listening.blend -P Art/export_glove_binding.py

Run after export_yard_hands.py. Match its saved float positions exactly,
without changing the hand mesh, its materials, or the Blender scene.
"""
from pathlib import Path
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_hands import ART, Hand, NAMES, cast, fetch, unit


def driver(name):
    # Draw, Gather and the thumb saddle share Blender's closure driver.
    if name == 'Cup':
        return 25
    if name == 'Thumb saddle':
        return 5
    prefix, label = name.split(' · ')
    digit = NAMES.index(label.split()[0])
    if prefix == 'Skin glide':
        return (15 if 'Middle.' in label else 20) + digit
    return {'Press': 0, 'Gather': 5, 'Draw': 5, 'Extensor': 10}[prefix] + digit


def bone(label):
    # The metacarpals in Blender are non-deforming parents. Their motion
    # is already in the resulting base, middle and tip FK matrices.
    if label.startswith(('hand.', 'forearm.')):
        return 0
    ray, joint = label[:-2].split()
    return 4*NAMES.index(ray) + {'Base': 1, 'Middle': 2, 'Tip': 3}[joint]


def bind(hand, name):
    obj = hand.obj(name)
    p, normals, _, faces, _ = hand.geometry(name)
    n = len(p)
    groups = [bone(g.name) for g in obj.vertex_groups]
    weights = np.zeros((n, 3), dtype='<u2')
    weights[:, 2] = 65535
    for i, vertex in enumerate(obj.data.vertices):
        active = [(groups[g.group], g.weight) for g in vertex.groups if g.weight > 0]
        assert len(active) in (1, 2) and abs(sum(w for _, w in active)-1.) < .00001
        if name == 'Fitted palm':
            wrist = sum(g.weight for g in vertex.groups
                        if obj.vertex_groups[g.group].name.startswith('hand.'))
            weights[i, 2] = round(wrist*65535)
        else:
            first, second = active[0], active[-1]
            weights[i, 0] = first[0] | (second[0] << 8)
            weights[i, 1] = round(second[1]*65535) if len(active) == 2 else 0

    a, b, c = faces.T
    deltas = []
    keys = obj.data.shape_keys
    driven = {fc.data_path for fc in keys.animation_data.drivers}
    for key in keys.key_blocks:
        if key.path_from_id('value') not in driven:
            continue
        raw = fetch(key.data, 'co', 3) - fetch(key.relative_key.data, 'co', 3)
        delta = (raw * 100.) @ hand.rotation
        # Recompute the deformed surface normal. Encode the corresponding
        # rest-space rotation, so the tangent frame follows the same fold.
        q = p + delta
        area = np.cross(q[c]-q[a], q[b]-q[a])
        moved = np.zeros_like(q)
        for ids in (a, b, c):
            np.add.at(moved, ids, area)
        moved = unit(moved)
        axis = np.cross(normals, moved)
        angle = np.arctan2(np.linalg.norm(axis, axis=1), (normals*moved).sum(1))
        spin = unit(axis)*angle[:, None]
        use = (np.abs(delta).max(1) > .0001) | (angle > .001)
        ids = np.flatnonzero(use)
        data = np.rint(np.c_[delta[use]*65536., spin[use]*8192.])
        assert np.isfinite(data).all() and np.max(np.abs(data), initial=0) < 32768
        deltas.append(np.column_stack([ids, np.full(len(ids), driver(key.name)), data]))
    data = np.concatenate(deltas).astype(np.int32)
    data = data[data[:, 0].argsort(kind='stable')]
    counts = np.bincount(data[:, 0], minlength=n)
    print(hand.side, name, 'driver keys', len(deltas), 'sparse responses', len(data),
          'max per vertex', counts.max())
    return p, np.c_[weights, counts].astype('<u2'), data[:, 1:].astype('<i2')


def export():
    source = cast()
    primary = (ART/'nell_hands.orra').read_bytes()
    mesh = zlib.decompress(primary[4:])
    assert mesh[:4] == b'NH01'
    offset = 4
    packets = []
    for side in 'LR':
        hand = Hand(side, source[side])
        parts = [bind(hand, obj) for obj in ('Skin', 'Leather fingers', 'Fitted palm')]
        p, weights, keys = (np.concatenate(group) for group in zip(*parts))
        _, n, f = struct.unpack_from('<III', mesh, offset)
        offset += 12
        saved = np.frombuffer(mesh, '<f4', n*3, offset).reshape(n, 3)
        offset += n*21 + f*14
        assert n == len(p) and np.max(abs(p-saved)) < .00005
        assert len(np.unique(saved, axis=0)) == n, 'ambiguous position in hand mesh'
        assert weights[:, 3].sum() == len(keys)
        packets.append(struct.pack('<II', n, len(keys)) + saved.tobytes() +
                       weights.tobytes() + keys.tobytes())
    assert offset == len(mesh)
    raw = b'NG01' + b''.join(packets)
    out = struct.pack('<I', len(raw)) + zlib.compress(raw, 6)
    (ART/'nell_glove_binding.orra').write_bytes(out)
    print('Glove binding', len(out), 'bytes')


if __name__ == '__main__':
    export()
