"""Nell's hidden nail return. Public geometry uses Maya object-space centimetres.

The visible nail lip, sleeve, skin and all joint endpoints stay fixed.
Nail topology belongs to the authored asset, not the engine mesh reader.
"""
from dataclasses import dataclass
import hashlib

import numpy as np


STRIDE = 4043
SKIN = 5 * STRIDE
DIGITS = ('Thumb', 'Index', 'Middle', 'Ring', 'Little')
PLATES = np.arange(SKIN).reshape(5, STRIDE)[:, -323:]
RETURNS = PLATES[:, -17:]
# SHA-256 of the measured NH01 skin run as little-endian uint32 corner IDs.
# Both sides have 40,060 triangles but their order differs.
CORNERS = {
    'L': 'c579c606a08f5563b00e1e04c127b1b241ca5f5bbb7f973d1ed51ba9d70d2110',
    'R': 'f5951a6b33e7503e53f306fa76fe27f8e41d58b65a92fd78a568b4e56922bcf2',
}


@dataclass(frozen=True)
class Fit:
    points: np.ndarray
    normals: np.ndarray
    moved: np.ndarray
    affected: np.ndarray


def require(condition, problem):
    if not condition:
        raise ValueError(problem)


def length(p):
    return np.linalg.norm(p, axis=-1)


def unit(p):
    d = length(p)
    require(np.all(d > 1.e-8), 'Degenerate profile')
    return p / d[..., None]


def crown(rings, reverse=False):
    # Seal the end in the ray test only. A diagonal change on a folded
    # quad affects the support distance, so consider both triangulations.
    a, b = rings[73:-1], rings[74:]
    grid = np.stack([a, b, np.roll(b, -1, 1), np.roll(a, -1, 1)], 2).reshape(-1, 4, 3)
    lines = [[0, 1, 3], [1, 2, 3]] if reverse else [[0, 1, 2], [0, 2, 3]]
    rim = rings[-1]
    cap = np.stack([rim, np.roll(rim, -1, 0), np.broadcast_to(rim.mean(0), rim.shape)], 1)
    return np.concatenate([grid[:, lines].reshape(-1, 3, 3), cap])


def distance(rings, row):
    """Signed distance along the outgoing ray from an interior pad station."""
    centre = rings[84].mean(0)
    ray = unit(row-centre)

    def shell(tri):
        a, b, c = (tri-centre).transpose(1, 0, 2)
        # For a positive ray through a triangle, its three barycentric
        # coefficients have the sign of the determinant.
        bc, ca, ab = np.cross(b, c), np.cross(c, a), np.cross(a, b)
        det = np.sum(a*bc, axis=1)
        w = (ray @ np.concatenate([bc, ca, ab]).T).reshape(len(ray), 3, -1)
        positive = np.min(w * np.sign(det)[None, None], axis=1) >= -1.e-8
        den = np.sum(w, axis=1)
        t = np.divide(det, den, out=np.zeros_like(den), where=np.abs(den) > 1.e-9)
        hit = np.where(positive, t, 0.).max(1)
        require(np.all(hit > 0.), 'Nail return outside terminal support')
        return length(row-centre) - hit

    return ray, np.stack([shell(crown(rings, diag)) for diag in (False, True)])


def reshape(rings, plate):
    require(rings.shape == (93, 40, 3) and plate.shape == (19, 17, 3), 'Changed finger topology')
    require(np.isfinite(rings).all() and np.isfinite(plate).all(), 'Invalid authored coordinates')
    ray, intervals = distance(rings, plate[-1])
    # Retain the shoulders and all preceding rows, including the rounded
    # distal lip. Seat the return 0.18 mm into soft skin.
    movement = np.maximum(0., .18 + intervals.max(0))
    require(movement.max() < 2.5, 'Unexpected return excursion')
    result = plate.copy()
    result[-1] -= movement[:, None] * ray
    return result


def panels(points):
    require(points.shape == (5*4043, 3), 'Changed hand topology')
    for group in points.reshape(5, 4043, 3):
        yield group[:3720].reshape(93, 40, 3), group[3720:].reshape(19, 17, 3)


def verify(rings, plate):
    a, b = plate[-1, :-1], plate[-1, 1:]
    row = np.vstack([a + t*(b-a) for t in (0., .25, .5, .75, 1.)])
    _, depth = distance(rings, row)
    require(np.max(depth) <= -.10, 'Underside still open')
    axis = unit(rings[90].mean(0) - rings[74].mean(0))
    reach = (plate @ axis).max() - (rings[70:] @ axis).max()
    require(1. < reach < 2.2, 'Free edge outside the existing Night limits')
    return reach, np.max(depth)


