"""Verify a fresh evaluation against the files consumed by Unreal, read-only.

Blender -b Art/Nell-Night-Listening.blend --python-exit-code 1 -P Art/check_yard_source.py
Repeat for Nell-Night-Glove.blend and Nell-Night-Turn.blend. A stale implementation must fail before filming.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import zlib

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
GAME = ART.parent / 'AliceSlop'
CPP = GAME / 'Source/AliceSlop'
DATA = GAME / 'Content/Orra'
scene = bpy.context.scene
take = Path(bpy.data.filepath).stem


def equal(actual, fresh):
    a, b = actual.read_bytes(), fresh.read_bytes()
    if actual.suffix == '.orra':
        a, b = zlib.decompress(a[4:]), zlib.decompress(b[4:])
    if a != b:
        at = next((i for i, pair in enumerate(zip(a, b)) if pair[0] != pair[1]), min(len(a), len(b)))
        raise ValueError(f'{actual.name} diverges from {take} at byte {at}, sizes {len(a)}/{len(b)}')
    print('Verified against evaluated scene', actual.name, len(a), flush=True)


def listening(tmp):
    import export_window_motion as window
    import export_yard_idle as idle
    import export_yard_neck as neck
    assert scene.objects['Nell · Attention']['Mode'] == 'Take'
    assert (scene.frame_start, scene.frame_end) == (97, 288)
    scene.frame_set(97)
    cam = scene.objects['Standing · planted feet']
    rig = scene.objects[window.BODY]
    print('Planted camera', cam.matrix_world, cam.data.lens, cam.data.shift_x, cam.data.shift_y)
    for bone in ('upper_arm.L', 'upper_arm.R', 'boot.L', 'boot.R'):
        xyz = rig.matrix_world @ rig.pose.bones[bone].head
        print('Blender normalized camera coordinates', bone, tuple(world_to_camera_view(scene, cam, xyz)), flush=True)
    markers = [(m.frame, window.CUES[m.name]) for m in scene.timeline_markers if m.name in window.CUES]
    assert len(markers) == len(window.CUES)
    idle.camera(tmp / 'OrraNightStanding.h')
    equal(CPP / 'OrraNightStanding.h', tmp / 'OrraNightStanding.h')
    window.emit(window.record(scene), markers, tmp / window.DEST.name)
    equal(window.DEST, tmp / window.DEST.name)
    header = 'OrraNightIdle.h'
    idle.export(tmp / header)
    equal(CPP / header, tmp / header)
    # The neck exporter changes modifier visibility. Run it last, in memory.
    neck.export(tmp / 'nell_neck.orra')
    equal(DATA / 'nell_neck.orra', tmp / 'nell_neck.orra')


def turn(tmp):
    import export_yard_idle as idle
    header = 'OrraNightTurn.h'
    idle.export(tmp / header)
    equal(CPP / header, tmp / header)


def glove(tmp):
    import export_glove_motion as motion
    import export_glove_stage as stage
    values = motion.sample(scene)
    motion.verify(scene, values)
    (tmp / motion.DEST.name).write_text(motion.generate(scene, values))
    equal(motion.DEST, tmp / motion.DEST.name)
    header = 'OrraGloveStage.h'
    stage.export(tmp / header)
    equal(CPP / header, tmp / header)
    raw = memoryview((DATA / 'nell_hand_weather.orra').read_bytes())
    assert raw[:4] == b'NW01'
    expected = np.frombuffer(raw[4:], '<f4').reshape(2, 20215, 3)
    for hand, side in enumerate('LR'):
        skin = scene.objects['arm'+side+' · Skin'].data
        for i, key in enumerate(('Sebum', 'Retained rain', 'Drift')):
            item = skin.attributes[key]
            assert item.domain == 'POINT' and item.data_type == 'FLOAT'
            field = np.empty(len(skin.vertices), dtype='<f4')
            item.data.foreach_get('value', field)
            np.testing.assert_array_equal(field, expected[hand, :, i], err_msg=key+' '+side)
    print('Verified both hand weather fields', flush=True)
    # A valid chart and moving NP01 positions can still mask missing folds.
    # Check the six material coordinates and their six independent weights.
    raw = (DATA / 'nell_digit_folds.orra').read_bytes()
    assert raw[:4] == b'NF01'
    fields = np.frombuffer(raw, '<f4', offset=4).reshape(2, 20215, 4, 3)
    for hand, side in enumerate('LR'):
        skin = scene.objects['arm'+side+' · Skin'].data
        for col, name in enumerate(('Knuckle arcs', 'Fold branches', 'Knuckle depth', 'Branch depth')):
            values = np.empty(len(skin.vertices)*3, dtype='<f4')
            skin.attributes[name].data.foreach_get('vector', values)
            np.testing.assert_array_equal(values.reshape(-1, 3), fields[hand, :, col], err_msg=name+' '+side)

    raw = (DATA / 'nell_glove_compression.orra').read_bytes()
    assert raw[:4] == b'NK01' and tuple(np.frombuffer(raw, '<i4', count=3, offset=4)) == (2,169,20215)
    source = np.frombuffer(raw, '<i2', offset=16).reshape(2, 169, 20215)
    initial = scene.frame_current
    try:
        for frame in (1, 11, 26, 47, 74, 90, 111, 131, 152, 168):
            scene.frame_set(frame)
            graph = bpy.context.evaluated_depsgraph_get()
            for hand, side in enumerate('LR'):
                mesh = scene.objects['arm'+side+' · Skin'].evaluated_get(graph).data
                actual = np.empty(len(mesh.vertices), dtype='<f4')
                mesh.attributes['Nell local compression'].data.foreach_get('value', actual)
                np.testing.assert_allclose(actual, source[hand, frame] / 32767., rtol=0, atol=.51/32767.,
                                           err_msg=f'NK01 side {side} frame {frame}')
    finally:
        scene.frame_set(initial)
    print('Verified both NF01 fold fields and 404,300 posed NK01 samples', flush=True)


assert scene.render.fps / scene.render.fps_base == 24
with TemporaryDirectory(prefix='nell-verify-') as folder:
    {'Nell-Night-Listening': listening, 'Nell-Night-Turn': turn, 'Nell-Night-Glove': glove}[take](Path(folder))
