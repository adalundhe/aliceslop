"""Blender -b Art/Nell-Night-Glove.blend --python-exit-code 1 -P Art/export_glove_stage.py

Retarget the authored 24 Hz gesture without replaying the pose controls.
Absolute member rotations map game bind points into actor-facing space.
"""
from pathlib import Path
import math
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_hands import BODY, GAME, SCENE, Hand, cast, fetch
from nell_cervical import BASIS


NAMES = ('upper_arm.L', 'forearm.L', 'hand.L')
STAGE = np.diag([1., -1., 1.]) @ np.array(BASIS.to_matrix()).T


def register(hand, part, kind, tag, origin, joint):
    """Fit twist from rigid mesh corners. The limb axis alone cannot determine it."""
    mesh = hand.obj(part).data
    loops = fetch(mesh.loops, 'vertex_index', dtype='i')
    rest = fetch(mesh.vertices, 'co', 3).astype(float)*100.
    selected = (hand.tags & 255) == kind
    corners = hand.source[selected, :3]
    game = np.empty_like(rest)
    game[loops] = corners
    assert np.array_equal(game[loops], corners)
    motion = np.zeros(len(rest), 'i')
    motion[loops] = hand.tags[selected] >> 8
    a, b = rest-origin, game-joint
    rigid = motion == tag
    keep = rigid
    for _ in range(10):
        u, _, vh = np.linalg.svd(a[keep].T @ b[keep])
        r = u @ vh
        error = np.linalg.norm(a @ r-b, axis=1)
        keep = rigid & (error <= np.quantile(error[rigid], .42))
    residual = np.median(error[rigid])*10.
    assert np.linalg.det(r) < -.99999 and residual < .002
    print(part, 'rigid median mm', residual, flush=True)
    return r


