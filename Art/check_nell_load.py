"""Verify playback on a fresh Blender load, without auto-running embedded scripts."""
from pathlib import Path
import sys,bpy,numpy as np
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_fixation import Fixation
s=bpy.context.scene
body=s.objects['Nell · Performance']
face=s.objects['Nell | Face controls']
aim=s.objects['Nell · Gaze target']
solver=Fixation(face,body)
free=s.objects['Nell · Free fibres']
count=len(free.data.splines)
keys=free.data.shape_keys.key_blocks
def sample(key):
    a=np.empty((len(key.data),3),dtype='f')
    key.data.foreach_get('co',a.ravel())
    return a.reshape(count,-1,3).astype(float)
def length(a):return np.linalg.norm(a,axis=-1)
p=sample(keys['Basis'])
links=length(np.diff(p,axis=1))
def pupil_miss():
    head=body.pose.bones['head']
    H=body.matrix_world@head.matrix@head.bone.matrix_local.inverted()@body.matrix_world.inverted()@face.matrix_world
    errors=[]
    for suffix,(pivot,axis,_,_) in solver.eyes.items():
        eye=face.pose.bones['Globe'+suffix]
        ray=H.to_3x3()@eye.matrix.to_3x3()@axis
        goal=aim.matrix_world.translation-H@pivot
        errors.append(1000*goal.cross(ray.normalized()).length)
    return max(errors)
def tests():
    errs=[];roots=[];tips=[];stretch=[];posed=[];headings=[];travel=[]
    for frame in range(s.frame_start,s.frame_end+1):
        s.frame_set(frame)
        for datablock in (face,body,*(o.data.shape_keys for o in s.objects if o.type in ('MESH','CURVE') and o.data.shape_keys)):
            if datablock.animation_data:
                assert all(d.driver.is_valid for d in datablock.animation_data.drivers),datablock.name
        if max(face['Blink.L'],face['Blink.R'])<.01:errs.append((pupil_miss(),frame))
        p1=sample(keys['Wind %05d'%frame])
        assert np.isfinite(p1).all()
        roots.append(length(p1[:,0]-p[:,0]).max())
        tips.append(p1[:,-1])
        stretch.append(length(np.diff(p1,axis=1))/links)
        pb=body.pose.bones
        travel.append([(pb['boot.'+i].head-pb['foot_target.'+i].head).length for i in ['L','R']])
        m=pb['head'].matrix@pb['head'].bone.matrix_local.inverted()@face.matrix_world
        v=m.to_3x3()@Vector((1,0,0))
        headings.append(np.degrees(np.arctan2(v.y,v.x)))
        posed.append([face['Rib expansion'],face['Jaw open'],face['Inner brow.L'],face['Lid tension.R'],body['Neck pull.R'],body['Air across']])
    print('Frames',len(roots),'open gaze frames',len(errs),'worst open gaze (mm,frame)',max(errs))
    print('Hair (mm) root max',max(roots)*1000,'tip range percentiles',np.percentile(length(np.ptp(tips,axis=0))*1000,[0,25,50,90,100]))
    print('Length ratio',np.percentile(stretch,[0,.5,5,50,95,99.5,100]))
    print('Planted ankle max (mm)',1000*np.max(travel),'head yaw range',np.ptp(headings))
    print('Activation ranges',np.ptp(posed,axis=0))
    assert max(roots)<1.e-6
    assert np.max(np.abs(np.asarray(stretch)-1))<.0001
    assert max(errs)[0]<1.
    assert np.max(travel)<.001
    assert min(np.ptp(posed,axis=0))>.05
if __name__=='__main__':tests()
