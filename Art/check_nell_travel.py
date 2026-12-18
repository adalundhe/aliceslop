"""Measure saved head motion without modifying the file.

Blender -b Art/Nell-Detail.blend --disable-autoexec --python-exit-code 1 \
    -P Art/check_nell_travel.py -- /tmp/before.json
Repeat on Nell-Arc.blend with a different destination. Pass --half after
the destination to check between keys. Compare derivatives at equal rates.
The landmark probes are rigidly bound to the skull, excluding jaw motion.
"""
import json
from pathlib import Path
import sys

import bpy
import numpy as np

# Virtual trackers in face bind coordinates, measured in mm from z = 1550.
PROBES = dict(nose=[104, 0, 1], chin=[83, 0, -52], ear_L=[0, 71, -14],
              ear_R=[0, -71, -14], skull=[0, 0, 0])
GESTURES = dict(arrival=(.55, 1.62), apology=(1.62, 2.68), swallow=(2.68, 3.63),
                return_look=(3.63, 4.25), admission=(4.25, 5.35), end=(5.35, 8.))


def sample(scene, steps):
    body = scene.objects['Nell · Performance']
    face = scene.objects['Nell | Face controls']
    times = []
    rows = []
    fps = scene.render.fps / scene.render.fps_base
    frames = (scene.frame_end - scene.frame_start) * steps + 1
    for i in range(frames):
        scene.frame_set(scene.frame_start + i // steps, subframe=(i % steps) / steps)
        B = np.asarray(body.matrix_world, dtype=float)
        bind = np.linalg.inv(B) @ np.asarray(face.matrix_world, dtype=float)
        row = []
        for name in ('head', 'neck', 'ribs'):
            p = body.pose.bones[name]
            # Remove bone rest orientation. Apply the actual pose to the
            # same bind frame used by the live gaze solver.
            row.append(B @ np.asarray(p.matrix, dtype=float)
                       @ np.linalg.inv(np.asarray(p.bone.matrix_local, dtype=float)) @ bind)
        times.append(i / (fps * steps))
        rows.append(row)
    return np.asarray(times), np.asarray(rows), fps


def angular_steps(R):
    # Log of each spatial rotation increment in fixed world axes. The
    # antisymmetric part remains accurate for near-zero angle changes.
    d = R[1:] @ R[:-1].transpose(0, 2, 1)
    skew = (d - d.transpose(0, 2, 1)) * .5
    v = skew[:, [2, 0, 1], [1, 2, 0]]
    st = np.linalg.norm(v, axis=1)
    ct = (np.trace(d, axis1=1, axis2=2) - 1.) * .5
    angle = np.arctan2(st, ct)
    assert np.max(angle) < np.pi / 2, 'Discontinuous pose'
    return np.degrees(v / np.sinc(angle[:, None] / np.pi))


def derivatives(t, delta):
    dt = t[1] - t[0]
    result = {}
    for name in ('speed', 'acceleration', 'jerk'):
        t = (t[1:] + t[:-1]) * .5
        delta = delta / dt
        result[name] = (t, np.linalg.norm(delta, axis=1))
        delta = np.diff(delta, axis=0)
    return result


def summary(series, window=None):
    metrics = {}
    for name, (t, v) in series.items():
        if window:
            use = (t >= window[0]) & (t < window[1])
            t, v = t[use], v[use]
        if len(v):
            i = v.argmax()
            metrics[name] = dict(peak=float(v[i]), at_s=float(t[i]),
                                 rms=float(np.sqrt(np.mean(v ** 2))),
                                 p95=float(np.percentile(v, 95)))
    return metrics


def angles(R):
    pitch = -np.arcsin(np.clip(R[:, 2, 0], -1, 1))
    yaw = np.unwrap(np.arctan2(R[:, 1, 0], R[:, 0, 0]))
    roll = np.unwrap(np.arctan2(R[:, 2, 1], R[:, 2, 2]))
    return np.degrees(np.stack((roll, pitch, yaw), axis=1))


def analyse(t, pose, fps):
    assert np.isfinite(pose).all()
    U, _, Vt = np.linalg.svd(pose[:, :, :3, :3])
    rot = U @ Vt
    assert np.all(np.linalg.det(rot) > 0.)
    report = dict(blend=Path(bpy.data.filepath).name, fps=fps, sample_hz=1/(t[1]-t[0]),
                  sample_count=len(t), time_s=t.tolist(), probe_bind_mm=PROBES,
                  probe_motion_mm={}, rotation_deg={}, windows_s=GESTURES)
    for name, point in PROBES.items():
        xyz = rot[:, 0] @ np.asarray(point) + 1000 * pose[:, 0, :3, 3]
        delta = np.diff(xyz, axis=0)
        d = derivatives(t, delta)
        report['probe_motion_mm'][name] = dict(
            path_mm=float(np.linalg.norm(delta, axis=1).sum()),
            span_xyz_mm=np.ptp(xyz, axis=0).tolist(),
            world_xyz_mm=xyz.round(5).tolist(), **summary(d))
    for name, R in (('head',rot[:,0]), ('neck',rot[:,1]), ('ribs',rot[:,2]),
                    ('head_over_ribs',rot[:,2].transpose(0,2,1) @ rot[:,0])):
        rpy = angles(R)
        delta = angular_steps(R)
        d = derivatives(t, delta)
        report['rotation_deg'][name] = dict(
            path_deg=float(np.linalg.norm(delta, axis=1).sum()),
            span_rpy_deg=np.ptp(rpy, axis=0).tolist(), rpy_deg=rpy.round(6).tolist(),
            gestures={k:summary(d,w) for k,w in GESTURES.items()}, **summary(d))
    return report


def main():
    args = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    target = next((Path(x) for x in args if x != '--half'), None)
    scene = bpy.context.scene
    old = scene.frame_current, scene.frame_subframe
    try:
        report = analyse(*sample(scene, 2 if '--half' in args else 1))
    finally:
        scene.frame_set(old[0], subframe=old[1])
    head = report['rotation_deg']['head']
    print('Samples',report['sample_count'],'at',report['sample_hz'],'Hz')
    print('Roll, pitch and yaw spans in degrees',np.round(head['span_rpy_deg'],2))
    for k,m in [('shot',head), *head['gestures'].items()]:
        if 'jerk' in m:
            print(f"{k:12} speed peak {m['speed']['peak']:.2f} deg/s at {m['speed']['at_s']:.3f}s"
                  f"  acceleration RMS {m['acceleration']['rms']:.2f} deg/s²"
                  f"  jerk RMS {m['jerk']['rms']:.1f} deg/s³")
    for k,m in report['probe_motion_mm'].items():
        print(f"{k:12} path {m['path_mm']:.2f} mm  peak speed {m['speed']['peak']:.2f} mm/s")
    if target:
        if target.suffix.lower() != '.json':
            raise ValueError('Expected a .json destination')
        target.write_text(json.dumps(report, allow_nan=False, indent=2)+'\n')


if __name__ == '__main__':
    main()
