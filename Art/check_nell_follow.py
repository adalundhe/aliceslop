"""Exercise a fresh Station-Live shot in memory without saving the scene."""
from pathlib import Path
import sys
import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import nell_live_follow as live
from nell_controls import BODY, FACE, POSTURE, path
from nell_spine import pose_tracks

s = bpy.context.scene
p, face, body = (s.objects[name] for name in (POSTURE, FACE, BODY))
live.register()
assert live.supported(s) and live.OUTPUT not in s.objects
s.frame_start, s.frame_end = 11, 42


def key(ob, k, points):
    for fr, value in points:
        ob[k] = float(value)
        ob.keyframe_insert(data_path=path(k), frame=fr)


def snapshot(ob, paths=None):
    return {f.data_path: tuple((tuple(k.co), tuple(k.handle_left), tuple(k.handle_right))
                               for k in f.keyframe_points)
            for f in pose_tracks(ob) if paths is None or f.data_path in paths}


def sample():
    joints = body.pose.bones
    jacket = s.objects['armR · Jacquard'].data.shape_keys.key_blocks
    return np.array([v for k in ('clavicle.R', 'scapula.L', 'upper_arm.L', 'forearm.R', 'hand.R')
                     for v in joints[k].tail] + [jacket['Forearm.R'].value])


def blend(x):
    out[live.BLEND] = x
    out.update_tag()
    bpy.context.view_layer.update()


key(p, 'Inhale', [(11, 0), (20, .52), (40, .04)])
key(p, 'Face turn', [(11, 0), (18, .22), (37, -.1)])
key(face, 'Rib expansion', [(11, 0), (23, .11), (36, .02)])
key(p, 'Hand settle.R', [(11, .05), (25, -.14), (42, .12)])
authored = snapshot(p), snapshot(face)
s.frame_set(23, subframe=.25)
instant = sample()
assert bpy.ops.nell.arm_response() == {'FINISHED'}
assert (s.frame_current, s.frame_subframe) == (23, .25)
out, mixer = s.objects[live.OUTPUT], s.objects[live.MIXER]
dynamic = sample()
assert np.max(abs(dynamic[:-1]-instant[:-1])) > .001
assert abs(dynamic[-1]-instant[-1]) > .0001
baked = snapshot(out, live.PATHS)
assert len(baked) == 11
for keys in baked.values():
    assert len(keys) == 32 and keys[0][0][0] == 11 and keys[-1][0][0] == 42
for gain in (0., .5, 1.):
    blend(gain)
    for k in live.AUTO:
        assert abs(mixer[k] - p[k]*(1-gain)) < 2.e-6, k
    for k in live.TRIMS:
        assert abs(mixer[k] - (p[k]+gain*out[k])) < 2.e-6, k
    if gain == 0.:
        np.testing.assert_allclose(sample(), instant, rtol=0, atol=1.e-6)
        p['Sternum'] = .00008
        p.update_tag()
        bpy.context.view_layer.update()
        assert abs(mixer['Sternum']-.00008) < 3.e-7
        p['Sternum'] = 0.
        p.update_tag()
    if gain == 1.:
        np.testing.assert_allclose(sample(), dynamic, rtol=0, atol=1.e-6)

# The mixer can be animated separately. Its previous value must never feed
# back into a subsequent measurement, even at a fractional frame.
key(out, live.BLEND, [(11, .04), (42, .92)])
mixed = snapshot(out, {path(live.BLEND)})
s.frame_set(23, subframe=.25)
mid = sample()
assert bpy.ops.nell.arm_response() == {'FINISHED'}
assert s.objects[live.OUTPUT] == out
np.testing.assert_allclose(sample(), mid, rtol=0, atol=1.e-6)
assert snapshot(out, live.PATHS) == baked
s.frame_end = 35
assert bpy.ops.nell.arm_response() == {'FINISHED'}
assert all(len(ks) == 25 for ks in snapshot(out, live.PATHS).values())
assert snapshot(out, {path(live.BLEND)}) == mixed
assert (snapshot(p), snapshot(face)) == authored
assert not [o.name for o in [*s.objects, *bpy.data.shape_keys]
            if o.animation_data for fc in o.animation_data.drivers
            if not fc.driver.is_valid or (fc.driver.type == 'SCRIPTED' and not fc.driver.is_simple_expression)]
live.unregister()
print('Shoulder timing OK. Peak landmark difference at 23.25 in mm',
      round(1000*np.linalg.norm((dynamic-instant)[:-1].reshape(-1, 3),axis=1).max(), 3))
print('Preserved hand, posture, breath and blend keys through three bakes.')
