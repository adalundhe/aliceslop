"""Bind passive neck tissue after changing Nell's resting posture.

Keep the material masks and neighbour indices of the existing face and lips.
The attached-skin node group uses four local chords and rest triangle area.
Only the cervical region needs new directions and compliance. Re-sample
positions and areas for both meshes before either surface solver runs.
"""
import bpy
import numpy as np
from mathutils.kdtree import KDTree

from nell_admission_fit import coordinates, ramp
from nell_membrane import BIND, MOBILITY, NEIGHBORS, THICK
from nell_strain import REFERENCE


def _neck(ob, face, ref, normals):
    mesh = ob.data
    p, sculpt, _ = coordinates(ob, face)
    x, y, z = sculpt.T
    # Coordinates follow the original cut. Fade to the covered base, then
    # into the skull behind the ear and the underside of the jaw in front.
    base = ramp(1401., 1426., p[:, 2]*1000.)
    occiput = 1.-ramp(1490., 1525., z)
    mandible = 1.-ramp(1., 32., x)*ramp(1467., 1495., z)
    lateral = 1.-ramp(42., 58., np.abs(y))
    mask = base*occiput*mandible*lateral*(1.-ramp(25., 33., x))

    # Surface tangents in frame-one object space. Lateral follows a contour
    # around the throat, vertical stays on the curved skin as the nape slopes.
    up = np.array(ob.matrix_world.inverted().to_3x3())[:, 2]
    up /= np.linalg.norm(up)
    across = np.cross(up, normals)
    length = np.linalg.norm(across, axis=1)
    across /= np.maximum(length[:, None], 1.e-8)
    vertical = np.cross(normals, across)
    mask *= ramp(.28, .69, length)
    active = np.flatnonzero(mask > .0001)
    if not len(active):
        raise ValueError('No cervical vertices on the fitted head')

    def read(name, dtype):
        a = np.empty(len(p), dtype)
        mesh.attributes[name].data.foreach_get('value', a)
        return a

    # Coordinates in mm only for the geometric query. Retain native metres
    # for the actual reference and thickness fields consumed by Blender.
    mm = ref.astype(float)*1000.
    tree = KDTree(len(active))
    for i in active:
        tree.insert(mm[i], int(i))
    tree.balance()

    # The mesh is more open behind the jaw than on the front. Exclude
    # coincident shading splits, reversed normals and transverse chords.
    span = 3.72 + .64*(1.-ramp(-60., 0., x[active]))
    for name, axis in zip(NEIGHBORS, (across, -across, vertical, -vertical)):
        indices = read(name, 'i')
        targets = mm[active] + span[:, None]*axis[active]
        for i, target, step in zip(active, targets, span):
            indices[i] = i
            _, j, distance = tree.find(target)
            if distance > .72*step or normals[i] @ normals[j] < .78:
                continue
            chord = mm[j]-mm[i]
            size = np.linalg.norm(chord)
            if .45*step < size < 1.55*step and chord @ axis[i] > .74*size:
                indices[i] = j
        mesh.attributes[name].data.foreach_set('value', indices)

    # Allow more tangential slip at the sides than over the midline.
    # Gradually vary the mobile depth so colour/relief and volume can
    # respond to a compression without imposing a particular crease line.
    side = ramp(9., 32., abs(y))
    mobility = read(MOBILITY, 'f')
    thickness = read(THICK, 'f')
    mobility[active] = (mask*(.37+.15*side))[active]
    thickness[active] = (.00142+.00036*side[active])
    mesh.attributes[MOBILITY].data.foreach_set('value', mobility)
    mesh.attributes[THICK].data.foreach_set('value', thickness)
    print('Cervical tissue vertices', len(active), flush=True)


def install(scene):
    """Call after the final armature, shape keys and animation have been set."""
    skin, lips = (scene.objects['head · '+name] for name in ('Complexion', 'Vermilion'))
    face = scene.objects['Nell | Face controls']
    surfaces = (skin, lips)
    expected = ('Nell · Tissue mechanics', 'Nell · Surface response')
    if any(tuple(m.name for m in ob.modifiers[-2:]) != expected for ob in surfaces):
        raise ValueError('Expected both Quiet surface modifiers after the rig')
    saved = [(m, m.show_viewport) for ob in surfaces for m in ob.modifiers[-2:]]
    try:
        for modifier, _ in saved:
            modifier.show_viewport = False
        scene.frame_set(1)
        bpy.context.view_layer.update()
        graph = bpy.context.evaluated_depsgraph_get()
        samples = []
        for ob in surfaces:
            mesh = ob.evaluated_get(graph).data
            if (len(mesh.vertices), len(mesh.polygons)) != (len(ob.data.vertices), len(ob.data.polygons)):
                raise ValueError('Pre-solve topology changed on '+ob.name)
            points = np.empty((len(mesh.vertices), 3), 'f')
            areas = np.empty(len(mesh.polygons), 'f')
            mesh.vertices.foreach_get('co', points.ravel())
            mesh.polygons.foreach_get('area', areas)
            if ob == skin:
                normals = np.empty_like(points)
                mesh.vertices.foreach_get('normal', normals.ravel())
            samples.append((ob, points, areas))

        # Finish both dependency-graph reads before any data writes.
        for ob, points, areas in samples:
            if ob == skin:
                _neck(ob, face, points, normals)
            ob.data.attributes[BIND].data.foreach_set('vector', points.ravel())
            ob.data.attributes[REFERENCE].data.foreach_set('value', areas)
            ob.data.update()
    finally:
        for modifier, visible in saved:
            modifier.show_viewport = visible
        bpy.context.view_layer.update()
