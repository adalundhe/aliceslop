"""Aim the two bound pupils through a common world point in Blender.

For a movable gaze target, key the location returned by install_live(face, body).
Alternatively, use solver = install(face, body) before keying a baked shot.
After updating the body pose, key the four values from solver.aim(target).
Targets use Blender world metres. No camera transform enters the calculation.
"""
from math import asin, atan2, cos, hypot, sin

from mathutils import Matrix, Vector
import numpy as np


# Dark pupil centroids in the packed NellComplexion atlas, measured from
# the top left. They differ from both the iris UV origins and globe poles.
PUPILS = {'.L': (901.894, 375.427), '.R': (373.201, 375.410)}
PAN, TILT, CONVERGE, DIFFERENCE = .45, .32, .08, .02


def pupil_positions(face):
    """Interpolate the pupil samples in the bind mesh, in face rig space."""
    cornea = face.users_scene[0].objects['head · Cornea']
    mesh = cornea.data
    uv = np.empty((len(mesh.loops), 2), 'f')
    mesh.uv_layers['Rest'].data.foreach_get('uv', uv.ravel())
    uv = (uv * (1., -1.) + (0., 1.)) * 1254
    indices = np.empty(len(mesh.loops), 'i')
    mesh.loops.foreach_get('vertex_index', indices)
    pos = np.empty((len(mesh.vertices), 3), 'f')
    mesh.vertices.foreach_get('co', pos.ravel())
    transform = np.array(face.matrix_world.inverted() @ cornea.matrix_world)
    xyz = pos @ transform[:3, :3].T + transform[:3, 3]
    for suffix, centre in PUPILS.items():
        # The same UV projection runs through the back of each eye.
        keep = (np.linalg.norm(uv-centre, axis=1) < 3.) & (xyz[indices, 0] > .070)
        _, ids = np.unique(indices[keep], return_index=True)
        samples = np.c_[uv[keep][ids]-centre, np.ones(len(ids))]
        point, _, rank, _ = np.linalg.lstsq(samples, xyz[indices[keep][ids]], rcond=None)
        if rank != 3:
            raise ValueError(f'Cannot locate the pupil of Globe{suffix} on the bind mesh')
        yield suffix, Vector(point[2])


class Fixation:
    def __init__(self, face, body):
        self.face, self.body = face, body
        self.eyes = {}
        for suffix, point in pupil_positions(face):
            pivot = face.data.bones['Globe'+suffix].head_local.copy()
            axis = (point-pivot).normalized()
            self.eyes[suffix] = pivot, axis, atan2(axis.y, axis.x), atan2(axis.z, axis.x)

    def aim(self, target_world_tuple_metres):
        head = self.body.pose.bones['head']
        body = self.body.matrix_world
        cranial = (body @ head.matrix @ head.bone.matrix_local.inverted()
                   @ body.inverted() @ self.face.matrix_world)
        point = cranial.inverted() @ Vector(target_world_tuple_metres)
        stereo = {}
        for suffix, (pivot, axis, zero_pan, zero_tilt) in self.eyes.items():
            direction = (point-pivot).normalized()
            if direction.x <= 0:
                raise ValueError('Eye targets must be in front of the face')
            # Globe bones rotate Y then Z. Solve for Y first because Z
            # cannot affect vertical aim. Retain asymmetric bind offsets.
            elevation = asin(direction.z / hypot(axis.x, axis.z))
            ry = zero_tilt-elevation
            horizontal = axis.x*cos(ry) + axis.z*sin(ry)
            rz = atan2(direction.y, direction.x) - atan2(axis.y, horizontal)
            stereo[suffix] = rz+zero_pan, elevation
        left, up_l = stereo['.L']
        right, up_r = stereo['.R']
        return {'Look across': (left+right)/(2*PAN),
                'Look up': (up_l+up_r)/(2*TILT),
                'Near focus': (right-left)/(2*CONVERGE),
                'Focus tilt': (up_l-up_r)/(2*DIFFERENCE)}


