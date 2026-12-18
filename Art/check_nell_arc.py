"""Read-only checks on the saved Arc shot and free posing file.
Blender -b Art/Nell-Arc.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_arc.py
"""
import sys
from pathlib import Path
import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_cervical import SEGMENTS,CONTROLS
from nell_strain import REFERENCE,FIELD
from nell_controls import FACE,BODY,POSTURE

s=bpy.context.scene
f,b,c=(s.objects[n] for n in (FACE,BODY,POSTURE))
skin,lips=(s.objects['head · '+k] for k in ('Complexion','Vermilion'))
bones=b.pose.bones
assert not b.data.bones['ribs'].use_connect
assert b.data.bones['head'].parent.name==SEGMENTS[-1]
assert all(bones[child].parent.name==parent for child,parent in zip(SEGMENTS,['ribs']+SEGMENTS))
assert set(CONTROLS).issubset(c.keys())
assert all(name in f for name in ['Lip seam taper','Lip softness','Upper lip folds','Lower lip folds','Corner softness.L','Corner softness.R'])
assert set(['Standing lace']).issubset(s.objects['body · Cotton lawn'].data.attributes.keys())
assert 'Iris · clean fibres' in s.objects['head · Cornea'].data.uv_layers
for ob in [skin,lips]:
    assert ob.modifiers[-1].node_group and REFERENCE in ob.data.attributes
    shader=ob.data.materials[0].node_tree
    assert shader.nodes['Compression after posing'].attribute_name==FIELD
    nodes=ob.data.shape_keys
    for group in [shader,nodes]:
        if group.animation_data:
            assert all(d.is_valid and d.driver.is_simple_expression for d in group.animation_data.drivers)
groups=[['Brow onset','Brow travel','Brow compression'],['Knit compression'],
        ['Lid fold onset','Lid fold travel'],['Cheek roll onset','Cheek roll travel']]
def check_keys():
    ks=skin.data.shape_keys.key_blocks
    for side in ('.L','.R'):
        for group,source in zip(groups,['Forehead gather','Bridge gather','Lid fold','Cheek roll']):
            assert abs(sum(ks[k+side].value for k in group)-ks[source+side].value)<1.e-4,(source,side)
        for lip in ('Upper','Lower'):
            a=lips.data.shape_keys.key_blocks
            assert a[lip+' lip gather'+side].value*a[lip+' lip stretch'+side].value<1.e-9


def measure(ob):
    graph=bpy.context.evaluated_depsgraph_get()
    data=ob.evaluated_get(graph).data
    field=data.attributes[FIELD]
    assert field.domain=='POINT'
    v=np.empty(len(data.vertices),dtype='f')
    field.data.foreach_get('value',v)
    assert np.isfinite(v).all() and abs(v).max()<1.0001
    return v


def live():
    def update():
        f.update_tag()
        c.update_tag()
        bpy.context.view_layer.update()
    neutral=measure(skin).copy()
    old=measure(lips).copy()
    for k in ('Upper lip folds','Lower lip folds'):
        assert f[k]>0.
    for name in ('Brow.L','Inner brow.L','Cheek.R','Lid tension.R','Muzzle.L','Round'):
        f[name]=.66
    c['Neck reach']=.58
    update()
    check_keys()
    ks=skin.data.shape_keys.key_blocks
    assert ks['Brow compression.L'].value>.1 and ks['Brow compression.R'].value==0
    assert ks['Lid fold travel.R'].value>.01
    assert ks['Cheek roll travel.L'].value>.01
    assert np.max(abs(measure(lips)-old))>.04
    assert np.max(abs(measure(skin)-neutral))>.04
    for name in ('Brow.L','Inner brow.L','Cheek.R','Lid tension.R','Muzzle.L','Round'):
        f[name]=0.
    c['Neck reach']=0.
    update()
    print('Return errors',max(abs(measure(skin)-neutral)),max(abs(measure(lips)-old)))
    assert np.allclose(measure(skin),neutral,atol=.0002)
    assert np.allclose(measure(lips),old,atol=.0002)


def shot():
    data=[]
    values=[]
    for i in range(1,193):
        s.frame_set(i)
        check_keys()
        data.append([list(bones[name].rotation_quaternion) for name in SEGMENTS])
        if i in [1,20,41,53,57,77,96,107,110,135,156,192]:
            row=[]
            for obj in (skin,lips):
                a=measure(obj)
                row.append(round(float(np.percentile(abs(a),95)),4))
            values.append(row)
            print('p95 response',i,row)
    assert min(np.ptp(values,axis=0))>.02
    excursion=np.max(np.ptp(data,axis=0),axis=1)
    assert min(excursion)>.001
    print('Joint quaternion spans',excursion)

if b.animation_data and b.animation_data.action:shot()
else:live()
print('Surface and support checks passed')
