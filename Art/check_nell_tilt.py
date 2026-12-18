"""Blender -b Art/Nell-Quiet.blend --disable-autoexec -P Art/check_nell_tilt.py

Append -- --all to print every frame. Angles in optical image space are
positive when the line rises toward screen right (Nell's anatomical left).
No file output or pose edits. The eye line joins socket centres, so eye
tracking, blinks and lashes cannot be mistaken for skull rotation.
"""
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector


def neck_stations(skin, body):
    """Follow paired strips between neck flare and jaw in the bind mesh."""
    positions = np.empty((len(skin.data.vertices), 3), 'f')
    skin.data.vertices.foreach_get('co', positions.ravel())
    bind = np.array(body.matrix_world.inverted() @ skin.matrix_world)
    centre = (body.data.bones.get('thoracic.01') or body.data.bones['ribs']).tail_local
    # These are the same stance axes as the performance curves.
    a = np.radians(34.6)
    c, s = np.cos(a), np.sin(a)
    axes = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
    p = (positions @ bind[:3, :3].T + bind[:3, 3] - np.array(centre)) @ axes * 1000
    ids = []
    for sign in (-1, 1):
        strip = []
        for h in (77., 87., 97., 107., 117.):
            # Average a neighbourhood on the lateral surface. Match the
            # same vertices on every frame, even when the head turns away.
            error = p - (8., -8.+sign*39., h)
            error[:, 1] *= .32
            error[p[:, 1]*sign < 0] = np.inf
            strip.append(np.argpartition((error**2).sum(axis=1), 8)[:8])
        ids.append(strip)
    ids = np.array(ids)

    def lengths(xyz, matrix):
        stations = xyz[ids].mean(axis=2) @ np.array(matrix)[:3, :3].T
        return 1000*np.linalg.norm(np.diff(stations, axis=1), axis=2).sum(axis=1)

    rest = lengths(positions, skin.matrix_world)

    def measure():
        ob = skin.evaluated_get(bpy.context.evaluated_depsgraph_get())
        assert len(ob.data.vertices) == len(positions), 'Neck topology changed'
        ob.data.vertices.foreach_get('co', positions.ravel())
        return lengths(positions, ob.matrix_world)

    return rest, measure


def main(scene):
    body = scene.objects['Nell · Performance']
    face = scene.objects['Nell | Face controls']
    bones = body.pose.bones
    rest, measure_neck = neck_stations(scene.objects['head · Complexion'], body)
    r = scene.render
    aspect = (r.resolution_y*r.pixel_aspect_y)/(r.resolution_x*r.pixel_aspect_x)

    def angle(a, b):
        start, end = (world_to_camera_view(scene, scene.camera, p) for p in (a, b))
        return np.degrees(np.arctan2((end.y-start.y)*aspect, end.x-start.x))

    def matrix(name):
        pb = bones[name]
        return body.matrix_world @ pb.matrix @ pb.bone.matrix_local.inverted()

    eyes = [body.matrix_world.inverted() @ face.matrix_world @
            face.data.bones['Globe.'+suffix].head_local for suffix in 'RL']
    # The bind shoulders already sit at unequal heights. Isolate the chest
    # roll with a level crossbar at the root of the clavicles.
    chest_bone = bones.get('thoracic.01') or bones['ribs']
    sternum = chest_bone.bone.tail_local
    a = np.radians(34.6)
    across = .1*Vector((-np.sin(a), np.cos(a), 0))
    frames = range(scene.frame_start, scene.frame_end+1)
    key = (1, 20, 26, 38, 53, 72, 77, 96, 105, 115, 136, 163, 177, 192)
    print('Positive rises to screen right. Angles in degrees. Neck strain in % of bind length.')
    print('Neck strip rest lengths R / L mm', rest.round(2))
    labels = ('eyes', 'shoulders', 'ribs', 'eye-shldr', 'eye-ribs', 'neck.R%', 'neck.L%')
    print('frame', *(f'{label:>9}' for label in labels))
    rows = []
    old = scene.frame_current, scene.frame_subframe
    try:
        for frame in frames:
            scene.frame_set(frame)
            head, ribs = matrix('head'), matrix(chest_bone.name)
            eye = angle(head @ eyes[0], head @ eyes[1])
            shoulder = angle(*(body.matrix_world @ bones['clavicle.'+s].tail for s in 'RL'))
            chest = angle(ribs @ (sternum-across), ribs @ (sternum+across))
            strain = 100*(measure_neck()/rest-1.)
            row = [eye, shoulder, chest, eye-shoulder, eye-chest, *strain]
            rows.append(row)
            if frame in key or '--all' in sys.argv:
                print(f'{frame:5}', *(f'{v:+9.3f}' for v in row))
    finally:
        scene.frame_set(old[0], subframe=old[1])
    assert np.isfinite(rows).all()
    print(len(rows), 'frames. Min, max and frame numbers')
    for label, channel in zip(labels, np.array(rows).T):
        print(f'{label:>9}  {channel.min():+7.3f} at {frames[channel.argmin()]:3d}'
              f'   {channel.max():+7.3f} at {frames[channel.argmax()]:3d}')


if __name__ == '__main__':
    main(bpy.context.scene)