def topology(side, triangles):
    f = np.asarray(triangles)
    require(side in CORNERS and f.shape == (40060, 3) and f.dtype.kind in 'iu', 'Wrong hand topology')
    require(f.min() == 0 and f.max() == SKIN-1, 'Hand ID outside skin')
    digest = hashlib.sha256(f.astype('<u4').tobytes()).hexdigest()
    require(digest == CORNERS[side], f'Skin_{side} changed triangle order or winding')
    return f[(f[:, 0] % STRIDE) >= 3720]


def area_normals(points, faces):
    a, b, c = faces.T
    area = np.cross(points[b]-points[a], points[c]-points[a])
    accum = np.zeros_like(points)
    for col in faces.T:
        np.add.at(accum, col, area)
    return accum, area


def fit(side, points_cm, normals, triangles):
    """Exact NH01 index order, with XZY applied to positions and directions."""
    faces = topology(side, triangles)
    p = np.asarray(points_cm, dtype=float)
    n = np.asarray(normals, dtype=float)
    require(p.shape == n.shape == (SKIN, 3), 'Expected the full skin panel')
    require(np.isfinite(p).all() and np.isfinite(n).all(), 'Non-finite surface')
    require(np.all(np.abs(length(n)-1.) < .0001), 'Invalid bind normals')
    require(np.all(p[PLATES, 2] * (-1 if side == 'L' else 1) > 0), 'Wrong side or basis')
    source, old_area = area_normals(p, faces)
    require(length(unit(source[PLATES])-n[PLATES]).max() < .0005, 'Stale keratin normals')
    fitted = p.copy()
    for i, (skin, nail) in enumerate(panels(p * 10.)):
        updated = reshape(skin, nail)
        verify(skin, updated)
        fitted[RETURNS[i]] = updated[-1] * .1

    # Preserve untouched values bit for bit, including already inset vertices.
    moved = np.flatnonzero(length(fitted-p) > 1.e-8)
    require(len(moved) and np.isin(moved, RETURNS).all(), 'Missing or misplaced return')
    keep = np.ones(len(p), bool)
    keep[moved] = False
    fitted[keep] = p[keep]
    changed = np.unique(faces[np.any(~keep[faces], axis=1)])
    dest, new_area = area_normals(fitted, faces)
    require((unit(old_area) * unit(new_area)).sum(1).min() > .94, 'Fold in return triangles')
    authored = n.copy()
    authored[changed] = unit(dest[changed])
    return Fit(fitted, authored, moved, changed)


def _mesh(path):
    from maya.api import OpenMaya as om
    selected = om.MSelectionList()
    selected.add(path)
    dag = selected.getDagPath(0)
    require(dag.hasFn(om.MFn.kMesh), 'Missing skin mesh ' + path)
    return om.MFnMesh(dag)


def locked_normals(mesh):
    """Read the actual corner vectors. A computed vertex average can ignore
    user normals. Every registered vertex has a single authored direction.
    """
    from maya.api import OpenMaya as om
    counts, corners = mesh.getVertices()
    lens, ids = mesh.getNormalIds()
    require(np.array_equal(counts,lens), 'Missing normal assignments')
    channel = np.array([(x.x,x.y,x.z) for x in mesh.getNormals(om.MSpace.kObject)])
    slot = np.asarray(corners)
    raw = channel[np.asarray(ids)]
    n = np.full((mesh.numVertices, 3), np.nan)
    n[slot] = raw
    require(np.isfinite(n).all() and np.allclose(n[slot],raw,atol=1.e-6,rtol=0.), 'Split normal at shared site')
    return n


def _read(mesh):
    from maya.api import OpenMaya as om

    def xyz(rows):
        return np.asarray([(p.x, p.y, p.z) for p in rows], dtype=float)

    counts, corners = mesh.getVertices()
    require(len(counts) == 40060 and np.all(np.asarray(counts) == 3), 'Non-triangular source')
    p = xyz(mesh.getPoints(om.MSpace.kObject))
    n = locked_normals(mesh)
    return p, n, np.asarray(corners, dtype='<i4').reshape(-1, 3)


def _chart(mesh):
    """Fingerprint the unmodified corner assignment as well as UV coordinates."""
    sets = {}
    for name in mesh.getUVSetNames():
        counts, ids = mesh.getAssignedUVs(name)
        u, v = mesh.getUVs(name)
        if len(ids) == 0:
            continue
        require(len(ids) == 3*40060 and len(u) == len(v), 'Incomplete skin chart')
        data = hashlib.sha256()
        for field, dtype in ((counts, '<i4'), (ids, '<i4'), (u, '<f4'), (v, '<f4')):
            data.update(np.asarray(field, dtype=dtype).tobytes())
        sets[name] = data.digest()
    require(sets, 'No skin chart')
    return sets


