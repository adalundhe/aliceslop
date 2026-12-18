"""Distributed corrective shapes, garment strain and independent hanging pieces."""
import bpy
import numpy as np
from mathutils import Vector
from nell_admission_fit import coordinates,add,control
from nell_tissue import g,ramp,driver

def fibres(ob,p):
    # UV and shading splits may occupy one point. Recover islands before adding motion.
    _,back=np.unique(p,axis=0,return_inverse=True)
    back=back.ravel()
    edges=np.empty((len(ob.data.edges),2),dtype='i')
    ob.data.edges.foreach_get('vertices',edges.ravel())
    a,b=back[edges].T
    root=np.arange(back.max()+1)
    for _ in range(60):
        x,y=root[a],root[b]
        if np.array_equal(x,y):break
        np.minimum.at(root,np.maximum(x,y),np.minimum(x,y))
        root=root[root]
    assert np.array_equal(root[a],root[b])
    group=root[back]
    order=np.argsort(group)
    return np.split(order,np.flatnonzero(np.diff(group[order]))+1)

def hair(body,face):
    ob=bpy.data.objects['head · Chestnut']
    p,d,R=coordinates(ob,face)
    strands=[]
    for ids in fibres(ob,p):
        v=d[ids]
        # Eyes, brows and wet rims share the material.
        if np.min(v[:,2])>1562 and np.min(v[:,0])>37 and max(abs(v[:,1]))<57:continue
        extent=np.ptp(v,axis=0)
        if np.linalg.norm(extent)<15 or max(v[:,2])<1200:continue
        strands.append(ids)
    rng=np.random.default_rng(713)
    field=np.zeros((6,len(p),3),dtype='f')
    for ids in strands:
        v=d[ids]
        lo,hi=min(v[:,2]),max(v[:,2])
        # First authored ring is at the root. Use the higher end for the long lengths.
        start=v[np.argmin(ids)]
        end=v[np.argmax(ids)]
        if hi-lo>36 and start[2]<end[2]:start=end
        along=np.linalg.norm(v-start,axis=1)
        length=max(along)
        u=along/max(1.,length)
        if hi-lo>30:u=.34*u+.66*(hi-v[:,2])/(hi-lo)
        gain=ramp(0,.97,u)**1.45
        side=1 if start[1]>0 else -1
        # Fine ends can part company with the heavier shared guides.
        amp=min(9.,length*.061)*rng.uniform(.58,1.25)
        phase=rng.uniform(-2.8,2.8)
        independent=rng.uniform(.31,.84) if len(ids)<320 else .16
        vec=np.array([.36*side,.89,.16*side])
        if start[0]>30:vec=np.array([.15,1.,.09*side])
        arc=gain[:,None]*amp*vec
        field[0,ids]=arc
        field[1,ids]=gain[:,None]*amp*np.array([.53,.15*side,.37])
        phase=phase+1.45*u
        for k,fn in enumerate((np.cos,np.sin)):
            field[k+2,ids]=arc*independent*fn(phase)[:,None]
            field[k+4,ids]=arc*independent*fn(phase*1.71)[:,None]*u[:,None]*.58
    print('Separate moving hair islands',len(strands),flush=True)
    body['Hair islands']=len(strands)
    for data,tag in zip(field,['Air across','Air lift','Wisp A','Wisp B','Tip A','Tip B']):
        control(body,tag,'Free-fibre displacement over the three long guide chains.')
        add(ob,p,data@R,tag,body)

def bind_pendants(body,face):
    # The two lower pieces are rigid bodies with separate hinges at the hoops.
    bpy.ops.object.select_all(action='DESELECT')
    body.select_set(True);bpy.context.view_layer.objects.active=body
    bpy.ops.object.mode_set(mode='EDIT')
    for s,side in [(1,'.L'),(-1,'.R')]:
        b=body.data.edit_bones.new('drop'+side)
        b.parent=body.data.edit_bones['head']
        b.head=face.matrix_world@Vector((.006,s*.071,-.027))
        b.tail=b.head+Vector((0,0,-.019))
    bpy.ops.object.mode_set(mode='OBJECT')
    for name in ['Moonstone','Patinated brass']:
        ob=bpy.data.objects['head · '+name]
        p,d,R=coordinates(ob,face)
        parts=fibres(ob,p)
        for s,side in [(1,'.L'),(-1,'.R')]:
            ids=[idx for idx in parts if np.mean(d[idx,1])*s>0 and np.mean(d[idx,2])<1524]
            assert ids
            ids=np.concatenate(ids).tolist()
            ob.vertex_groups['head'].remove(ids)
            ob.vertex_groups.new(name='drop'+side).add(ids,1.,'REPLACE')

