"""Read-only regression tests for the saved unkeyed and dialogue derivatives."""
from pathlib import Path
import sys
import bpy
import numpy as np

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_detail import CHANNELS, SIDES, UV
s=bpy.context.scene
face=s.objects['Nell | Face controls']
ob=s.objects['head · Complexion']
ks=ob.data.shape_keys.key_blocks
tree=ob.data.materials[0].node_tree
names=[name+side for _,side in SIDES for name in CHANNELS]
assert ob.data.uv_layers.active.name=='Rest' and ob.data.uv_layers['Rest'].active_render
assert UV in ob.data.uv_layers
assert tree.nodes['Principled BSDF'].inputs['Normal'].links[0].from_node.name=='Fine expression folds'
for _,side in SIDES:
    im=bpy.data.images['Nell · Skin folds'+side]
    assert im.packed_file and im.alpha_mode=='CHANNEL_PACKED'
    p=np.empty(len(im.pixels),dtype='f')
    im.pixels.foreach_get(p)
    assert np.all(np.ptp(p.reshape(-1,4),axis=0)>.015)
for db in [ob.data.shape_keys,tree]:
    assert all(d.driver.is_valid and d.driver.is_simple_expression for d in db.animation_data.drivers)
for name in names:
    assert name in face and name in ks and name in tree.nodes
assert face['Lip coverage']>0.

def values():
    row=np.array([ks[k].value for k in names])
    material=np.array([tree.nodes[k].inputs[1].default_value for k in names])
    assert np.allclose(row,material,atol=1.e-5)
    assert np.all((row>=0.)&(row<=1.))
    return row

def update():
    face.update_tag()
    bpy.context.view_layer.update()
    return values()

def test_live():
    assert np.max(update())==0
    for _,side in SIDES:
        for (name,action) in zip(CHANNELS,('Inner brow','Knit','Lid tension','Muzzle')):
            face[action+side]=.83
            i=names.index(name+side)
            w=update()
            assert w[i]>.35 and np.count_nonzero(w)==1,(name,w)
            gain=face[name+side]
            face[name+side]=0.
            assert max(update())==0
            face[name+side]=gain
            face[action+side]=0.
        face['Blink'+side]=face['Blink support'+side]=1.
        assert not np.any(update()),'Ordinary blink drove expression lines'
        face['Blink'+side]=face['Blink support'+side]=0.
        face['Corner'+side]=-.9
        assert not np.any(update()),'Turned-down corner drove a smile crease'
        face['Corner'+side]=0.
    face['Jaw open']=.36
    face['Lip contact']=0.
    update()
    a=ks['Speaking edge'].value
    assert a>.1
    face['Lip contact']=1.
    update()
    assert ks['Speaking edge'].value==0.
    print('Eight independent responses, gain zero, ordinary blinks, downturns and lip closure passed')

def test_take():
    rows=[]
    for frame in range(1,193):
        s.frame_set(frame)
        rows.append(values())
    v=np.array(rows)
    assert not v[0].any()
    assert min(v[106,0],v[106,4])>.47 and max(v[76,0],v[76,4])<.03
    assert min(v[76,1],v[76,5])>.62
    assert max(v[76,3],v[76,7])<.05
    assert min(v[155,2],v[155,6])>.40
    assert v[46,3]>v[46,7]+.20
    for i,name in enumerate(names):
        a=v[:,i]
        print(name,'peak, frame, largest adjacent change',round(float(a.max()),3),a.argmax()+1,
              round(float(np.abs(np.diff(a)).max()),3))
    print('Checked skin shape and material agreement on all 192 frames')

if face.animation_data.action:test_take()
else:test_live()
