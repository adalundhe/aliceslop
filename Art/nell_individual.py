"""Redistribute the 127 drawn flyaways before simulation, in scalp space."""
import bpy
import numpy as np


def install(s):
    ob=s.objects['Nell · Free fibres']
    base=ob.data
    q=base.shape_keys.key_blocks['Basis']
    p=np.empty((len(q.data),3),dtype='f')
    q.data.foreach_get('co',p.ravel())
    guides=p.reshape(len(base.splines),28,3)
    # A fresh curve avoids mutating a shape-keyed data block. Every hair
    # owns 28 stations, including the two clamped points at the root.
    strands=bpy.data.curves.new('Nell · Loose strands','CURVE')
    strands.dimensions='3D'
    strands.bevel_depth=base.bevel_depth
    strands.bevel_resolution=0
    strands.resolution_u=1
    for mat in base.materials:strands.materials.append(mat)
    rng=np.random.default_rng(13768)
    u=np.linspace(0.,1.,28)[:,None]
    for j in range(6):
        for path,src in zip(guides,base.splines):
            hair=strands.splines.new('POLY')
            hair.material_index=src.material_index if j==0 else int(rng.choice([0,0,1,1,2,3,3]))
            hair.points.add(27)
            radius=src.points[0].radius*.67
            v=path
            if j:
                fraction=rng.uniform(.892,1.)
                v=np.column_stack([np.interp(u[:,0]*fraction,u[:,0],col) for col in path.T])
                start=rng.normal(size=3)*.00028
                end=rng.normal(size=3)*.0018
                phase=rng.uniform(0,6.28)
                kink=rng.normal(size=3)*.00062
                v+=start*(1-u)+end*u**1.25+kink*np.sin(phase+u*rng.uniform(5.,11.))*u**.85
                radius=rng.uniform(.185,.385)
            for pt,pos,r in zip(hair.points,v,radius*(1.-.959*u[:,0]**2.72)):
                pt.co=(*pos,1.)
                pt.radius=float(r)
    ob.data=strands
    ob.shape_key_add(name='Basis',from_mix=False)
    ob['independent_strands']=len(strands.splines)
    if not base.users:bpy.data.curves.remove(base)
    print('Independently integrated splines',len(strands.splines),flush=True)
