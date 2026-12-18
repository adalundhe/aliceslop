"""Fit the open crown sheets and continue the frontal wisps around both temples.

Works in the authored head space. The two banks have different departure
angles and elevations. Never mirror one side or attach hair to world axes.
"""
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from nell_lock_guides import _grid, _rest, _sections

KEY = 'Temple contact'
PER_SIDE = 320
KNOTS = 9
# Follow the narrow return between the part and the outer right-hand bank
# in the front view. Rest coordinates in mm, projected onto the posed scalp.
RETURN = np.array([(69.71,40.88,78.32),(68.86,42.01,76.06),(67.98,43.14,73.81),
                   (66.95,44.48,70.91),(65.64,46.07,67.99),(64.63,47.42,65.08),
                   (63.47,49.02,61.84),(62.67,50.63,58.)])*.001


def install(scene):
    crown = scene.objects['head · Chestnut.001']
    roots = scene.objects['Nell · Feathered roots']
    if KEY in crown.data.shape_keys.key_blocks:
        assert roots.get(KEY) == PER_SIDE * 2
        return
    face = scene.objects['Nell | Face controls']
    skin = scene.objects['head · Complexion']
    graph = bpy.context.evaluated_depsgraph_get()
    # Evaluate the real skin after the rig and invert the bone parent of the
    # short hairs. This also works in the Turn file with the neck rotated.
    local = roots.matrix_world.inverted() @ skin.matrix_world
    posed = skin.evaluated_get(graph).data
    coords = np.empty((len(posed.vertices), 3), 'f')
    posed.vertices.foreach_get('co', coords.ravel())
    matrix = np.asarray(local)
    points = coords @ matrix[:3,:3].T + matrix[:3,3]
    tree = BVHTree.FromPolygons(points.tolist(), [p.vertices[:] for p in posed.polygons])
    def contact(point):
        direction = Vector((point[0], point[1], 0.)).normalized()
        hit, normal, _, _ = tree.ray_cast(Vector(point)+direction*.015, -direction, .030)
        if hit is None:
            raise ValueError(f'Temple root missed the scalp at {point}')
        if normal.dot(direction) < 0:
            normal.negate()
        return np.array(hit), np.array(normal)
    rest, xyz = _rest(crown, face)
    parts, station, u = _sections(crown.data, rest)
    delta = np.zeros_like(xyz)
    rng = np.random.default_rng(29071)
    sweep = np.random.default_rng(9805)
    banks = 0
    for ids, k, n in parts:
        if k != 39:
            continue
        grid = _grid(ids, k, n, station, u)
        bank = xyz[grid]
        # Keep the central part and earlines intact. Distribute the root
        # correction over three stations. Move every seam copy together.
        y = abs(bank[0,:,1])
        edge = np.clip(np.minimum((y-.036)/.009, (.063-y)/.005), 0., 1.)
        edge[bank[0,:,0]<.040] = 0.
        offsets = np.zeros((k,3))
        for col in np.flatnonzero(edge):
            p = bank[0,col]
            q, normal = contact(p)
            offsets[col] = (q-.00016*normal-p)*edge[col]
        row = station[ids]
        column = np.rint(u[ids]*k).astype(int)
        delta[ids] = offsets[column]*np.interp(row,[0,1,2,3],[1.,.62,.22,0.])[:,None]
        fitted = bank+delta[grid]
        cols = np.flatnonzero((y>.039)&(y<.061)&(bank[0,:,0]>.040))
        assert len(cols)>=3 and np.all(np.diff(cols)==1)
        banks += 1
        # Stagger the emergence of short hairs in the spaces between the
        # longer shafts. Their tips follow the actual bank's tangent.
        for i in range(PER_SIDE):
            x = cols[0]+(cols[-1]-cols[0])*(i+rng.random())/PER_SIDE
            col = int(x)
            a,b = fitted[:2,col]*(1.-(x-col))+fitted[:2,col+1]*(x-col)
            along = (b-a)/np.linalg.norm(b-a)
            side = fitted[0,col+1]-fitted[0,col]
            side /= np.linalg.norm(side)
            start = rng.uniform(.0006,.0062)
            length = start+rng.uniform(.003,.008)
            arc = rng.uniform(.0008,.0031)
            turn = rng.uniform(-.0016,.0016)
            spline = roots.data.splines.new('POLY')
            spline.points.add(KNOTS-1)
            spline.material_index = int(rng.choice([0,0,0,1,1,2,3]))
            radius = rng.uniform(.43,.91)
            # Spread a portion of the upper fringe down to the inner edge
            # of the temple. Retain the bank and all loose, simulated hairs.
            if a[1]>0 and (i*9)%20<9:
                u0 = (i+sweep.random())/PER_SIDE
                f = (len(RETURN)-1)*u0
                a = RETURN[int(f)]*(1-f%1)+RETURN[int(f)+1]*(f%1)
                a += sweep.uniform([0,-.0013,-.0016],[0,.0015,.0016])
                along = sweep.uniform([-.007,.0038,.006],[ -.003,.0078,.011])
                side = np.array([0.,1.,-.36])
                start,length = 0.,1.
                radius *= .69+.42*np.sin(u0*np.pi)
            for j, pt in enumerate(spline.points):
                t = j/(KNOTS-1)
                p = a+along*(t*length-start)+side*turn*np.sin(t*np.pi)
                q, normal = contact(p)
                pt.co = (*(q+normal*(-.0001+arc*t**1.42)),1.)
                pt.radius = radius*(.76+.24*np.sin(j*.53))*(1.-.95*t*t)
    assert banks==2 and np.max(np.abs(delta))<.006, (banks, np.max(np.abs(delta)))
    key = crown.shape_key_add(name=KEY,from_mix=False)
    basis = np.asarray(crown.matrix_world.inverted() @ face.matrix_world)[:3,:3]
    key.data.foreach_set('co',(rest+delta@basis.T).astype('f').ravel())
    key.value = 1.
    roots[KEY] = PER_SIDE*2
    bpy.context.view_layer.update()
    print('Temple roots', roots[KEY], 'maximum bank adjustment mm', np.linalg.norm(delta,axis=1).max()*1000,flush=True)
