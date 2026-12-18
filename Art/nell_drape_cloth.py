"""Final moving-garment contacts on Nell's baked free fibres.

Run correct(scene) once after the wet fibre bake. Coordinates and radii are in
metres in the moving hair object's frame. Only the Wind keys in the current
shot are written. No file saves and no changes to the rig or garment meshes.
"""
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

GARMENTS = ('body · Cotton lawn', 'body · Wine silk', 'body · Jacquard',
            'armR · Jacquard', 'armL · Jacquard')


def _read(key):
    p = np.empty((len(key.data), 3), 'f')
    key.data.foreach_get('co', p.ravel())
    return p.reshape(-1, 28, 3).astype(float)


def _surface(s, hair):
    """Cache topology only. Transform actual posed cloth vertices each frame."""
    deps = bpy.context.evaluated_depsgraph_get()
    faces = []
    pieces = []
    count = 0
    for name in GARMENTS:
        obj = s.objects[name]
        mesh = obj.evaluated_get(deps).data
        tri = np.empty((len(mesh.loop_triangles), 3), 'i')
        mesh.loop_triangles.foreach_get('vertices', tri.ravel())
        faces.append(tri + count)
        pieces.append((obj, np.empty((len(mesh.vertices), 3), 'f')))
        count += len(mesh.vertices)
    faces = np.concatenate(faces)
    vertices = np.empty((count, 3), 'f')

    def build():
        inv = hair.evaluated_get(deps).matrix_world.inverted()
        start = 0
        for obj, buf in pieces:
            posed = obj.evaluated_get(deps)
            posed.data.vertices.foreach_get('co', buf.ravel())
            matrix = np.asarray(inv @ posed.matrix_world, dtype='f')
            vertices[start:start+len(buf)] = buf @ matrix[:3, :3].T + matrix[:3, 3]
            start += len(buf)
        # Broad phase for the head, collar and shoulders. Retain triangles
        # touching this region, including their vertices outside the bounds.
        active = (vertices[:, 2] > -.28) & (abs(vertices[:, 1]) < .20)
        triangles = faces[active[faces].any(axis=1)]
        ids = np.flatnonzero(np.bincount(triangles.ravel(), minlength=count))
        remap = np.empty(count, 'i')
        remap[ids] = np.arange(len(ids))
        return BVHTree.FromPolygons(vertices[ids].tolist(), remap[triangles].tolist(), all_triangles=True)
    return build


def _slide(tree, a, edge, length, tangent, margin):
    """Intersect the link's sphere with a contact plane on the incoming side."""
    for _ in range(4):
        hit, normal, _, distance = tree.ray_cast(a, edge, length + margin)
        if hit is None:
            break
        if normal.dot(edge) > 0:
            normal.negate()
        height = (hit-a).dot(normal) + margin
        # Fall back to the preceding link for nearly head-on impacts.
        along = edge - edge.dot(normal)*normal
        if along.length < .20*length:
            along += .30*(tangent - tangent.dot(normal)*normal)
        if along.length < 1e-8:
            along = normal.orthogonal()
        height = min(.97*length, height)
        edge = normal*height + along.normalized()*(length**2 - height**2)**.5
    return edge


def _correct_frame(tree, pose, pin, offset, margin):
    result = pose.copy()
    lengths = np.linalg.norm(np.diff(pose, axis=1), axis=2)
    # Retain some prior sliding displacement in the head frame. Detached ends
    # ease back towards the wet solve instead of snapping back on release.
    target = pose + .68*offset
    for i in np.flatnonzero(pose[:, :, 2].min(axis=1) < -.030):
        first = max(pin[i], int(np.flatnonzero(pose[i, :, 2] < -.030)[0]))
        a = Vector(pose[i, first-1])
        tangent = a - Vector(pose[i, first-2])
        for j in range(first, pose.shape[1]):
            length = lengths[i, j-1]
            edge = Vector(target[i, j]) - a
            if edge.length < 1e-8:
                edge = tangent.copy()
            edge.length = length
            tangent = _slide(tree, a, edge, length, tangent, margin[i, j])
            a = a + tangent
            result[i, j] = a
    return result


