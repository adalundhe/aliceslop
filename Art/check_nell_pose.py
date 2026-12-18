"""Measure rotation of individual parts by matching exported triangle centres."""
from io import BytesIO
from pathlib import Path
import struct, zlib, sys
import numpy as np

root=Path(__file__).resolve().parents[1]
pose=root/'AliceSlop/Saved/OrraPortrait/Nell.pose'
if '--' in sys.argv:
    pose=Path(sys.argv[sys.argv.index('--')+1])
data=(root/'AliceSlop/Content/Orra/cast.orra').read_bytes()
if data[:4]==b'ORZ1':
    data=zlib.decompress(data[8:])
source=BytesIO(data)
assert source.read(4)==b'ORR2'
rest={}
for _ in range(struct.unpack('<I',source.read(4))[0]):
    actor,key,n,flags=struct.unpack('<32s16sII',source.read(56))
    part=key.rstrip(b'\0').decode()
    verts=np.frombuffer(source.read(40*n),'<f4').reshape((-1,3,10))
    tags=np.frombuffer(source.read(2*(n//3)),'<u2') if flags&1 else None
    if flags&2:
        source.seek(n*8,1)
    if actor.rstrip(b'\0')==b'nell' and part in ('body','head','skirt','armL','armR','sword'):
        rest[part]=(verts[:,:,:3].mean(axis=1)*[10.,-10.,10.], tags)
del data,source
posed={}
with pose.open('rb') as f:
    assert struct.unpack('<I',f.read(4))==(1,)
    while h:=f.read(28):
        key,paint,n,m=struct.unpack('<16sIII',h)
        part=key.rstrip(b'\0').decode()
        p=np.fromfile(f,'<f4',n*12).reshape(-1,12)
        tris=np.fromfile(f,'<i4',m).reshape(-1,3)
        if part in rest:
            posed[part,paint,len(tris)]=p[tris,:3].mean(axis=1)*1000.

def orientation(name,part,paint,match,region):
    # Centroids survive a winding change and splitting at UV seams.
    xyz,tag=rest[part]
    src=xyz[match(tag)]
    dst=posed[part,paint,len(src)]
    take=np.flatnonzero(region(src))[::max(1,len(src)//20000)]
    assert len(take)>10, name
    x=src[take]
    y=dst[take].astype(float)
    u,_,vt=np.linalg.svd((x-x.mean(0)).T @ (y-y.mean(0)))
    R=(u@vt).T
    assert np.linalg.det(R) > 0
    t=y.mean(0)-R@x.mean(0)
    err=np.linalg.norm(x@R.T+t-y,axis=1)
    yaw,pitch,roll=np.degrees([np.arctan2(R[1,0],R[0,0]),np.arcsin(R[2,0]),np.arctan2(R[2,1],R[2,2])])
    print(f'{name:14} yaw {yaw:6.2f} pitch {pitch:6.2f} roll {roll:6.2f}  95% residual {np.percentile(err,95):.4f} mm')
    return R,t

def upper(p):
    return (p[:,2]>1575)&(p[:,0]<25)
skull,offset=orientation('Cranium','head',14,lambda t:(t&255)==11,upper)
orientation('Nose bridge','head',14,lambda t:(t&255)==11,
            lambda p:(p[:,0]>78)&(np.abs(p[:,1])<8)&(p[:,2]>1526)&(p[:,2]<1555))
# Hair surface 10 with pinned motion 1 in the high byte.
pinned=10 | (1<<8)
hair,_=orientation('Hair roots','head',16,lambda t:t==pinned,upper)
orientation('Upper chest','body',11,lambda t:(t&255)==2,lambda p:(p[:,2]>1290)&(p[:,2]<1370))
orientation('Belt','body',7,lambda t:(t&255)==6,lambda p:p[:,2]<1080)
orientation('Upper skirt','skirt',11,lambda t:(t&255)==2,lambda p:p[:,2]>1015)
delta=np.degrees(np.arccos(np.clip((np.trace(skull.T@hair)-1)*.5,-1.,1.)))
print(f'Root rotation relative to cranium {delta:.5f} degrees')
points,tags=rest['head']
roots=points[tags==pinned]
predicted=roots@skull.T+offset
actual=posed['head',16,len(roots)]
deviation=np.linalg.norm(predicted-actual,axis=1).max()
print(f'Maximum separation from the predicted root position {deviation:.4f} mm across {len(roots)} triangle centres')
assert delta<.1 and deviation<.1

# Recover each arm from the rendered triangles rather than assuming the
# display rig uses the same pivots as the dress pattern.
sys.path.insert(0,str(root/'Art'))
from nell_tailor import arm_landmarks
for s,arm in ((1,'armL'),(-1,'armR')):
    a,b,c=[np.asarray(v)*1000 for v in arm_landmarks(s)[:3]]
    cap,ct=orientation(arm+' upper',arm,11,lambda t:(t&255)==2,lambda p:p[:,2]>1220)
    # Exclude the small metal glove studs. They follow the wrist while
    # the tagged cuff hardware stays rigidly attached to the forearm.
    tags=rest[arm][1]
    cuff,bt=orientation(arm+' cuff',arm,8,lambda t:(t&255)==7,
        lambda p:(tags[(tags&255)==7]>>8)==9)
    glove,gt=orientation(arm+' glove',arm,7,lambda t:(t&255)==6,
        lambda p:(p[:,2]>816)&(p[:,2]<842)&(abs(p[:,1])<286)&(abs(p[:,1])>244)
            &((tags[(tags&255)==6]>>8)==0))
    shoulder=cap@a+ct
    elbow=cap@b+ct
    wrist=cuff@c+bt
    err=max(np.linalg.norm(cuff@b+bt-elbow),np.linalg.norm(glove@c+gt-wrist))
    lengths=np.array([np.linalg.norm(elbow-shoulder),np.linalg.norm(wrist-elbow)])
    print(arm,'upper arm and forearm in mm',lengths.round(2),'pivot error in mm',round(float(err),3))
    print(arm,'horizontal shoulder to elbow offset in mm',round(float(np.linalg.norm((elbow-shoulder)[:2])),1))
    assert err<1 and np.allclose(lengths,[287.2,229.4],atol=.7)
    if s<0 and 'sword' in rest:
        prop,pt=orientation('Hand prop','sword',8,lambda t:(t&255)==7,lambda p:p[:,2]>0)
        socket=c+np.array([27.,29.,-87.])
        gap=np.linalg.norm(prop@socket+pt-(glove@socket+gt))
        print('Prop to glove error in mm',round(float(gap),3))
        assert gap<1. and np.max(abs(prop-glove))<.01
