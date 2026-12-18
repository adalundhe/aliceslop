"""Bake Night Listening's evaluated facial performance onto the yard bind.

Blender -b Art/Nell-Night-Listening.blend --python-exit-code 1 -P Art/export_yard_performance.py
Append -- --neutral to export the unposed, fitted face as nell_neutral.orra.
Append -- --output PATH to stage a packet outside the runtime content.

Run after export_yard_groom.py. The original .blend is not saved. NP01 stores
the frame range and five sections in a zlib stream prefixed by its raw size.
Section order within each array is animated indices followed by static ones.
All deltas are signed 16-bit XYZ offsets from the fitted rest in 5 micron units.
"""
from pathlib import Path
import struct
import sys
import time
import zlib
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_groom import AXES, FACE, ROOT, SCENE, head, values

FRAMES = range(97, 289)
STEP = .0005  # cm
PIVOT = np.array([0., 0., 155. - 3.2])  # original face origin, then yard head drop
SCULPT = {'Lip seam', 'Mandible contour', 'End lip seam', 'Vermilion profile',
          'Sclera · temporal clearance', 'Recess original brow mark',
          'Crown and temples', 'Rounded hairline', 'Nape · Tie tension'}


def groom_fits():
    data = (ROOT / 'nell_groom.orra').read_bytes()
    raw = zlib.decompress(data[4:])
    assert len(raw) == struct.unpack_from('<I', data)[0] and raw[:4] in (b'NG01', b'NG02', b'NG03')
    offset = 8
    fits = {}
    for _ in range(struct.unpack_from('<I', raw, 4)[0]):
        n, corners = struct.unpack_from('<II', raw, offset)
        rest = np.frombuffer(raw, '<f4', 3*n, offset+8).reshape(n, 3)
        delta = np.frombuffer(raw, '<i2', 3*n, offset+8+12*n).reshape(n, 3)
        fits[n, corners] = (rest, delta)
        offset += 8 + 30*n
    return fits


class PosedNeck:
    """Evaluate tissue after cervical articulation, then undo just the bones."""
    def __init__(self, skin):
        from export_yard_cervical import NAMES
        obj = skin.obj
        assert skin.body.show_viewport and skin.body.use_deform_preserve_volume
        assert obj.modifiers.find(skin.body.name) < obj.modifiers.find('Nell · Tissue mechanics')
        groups = {obj.vertex_groups[name].index: j for j, name in enumerate(NAMES)}
        weights = np.zeros((skin.size, len(groups)))
        for v in obj.data.vertices:
            for g in v.groups:
                if g.group in groups:
                    weights[v.index, groups[g.group]] = g.weight
        assert np.all(weights.sum(1) == 1.) and np.all(weights*512 == np.rint(weights*512))
        self.flex = weights[:, -1] < 1.
        self.weights = weights[self.flex]
        # Share shape keys, weights and the original armature. The normal
        # unposed path still supplies every head-only row, including seams.
        self.posed = obj.copy()
        SCENE.collection.objects.link(self.posed)

    def restore(self, pose, graph, body):
        from export_yard_cervical import matrices, warp
        obj = self.posed.evaluated_get(graph)
        spin, shift, to_skull = matrices(obj, body.evaluated_get(graph))
        verts = values(obj.data.vertices, 'co', 3)[self.flex]
        final = verts @ to_skull[:3, :3].T + to_skull[:3, 3]
        # Quaternion conjugation on both halves of the unit dual quaternion
        # commutes with weighted summation and normalization. Invert the
        # seven rigid transforms, then blend with the same NC01 weights.
        inverse = spin * [-1., -1., -1., 1.]
        v = inverse[:, :3]
        offset = -shift - 2.*np.cross(v, np.cross(v, shift) + inverse[:, 3:]*shift)
        local = warp(final, self.weights, inverse, offset)
        assert np.max(np.abs(warp(local, self.weights, spin, shift) - final)) < 1.e-6
        pose[self.flex] = local