def _settle(pose, delta):
    """Keep the wet solve intact. Filter only contact reactions across time.

    A collision with a fine pleat can switch supporting triangles in one
    frame. Spread that change across neighbouring poses and project back
    onto each link sphere, starting at the first affected station.
    """
    if len(pose) == 1:
        return pose + delta
    kernel = np.hanning(13)[1:-1]
    kernel /= kernel.sum()
    pad = len(kernel)//2
    # At the ends a reflected neighbourhood avoids extending a one-frame
    # collision over the entire warm-up.
    indices = np.pad(np.arange(len(pose)), pad, mode='reflect')
    out = pose.copy()
    for i, w in enumerate(kernel):
        out += w * delta[indices[i:i+len(pose)]]
    target = out.copy()
    for j in range(1, pose.shape[2]):
        start = out[:, :, j-1]
        rest = pose[:, :, j] - pose[:, :, j-1]
        edge = target[:, :, j] - start
        size = np.linalg.norm(edge, axis=2, keepdims=True)
        length = np.linalg.norm(rest, axis=2, keepdims=True)
        out[:, :, j] = start + np.where(size > 1e-10, edge * (length/np.maximum(size, 1e-10)), rest)
    return out


def correct(s, frames=None):
    """Solve in chronological order. A frame subset is for isolated QA probes."""
    hair = s.objects['Nell · Free fibres']
    blocks = hair.data.shape_keys.key_blocks
    rest = _read(blocks['Basis'])
    # Match the combed sections in nell_drape.guides, including the root tangent.
    pin = np.clip(np.where(rest[:, :, 2] < .034, np.arange(28), 25).min(axis=1), 2, 25)
    radii = np.array([[p.radius for p in c.points] for c in hair.data.splines])
    margin = .00030 + hair.data.bevel_depth*radii
    if frames is None:
        frames = range(s.frame_start, s.frame_end+1)
    keys = [(f, blocks['Wind %05d' % f]) for f in frames]
    old = s.frame_current, s.frame_subframe
    build = _surface(s, hair)
    peak = moved = 0.
    raw = np.stack([_read(key) for _, key in keys])
    delta = np.zeros_like(raw)
    boundaries = [0]
    try:
        for i, (f, key) in enumerate(keys):
            s.frame_set(f)
            if i and keys[i-1][0]+1 != f:
                boundaries.append(i)
            offset = delta[i-1] if i > boundaries[-1] else np.zeros_like(rest)
            q = _correct_frame(build(), raw[i], pin, offset, margin)
            delta[i] = q - raw[i]
            # Leave every untouched link and pinned station exactly as authored.
            delta[i, np.linalg.norm(delta[i], axis=2) < 1e-7] = 0.
        boundaries.append(len(keys))
        output = np.empty_like(raw, dtype='f')
        for lo, hi in zip(boundaries, boundaries[1:]):
            output[lo:hi] = _settle(raw[lo:hi], delta[lo:hi])
        for i, q in enumerate(output):
            before = np.linalg.norm(np.diff(raw[i], axis=1), axis=2)
            after = np.linalg.norm(np.diff(q.astype(float), axis=1), axis=2)
            peak = max(peak, np.max(abs(before-after))*1000)
            moved = max(moved, np.max(np.linalg.norm(q-raw[i], axis=2))*1000)
            if not np.isfinite(q).all() or peak > .00025:
                raise ValueError(f'Invalid cloth solve at frame {keys[i][0]}, stretch {peak} mm')
        for (_, key), q in zip(keys, output):
            key.data.foreach_set('co', q.ravel())
        hair.data.update_tag()
    finally:
        s.frame_set(old[0], subframe=old[1])
    print('Cloth contact', len(keys), 'frames, peak length error mm', peak, 'peak offset mm', moved, flush=True)
    return dict(peak_stretch_mm=peak, peak_offset_mm=moved)
