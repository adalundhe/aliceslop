"""Check an evaluated Nell shot or exercise the unkeyed posture controls.

blender -b <shot>.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_spine.py
Append -- --neutral for the Live file. Append -- --baseline for the old
two-link Quiet torso, or -- --baseline --neutral for Quiet-Live.
No saves, mode changes, new actions, or edits to the model. The neutral
test temporarily sets posture dials, then restores their original values.
"""
import sys

import bpy
import numpy as np


LUMBAR = ['lumbar'] + [f'lumbar.{i:02d}' for i in range(4, 0, -1)]
THORACIC = ['ribs'] + [f'thoracic.{i:02d}' for i in range(11, 0, -1)]
NECK = ['neck'] + [f'cervical.{i:02d}' for i in range(6, 0, -1)] + ['skull cradle']
MUSCLES = ('Erector', 'Multifidus', 'Flank', 'Internal oblique', 'External oblique')
TENSION = [stem+'.'+side for stem in MUSCLES for side in 'LR']
SIDES = ('L', 'R')
ANGLE = np.radians(34.6)
X, Y = np.cos(ANGLE), np.sin(ANGLE)
STANCE = np.array([[X, -Y, 0.], [Y, X, 0.], [0., 0., 1.]])


def norm(x):
    return np.linalg.norm(x, axis=-1)


def rotation_vector(a, b):
    """Relative rotations, expressed in common stance axes, in degrees."""
    delta = STANCE.T @ (a.swapaxes(-1, -2) @ b) @ STANCE
    skew = (delta - delta.swapaxes(-1, -2))*.5
    vector = skew[..., [2, 0, 1], [1, 2, 0]]
    sine = norm(vector)
    cosine = (np.trace(delta, axis1=-2, axis2=-1)-1.)*.5
    angle = np.arctan2(sine, cosine)
    assert np.max(angle) < np.pi/2, 'Unexpected quarter turn in spine'
    return np.degrees(vector*(angle/np.maximum(sine, 1.e-15))[..., None])


class Rig:
    def __init__(self, scene, baseline):
        self.scene = scene
        self.body = scene.objects['Nell · Performance']
        self.posture = scene.objects['Nell · Posture']
        self.baseline = baseline
        self.chain = ['lumbar', 'ribs'] if baseline else LUMBAR + THORACIC
        self.names = ['pelvis'] + self.chain + NECK
        self.top = len(self.chain)
        self.pose = self.body.pose.bones
        rest = self.body.data.bones
        for parent, child in zip(self.names, self.names[1:]):
            bone = rest[child]
            assert bone.parent and bone.parent.name == parent, (child, 'expected parent', parent)
            if not (baseline and child == 'ribs'):
                assert bone.use_connect, (child, 'disconnected')
            assert (bone.head_local-rest[parent].tail_local).length < 1.e-6, child
        for side in SIDES:
            shoulder = rest['clavicle.'+side]
            assert shoulder.parent.name == self.chain[-1] and shoulder.use_connect, shoulder.name
        self.length = np.array([rest[n].length for n in self.names])
        assert np.all(self.length > 0.)
        self.rest = np.array([rest[n].matrix_local.to_3x3() for n in self.names], dtype=float)

    def sample(self):
        chain = [self.pose[n] for n in self.names]
        heads = np.array([p.head for p in chain], dtype=float)
        tails = np.array([p.tail for p in chain], dtype=float)
        gaps = norm(heads[1:]-tails[:-1])*1000
        lengths = np.abs(norm(tails-heads)-self.length)*1000
        assert lengths.max() < .01, ('segment stretch mm', self.names[lengths.argmax()], lengths.max())
        gaps_check = gaps.copy()
        if self.baseline:
            gaps_check[1] = 0.  # Old disconnected ribs used keyed translation.
        assert gaps_check.max() < .01, ('gap mm', self.names[1+gaps_check.argmax()], gaps_check.max())

        # Strip bind roll, then isolate rotation from any residual scale.
        mats = np.array([p.matrix.to_3x3() for p in chain], dtype=float)
        u, _, vt = np.linalg.svd(mats @ self.rest.transpose(0, 2, 1))
        r = u @ vt
        assert np.all(np.linalg.det(r) > 0.)
        world = self.body.matrix_world
        feet, targets = [np.array([world @ getattr(self.pose[stem+side], end)
                                   for side in SIDES for end in ('head', 'tail')], float)*1000
                         for stem in ('boot.', 'foot_target.')]
        core = np.array([world @ chain[0].head, world @ chain[self.top].tail], float)*1000
        return dict(r=r, joint=rotation_vector(r[:-1], r[1:]),
                    trunk=rotation_vector(r[0], r[self.top]),
                    neck=rotation_vector(r[self.top], r[-1]),
                    core=core, feet=feet, target_error=norm(feet-targets),
                    gap=gaps.max(), stretch=lengths.max())