class Section:
    def __init__(self, name, cast, tags, mask, fits, neutral=False):
        self.name = name
        self.obj = SCENE.objects['head · ' + name]
        self.body = self.obj.modifiers['Nell · volume preservation']
        assert self.body.type == 'ARMATURE' and self.body.object.name == 'Nell · Performance'
        mesh = self.obj.data
        loops = values(mesh.loops, 'vertex_index', dtype='i')
        _, first = np.unique(loops, return_index=True)
        self.size = len(mesh.vertices)
        assert self.size == len(first) and np.all(np.diff(first) > 0)
        corners = cast[mask, :3]
        rest = corners[first].copy()
        assert np.array_equal(rest[loops], corners), name
        motion = tags[mask][first] >> 8
        assert np.array_equal(motion[loops], tags[mask] >> 8)
        if name in ('Complexion', 'Skin', 'Chestnut'):
            bind, delta = fits[self.size, len(loops)]
            assert np.array_equal(rest, bind), name
            rest += delta * .0001

        # Never replace locks. The free rows in Chestnut are brow and lash fibres.
        self.index = (np.flatnonzero(motion == 0) if name == 'Chestnut'
                      else np.arange(self.size)).astype('<i4')
        self.bind = rest[self.index]
        self.frames = np.empty((1 if neutral else len(FRAMES), len(self.index), 3), dtype='<i2')
        self.neck_offset = None
        self.optical = None
        if neutral:
            # Basis was sculpted on a posed UE sample. Keep changes relative
            # to that sample. Otherwise old gaze, eyelid and lip motion get
            # added a second time when the gameplay rig acts on the face.
            base = self.positions(mesh.shape_keys.key_blocks[0].data, self.obj.matrix_world)
            self.neck_offset = base - corners[first][self.index]
            if name == 'Skin':
                # The dental arch was refitted directly in Basis, not via a key.
                self.neck_offset[motion[self.index] == 1] = 0.
            if name == 'Cornea':
                # The fitted scleral correction was authored after OpticalBind.
                # Return it to unrotated space before gameplay aims each eye.
                a = -.08210141644
                self.optical = np.array([[np.cos(a), -np.sin(a), 0.],
                                         [np.sin(a), np.cos(a), 0.], [0., 0., 1.]])
                side = np.where(self.bind[:, 1] > 0, -1., 1.)
                pivot = np.c_[side*0+6.15764, -side*3.04519, 158.121+.015*side-3.2]
                assert np.max(np.abs(base-pivot-(self.bind-pivot)@self.optical.T)) < .0001
        elif name == 'Complexion':
            # The previous listening pose is already baked into the throat
            # in the source Basis. Remove only that bind displacement on
            # the cervical chain, retaining the moving soft tissue.
            base = self.positions(mesh.shape_keys.key_blocks[0].data, self.obj.matrix_world)
            head_group = self.obj.vertex_groups['head'].index
            rigid = np.fromiter((next((g.weight for g in v.groups if g.group == head_group), 0.)
                                 for v in mesh.vertices), float, self.size)
            self.neck_offset = (base - corners[first]) * (1. - rigid[:, None])

    def positions(self, verts, transform):
        assert len(verts) == self.size, self.name
        frame = np.asarray(FACE.matrix_world.inverted() @ transform)
        points = values(verts, 'co', 3)[self.index]
        return (points @ frame[:3, :3].T + frame[:3, 3])*AXES + PIVOT

    def sample(self, i, graph, neck=None):
        evaluated = self.obj.evaluated_get(graph)
        pose = self.positions(evaluated.data.vertices, evaluated.matrix_world)
        if neck is not None and self.name == 'Complexion':
            neck.restore(pose, graph, self.body.object)
        if self.neck_offset is not None:
            pose -= self.neck_offset
        displacement = pose - self.bind
        if self.optical is not None:
            displacement = displacement @ self.optical
        delta = np.rint(displacement / STEP)
        assert np.isfinite(delta).all() and np.max(np.abs(delta)) <= 32767, self.name
        self.frames[i] = delta

    def write(self, emit):
        # A static row must reproduce every source sample within one tick.
        # Keep even zero rows so the game can crossfade a procedural face
        # to the captured expression without leaving any old controls on.
        lo = self.frames.min(axis=0).astype('i')
        hi = self.frames.max(axis=0).astype('i')
        dynamic = np.any(hi - lo > 2, axis=1)
        active, fixed = np.flatnonzero(dynamic), np.flatnonzero(~dynamic)
        order = np.concatenate([active, fixed])
        emit(struct.pack('<iii', self.size, len(active), len(fixed)))
        emit(self.index[order].tobytes())
        emit(self.bind[order].astype('<f4').tobytes())
        emit(((hi[fixed] + lo[fixed]) // 2).astype('<i2').tobytes())
        for frame in self.frames:
            emit(frame[active].tobytes())
        print(self.name, self.size, len(active), 'dynamic,', len(fixed), 'static,',
              'max component excursion mm', (hi-lo).max()*STEP*10, flush=True)


def export(neutral=False, target=None):
    start = time.monotonic()
    points, tags, _ = head()
    kind = tags & 255
    masks = {'Complexion': kind == 11, 'Vermilion': kind == 13,
             'Chestnut': (kind == 14) | ((kind == 10) & (tags != 266)),
             'Skin': kind == 5, 'Cornea': kind == 12}
    fits = groom_fits()
    tracks = [Section(name, points, tags, mask, fits, neutral) for name, mask in masks.items()]
    del fits, points, tags
    original = SCENE.frame_current
    modifiers = [section.body for section in tracks]
    keys = []
    if neutral:
        for section in tracks:
            modifiers.append(section.obj.modifiers['Expression offsets'])
            keys.extend(k for k in section.obj.data.shape_keys.key_blocks[1:]
                        if k.name not in SCULPT)
    enabled = [m.show_viewport for m in modifiers]
    muted = [k.mute for k in keys]
    neck = None if neutral else PosedNeck(tracks[0])
    try:
        # Factor out the body on the original rig. Only the deformable
        # throat needs the second, fully posed tissue evaluation above.
        for modifier in modifiers:
            modifier.show_viewport = False
        for key in keys:
            key.mute = True
        # Include a gaze change and blink to catch leaking animation drivers.
        for i, frame in enumerate((97, 153, 272, 288) if neutral else FRAMES):
            SCENE.frame_set(frame)
            graph = bpy.context.evaluated_depsgraph_get()
            for section in tracks:
                if neutral and i:
                    previous = section.frames[0].copy()
                    section.sample(0, graph)
                    assert np.array_equal(previous, section.frames[0]), section.name
                else:
                    section.sample(i, graph, neck)
            if i == 0 or (i+1) % 24 == 0:
                print('Evaluated frame', frame, 'in', round(time.monotonic()-start, 1), 's', flush=True)
    finally:
        if neck is not None:
            bpy.data.objects.remove(neck.posed, do_unlink=True)
        for modifier, state in zip(modifiers, enabled):
            modifier.show_viewport = state
        for key, state in zip(keys, muted):
            key.mute = state
        SCENE.frame_set(original)

    compressor = zlib.compressobj(4)
    output = bytearray(4)
    size = 0

    def emit(block):
        nonlocal size
        size += len(block)
        output.extend(compressor.compress(block))

    span = range(1) if neutral else FRAMES
    emit(struct.pack('<4siii', b'NP01', span.start, len(span), len(tracks)))
    for section in tracks:
        section.write(emit)
    output.extend(compressor.flush())
    struct.pack_into('<I', output, 0, size)
    name = 'nell_neutral.orra' if neutral else 'nell_performance.orra'
    path = target or ROOT / name
    path.write_bytes(output)
    print(path, len(output), 'compressed bytes,', size, 'decoded bytes')


if __name__ == '__main__':
    path = Path(sys.argv[sys.argv.index('--output') + 1]) if '--output' in sys.argv else None
    export('--neutral' in sys.argv, path)
