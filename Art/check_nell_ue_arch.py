"""Check the runtime take against the cranium in each exported UE sample.
Blender -b --factory-startup --python-exit-code 1 -P Art/check_nell_ue_arch.py
"""
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_performance import read_pose, rest_landmarks, TAKE

paths=sorted(TAKE.glob('head[0-9][0-9][0-9][0-9].pose'))
assert len(paths)>1,'Record the face study first'
base=read_pose(paths[0])
skin,=[k for k in base if k[0]==14]
oral,=[k for k in base if k[0]==9]
ids=[]
rest=rest_landmarks(base,tooth_ids=ids)
assert len(ids)==6*432, len(ids)
crown=rest[skin][:,2]>1630
assert sum(crown)>1000
points=base[skin][0][crown,:3].astype(float)
origin=points.mean(axis=0)
skull=points-origin
teeth=base[oral][0][ids,:3].astype(float)-origin
assert .02<np.ptp(teeth,axis=0).max()<.08
peak=0.
for path in paths:
    take=read_pose(path)
    for part in (skin,oral):
        assert np.array_equal(base[part][1],take[part][1])
    current=take[skin][0][crown,:3].astype(float)
    center=current.mean(axis=0)
    u,_,vt=np.linalg.svd(skull.T@(current-center))
    rotation=vt.T@u.T
    assert np.linalg.det(rotation)>.999
    p=(take[oral][0][ids,:3].astype(float)-center)@rotation
    peak=max(peak,np.linalg.norm(p-teeth,axis=1).max()*1000.)
print('Unreal upper arch:',len(ids),'vertices in',len(paths),'samples. Maximum travel relative to cranium %.6f mm'%peak)
assert peak<.005,peak