def _normals(mesh, result):
    from maya.api import OpenMaya as om
    ids = result.affected.tolist()
    vectors = [om.MVector(*value) for value in result.normals[ids]]
    mesh.lockVertexNormals(ids)
    mesh.setVertexNormals(vectors, ids, om.MSpace.kObject)
    mesh.updateSurface()


def field(label,mesh,result):
    actual=locked_normals(mesh)
    d=length(actual-result.normals)
    locks=mesh.getNormalIds()[1]
    k=np.asarray(locks)[np.asarray(mesh.getVertices()[1])==d.argmax()]
    print(label, "max",d.max(),"count",sum(d>.0001),"at",int(d.argmax()),
          "locks",sorted(set(mesh.isNormalLocked(int(n)) for n in k)),
          "got",actual[d.argmax()],"expected",result.normals[d.argmax()],flush=True)
    return d.max()


def author(side):
    """Call once at bind after UVs and locks, before skin and corrective drivers.

    The fit is a live, independent local-space target. The correct neutral
    normal field is attached to the pre-skin mesh so skinCluster transports
    it along with the original locked field. No history is deleted or baked.
    """
    from maya import cmds
    from maya.api import OpenMaya as om

    require(side in CORNERS, 'Select L or R')
    group = '|Nell|Hands|Hand_' + side
    base = group + '|Skin_' + side
    shape = base + '|Skin_' + side + 'Shape'
    target = 'NailReturn_' + side
    node = 'NailFit_' + side
    require(cmds.objExists(shape) and not cmds.objExists(node) and not cmds.objExists(target),
            'Missing bare skin or duplicate nail fit')
    require(not cmds.listConnections(shape + '.inMesh', source=True, destination=False),
            'Author on the undriven mesh before deformation')
    src = _mesh(shape)
    chart = _chart(src)
    points, normals, faces = _read(src)
    result = fit(side, points, normals, faces)
    selection = om.MGlobal.getActiveSelectionList()
    try:
        # Update the affected one-ring only. Smooth surface normals on the
        # adjacent lip are influenced by the fold even though it cannot move.
        _normals(src, result)
        field('source',_mesh(shape),result)
        duplicate, = cmds.duplicate(base, name=target, returnRootsOnly=True)
        goal, = cmds.listRelatives(duplicate, shapes=True, noIntermediate=True, fullPath=True)
        dst = _mesh(goal)
        vertices = dst.getPoints(om.MSpace.kObject)
        for idx in result.moved.tolist():
            vertices[idx] = om.MPoint(*result.points[idx])
        dst.setPoints(vertices, om.MSpace.kObject)
        _normals(dst, result)
        field('goal',_mesh(goal),result)
        cmds.setAttr(duplicate + '.visibility', False)
        driver, = cmds.blendShape(duplicate, base, name=node, frontOfChain=True,
                                  origin='local', topologyCheck=True)
        require(driver == node, 'Unexpected nail driver')
        weight = driver + '.weight[0]'
        cmds.setAttr(weight, 0.)
        original = _mesh(shape)
        rest = _read(original)[0]
        field('off',original,result)
        require(length(rest-points).max() < 2.e-5, 'Off state retained a position change')
        cmds.setAttr(weight, 1.)
        active = _mesh(shape)
        p, n, triangles = _read(active)
        require(np.array_equal(triangles, faces) and _chart(active) == chart, 'Changed topology or UVs')
        require(length(p-result.points).max() < 2.e-5, 'Maya target differs from measured fit')
        if field('active',active,result) >= .0001:
            print("Filter normal controls",cmds.listAttr(node,string="*ormal*"))
            if cmds.attributeQuery("deformUserNormals",node=node,exists=True):
                cmds.setAttr(node+".deformUserNormals",False)
                field('no double transport',_mesh(shape),result)
            if field('check',_mesh(shape),result) >= .0001:
                # Only direction assignment is driven by the fit's actual output.
                # Preserve every vertex and corner address, independent of UV.
                cmds.transferAttributes(duplicate,base,transferPositions=0,transferNormals=1,
                                        transferUVs=0,transferColors=0,sampleSpace=4,
                                        name='FoldNormals_'+side)
                field('component transfer',_mesh(shape),result)
        p,n,triangles=_read(_mesh(shape))
        require(length(n-result.normals).max() < .0001, 'Lost locked bind normals')
        for skin, plate in panels(10.*p):
            verify(skin, plate)
        print(node, len(result.moved), 'return sites,', len(result.affected), 'one-ring normals')
    finally:
        om.MGlobal.setActiveSelectionList(selection)
    return result


