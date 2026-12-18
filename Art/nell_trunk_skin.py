"""Weight Quiet's garments after splitting the connected trunk in edit mode.

The six original body meshes share a 1/512-quantised pelvis–spine boundary.
Only the combined lumbar + ribs budget changes ownership. In particular the
collar still uses its original neck and cervical masks and the belt retains
its pelvis attachment. Coordinates are measured in armature bind metres.
"""
import numpy as np
from nell_load import fibres

LUMBAR = ('lumbar',) + tuple('lumbar.%02d'%i for i in range(4,0,-1))
THORACIC = ('ribs',) + tuple('thoracic.%02d'%i for i in range(11,0,-1))
CHAIN = LUMBAR + THORACIC
UNITS = 2048  # four subdivisions of each original unit, all exactly binary


def _centres(arm):
    bones = [arm.data.bones[name] for name in CHAIN]
    for a,b in zip(bones,bones[1:]):
        if b.parent != a or (a.tail_local-b.head_local).length > 1.e-5:
            raise ValueError('Expected adjacent trunk bones at '+b.name)
    return np.array([.5*(b.head_local.z+b.tail_local.z) for b in bones])


def _partition(z,centres):
    """Clamped cubic B-spline in physical height, with four local influences.

    One continuous field across the lumbar/thoracic junction avoids a hinge
    from redistributing each old weight separately. Straight height keeps
    adjacent panels and stitching registered at each shared seam.
    """
    knots = np.r_[np.repeat(centres[0],4),centres[2:-2],np.repeat(centres[-1],4)]
    z = np.clip(z,knots[0],np.nextafter(knots[-1],-np.inf))
    i = np.searchsorted(knots,z,side='right')-1
    basis = np.zeros((len(i),4))
    basis[:,0] = 1.
    for k in range(1,4):
        carry = 0.
        for j in range(k):
            high = knots[i+j+1]
            low = knots[i+j+1-k]
            v = basis[:,j]/(high-low)
            basis[:,j] = carry+(high-z)*v
            carry = (z-low)*v
        basis[:,k] = carry
    return i[:,None]+np.arange(-3,1),basis


def _metal_heights(ob,p):
    # Weld shading splits for island discovery only. The placket buttons
    # each have independent caps, bezels and bases within 3.2 mm. The two
    # rows are over 10 mm apart. Adjacent chain links remain independent.
    ids = fibres(ob,p)
    centre = np.array([p[k].mean(axis=0) for k in ids])
    dist = np.linalg.norm(centre[:,None]-centre[None,:],axis=2)
    root = np.arange(len(ids))
    for a,b in zip(*np.where(np.triu(dist < .0038,1))):
        root[root==root[b]] = root[a]
    height = np.empty(len(p))
    for i in np.unique(root):
        group = np.concatenate([ids[j] for j in np.flatnonzero(root==i)])
        height[group] = p[group,2].mean()
    return height


def _mass(ob):
    indices = {g.index for g in ob.vertex_groups if g.name in ('lumbar','ribs')}
    return np.fromiter((sum(g.weight for g in v.groups if g.group in indices)
                        for v in ob.data.vertices),dtype=float,count=len(ob.data.vertices))


def _redistribute(ob,arm,centres):
    mass = _mass(ob)
    ids = np.flatnonzero(mass>0)
    if not len(ids):return
    budget = np.rint(mass[ids]*UNITS).astype(np.int32)
    if np.any(budget/UNITS!=mass[ids]):
        raise ValueError('Unexpected spine weight precision on '+ob.name)
    p = np.empty((len(mass),3),dtype='f')
    ob.data.vertices.foreach_get('co',p.ravel())
    matrix = np.array(arm.matrix_world.inverted()@ob.matrix_world)
    p = p@matrix[:3,:3].T+matrix[:3,3]
    if ob.name=='body · Patinated brass':
        h = _metal_heights(ob,p)
    elif ob.name=='body · Moonstone':
        # The jewel and its backing share the upper attachment of the brooch.
        h = np.full(len(p),p[:,2].mean())
    else:
        h = p[:,2]
    columns,basis = _partition(h[ids],centres)
    # Quantise cumulative boundaries. Residuals stay in the same vertex,
    # and existing non-spine weights never enter a normalisation pass.
    edges = np.rint(np.cumsum(basis,axis=1)*budget[:,None]).astype(np.int32)
    amount = np.diff(edges,axis=1,prepend=0)
    assert np.all(amount>=0) and np.array_equal(amount.sum(axis=1),budget)
    for j,name in enumerate(CHAIN):
        group = ob.vertex_groups.get(name)
        if group:
            group.remove(ids.tolist())
        row,col = np.nonzero((columns==j)&(amount>0))
        if not len(row):continue
        if group is None:group = ob.vertex_groups.new(name=name)
        values = amount[row,col]
        order = np.argsort(values)
        for chunk in np.split(order,1+np.flatnonzero(np.diff(values[order]))):
            group.add(ids[row[chunk]].tolist(),float(values[chunk[0]])/UNITS,'REPLACE')
    ob.data.update()


def install(scene):
    arm = scene.objects['Nell · Performance']
    centres = _centres(arm)
    for ob in scene.objects:
        if ob.type!='MESH':continue
        if not any(m.type=='ARMATURE' and m.object==arm for m in ob.modifiers):continue
        if not any(name in ob.vertex_groups for name in ('lumbar','ribs')):continue
        _redistribute(ob,arm,centres)
