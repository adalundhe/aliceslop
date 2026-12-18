"""Compare still-head bakes with independently varied gravity and air.
Run against the free rig. All results exist only for this process.
"""
import sys
from pathlib import Path
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_controls as ui

s=bpy.context.scene
b=s.objects[ui.BODY]
assert not b.animation_data or not b.animation_data.action
s.frame_start=1
s.frame_end=20
hair=s.objects['Nell · Free fibres']
keys=hair.data.shape_keys.key_blocks
R=np.asarray(hair.matrix_world.to_3x3())

def read(key):
    q=np.empty((len(key.data),3),dtype='f')
    key.data.foreach_get('co',q.ravel())
    return q.reshape(len(hair.data.splines),28,3)
base=read(keys['Basis'])

def bake(gravity,wind,damping=1.):
    s.use_gravity=gravity
    s.frame_set(1)
    ui.settle_motion(s,b,wind=wind,drag=damping,response=1.)
    q=np.stack([read(keys['Wind %05d'%i]) for i in range(1,s.frame_end+1)])
    assert abs(q[:,:,:2]-base[None,:,:2]).max()<1.e-7
    tips=(q[:,:,-1]-base[None,:,-1])@R.T*1000.
    return tips[-4:].mean(axis=0)

still=bake(False,0.)
fall=bake(True,0.)
east=bake(True,.48)
west=bake(True,-.48)
viscous=bake(True,.48,1.41)
down=fall-still
across=east-west
unit=np.array([-.94,.58,.13])
unit/=np.linalg.norm(unit)
print('World down, median shift (mm)',np.median(-down[:,2]))
print('Signed tip shift across reversed air (mm)',np.percentile(across@unit,[5,50,95]))
print('Change with drag (mm)',np.percentile(np.linalg.norm(east-viscous,axis=-1),[5,50,95]))
assert np.median(-down[:,2])>.05
assert np.median(across@unit)>.3
assert np.median(np.linalg.norm(east-viscous,axis=-1))>.01
print('Stationary scalp, reversing air and gravity checks passed')
