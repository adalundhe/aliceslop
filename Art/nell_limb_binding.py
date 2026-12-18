"""Attach the study's limb compartments to the Night armature."""
import numpy as np


# Belly carrier and two blend lengths along the actual loft, in mm. These
# are skinning choices, independent of the mechanical tendon slack lengths.
_ROUTES = {
    'GluteMax': ('pelvis', 0, 153), 'GluteMed': ('pelvis', 0, 116),
    'GluteMin': ('pelvis', 0, 92), 'Iliopsoas': ('pelvis', 101, 91),
    'Adductor': ('thigh', 130, 0), 'Vastus': ('thigh', 0, 109),
    'Hamstring': ('thigh', 117, 116), 'RectusFemoris': ('thigh', 160, 108),
    'Sartorius': ('thigh', 202, 107), 'TFL': ('thigh', 198, 103),
    'Brevis': ('thigh', 72, 0), 'Gracilis': ('thigh', 124, 85),
    'Fibularis': ('shin', 0, 125), 'TibPosterior': ('shin', 0, 96),
    'Calf': ('shin', 97, 124), 'Tibialis': ('shin', 0, 107),
    'Biceps': ('upper_arm', 90, 85), 'Triceps': ('upper_arm', 90, 68),
    'Deltoid': ('upper_arm', 119, 0), 'Coracobrachialis': ('upper_arm', 91, 0),
    'Brachialis': ('upper_arm', 0, 74), 'Forearm': ('forearm', 65, 54),
}


def weights(group, label, suffix, ends, centres):
    """Return a partition of unity on rings of one muscle compartment."""
    main, lead, tail = _ROUTES[group]
    main = main if main == 'pelvis' else main+suffix
    start, stop = ends
    # Heads in the same force group can start or end on different bones.
    if ((group == 'Hamstring' and label == 'biceps short head') or
            (group == 'Calf' and label == 'soleus') or
            (group == 'Triceps' and label in ('medial head', 'lateral head'))):
        start = main
    if group == 'Deltoid' and label in ('acromial', 'spinal'):
        start = 'scapula'+suffix
    if group == 'Forearm':
        if label in ('deep thumb and index extensors', 'flexor digitorum profundus',
                     'flexor pollicis longus', 'pronator quadratus'):
            start = main
        if label in ('anconeus', 'supinator', 'pronator teres', 'pronator quadratus',
                     'brachioradialis'):
            stop = main
        if label == 'brachioradialis':
            lead = 117
        if label == 'extensor carpi radialis':
            lead = 91
    # Preserve the whole transverse section. A world-height mask would
    # weight the bent left forearm and raised right heel incorrectly.
    arc = np.r_[0., np.cumsum(np.linalg.norm(np.diff(centres, axis=0), axis=1))]
    if not np.isfinite(arc).all() or arc[-1] < 1.:
        raise ValueError('Invalid muscle centreline '+group+suffix+' '+label)

    def attachment(distance, extent):
        length = min(extent, arc[-1]*.92)
        t = np.clip((distance/length-.04)/.96, 0., 1.)
        return 1.-t*t*(3.-2.*t)

    out = {main: np.ones_like(arc)}
    if start != main:
        out[start] = attachment(arc, lead)
        out[main] -= out[start]
    if stop != main:
        out[stop] = attachment(arc[-1]-arc, tail)
        out[main] -= out[stop]
    if group == 'Iliopsoas':
        # Carry the deep slip down the two lumbar links to the pelvis.
        t = 3.*(1.-out[start])
        for i, bone in enumerate((start, 'lumbar.04', 'lumbar')):
            out[bone] = np.maximum(0., 1.-np.abs(t-i))
        out[main] = np.clip(t-2., 0., 1.)-out[stop]
    w = np.stack(list(out.values()))
    if (np.min(w) < 0. or not np.allclose(w.sum(axis=0), 1.) or
            out[start][0] != 1. or out[stop][-1] != 1. or not np.any(out[main] == 1.)):
        raise ValueError('Invalid attachment weights '+group+suffix+' '+label)
    return out


def bind(rig, origin, basis, chain, objects, sites, mat):
    import bpy
    import nell_myology as myo
    from mathutils import Matrix

    for obj, targets, rest in objects:
        group, suffix = obj.name.split('.')[0], obj.name[-2:]
        if group not in _ROUTES:
            continue
        labels = [g.name for g in obj.vertex_groups]
        if not labels or len(obj.data.vertices) != len(labels)*(myo.N+1)*myo.M:
            raise ValueError('Unexpected compartment topology '+obj.name)
        # The gauge retains the original two attachments and stretch.
        # The mesh inherits rig translation once, then bends with the armature.
        local = rig.matrix_world.inverted() @ obj.matrix_world
        gauge = bpy.data.objects.new('Gauge · '+obj.name, None)
        sites.objects.link(gauge)
        gauge.empty_display_size = .002
        gauge.rotation_mode = 'QUATERNION'
        gauge.rotation_quaternion = obj.rotation_quaternion
        gauge.constraints.new('COPY_LOCATION').target = targets[0]
        stretch = gauge.constraints.new('STRETCH_TO')
        stretch.target = targets[1]
        stretch.rest_length = rest*.001
        stretch.volume, stretch.keep_axis = 'VOLUME_XZX', 'SWING_Y'
        obj['gauge_name'] = gauge.name
        for con in list(obj.constraints):
            obj.constraints.remove(con)
        obj.parent = rig
        obj.matrix_parent_inverse = Matrix.Identity(4)
        obj.matrix_basis = local
        xyz = np.empty(len(obj.data.vertices)*3, dtype=np.float32)
        obj.data.vertices.foreach_get('co', xyz)
        rings = xyz.reshape(len(labels), myo.N+1, myo.M, 3).mean(axis=2)
        centres = (rings @ np.array(local.to_3x3()).T)*1000.
        ends = tuple(t.parent_bone for t in targets)
        groups = {}
        for index, label in enumerate(labels):
            for bone, samples in weights(group, label, suffix, ends, centres[index]).items():
                if bone not in rig.data.bones or not rig.data.bones[bone].use_deform:
                    raise ValueError(f'{obj.name} requires deform bone {bone}')
                if bone not in groups:
                    groups[bone] = obj.vertex_groups.new(name=bone)
                for ring, weight in enumerate(samples):
                    if weight > 0.:
                        j = (index*(myo.N+1)+ring)*myo.M
                        groups[bone].add(list(range(j, j+myo.M)), float(weight), 'REPLACE')
        if not set(ends).issubset(groups):
            raise ValueError('Unbound endpoint '+obj.name)
        modifier = obj.modifiers.new('Limb attachments', 'ARMATURE')
        modifier.object = rig
        modifier.use_deform_preserve_volume = True
        obj['distributed'] = True
