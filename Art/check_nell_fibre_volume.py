"""Test the saved close groom on posed frames without saving the scene."""
import bpy
import sys
import numpy as np
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_fibre_volume import TENSION
from nell_rain import FREE,LOCKS
from nell_window_light import WINDOW,FRAME
from nell_complexion import GROUP

s=bpy.context.scene
for key,(w,h,power,colour) in WINDOW.items():
    area=s.objects[key].data
    assert np.allclose([area.size,area.size_y,area.energy],[w,h,power])
for name in ('Complexion','Vermilion'):
    nodes=bpy.data.materials[name].node_tree.nodes
    assert sum(n.parent==nodes[FRAME] for n in nodes)==4
    coat = nodes['Principled BSDF'].inputs['Coat Weight'].links[0].from_node
    if name == 'Complexion':
        assert coat == nodes[GROUP]
        coat = coat.inputs['Coat Weight'].links[0].from_node
    assert coat.parent == nodes[FRAME]
assert not bpy.data.materials['Cornea'].node_tree.nodes.get(FRAME)
assert s.objects[FREE]['Drape guides']==341
assert all(s.objects[n].hide_render and s.objects[n].hide_viewport for n in LOCKS)
deps=bpy.context.evaluated_depsgraph_get()
def points(obj):
    data=obj.evaluated_get(deps).data
    p=np.empty((len(data.attributes['position'].data),3),'f')
    data.attributes['position'].data.foreach_get('vector',p.ravel())
    assert np.isfinite(p).all()
    return p
def read(obj,key,dtype='f',evaluated=False):
    mesh=(obj.evaluated_get(deps) if evaluated else obj).data
    attr=mesh.attributes[key].data
    buf=np.empty(len(attr),dtype)
    attr.foreach_get('value',buf)
    return buf
s.frame_set(155)
for src,label in zip(LOCKS,['Hair lengths','Hair crown']):
    obj=s.objects['Nell · '+label]
    assert obj.type=='CURVES' and not obj.hide_render
    assert len(obj.data.curves)==obj['Follower strands']>30000
    where=np.arange(0,len(obj.data.points),197)
    idx=np.stack([read(obj,k,'i')[where] for k in 'ABCD'],axis=1)
    w=np.stack([read(obj,'Weight '+k)[where] for k in 'ABCD'],axis=1)
    assert abs(w.sum(1)-1).max()<1e-6
    assert (read(obj,'radius',evaluated=True).max()<.00006)
    assert (read(obj,'radius',evaluated=True).mean()>.00002)
    samples=[]
    for f in [s.frame_start,155,173,195,s.frame_end]:
        s.frame_set(f)
        x=points(obj)[where]
        ref=(points(s.objects[src])[idx]*w[:,:,None]).sum(1)
        drift=np.linalg.norm(x-ref,axis=1).max()
        assert drift<.000002, (f,label,drift)
        samples.append(x)
    print(label,len(obj.data.curves),'strands',len(obj.data.points),'control points. Maximum travel mm',np.ptp(samples,axis=0).max()*1000,flush=True)
    assert np.ptp(samples,axis=0).max()>.001
s.frame_set(155)
k=s.objects[LOCKS[0]].data.shape_keys.key_blocks[TENSION]
hair=s.objects[FREE]
assert k.value>.99
p=points(s.objects['Nell · Hair lengths'])
hair['Tie tension']=0.
hair.update_tag()
bpy.context.view_layer.update()
assert k.value<.001
difference=np.linalg.norm(points(s.objects['Nell · Hair lengths'])-p,axis=1)
assert 0.01<difference.max()<.04
assert 0 < (difference>.0005).mean()<.2
print('Local tie change in mm',difference.max()*1000, 'Affected percent',100*(difference>.0005).mean())
hair['Tie tension']=1.
hair.update_tag()
bpy.context.view_layer.update()
assert np.abs(points(s.objects['Nell · Hair lengths'])-p).max()<.000001
print('Native groom, ties and lights passed')