def shot(rig):
    scene = rig.scene
    assert rig.body.animation_data and rig.body.animation_data.action, 'Use --neutral for a live rig'
    samples = []
    for frame in range(scene.frame_start, scene.frame_end+1):
        scene.frame_set(frame)
        samples.append(rig.sample())
    data = {k: np.array([s[k] for s in samples]) for k in samples[0]}
    assert len(samples) >= 3 and all(np.isfinite(x).all() for x in data.values())
    print('Samples', len(samples), 'max joint gap / stretch mm',
          data['gap'].max(), data['stretch'].max())
    joints = data['joint']
    span = np.ptp(joints, axis=0)
    steps = np.max(norm(np.diff(joints, axis=0)), axis=0)
    # Subtract each channel's mean so a fixed offset between identical
    # animation curves cannot pass for differential motion.
    centred = joints-joints.mean(axis=0)
    relative = np.diff(centred, axis=1)
    rms = np.sqrt(np.mean(norm(relative)**2, axis=0))
    # Also find the residual after fitting a constant gain. This exposes
    # neighbouring links that only scale an identical three-axis trajectory.
    a, b = centred[:, :-1], centred[:, 1:]
    gain = np.sum(a*b, axis=(0, 2))/np.maximum(1.e-18, np.sum(a*a, axis=(0, 2)))
    residual = np.sqrt(np.mean(norm(b-a*gain[None, :, None])**2, axis=0))
    print('Joint range in degrees, parent-relative. RMS compares to the preceding joint.')
    print('                side bend       flex      twist    max step   delta RMS   after fit')
    for j, name in enumerate(rig.names[1:]):
        delta = f'{rms[j-1]:11.6f} {residual[j-1]:11.6f}' if j else '          -           -'
        print(f'{name:15}', *(f'{v:10.6f}' for v in span[j]), f'{steps[j]:11.6f}', delta)
    print('Trunk / neck angular ranges', np.ptp(data['trunk'], axis=0).round(3),
          np.ptp(data['neck'], axis=0).round(3))
    print('Near-identical adjacent rotations',
          [name for name, v in zip(rig.names[2:], rms) if v < .0001])
    assert np.all(norm(span[:rig.top]) > .0001), 'A torso link never rotates'
    assert np.all(span[:rig.top].max(axis=0) > .001), 'Missing torso axis'

    # Measured in Quiet at 24 fps, in mm/frame. Ratios are diagnostics:
    # changing the acting may legitimately change centre travel.
    pelvis, neck = data['core'].transpose(1, 0, 2)
    for part, track, reference in [('pelvis', pelvis, .6895), ('neck base', neck, 1.0483),
                                   ('relative', neck-pelvis, .8572)]:
        step = norm(np.diff(track, axis=0))
        ratio = step.max()*scene.render.fps/scene.render.fps_base/24/reference
        print(part, 'xyz span mm', np.ptp(track, axis=0).round(3),
              'peak step mm', round(step.max(), 4), 'at frame', scene.frame_start+1+step.argmax(),
              'peak speed vs Quiet', round(ratio, 3))
    drift = norm(data['feet']-data['feet'][0]).max(axis=0)
    print('L ankle/toe, R ankle/toe: drift mm', drift.round(5),
          'target error mm', data['target_error'].max(axis=0).round(5))
    assert drift.max() < 1. and data['target_error'].max() < 1., 'Foot plant slipped'


def neutral(rig):
    assert not (rig.body.animation_data and rig.body.animation_data.action), 'Use an unkeyed Live file'
    controls = rig.posture
    ordinary = {'Shift': .14, 'Incline': .17, 'Face turn': .21,
                'Inhale': .31, 'Brace': .18, 'Shoulder.L': .12}
    keys = list(ordinary) + ([] if rig.baseline else ['Side bend']+TENSION)
    saved = {k: controls[k] for k in keys}

    def pose(values):
        for key in saved:
            controls[key] = float(values.get(key, 0.))
        controls.update_tag()
        bpy.context.view_layer.update()
        return rig.sample()

    before = rig.sample()
    try:
        rest = pose({})
        def test(label, values):
            sample = pose(values)
            drift = norm(sample['feet']-rest['feet']).max()
            assert max(drift, sample['target_error'].max()) < 1., (label, 'foot slip', drift)
            torso = sample['trunk']-rest['trunk']
            neck = sample['neck']-rest['neck']
            print(label, 'torso / neck bend, flex, twist deg', torso.round(4), neck.round(4))
            return torso, neck

        test('Existing controls', ordinary)
        if not rig.baseline:
            positive = test('Side bend +', {'Side bend': .42})[1]
            negative = test('Side bend -', {'Side bend': -.42})[1]
            assert positive[0]*negative[0] < 0., 'Signed side bend failed to reverse'
            for key in TENSION:
                torso, neck = test(key, {key: .56})
                assert norm(torso)+norm(neck) > .0001, (key, 'no angular response')
            load = {'Erector.L': .46, 'Flank.R': .34, 'Internal oblique.L': .38,
                    'External oblique.R': .29, 'Side bend': -.22}
            mixed, _ = test('Unilateral load', load)
            assert np.all(abs(mixed) > .0001), ('Missing coupled axis', mixed)
            test('Load with stance and breath', {**ordinary, **load})
            test('Bilateral brace', {key: .38 for key in TENSION})
    finally:
        restored = pose(saved)
        for key in ['core', 'feet', 'joint']:
            assert np.max(abs(before[key]-restored[key])) < .002, ('Return error', key)


if __name__ == '__main__':
    options = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    scene = bpy.context.scene
    frame, sub = scene.frame_current, scene.frame_subframe
    try:
        rig = Rig(scene, '--baseline' in options)
        (neutral if '--neutral' in options else shot)(rig)
        print('Spine checks passed')
    finally:
        scene.frame_set(frame, subframe=sub)
