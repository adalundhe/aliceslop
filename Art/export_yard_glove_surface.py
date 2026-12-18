"""Export posed hand surfaces in the local wrist basis of the yard rig.

Blender -b Art/Nell-Night-Glove.blend --python-exit-code 1 -P Art/export_yard_glove_surface.py

NP01 sections in order: L, R XYZ offsets, L, R absolute unit normals.
A row index is an NG01 binding index, including for split copies in the yard.
Every record carries the exact NG01 bind position. Signed XYZ use 0.0005 per
unit (cm for offsets). Frame 0 is the unposed correction, 1..168 the 24 Hz
source. Normal rows carry absolute directions at every sample including 0.
"""
from pathlib import Path
import struct
import sys
import time
import zlib
import bpy
from mathutils import Quaternion
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_hands import ART, SCENE, BODY, Hand, fetch, cast, unit

PARTS = ('Skin', 'Leather fingers', 'Fitted palm')
COUNT = 168
STEP = .0005


def read_binds():
    data = (ART/'nell_glove_binding.orra').read_bytes()
    raw = zlib.decompress(data[4:])
    assert raw[:4] == b'NG01' and len(raw) == struct.unpack_from('<I', data)[0]
    offset = 4
    for side in 'LR':
        n, k = struct.unpack_from('<II', raw, offset)
        bind = np.frombuffer(raw, '<f4', 3*n, offset+8).reshape(n, 3)
        wrist = np.frombuffer(raw, '<u2', 4*n, offset+8+12*n).reshape(n, 4)[:, 2]
        yield side, bind, wrist
        offset += 8 + 20*n + 14*k
    assert offset == len(raw)


