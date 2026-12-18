"""Project the evaluated surfaces of the Listening take into the 2x detail pass.

Run in Blender. The data in the supplied scratch directory is disposable.
Stable triangle and vertex indices let the resolve follow material points
directly, even when neighbouring hairs have different velocities.
"""
import sys
from pathlib import Path
import bpy
import numpy as np

BLOCK, GROOM, PIN, EYE, CLOTH, FIBRE = range(6)
SURFACES = {
    'head · Complexion': BLOCK, 'head · Vermilion': BLOCK, 'head · Skin': BLOCK,
    'head · Cornea': EYE, 'head · Chestnut': GROOM, 'head · Chestnut.001': GROOM,
    'head · Patinated brass': PIN, 'head · Moonstone': PIN,
    'body · Jacquard': CLOTH, 'body · Wine silk': CLOTH,
    'body · Cotton lawn': CLOTH, 'body · Patinated brass': PIN, 'body · Moonstone': PIN,
    'armL · Jacquard': CLOTH, 'armR · Jacquard': CLOTH,
}


def project(obj, proj, w, h, v):
    matrix = np.asarray(proj @ obj.matrix_world, np.float32)[[0, 1, 3]]
    p = v @ matrix[:, :3].T + matrix[:, 3]
    if (w,h) in ((768,912),(992,1120),(1368,1284)):
        p[:, 0] = .5*w*(p[:, 0]/p[:, 2]+1)-.5
        p[:, 1] = .5*h*(1-p[:, 1]/p[:, 2])-.5
    else:
        p[:, 0] = w*p[:, 0]/p[:, 2] + (w - 2*368 - .5)
        p[:, 1] = -h*p[:, 1]/p[:, 2] + (h - 2*48 - .5)
    return p


def ribbons(p):
    # Only for identifying pixels covered by the reconstruction filter.
    # Never enlarge the rendered or simulated hair. Paired station indices
    # keep the motion of a free tip independent from the lock behind it.
    tangent = np.gradient(p[:, :, :2], axis=1)
    t = tangent / np.maximum(1e-6, np.linalg.norm(tangent, axis=2, keepdims=True))
    xy = t[:, :, ::-1] * np.array([1.15, -1.15], np.float32)
    strips = np.repeat(p[:, :, None, :], 2, axis=2)
    strips[:, :, 0, :2] += xy
    strips[:, :, 1, :2] -= xy
    return strips


def write_sequence(scene, folder):
    folder.mkdir(parents=True, exist_ok=True)
    w, h = scene.render.resolution_x, scene.render.resolution_y
    if (w, h, scene.frame_start, scene.frame_end) not in ((1008,1288,97,288),(768,912,129,236),(992,1120,129,180),(1368,1284,140,199)):
        raise ValueError('Expected the Listening or Turn camera and frame range')
    topology, sizes = [], {}
    free = scene.objects['Nell · Free fibres']
    roots = scene.objects['Nell · Feathered roots']
    root_points = np.asarray([point.co[:3] for curve in roots.data.splines
                              for point in curve.points], np.float32)
    for f in range(scene.frame_start, scene.frame_end+1):
        scene.frame_set(f)
        deps = bpy.context.evaluated_depsgraph_get()
        cam = scene.camera.evaluated_get(deps)
        proj = cam.calc_matrix_camera(deps, x=w, y=h) @ cam.matrix_world.inverted()
        # Project directly to the coordinate system of pixel centres in the
        # supersampled crop. W in clip space equals the camera depth in metres.
        offset = 0
        with (folder / ('projection%04d.bin' % f)).open('wb') as out:
            for name, surface in SURFACES.items():
                obj = scene.objects[name].evaluated_get(deps)
                mesh = obj.data
                n = len(mesh.vertices)
                if name not in sizes:
                    tri = np.empty((len(mesh.loop_triangles), 3), np.int32)
                    mesh.loop_triangles.foreach_get('vertices', tri.ravel())
                    topology.append(np.column_stack((tri+offset, np.full(len(tri), surface, np.int32))))
                    sizes[name] = n
                elif sizes[name] != n:
                    raise ValueError('Vertex count changed at %s on %s' % (f, name))
                v = np.empty((n, 3), np.float32)
                mesh.vertices.foreach_get('co', v.ravel())
                project(obj, proj, w, h, v).tofile(out)
                offset += n
            key = free.data.shape_keys.key_blocks['Wind %05d' % f]
            if abs(key.value - 1) > 1e-5:
                raise ValueError('Expected the baked wind pose at frame %d' % f)
            tips = np.empty((len(key.data), 3), np.float32)
            key.data.foreach_get('co', tips.ravel())
            for obj, coords, steps in ((free, tips, 28), (roots, root_points, 9)):
                p = project(obj.evaluated_get(deps), proj, w, h, coords).reshape(-1, steps, 3)
                if f == scene.frame_start:
                    starts = np.arange(0, len(coords)*2, 2, dtype=np.int32).reshape(-1, steps)
                    idx = starts[:, :-1].reshape(-1, 1, 1) + offset
                    tri = (idx + np.array([[0, 1, 2], [2, 1, 3]], np.int32)).reshape(-1, 3)
                    topology.append(np.column_stack((tri, np.full(len(tri), FIBRE, np.int32))))
                ribbons(p).tofile(out)
                offset += len(coords)*2
        if f == scene.frame_start:
            np.vstack(topology).tofile(folder/'topology.bin')
            print('Projected vertices', offset, flush=True)
        if f % 48 == 0:
            print('Projected frame', f, flush=True)


if __name__ == '__main__':
    if '--window' in sys.argv:
        sys.path.insert(0,str(Path(__file__).resolve().parent))
        import nell_window_study
        nell_window_study.portrait(bpy.context.scene)
    if '--macro' in sys.argv:
        sys.path.insert(0,str(Path(__file__).resolve().parent))
        import nell_drape_turn
        nell_drape_turn.close(bpy.context.scene)
    write_sequence(bpy.context.scene, Path(sys.argv[sys.argv.index('--')+1]))
