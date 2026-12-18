"""Run Blender -b Art/Nell-Night-Turn.blend -P Art/export_yard_drape.py.

Export undeformed guides, contact frames, settled initial state and sparse
bindings. The scene remains untouched. ND01 is little endian, SI in reflected
game axes except the per-vertex radial offsets (cm, added after simulation).
"""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import bpy
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import nell_drape as d

OUT=HERE.parent/'AliceSlop/Content/Orra/nell_drape.orra'
AXIS=np.array([1.,-1.,1.])
scene=bpy.context.scene
scene.frame_set(scene.frame_start)
hair=scene.objects[d.HAIR]
groups,free=d.guides(scene,hair)
guides=groups[0]+groups[1]+free
face=scene.objects[d.REF]
body=scene.objects[d.RIG]
rig=face.matrix_world.inverted()@body.matrix_world
bones=np.array([rig@body.data.bones[k].head_local for k in d.BONES])
bones[0]=0. # the hair root is the face origin, not the head bone pivot
wet=float(scene.objects['Nell · Exposure']['Rain'])
gravity=np.array(scene.gravity) if scene.use_gravity else np.zeros(3)
# Use the production solver's own 1.65 second still-air settle. The warm
# positions / velocities live in head space so cuts can inherit actor motion.
# Settle with the real head, sleeve and torso transforms at the first
# frame, preserving gravity in world space. Duplicate one pose to measure
# residual velocity only, without baking any future actor movement.
pose=[np.asarray(hair.matrix_world)]
for name in d.BONES[1:]:
    bone=body.pose.bones[name]
    m=body.matrix_world@bone.matrix@bone.bone.matrix_local.inverted()@face.matrix_world
    m.translation=body.matrix_world@bone.head
    pose.append(np.asarray(m))
poses=np.repeat(np.array(pose)[None,:,:3,:].transpose(0,1,3,2),2,axis=0)
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'settle'
    subprocess.run(['clang++','-O3','-std=c++17',str(HERE/'nell_drape.cpp'),'-o',str(exe)],check=True)
    tracks=d.solve(scene,hair,guides,poses,exe,wet)
counts=[len(g.centres) for g in guides]
assert len(free)==762 and all(len(g.centres)==28 for g in free)
assert all(np.isfinite(t).all() for t in tracks)
assert max(np.abs(t[:,:g.pin]-g.centres[:g.pin]).max() for g,t in zip(guides,tracks))<1.e-6
dist=lambda x:np.linalg.norm(np.diff(x,axis=0),axis=1)
err=max(abs(dist(t[0])-dist(g.centres)).max() for t,g in zip(tracks,guides))
assert err<.001,err
tmp=OUT.with_suffix('.nd01.tmp')
with tmp.open('wb') as f:
    def write(x,dtype='<f4'):
        a=np.asarray(x,dtype)
        assert np.isfinite(a).all()
        f.write(a.tobytes())
    f.write(struct.pack('<4s4i',b'ND01',len(guides),sum(counts),len(bones),len(d.VOLUMES)))
    write([hair[k] for k in d.DEFAULTS])
    write(gravity*AXIS)
    write(bones*AXIS)
    for b,off,r in d.VOLUMES:
        write(b,'<i4')
        write(np.array(off)*AXIS*.001)
        write(np.array(r)*.001)
    for g,t in zip(guides,tracks):
        write([len(g.centres),g.pin,g.tip_pin,d.TAGS.index(g.tag)],'<i4')
        vel=(t[1]-t[0])*scene.render.fps/scene.render.fps_base
        write(np.column_stack([g.centres*AXIS,g.radii,t[0]*AXIS,vel*AXIS]))
    start=0
    for layer,section in enumerate([*groups,free]):
        size=len(scene.objects[d.MESH[layer]].data.vertices) if layer<2 else sum(counts[-len(free):])
        rows=[]
        first=0
        for g in section:
            n=len(g.centres)
            if layer<2:
                vertex,ring,off=g.ids,g.rings,g.offsets
            else:
                vertex,ring,off=np.arange(n)+first,np.arange(n),np.zeros((n,3))
            moving=(ring>=g.pin)&(ring<n-g.tip_pin)
            rows.append((vertex[moving],start+ring[moving],off[moving]*AXIS*100.))
            start+=n
            first+=n
        ids,ix,radial=[np.concatenate(v) for v in zip(*rows)]
        assert ids.min()>=0 and ids.max()<size and len(np.unique(ids))==len(ids)
        write([size,len(ids)],'<i4')
        write(np.column_stack([ids,ix]),'<i4')
        write(radial)
        print('Night drape layer',layer,'moving',len(ids),'of',size,flush=True)
    assert start==sum(counts)
tmp.replace(OUT)
print('Night drape',len(guides),'chains',sum(counts),'stations',len(d.VOLUMES),'contacts',
      'wet',round(wet,3),'peak warm stretch mm',err*1000,'bytes',OUT.stat().st_size,flush=True)
