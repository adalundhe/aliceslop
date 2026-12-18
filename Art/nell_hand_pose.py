"""Native finger articulation for a copy of the re-lofted Nell rig.

Run install(scene) once after nell_hands.apply(scene). Neutral leaves the
original grasp in place. All channels and skin weights work without Python.
"""
from math import radians
from pathlib import Path
import sys

import bpy
from mathutils import Vector
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nell_hands import ROWS, SIDES, points, ramp, unit
from nell_load import fibres
from nell_controls import BODY
from nell_girdle import linear_map
from nell_spine import var
from humanoid_hand import load

FINGERS = 'Nell · Fingers'
DIGITS = ('Thumb', 'Index', 'Middle', 'Ring', 'Little')
JOINTS = ('Base', 'Middle', 'Tip')
SPAN = ROWS*SIDES
STRIDE = SPAN + 19*17


def landmarks(scene, side):
    skin = scene.objects['arm'+side+' · Skin']
    glove = scene.objects['arm'+side+' · Kid leather']
    if len(skin.data.vertices) != 5*STRIDE or 'Tailored finger openings' not in glove.data.shape_keys.key_blocks:
        raise ValueError('Apply the hand lofts before adding finger controls')
    rings = points(skin).reshape(5, STRIDE, 3)[:, :SPAN].reshape(5, ROWS, SIDES, 3)
    centre = rings.mean(axis=2)
    dorsal = unit(rings[:, :, 0]-rings[:, :, SIDES//2])
    v = points(glove)
    parts = sorted(fibres(glove, v), key=min)
    starts = [j for j, ids in enumerate(parts) if len(np.unique(v[ids], axis=0)) == 150]
    assert len(starts) == 5
    fitted = np.empty_like(v, dtype='f')
    glove.data.shape_keys.key_blocks['Tailored finger openings'].data.foreach_get('co', fitted.ravel())
    for i, digit in enumerate(DIGITS):
        # Match the PIP, DIP and single thumb IP creases on the skin.
        knots = [0, 53, ROWS-1] if i == 0 else [0, 36, 64, ROWS-1]
        names = ('Base', 'Tip') if i == 0 else JOINTS
        ids = np.concatenate(parts[starts[i]:starts[i]+10])
        axis = unit(centre[i, knots[1]]-centre[i, 0])
        across = np.cross(axis, dorsal[i, 0])
        # The middle finger swings toward the index. Others open away
        # from the middle. Resolve handedness in the actual grasp.
        outward = centre[i, 0]-centre[2, 0] if i != 2 else centre[1, 0]-centre[2, 0]
        spread = -1. if across.dot(outward) > 0. else 1.
        yield (digit, side, centre[i], dorsal[i], knots, names, spread,
               skin, glove, ids, 1000.*fitted[ids], i)


def bones(data, collection, digit, side, centre, dorsal, knots, names, *_):
    parent = data.edit_bones['hand.'+side]
    for j, joint in enumerate(names):
        bone = data.edit_bones.new(digit+' '+joint+'.'+side)
        bone.head = Vector(centre[knots[j]]*.001)
        bone.tail = Vector(centre[knots[j+1]]*.001)
        bone.parent = parent
        bone.use_connect = j > 0
        bone.align_roll(Vector(dorsal[knots[j]]))
        bone.head_radius = bone.tail_radius = .002
        collection.assign(bone)
        parent = bone


def weights(obj, ids, at, side, names, knots):
    # Partition of unity through each joint. Feather across the glove
    # mouth and preserve a fully rigid nail bed past the last knuckle.
    values = [ramp(-7., 10., at)]
    for k in knots[1:-1]:
        half = 9 if k < 50 else 6
        values.append(ramp(k-half, k+half, at))
    curves = -np.diff(np.vstack([np.ones(len(at)), *values, np.zeros(len(at))]), axis=0)
    for label, curve in zip(['hand.'+side]+names, curves):
        group = obj.vertex_groups.get(label) or obj.vertex_groups.new(name=label)
        if label == 'hand.'+side:
            group.remove(ids.tolist())
        for w in np.unique(curve):
            if w > 0:
                group.add(ids[curve == w].tolist(), float(w), 'REPLACE')


def cuff_rows(points, centre):
    """Continuous coordinate on the proximal centreline for seams and trim."""
    a = centre[:60]
    axis = centre[1:61]-a
    offset = points[:, None, :]-a
    t = (offset*axis).sum(2)/(axis*axis).sum(1)
    t = np.clip(t, np.r_[-24., np.zeros(59)], 1.)
    error = offset-axis*t[:, :, None]
    j = np.argmin((error*error).sum(2), axis=1)
    return j+t[np.arange(len(j)), j]


def drive(bone, controls, name, axis, positive, negative, description):
    controls[name] = 0.
    controls.id_properties_ui(name).update(min=-1., max=1., default=0., description=description)
    curve = bone.driver_add('rotation_euler', axis)
    linear_map(curve)
    d = curve.driver
    d.type = 'SCRIPTED'
    var(d, 'amount', controls, name)
    d.expression = 'amount*(%.8g if amount>0 else %.8g)' % (radians(positive), radians(negative))
    assert d.is_simple_expression


def bind(body, controls, digit, side, centre, dorsal, knots, names, spread,
         skin, glove, cuff, fitted, i):
    labels = [digit+' '+k+'.'+side for k in names]
    rows = np.r_[np.repeat(np.arange(ROWS), SIDES), np.full(STRIDE-SPAN, ROWS-1)]
    weights(skin, np.arange(STRIDE)+i*STRIDE, rows, side, labels, knots)
    weights(glove, cuff, cuff_rows(fitted, centre), side, labels, knots)
    # Extra travel is smaller on the side already gripping. Each bone
    # points along Y and its dorsal side is +Z, so -X bends toward palm.
    model = load()
    key = 'left' if side == 'L' else 'right'
    limits = dict(zip(JOINTS, zip(model['positive_'+key], model['negative_'+key])))
    for j, label in enumerate(labels):
        pb = body.pose.bones[label]
        pb.rotation_mode = 'XYZ'
        flex, release = limits[names[j]]
        drive(pb, controls, label, 0, -flex, -release,
              'Curl toward the palm. Negative straightens the joint.')
        if j == 0:
            arc = (19, 10, 6, 8, 13)[i] * spread
            drive(pb, controls, digit+' Spread.'+side, 2, arc, arc,
                  'Open the fan. The middle finger moves toward the index.')


def install(scene):
    objects = scene.objects
    if FINGERS in objects:
        if len(objects[FINGERS].keys()) != 38:
            raise ValueError('Found an incomplete hand controller')
        return objects[FINGERS]
    body = objects[BODY]
    specs = [spec for side in 'LR' for spec in landmarks(scene, side)]
    view = bpy.context.view_layer
    if bpy.context.mode != 'OBJECT':
        raise ValueError('Install finger controls in Object mode')
    old = view.objects.active
    hidden = body.hide_get()
    selected = list(bpy.context.selected_objects)
    before = {b.name: np.array(b.matrix_local) for b in body.data.bones}
    group = body.data.collections.new('Fingers')
    try:
        bpy.ops.object.select_all(action='DESELECT')
        body.hide_set(False)
        body.select_set(True)
        view.objects.active = body
        bpy.ops.object.mode_set(mode='EDIT')
        for spec in specs:
            bones(body.data, group, *spec)
    finally:
        if bpy.context.mode == 'EDIT_ARMATURE':
            bpy.ops.object.mode_set(mode='OBJECT')
        body.select_set(False)
        body.hide_set(hidden)
        for obj in selected:
            obj.select_set(True)
        view.objects.active = old
    assert max(abs(np.array(body.data.bones[k].matrix_local)-m).max()
               for k, m in before.items()) < 1.e-5
    controls = bpy.data.objects.new(FINGERS, None)
    scene.collection.objects.link(controls)
    controls.empty_display_size = .015
    controls.hide_render = True
    for spec in specs:
        bind(body, controls, *spec)
    controls.update_tag()
    body.update_tag()
    view.update()
    return controls


def check(scene):
    """Exercise a fresh or already installed live rig in memory. Never save."""
    graph = bpy.context.evaluated_depsgraph_get()

    def sample(label):
        v = scene.objects[label].evaluated_get(graph).data.vertices
        xyz = np.empty((len(v), 3), 'f')
        v.foreach_get('co', xyz.ravel())
        return xyz.astype(float)*1000.

    arms = ['arm'+side+' · '+mat for side in 'LR' for mat in ('Skin', 'Kid leather')]
    baseline = {name: sample(name) for name in arms+['head · Complexion', 'sword · Patinated brass']}
    controls = install(scene)
    assert len(controls.keys()) == 38 and all(x == 0. for x in controls.values())
    assert install(scene) == controls
    neutral = max(np.linalg.norm(sample(k)-p, axis=1).max() for k, p in baseline.items())
    assert neutral < .001
    for k in arms:
        v = scene.objects[k].data.vertices
        # The mask which hides the original cut is independent of bone weights.
        deform={g.index for g in scene.objects[k].vertex_groups
                if g.name in scene.objects[BODY].data.bones}
        assert max(abs(sum(g.weight for g in p.groups if g.group in deform)-1.) for p in v) < 1.e-6
    peak = other = 0.
    try:
        for key in controls.keys():
            label, side = key.split('.')
            i = DIGITS.index(label.split()[0])
            k = 'arm'+side+' · Skin'
            controls[key] = .65
            controls.update_tag()
            bpy.context.view_layer.update()
            x = baseline[k].reshape(5, STRIDE, 3)
            y = sample(k).reshape(5, STRIDE, 3)
            movement = np.linalg.norm(y-x, axis=2).max(axis=1)
            assert movement[i] > .3, key
            other = max(other, np.delete(movement, i).max())
            # Distances to two opposing plate corners stay constant.
            for anchor in (SPAN, STRIDE-1):
                a = np.linalg.norm(x[i, SPAN:]-x[i, anchor], axis=1)
                b = np.linalg.norm(y[i, SPAN:]-y[i, anchor], axis=1)
                peak = max(peak, np.max(np.abs(a-b)))
            controls[key] = 0.
    finally:
        for key in controls.keys():
            controls[key] = 0.
        controls.update_tag()
        bpy.context.view_layer.update()
    assert max(peak, other) < .001
    curves = scene.objects[BODY].animation_data.drivers
    assert all(f.driver.is_valid and f.driver.is_simple_expression for f in curves
               if any(v.targets[0].id == controls for v in f.driver.variables))
    print('All 38 finger controls passed. Neutral, other fingers, nail error in mm',
          np.round([neutral, other, peak], 6))


if __name__ == '__main__' and '--check' in sys.argv:
    check(bpy.context.scene)