def install(face, body):
    """Adapt the existing gaze drivers in this shot, preserving lid controls."""
    solver = Fixation(face, body)
    # F-curves clamp to custom property hard limits on playback. Leave
    # headroom for the eye lead during a turn before the head catches up.
    for name in ('Look across', 'Look up'):
        face.id_properties_ui(name).update(min=-1.65, max=1.65, soft_min=-1., soft_max=1.)
    face['Focus tilt'] = 0.
    face.id_properties_ui('Focus tilt').update(
        min=-1., max=1., description='Vertical difference when both eyes fix on a nearby point.')
    drivers = face.animation_data.drivers
    for suffix, (_, _, zero_pan, zero_tilt) in solver.eyes.items():
        sign = 1 if suffix == '.L' else -1
        path = face.pose.bones['Globe'+suffix].path_from_id('rotation_euler')
        pan = drivers.find(path, index=2).driver
        tilt = drivers.find(path, index=1).driver
        if 'diff' not in tilt.variables:
            var = tilt.variables.new()
            var.name = 'diff'
            var.type = 'SINGLE_PROP'
            var.targets[0].id = face
            var.targets[0].data_path = '["Focus tilt"]'
        pan.expression = f'{-zero_pan}+{PAN}*h-({sign*CONVERGE})*n'
        # Retain a slight downward rotation only behind the closing lid.
        tilt.expression = f'{zero_tilt}-{TILT}*v-({sign*DIFFERENCE})*diff+.035*b*b*b'
    return solver


def install_live(face, body):
    """Return a movable world-space target. Key location instead of eye angles.

    The saved file needs only Blender's standard constraints and simple drivers.
    The two sets of helpers measure the same world point from the posed pivots.
    No dependency goes back from the face, or the camera, into the head pose.
    """
    import bpy

    solver = install(face, body)
    collection = face.users_collection[0]

    def empty(name, control=False):
        ob = bpy.data.objects.new('Nell · '+name, None)
        collection.objects.link(ob)
        ob.empty_display_type = 'SPHERE' if control else 'PLAIN_AXES'
        ob.empty_display_size = .055 if control else .001
        ob.hide_select = not control
        ob.hide_render = True
        if not control:
            ob.hide_set(True)
        return ob

    target = empty('Gaze target', True)
    target.show_in_front = True
    target.show_name = True
    target.lock_scale = target.lock_rotation = (True,)*3
    target.location = (1.02, 1.40, 1.537)
    target['Usage'] = 'Move this sphere in front of Nell. Key its location to change her focus.'
    angles = empty('Eye angles')
    bone = body.data.bones['head']
    # Bone parenting places a child's origin at the bone tail. Undo this
    # before expressing each eye pivot in the original face basis.
    offset = (Matrix.Translation((0, -bone.length, 0)) @ bone.matrix_local.inverted()
              @ body.matrix_world.inverted() @ face.matrix_world)
    for suffix, (pivot, axis, zero_pan, _) in solver.eyes.items():
        origin = empty('Orbit'+suffix)
        origin.parent, origin.parent_type, origin.parent_bone = body, 'BONE', bone.name
        origin.matrix_basis = offset @ Matrix.Translation(pivot)
        probe = empty('Sightline'+suffix)
        probe.parent = origin
        copy = probe.constraints.new('COPY_LOCATION')
        copy.target = target
        copy.owner_space = copy.target_space = 'WORLD'
        # Equivalent to aim(). In the Y rotation the Y component stays
        # constant. The remaining X component follows from unit length.
        z2 = 'z*z/max(1e-10,x*x+y*y+z*z)'
        xz = axis.x**2+axis.z**2
        expressions = {
            'Azimuth': f'atan2(y,max(x,1e-5))-atan2({axis.y},sqrt(max(1e-8,{xz}-{z2})))+({zero_pan})',
            'Elevation': f'asin(max(-1,min(1,z/sqrt(max(1e-10,(x*x+y*y+z*z)*{xz})))))',
        }
        for measure, expression in expressions.items():
            angles[measure+suffix] = 0.
            driver = angles.driver_add(f'["{measure+suffix}"]').driver
            driver.type = 'SCRIPTED'
            for letter in 'xyz':
                var = driver.variables.new()
                var.name, var.type = letter, 'TRANSFORMS'
                v = var.targets[0]
                v.id = probe
                v.transform_type = 'LOC_'+letter.upper()
                v.transform_space = 'LOCAL_SPACE'
            driver.expression = expression

    # Bounded rotation protects the eyelids when the target passes behind
    # the head. Use the head and torso for larger changes of direction.
    for channel, measure, expression in (
        ('Look across', 'Azimuth', f'max(-1.4,min(1.4,(l+r)/{2*PAN}))'),
        ('Look up', 'Elevation', f'max(-1.45,min(1.45,(l+r)/{2*TILT}))'),
        ('Near focus', 'Azimuth', f'max(0,min(1,(r-l)/{2*CONVERGE}))'),
        ('Focus tilt', 'Elevation', f'max(-1,min(1,(l-r)/{2*DIFFERENCE}))'),
    ):
        driver = face.driver_add(f'["{channel}"]').driver
        driver.type = 'SCRIPTED'
        for side in 'lr':
            var = driver.variables.new()
            var.name, var.type = side, 'SINGLE_PROP'
            var.targets[0].id = angles
            var.targets[0].data_path = f'["{measure}.{side.upper()}"]'
        driver.expression = expression
    return target
