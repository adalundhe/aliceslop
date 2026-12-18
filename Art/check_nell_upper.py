"""Measure upper-limb motion in a saved Nell take, without saving or rendering.

blender -b Art/Nell-Rest.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_upper.py
Use the same command on Nell-Tilt.blend. Each landmark is a bone tail.
T1 coordinates follow thoracic.01 and use the armature's bind axes.
"""
import bpy
import numpy as np


NAMES = ('clavicle', 'upper_arm', 'forearm', 'hand')
LABELS = [k+'.'+side for side in 'LR' for k in ('shoulder', 'elbow', 'wrist', 'hand')]


def length(x):
    return np.linalg.norm(x, axis=-1)


def collect(scene):
    body = scene.objects['Nell · Performance']
    chest = body.pose.bones['thoracic.01']
    bones = [body.pose.bones[n+'.'+side] for side in 'LR' for n in NAMES]
    record = scene.objects.get('Nell · Recovery record')
    source, key = ((record, 'Expansion') if record else
                   (scene.objects['Nell | Face controls'], 'Rib expansion'))
    world, relative, orientation, air = [], [], [], []
    for frame in range(scene.frame_start, scene.frame_end+1):
        scene.frame_set(frame)
        m = np.asarray(body.matrix_world, float)
        xyz = np.array([p.tail for p in bones], float)
        world.append((xyz @ m[:3, :3].T + m[:3, 3])*1000.)
        # Remove T1's translation, roll, pitch and yaw. Subtract before
        # conversion to world space to preserve very small excursions.
        t1 = np.array(chest.matrix.to_3x3(), float) @ np.array(chest.bone.matrix_local.to_3x3(), float).T
        relative.append((xyz-np.array(chest.tail)) @ np.linalg.inv(t1).T*1000.)
        orientation.append([np.linalg.solve(np.array(p.parent.matrix.to_3x3(), float),
                                            np.array(p.matrix.to_3x3(), float)) for p in bones])
        air.append(source[key])
    u, _, vt = np.linalg.svd(np.array(orientation))
    result = np.array(world), np.array(relative), u @ vt, np.array(air)
    assert all(np.isfinite(v).all() for v in result)
    return result


def rotation_range(matrices):
    # The Frobenius distance of two rotations is sqrt(8)*sin(angle/2).
    # This stays accurate even for near-stationary joints.
    delta = matrices[:, None]-matrices[None, :]
    sine = np.sqrt(np.sum(delta*delta, axis=(-2, -1)).max()/8.)
    return np.degrees(2*np.arcsin(min(1., sine)))


def report(title, frames, data, fps, loop=False):
    world, local, rotation, air = data
    first = int(frames[0])
    print(f'\n{title}, frames {first} to {frames[-1]}')
    print('Span is maximum pairwise distance in mm. Step is mm/frame at the ending frame.')
    print('Peak jerk in m/s³, timed at midpoint of four samples.')
    print('Angle = rotation of the bone ENDING at the landmark relative to its parent, in degrees.')
    print('Rows shoulder / elbow / wrist / hand correspond to clavicle / upper_arm / forearm / hand.')
    print('landmark |  world span   step@frame     jerk@centre  |   T1 span     step@frame    jerk@centre  | joint span')
    # Wrap across the seam after removing its duplicate pose. Keep the
    # actual endpoint in the seam comparison, even if the loop has drifted.
    stop = -1 if loop else None
    for i, label in enumerate(LABELS):
        row = []
        for values in (world, local):
            p = values[:stop, i]
            span = length(p[:, None]-p[None, :]).max()
            series = np.concatenate((p, p[:3])) if loop else p
            step = length(np.diff(series, axis=0))[:len(p)]
            jerk = length(np.diff(series, n=3, axis=0))*(fps**3/1000.)
            peak = first+jerk.argmax()+1.5
            if loop:
                peak = first+(peak-first)%len(p)
            row.append(f'{span:9.3f} {step.max():6.3f}@{first+step.argmax()+1:3d}'
                       f' {jerk.max():7.3f}@{peak:5.1f}')
        print(f'{label:10} '+' | '.join(row)+f' | {rotation_range(rotation[:stop,i]):9.5f}')
    if loop:
        for name, values in [('world', world), ('T1', local)]:
            mismatch = length(values[-1]-values[0])
            # Velocity either side of the edit, measured independently.
            dq = (values[1]-values[0])-(values[-1]-values[-2])
            print(name, 'largest seam gap mm', round(mismatch.max(), 5),
                  'largest velocity change across seam mm/s', round(length(dq).max()*fps, 4))
    breath(frames[:stop], air[:stop], local[:stop], fps, loop)


def breath(frames, air, local, fps, loop):
    # Measure lift in the moving T1 frame. For the repeat, fit a shifted
    # expansion curve to the full cycle rather than choosing one of two
    # peaks. A high correlation can also arise from coincident sway.
    z = local[:, :, 2]
    peaks = np.flatnonzero((air[1:-1] > air[:-2]) & (air[1:-1] >= air[2:]))+1
    peaks = peaks[air[peaks] > air.min()+.2*np.ptp(air)]
    print('Expansion crests', [(int(frames[i]), round(float(air[i]), 3)) for i in peaks])
    print('T1 vertical range mm', ' '.join(f'{k} {v:.3f}' for k,v in zip(LABELS, np.ptp(z, axis=0))))
    if not loop or np.ptp(air) < 1.e-6:
        return
    for i, peak in enumerate(peaks):
        low = 0 if not i else peaks[i-1]+1
        trough = low+air[low:peak].argmin()
        print(f'T1 rise mm, f{frames[trough]} to f{frames[peak]} in table order',
              np.round(z[peak]-z[trough], 3))
    window = int(round(fps*.5))
    delays = np.arange(-window, window+1)
    waves = np.stack([np.roll(air-air.mean(), k) for k in delays])
    z = z-z.mean(axis=0)
    corr = (waves @ z)/np.maximum(1.e-12, length(waves)[:,None]*length(z.T))
    print('Expansion vs T1 lift. Signed correlation and lag in frames. Positive lag follows breath.')
    print('Only shown when |r| ≥ 0.5 and range exceeds 0.05 mm. * marks search limit.')
    for i, label in enumerate(LABELS):
        k = abs(corr[:, i]).argmax()
        if abs(corr[k, i]) >= .5 and np.ptp(z[:, i]) > .05:
            print(f'{label:10} r={corr[k,i]:+.3f} lag={delays[k]:+d}',
                  '*' if abs(delays[k]) == window else '')


def main(scene):
    frames = np.arange(scene.frame_start, scene.frame_end+1)
    fps = scene.render.fps/scene.render.fps_base
    old = scene.frame_current, scene.frame_subframe
    try:
        data = collect(scene)
    finally:
        scene.frame_set(old[0], subframe=old[1])
    report('Full take', frames, data, fps)
    if frames[0] == 1 and frames[-1] == 289:
        report('Quiet repeat', frames[96:], tuple(x[96:] for x in data), fps, loop=True)


if __name__ == '__main__':
    main(bpy.context.scene)