class Channel:
    def __init__(self, rest, name):
        self.rest = rest
        self.name = name
        self.samples = np.empty((COUNT+1, len(rest), 3), dtype='<i2')

    def sample(self, frame, values):
        q = np.rint(values/STEP)
        assert np.isfinite(q).all() and np.max(np.abs(q)) <= 32767
        self.samples[frame] = q

    def write(self, emit):
        low = self.samples.min(0).astype('i')
        high = self.samples.max(0).astype('i')
        moving = np.any(high-low > 2, axis=1)
        dynamic = np.flatnonzero(moving)
        fixed = np.flatnonzero(~moving)
        order = np.concatenate([dynamic, fixed]).astype('<i4')
        emit(struct.pack('<iii', len(order), len(dynamic), len(fixed)))
        emit(order.tobytes())
        emit(self.rest[order].tobytes())
        emit(((low[fixed] + high[fixed])//2).astype('<i2').tobytes())
        for frame in self.samples:
            emit(frame[dynamic].tobytes())
        print(self.name, len(dynamic), 'moving', len(fixed), 'static', flush=True)


def dual_quaternion(bone):
    transform = bone.matrix @ bone.bone.matrix_local.inverted()
    assert abs(transform.to_3x3().determinant()-1.) < .0001
    real = transform.to_quaternion()
    dual = Quaternion((0., *transform.translation)) @ real
    return np.array([tuple(real), tuple(dual)])


def unpose_palm(rig, side, weights):
    # Blender's preserve-volume skin uses a dual quaternion for each
    # forearm/wrist mixture. Invert that same transform on the cuff to
    # avoid baking a wrist bend under the game's own wrist controls.
    fore = dual_quaternion(rig.pose.bones['forearm.' + side])
    hand = dual_quaternion(rig.pose.bones['hand.' + side])
    if fore[0] @ hand[0] < 0:
        hand = -hand
    blend = fore[None] + weights[:, None, None]*(hand-fore)[None]
    blend /= np.linalg.norm(blend[:, 0], axis=1)[:, None, None]
    matrices = np.empty((len(weights), 3, 3))
    translations = np.empty((len(weights), 3))
    for i, (real, dual) in enumerate(blend):
        q = Quaternion(real)
        matrices[i] = np.asarray(q.to_matrix()).T
        translations[i] = tuple(Quaternion(dual) @ q.conjugated())[1:]
    return matrices, translations


def crease_pattern(mesh):
    # Follow nell_digit_folds.shader. The fine shoulders are already
    # represented in the native interphalangeal keys. Carry just the
    # existing NH01 core with the current compression, never stack it.
    def attribute(name):
        return fetch(mesh.attributes[name].data, 'vector', 3)
    def lines(distance, depth, radii):
        d = attribute(distance)/radii
        return np.sum(attribute(depth)/(1.+d*d), axis=1)
    return (lines('Knuckle arcs', 'Knuckle depth', [.20, .226, .184]) +
            lines('Fold branches', 'Branch depth', [.13, .155, .147]))


class Surface:
    def __init__(self, hand, rest, wrist):
        self.hand = hand
        self.rest = rest
        self.objects = [hand.obj(label) for label in PARTS]
        self.position = Channel(rest, hand.side+' position')
        self.direction = Channel(rest, hand.side+' normals')
        self.counts = [len(o.data.vertices) for o in self.objects]
        assert self.counts == [20215, 49890, 19360] and sum(self.counts) == len(rest)
        self.pattern = crease_pattern(self.objects[0].data)
        # The evaluated geometry node measures signed local area change.
        # Keep its original point order and the same sample as NP01.
        self.compression = np.empty((COUNT+1, self.counts[0]), dtype='<i2')
        self.weights, self.inverse = np.unique(wrist[-self.counts[-1]:], return_inverse=True)
        self.weights = self.weights.astype(float) / 65535.
        self.inverse = self.inverse.ravel()
        assert np.all(wrist[:-self.counts[-1]] == 65535)
        assert self.objects[1].modifiers['Leather roll at the knuckles'].show_viewport
        assert self.objects[0].modifiers['Nell · Finger surface response'].show_viewport
        assert self.objects[2].modifiers['Hand and cuff'].use_deform_preserve_volume
        for obj in self.objects:
            assert obj.modifiers[0].type == 'ARMATURE' and obj.modifiers[0].object == BODY
            assert np.allclose(obj.matrix_world, BODY.matrix_world, atol=1.e-6)
        reference = np.concatenate([hand.geometry(part)[0] for part in PARTS])
        assert np.max(np.abs(reference-rest)) < .00005

    def sample(self, frame, rig, graph):
        if frame:
            wrist = rig.pose.bones['hand.' + self.hand.side]
            tx = np.array(wrist.bone.matrix_local @ wrist.matrix.inverted())
        points, normals = [], []
        for part, obj, n in zip(PARTS, self.objects, self.counts):
            evaluated = obj.evaluated_get(graph)
            mesh = evaluated.data
            assert len(mesh.vertices) == n and mesh.normals_domain == 'POINT'
            # Evaluated sleeve normals include the nearest-point transfer
            # from the actual posed palm. Triangle normals lose this effect.
            if part == 'Leather fingers':
                assert mesh.has_custom_normals and 'custom_normal' in mesh.attributes
            p = fetch(mesh.vertices, 'co', 3).astype(float)
            v = fetch(mesh.vertex_normals, 'vector', 3).astype(float)
            if frame and part == 'Fitted palm':
                matrices, offsets = unpose_palm(rig, self.hand.side, self.weights)
                p = np.einsum('nij,nj->ni', matrices[self.inverse], p-offsets[self.inverse])
                v = np.einsum('nij,nj->ni', matrices[self.inverse], v)
                if frame in (1, 26, 72, 131, COUNT):
                    # Validate against the pre-wrist shape stack independently.
                    keys = obj.data.shape_keys.key_blocks
                    base = fetch(keys[0].data, 'co', 3).astype(float)
                    for key in keys[1:]:
                        base += key.value*(fetch(key.data, 'co', 3) -
                                           fetch(key.relative_key.data, 'co', 3))
                    drift = np.linalg.norm(p-base, axis=1).max()*1000
                    assert drift < .005, (frame, self.hand.side, drift)
            elif frame:
                p = p @ tx[:3, :3].T + tx[:3, 3]
                v = v @ tx[:3, :3].T
            p = self.hand.to_game(p)
            v = unit(v @ self.hand.rotation)
            if part == 'Skin':
                strain = fetch(mesh.attributes['Nell local compression'].data, 'value')
                assert np.max(abs(strain)) < 1.00001
                self.compression[frame] = np.rint(strain*32767)
                p -= v * (.0138 * .73 * self.pattern * (1. + .48*strain))[:, None]
            points.append(p)
            normals.append(v)
        p, v = np.concatenate(points), np.concatenate(normals)
        assert np.min(np.linalg.norm(v, axis=1)) > .999
        self.position.sample(frame, p - self.rest)
        self.direction.sample(frame, v)


def neutral(tracks):
    # Disable only armatures and animated shape keys. Retain the source
    # sculpt, leather transfer and strain modifiers even at frame zero.
    armatures, keys = [], []
    for track in tracks:
        for obj in track.objects:
            armatures.append(obj.modifiers[0])
            shapes = obj.data.shape_keys
            driven = {fc.data_path for fc in shapes.animation_data.drivers}
            keys.extend(k for k in shapes.key_blocks[1:] if k.path_from_id('value') in driven)
    enabled = [m.show_viewport for m in armatures]
    muted = [k.mute for k in keys]
    try:
        for modifier in armatures:
            modifier.show_viewport = False
        for key in keys:
            key.mute = True
        bpy.context.view_layer.update()
        graph = bpy.context.evaluated_depsgraph_get()
        for track in tracks:
            track.sample(0, None, graph)
    finally:
        for m, flag in zip(armatures, enabled):
            m.show_viewport = flag
        for key, flag in zip(keys, muted):
            key.mute = flag
        bpy.context.view_layer.update()


def export():
    assert Path(bpy.data.filepath).name == 'Nell-Night-Glove.blend'
    assert (SCENE.frame_start, SCENE.frame_end, SCENE.render.fps/SCENE.render.fps_base) == (1, COUNT, 24.)
    start = time.monotonic()
    source = cast()
    tracks = [Surface(Hand(side, source[side]), rest, wrist) for side, rest, wrist in read_binds()]
    initial = SCENE.frame_current
    try:
        neutral(tracks)
        for frame in range(1, COUNT+1):
            SCENE.frame_set(frame)
            graph = bpy.context.evaluated_depsgraph_get()
            body = BODY.evaluated_get(graph)
            for track in tracks:
                track.sample(frame, body, graph)
            if frame == 1 or frame % 24 == 0:
                print('Evaluated frame', frame, 'in', round(time.monotonic()-start, 1), 's', flush=True)
    finally:
        SCENE.frame_set(initial)
    packed = bytearray(4)
    length = 0
    compressor = zlib.compressobj(4)
    def emit(data):
        nonlocal length
        length += len(data)
        packed.extend(compressor.compress(data))
    emit(struct.pack('<4siii', b'NP01', 0, COUNT+1, 4))
    for channel in ('position', 'direction'):
        for track in tracks:
            getattr(track, channel).write(emit)
    packed.extend(compressor.flush())
    struct.pack_into('<I', packed, 0, length)
    assert [t.hand.side for t in tracks] == ['L', 'R']
    loads = np.stack([t.compression for t in tracks])
    assert np.isfinite(loads).all() and all(np.ptp(t.astype(float)) > 1000 for t in loads)
    (ART/'nell_glove_compression.orra').write_bytes(
        struct.pack('<4siii', b'NK01', *loads.shape) + loads.tobytes())
    (ART/'nell_glove_surface.orra').write_bytes(packed)
    print('Glove surfaces', len(packed), 'compressed', length, 'raw bytes')


if __name__ == '__main__':
    export()
