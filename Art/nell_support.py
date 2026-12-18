"""Secondary body performance for the keyed Nell dialogue take.

Run perform(scene, body) once on the source action, before fitting the neck
and fixing the gaze. The caller releases the ribs bone's connected flag.
The live pose drivers, targets and foot constraints stay as authored.
"""
import numpy as np
from mathutils import Euler


def _filter(samples, fps, width, lag=0.):
    """Low-pass a vector channel with a fractional delay, in seconds."""
    n = int(np.ceil(fps*(4*width + abs(lag))))
    time = np.arange(-n, n+1)/fps
    kernel = np.exp(-.5*((time-lag)/width)**2)
    kernel /= kernel.sum()
    return np.apply_along_axis(
        lambda x: np.convolve(np.pad(x, n, mode='edge'), kernel, mode='valid'),
        0, samples)


def _read(curves):
    return np.array([[point.co.y for point in f.keyframe_points]
                     for f in curves], dtype=float).T


def _write(curves, values):
    # Natural cubic tangents. Adjacent segments share both velocity and
    # acceleration, including between frame samples used for motion blur.
    slope = np.diff(values, axis=0)
    tangent = np.empty_like(values)
    tangent[1:-1] = 3*(slope[1:]+slope[:-1])
    tangent[[0, -1]] = 3*slope[[0, -1]]
    diagonal = np.full(len(values), 4.)
    diagonal[[0, -1]] = 2.
    for i in range(1, len(values)):
        diagonal[i] -= 1/diagonal[i-1]
        tangent[i] -= tangent[i-1]/diagonal[i-1]
    tangent[-1] /= diagonal[-1]
    for i in reversed(range(len(values)-1)):
        tangent[i] = (tangent[i]-tangent[i+1])/diagonal[i]
    for f, column, derivative in zip(curves, values.T, tangent.T):
        for key, val, speed in zip(f.keyframe_points, column, derivative):
            t = key.co.x
            key.interpolation = 'BEZIER'
            key.handle_left_type = key.handle_right_type = 'FREE'
            key.co = (t, val)
            key.handle_left = (t-1/3, val-speed/3)
            key.handle_right = (t+1/3, val+speed/3)
        f.update()


def perform(s, b):
    """Stagger chest, waist, load-bearing hip and the two hanging arms."""
    anim = b.animation_data
    bag = anim.action.layers[0].strips[0].channelbag(anim.action_slot)
    channels = {(f.data_path, f.array_index): f for f in bag.fcurves}
    fps = s.render.fps/s.render.fps_base
    frames = range(s.frame_start, s.frame_end+1)
    if b.data.bones['ribs'].use_connect:
        raise ValueError('Release ribs.use_connect before fitting the take')

    def curves(name, prop='rotation_quaternion'):
        path = b.pose.bones[name].path_from_id(prop)
        group = [channels[path, j] for j in range(3 if prop=='location' else 4)]
        for f in group:
            if [k.co.x for k in f.keyframe_points] != list(frames):
                raise ValueError('Expected original per-frame action on '+path)
        return group

    # The body was authored in a stance 34.6 degrees from the scene X axis.
    # Transform quaternion logs to that basis so yaw, tilt and flexion can
    # travel separately even on the two oblique clavicles.
    stance = np.array(Euler((0., 0., np.deg2rad(34.6))).to_matrix())
    basis = {}

    def read(name):
        m = b.data.bones[name].matrix_local.to_3x3()
        basis[name] = stance.T @ np.array(m)
        q = _read(curves(name))
        q[q[:, 0] < 0] *= -1
        v = q[:, 1:] @ basis[name].T
        r = np.linalg.norm(v, axis=1, keepdims=True)
        return v * (2*np.arctan2(r, q[:, :1])/np.maximum(r, 1.e-12))

    def write(name, xyz):
        half = np.linalg.norm(xyz, axis=1, keepdims=True)/2
        q = np.c_[np.cos(half), .5*np.sinc(half/np.pi)*(xyz @ basis[name])]
        _write(curves(name), q)

    # Let the centre of mass settle before the waist finishes its turn.
    # Translation stays close to the original foot loads and breath.
    for name, gain, width, lag in [('pelvis', 1., .088, .018),
                                   ('ribs', .60, .083, .034)]:
        loc = curves(name, 'location')
        _write(loc, gain*_filter(_read(loc), fps, width, lag))

    # Matching torso rotation peaks used to make this one rigid unit. Keep
    # the breath phase close to the expansion shapes, but let yaw propagate
    # down from the chest. Hip receives the longest, most damped response.
    for name, width, tilt_lag, turn_lag in [
            ('ribs', .092, .030, .138),
            ('lumbar', .119, .066, .186),
            ('pelvis', .141, .018, .264)]:
        source = read(name)
        pose = _filter(source, fps, width, tilt_lag)
        pose[:, 2] = _filter(source[:, 2], fps, width, turn_lag)
        if name == 'ribs':
            chest_speed = np.gradient(pose[:, 2])*fps
        write(name, pose)

    # The bent left arm stays closer to the bodice. The hanging right
    # follows later and travels further. Replace most of the simultaneous
    # shoulder twitch with a small drag and release driven by chest speed.
    for side, sign, lag, drag in [('L', 1, .036, .031), ('R', -1, .074, .052)]:
        shoulder = 'clavicle.' + side
        arm = 'upper_arm.' + side
        clav = _filter(read(shoulder), fps, .084, lag)
        humerus = _filter(read(arm), fps, .102, lag+.063)
        slow = _filter(chest_speed, fps, .086, lag)
        late = _filter(chest_speed, fps, .108, lag+.123)
        clav[:, 0] += sign*.014*slow
        clav[:, 2] = .52*clav[:, 2] - drag*(slow-.55*late)
        humerus[:, 0] -= sign*.011*late
        humerus[:, 2] = .26*humerus[:, 2] - drag*late
        write(shoulder, clav)
        write(arm, humerus)

    b.update_tag()
    s.frame_set(s.frame_current, subframe=s.frame_subframe)