def supports(body,face):
    # Garment response to contraction and compression. Tangential shearing
    # fades to zero at seams, tendons and hardware. Inputs remain editable.
    for sign,side in ((1,'L'),(-1,'R')):
        suff='.'+side
        for prop,desc in [('Neck pull','Oblique pull from the mastoid towards the collar.'),
             ('Scapula','Protract the shoulder seam and load the trapezius.'),
             ('Upper arm','Contract the elbow flexors and gather the sleeve.'),
             ('Forearm','Tense the flexor side of the cuff.'),('Thigh load','Quadriceps load at the planted leg.'),
             ('Calf load','Calf contracts with ankle push-off.')]:
            control(body,prop+suff,desc)
        ob=bpy.data.objects['head · Complexion']
        p,d,R=coordinates(ob,face)
        x,y,z=d.T
        h=ramp(1452,1471,z)*(1-ramp(1516,1547,z))
        tendon=h*g((y*sign-(29+.35*(z-1460)))/7.6)*g((x-(23-.39*(z-1460)))/23)
        add(ob,p,np.column_stack([1.3*tendon,sign*2.25*tendon,1.4*tendon])@R,'Neck pull'+suff,body)
        for part in bpy.context.scene.objects:
            if not part.name.startswith(('body · ','arm'+side+' · ','leg'+side+' · ')):continue
            area,mat=part.name.split(' · ')
            if mat in ('Patinated brass','Moonstone','Skin'):continue
            p,d,R=coordinates(part,face)
            pt=p*1000
            x,y,z=pt.T
            if area=='body':
                delta=sign*(-.565*x+.825*y)
                w=g((z-1384)/50)*ramp(34,125,delta)
                if w.max()>.1:add(part,p,np.column_stack([3.7*w,1.9*w,2.42*w]),'Scapula'+suff,body)
                continue
            arm=area.startswith('arm')
            names=('upper_arm','forearm') if arm else ('thigh','shin')
            for i,n in enumerate(names):
                bone=body.data.bones[n+suff]
                a=np.array(bone.head_local)*1000
                v=np.array(bone.tail_local-bone.head_local)*1000
                t=(pt-a)@v/(v@v)
                radial=pt-a-t[:,None]*v
                r=np.linalg.norm(radial,axis=1)
                radial/=np.maximum(r[:,None],1.)
                muscle=g((t-(.61 if i==0 else .32))/.27)*ramp(0,.2,t)*(1-ramp(.79,1.,t))*(1-ramp(50,82,r))
                if max(muscle)<.01:continue
                fold=0 if not arm else np.sin(52*t+.047*x)*.47
                delta=radial*((2.1+fold)*muscle)[:,None]-1.65*muscle[:,None]*v/np.linalg.norm(v)
                prop=(('Upper arm','Forearm') if arm else ('Thigh load','Calf load'))[i]+suff
                add(part,p,delta,prop,body)

def fine_hair(body,face):
    """Loose fibres for the secondary solve. Local frame in metres."""
    from mathutils import Matrix
    from math import sin,pi
    from random import Random
    rng=Random(4539)
    curves=bpy.data.curves.new('Temple wisps','CURVE')
    curves.dimensions='3D'
    curves.bevel_depth=.0001
    curves.bevel_resolution=1
    curves.resolution_u=1
    ob=bpy.data.objects.new('Nell · Free fibres',curves)
    bpy.context.scene.collection.objects.link(ob)
    ob.parent=body;ob.parent_type='BONE';ob.parent_bone='head'
    bone=body.data.bones['head']
    ob.matrix_basis=Matrix.Translation((0,-bone.length,0))@bone.matrix_local.inverted()@face.matrix_world
    for i,color in enumerate([(.047,.013,.009,1),(.078,.026,.016,1),(.139,.061,.036,1),(.023,.007,.004,1)]):
        m=bpy.data.materials.new('Unpinned auburn '+str(i));m.use_nodes=True
        bs=m.node_tree.nodes.get('Principled BSDF')
        bs.inputs['Base Color'].default_value=color
        bs.inputs['Roughness'].default_value=.355
        bs.inputs['Sheen Weight'].default_value=.15
        curves.materials.append(m)
    def bundle(count,guide,spread,thickness):
        path=np.array(guide,dtype=float)
        a=np.vstack((2*path[0]-path[1],path,2*path[-1]-path[-2]))
        for j in range(count):
            spline=curves.splines.new('POLY')
            spline.points.add(27)
            spline.material_index=rng.choice([0,0,1,1,2,3])
            offset=Vector([rng.uniform(-1.,1.) for _ in range(3)])*spread
            bend=Vector([rng.uniform(-1.,1.) for _ in range(3)])*spread
            radius=rng.uniform(.46,1.13)*thickness
            end=rng.uniform(.74,1.)
            for i,pt in enumerate(spline.points):
                u=i/27.
                p=u*end*(len(path)-1)
                k=min(len(path)-2,int(p));t=p-k
                A,B,C,D=a[k:k+4]
                q=B+.5*t*((C-A)+t*((2*A-5*B+4*C-D)+t*(3*B-A-3*C+D)))
                v=Vector(q)+offset*(.33+.67*u)+bend*(.74*sin(pi*u*2.3)+u*.56)
                pt.co=(*((v-Vector((0,0,1550)))*.001),1.)
                pt.radius=radius*(1.-.94*u**3)
    bundle(19,[(68,-8,1643),(81,-25,1632),(84,-39,1613),(80,-47,1588),(81,-49,1567),(85,-43,1540),(82,-48,1511),(78,-54,1486)],3.4,1.09)
    bundle(6,[(74,-15,1642),(84,-32,1620),(83,-41,1605),(80,-43,1581),(83,-51,1562),(86,-52,1540),(88,-46,1521)],1.82,.66)
    bundle(12,[(71,18,1641),(78,34,1629),(74,49,1605),(71,53,1582),(74,55,1551),(84,46,1529),(82,51,1511)],2.89,.89)
    for side in (1,-1):
        bundle(14,[(40,side*63,1620),(55,side*70,1582),(53,side*68,1557),(58,side*60,1530),(68,side*60,1500),(75,side*68,1461),(76,side*64,1422)],4.7,1.02)
        bundle(20,[(-36,side*76,1604),(-53,side*93,1572),(-74,side*114,1540),(-74,side*126,1505),(-106,side*149,1458),(-129,side*146,1401),(-169,side*140,1362)],13,.88)
        bundle(11,[(-14,side*84,1582),(-26,side*96,1551),(-38,side*104,1515),(-51,side*96,1477),(-51,side*104,1433),(-35,side*109,1400)],6.7,1.03)
    ob.shape_key_add(name='Basis')
    return ob