def export(target=None):
    s = SCENE
    assert Path(bpy.data.filepath).name == 'Nell-Night-Glove.blend'
    assert (s.frame_start, s.frame_end, s.render.fps/s.render.fps_base) == (1, 168, 24)
    width, height = s.render.resolution_x, s.render.resolution_y
    assert (width, height) == (1440, 1036) and s.render.resolution_percentage == 100
    assert s.render.pixel_aspect_x == s.render.pixel_aspect_y
    camera = s.camera
    lens = camera.data
    assert not lens.shift_x and not lens.shift_y and lens.sensor_fit in ('AUTO', 'HORIZONTAL')
    assert lens.type == 'PERSP'
    fov = math.degrees(2.*math.atan(lens.sensor_width/(2.*lens.lens)))
    focal = .5*width/math.tan(.5*math.radians(fov))
    hand = Hand('L', cast()['L'])
    joints = np.array([[-1., -15.75, 135.6], [-3.88, -21.915, 107.7], hand.wrist])
    origin = np.array([BODY.data.bones[n].head_local[:] for n in NAMES])*100.
    bind = np.stack([register(hand, 'Wine silk', 3, 8, origin[0], joints[0]),
                     register(hand, 'Patinated brass', 7, 9, origin[1], joints[1]),
                     hand.rotation])
    rest = [BODY.data.bones[n].matrix_local.inverted() for n in NAMES]
    graph = bpy.context.evaluated_depsgraph_get()
    previous = [None]*4
    rows = []
    max_mm = max_pixels = 0.
    for frame in range(1, 169):
        s.frame_set(frame)
        body = BODY.evaluated_get(graph)
        cam = camera.evaluated_get(graph)
        bones = [body.pose.bones[n] for n in NAMES]
        pivots = np.array([tuple(body.matrix_world @ bone.head) for bone in bones])
        shoulder, elbow, wrist = 100.*pivots @ STAGE.T
        delta = [np.array((body.matrix_world @ b.matrix @ inv).to_3x3())
                 for b, inv in zip(bones, rest)]
        rotations = STAGE @ np.stack(delta) @ bind
        # Blender sees along -Z, with image right +X and image up +Y.
        # UE sees along +X with image right +Y and image up +Z. Transform
        # all three axes so the camera retains the authored bank angle.
        world = np.array(cam.matrix_world)
        camera_axes = STAGE @ world[:3, [2, 0, 1]] @ np.diag([-1., 1., 1.])
        offset = 100.*STAGE @ (world[:3, 3]-pivots[2])
        fields = ['FVector(%.8f,%.8f,%.8f)' % tuple(p) for p in (shoulder, wrist, offset)]
        axes = []
        for i, matrix in enumerate([*rotations, camera_axes]):
            assert abs(np.linalg.det(matrix)-1.) < .00002
            q = Matrix(matrix.tolist()).to_quaternion().normalized()
            if previous[i] is not None and q.dot(previous[i]) < 0.:
                q.negate()
            previous[i] = q
            fields.append('FQuat(%.10f,%.10f,%.10f,%.10f)' % (q.x, q.y, q.z, q.w))
            axes.append(np.array(q.to_matrix()))
        fields.append('%.8f' % (100.*cam.data.dof.focus_distance))
        rows.append('        {' + ','.join(fields) + '},')

        # Rebuild FK from the game's joint centres, then independently
        # compare projected palm landmarks against Blender's camera.
        fit_elbow = shoulder+axes[0] @ (joints[1]-joints[0])
        fit_wrist = fit_elbow+axes[1] @ (joints[2]-joints[1])
        max_mm = max(max_mm, 10.*np.linalg.norm(elbow-fit_elbow), 10.*np.linalg.norm(wrist-fit_wrist))
        for landmark in (origin[2], origin[2]+[3., -4., -1.], origin[2]+[5., -3., -3.]):
            actual = body.matrix_world @ bones[2].matrix @ rest[2] @ Vector(landmark*.01)
            v = world_to_camera_view(s, cam, actual)
            point = fit_wrist + axes[2] @ (bind[2].T @ (landmark-origin[2]))
            x, y, z = axes[3].T @ (point-fit_wrist-offset)
            assert x > 0. and v.z > 0.
            error = math.hypot((v.x-.5)*width-focal*y/x, (v.y-.5)*height-focal*z/x)
            max_pixels = max(max_pixels, error)
        if frame in (1, 72, 168):
            print(frame, 'wrist', wrist.round(4), 'camera offset', offset.round(4), flush=True)
    assert max_mm < .01 and max_pixels < .01, (max_mm, max_pixels)
    header = ['#pragma once', '#include "CoreMinimal.h"', '',
              '// Generated by Art/export_glove_stage.py. Sample frame 1 at index 0.',
              '// UE centimetres in actor-facing space. CameraOffset is relative to the posed wrist.',
              'namespace OrraGloveStage', '{',
              f'    inline constexpr int Count={len(rows)}, Width={width}, Height={height}, Fps=24;',
              f'    inline constexpr double Fov={fov:.12f};',
              '    struct FFrame', '    {',
              '        FVector Shoulder,Wrist,CameraOffset;',
              '        FQuat Upper,Forearm,Hand,Camera;',
              '        double Focus;', '    };',
              '    inline const FFrame Frames[Count] = {']
    if target is None:
        target = GAME/'Source'/'AliceSlop'/'OrraGloveStage.h'
    sample = """    inline FFrame AtFrame(double Frame)
    {
        // Source time is 1-based. The yard records this motion at 60 Hz.
        const double Sample=FMath::Clamp(Frame-1.,0.,double(Count-1));
        const int Index=int(Sample);
        if(Index==Count-1 || Sample==Index)return Frames[Index];
        const auto& A=Frames[Index];
        const auto& B=Frames[Index+1];
        const double T=Sample-Index;
        return {FMath::Lerp(A.Shoulder,B.Shoulder,T),FMath::Lerp(A.Wrist,B.Wrist,T),
            FMath::Lerp(A.CameraOffset,B.CameraOffset,T),FQuat::Slerp(A.Upper,B.Upper,T),
            FQuat::Slerp(A.Forearm,B.Forearm,T),FQuat::Slerp(A.Hand,B.Hand,T),
            FQuat::Slerp(A.Camera,B.Camera,T),FMath::Lerp(A.Focus,B.Focus,T)};
    }"""
    target.write_text('\n'.join(header+rows+['    };', sample, '}', '']))
    print(target.name, 'horizontal FOV', fov, 'max FK mm', max_mm, 'max reprojection px', max_pixels)


if __name__ == '__main__':
    export()
