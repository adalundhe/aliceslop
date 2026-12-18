"""Verify every tagged dental vertex after all modifiers, in skull space.
Optionally append -- --compare to measure the archived source with the same indices.
"""
import bpy
import numpy as np
from pathlib import Path
import sys

scene=bpy.context.scene
body=bpy.data.objects['Nell · Performance']
skin=bpy.data.objects['head · Skin']
group=skin.vertex_groups['Upper dental arch']
assert len([g for g in skin.vertex_groups if g.name.startswith('Upper dental arch')])==1
assert len([ob for ob in scene.objects if ob.name.startswith('Nell · Tongue')])==1
ids=np.array([v.index for v in skin.data.vertices if any(g.group==group.index and g.weight==1 for g in v.groups)])
archive='--compare' in sys.argv
if archive:
    faces=np.empty(len(skin.data.loops),dtype='i')
    skin.data.loops.foreach_get('vertex_index',faces)
    previous=Path(__file__).resolve().parent/'Previous/First-Dialogue/Nell-Dialogue.blend'
    bpy.ops.wm.open_mainfile(filepath=str(previous))
    scene=bpy.context.scene
    body=bpy.data.objects['Nell · Performance']
    skin=bpy.data.objects['head · Skin']
    other=np.empty(len(skin.data.loops),dtype='i')
    skin.data.loops.foreach_get('vertex_index',other)
    assert np.array_equal(faces,other),'Dental topology changed'
xyz=np.empty((len(skin.data.vertices),3),dtype='f')
skin.data.vertices.foreach_get('co',xyz.ravel())
rest=xyz[ids].astype(float)
assert len(ids)==6*432
assert len(np.unique(rest.round(6),axis=0))>=1900
# In this sculpt the teeth occupy disjoint lateral intervals. Find the
# facing surface samples of every adjacent pair in the neutral arch.
face=np.array(bpy.data.objects['Nell | Face controls'].matrix_world.inverted()@skin.matrix_world)
side=rest@face[1,:3]+face[1,3]
teeth=np.argsort(side).reshape(6,432)
assert np.all(np.diff(np.mean(side[teeth],axis=1))>.006)
pairs=[]
for a,b in zip(teeth,teeth[1:]):
    distance=np.linalg.norm(rest[a,None]-rest[b],axis=2)
    i,j=np.unravel_index(distance.argmin(),distance.shape)
    pairs.append((a[i],b[j]))
left,right=np.array(pairs).T
def gaps(points):
    return np.linalg.norm(points[left]-points[right],axis=1)*1000
neutral=gaps(rest)
assert np.all((neutral>.001)&(neutral<.5)),neutral
gap_peak=0.
assert all(d.driver.is_valid for action in bpy.data.shape_keys if action.animation_data for d in action.animation_data.drivers)
peak=0
for frame in range(scene.frame_start,scene.frame_end+1):
    scene.frame_set(frame)
    obj=skin.evaluated_get(bpy.context.evaluated_depsgraph_get())
    obj.data.vertices.foreach_get('co',xyz.ravel())
    head=body.pose.bones['head']
    mat=np.array((body.matrix_world@head.matrix@head.bone.matrix_local.inverted()).inverted()@obj.matrix_world)
    local=xyz[ids]@mat[:3,:3].T+mat[:3,3]
    gap_peak=max(gap_peak,np.abs(gaps(local)-neutral).max())
    err=np.linalg.norm(local-rest,axis=1)*1000
    peak=max(peak,err.max())
    if not archive:assert peak<.005,(frame,peak)
print('Upper arch:',len(ids),'split vertices across',scene.frame_end,'frames. Maximum travel relative to skull %.6f mm'%peak)
print('Rest separations at facing samples',neutral.round(4),'mm. Peak change %.6f mm'%gap_peak)
if not archive:assert gap_peak<.002
print('Sound in file:',bool(scene.sequence_editor.strips[0].sound.packed_file))
