"""Inspect the native surface solve and independent strands. No file save."""
import sys,hashlib
from pathlib import Path
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_admission_fit import coordinates
from nell_membrane import DRAW,MOBILITY
from nell_controls import FACE,BODY
import nell_labial as lab

scene=bpy.context.scene
face,body=scene.objects[FACE],scene.objects[BODY]
skin=scene.objects['head · Complexion']
lips=scene.objects['head · Vermilion']
hair=scene.objects['Nell · Free fibres']
assert len(hair.data.splines)==hair['independent_strands']==762
# Archived controls are frozen with the shots they were made for. A newly
# built file must carry current controls unless it is an exact old release.
archive={
    'Nell-Station':'d064506618ce110187bb6ab726329acdadc31701585d107a78fbf8789c6789b9',
    'Nell-Quiet':'88b5ae228a8667fe5c07cd8c8f8e86d2b3053be3bd0ebaacc7b3b320d353994e',
    'Nell-Tilt':'176141ef0472302bacc75c66b64522d8fe31098304bf771ed73db5673e636fff',
}
for name in ('nell_fibres.py','nell_locks.py','nell_controls.py'):
    text=bpy.data.texts[name].as_string().strip()
    if text!=(Path(__file__).parent/name).read_text().strip():
        shot=Path(bpy.data.filepath).stem.removesuffix('-Live')
        assert name=='nell_controls.py' and hashlib.sha256(text.encode()).hexdigest()==archive.get(shot),name
profile=lab.FORM in face
if Path(bpy.data.filepath).stem in ('Nell-Night','Nell-Night-Live'):
    assert profile
for ob in (skin,lips):
    # Relief reads the strain of the already relaxed surface on the red lip.
    expected=[('Expression offsets','ARMATURE',None),
              ('Nell · volume preservation','ARMATURE',None),
              ('Nell · Tissue mechanics','NODES','Nell · Attached skin'),
              ('Nell · Surface response','NODES','Nell · Local skin strain')]
    if ob==lips and profile:
        expected.append(('Nell · Vermilion relief','NODES','Nell · Lip compression'))
    stack=[(m.name,m.type,m.node_group.name if m.type=='NODES' else None) for m in ob.modifiers]
    assert stack==expected,(ob.name,stack)
    assert all(m.show_viewport and m.show_render for m in ob.modifiers),ob.name
    assert MOBILITY in ob.data.attributes
    assert not ob.modifiers['Nell · Tissue mechanics'].node_group.animation_data
    mat=ob.data.materials[0].node_tree
    assert mat.nodes['Image Texture.003'].image.name=='Nell · Rest grain and pores'
    assert not any('Brow compression' in k.name for k in ob.data.shape_keys.key_blocks)
    assert not any('lip gather' in k.name for k in ob.data.shape_keys.key_blocks)
    assert all(d.driver.is_valid and d.driver.is_simple_expression for d in ob.data.shape_keys.animation_data.drivers)
assert abs(face['Speech effort']-(.61 if 'Fine control' in face else .72))<.0001

def sample(ob):
    graph=bpy.context.evaluated_depsgraph_get()
    mesh=ob.evaluated_get(graph).data
    d=np.empty((len(mesh.vertices),3),dtype='f')
    mesh.attributes[DRAW].data.foreach_get('vector',d.ravel())
    assert np.all(np.isfinite(d))
    return d*1.e3

def mag(x):
    return np.linalg.norm(x,axis=-1)

def reference():
    # Night adds a deliberately nonzero facial performance after binding.
    # Return to the captured pre-mixer face to check rest strain.
    keys={'Fine control':0.,'Speech effort':.72,'Brow effort':.55,
          'Upper lip folds':.78,'Lower lip folds':.78}
    if profile:
        # These shape keys were fitted after the original tissue bind.
        keys.update({lab.FORM:0.,lab.UPPER:0.,lab.LOWER:0.})
    keys.update({key+side:.88 for side in ('.L','.R')
                 for key in ('Forehead gather','Bridge gather','Lid fold','Cheek roll')})
    if 'Nell · Attention' in scene.objects and not face.animation_data.action:
        # LiveSupport bound the skin with its acting inputs at zero.
        # The Live rig now opens in character, including a different fixation.
        import nell_attention as a
        rest=a.pose(a.create(scene),0.,scene.objects[a.DIRECTOR])
        for name in rest[FACE]:
            keys.setdefault(name,0.)
        aim=scene.objects[a.AIM]
        aim.location=(1.4,.99,1.4)
        aim.update_tag()
    old={k:face[k] for k in keys}
    for k,v in keys.items():face[k]=v
    face.update_tag()
    bpy.context.view_layer.update()
    for ob in (skin,lips):
        assert mag(sample(ob)).max()<.001
    return old

def test_pull():
    if 'Fine control' in face:reference()
    # Introduce a force proxy the rig has never seen. No expression
    # drivers, muscle dials, head pose or material controls are changed.
    v,d,basis=coordinates(skin,face)
    x,y,z=d.T
    region=(x>65)&(abs(y)<36)&(z>1598)&(z<1624)
    pad=np.maximum(0.,1.-((y-10.)/6.)**2-((z-1608.)/5.)**2)**2
    pad*=region
    anchor=sample(skin)
    assert abs(anchor).max()<.001
    k=skin.shape_key_add(name='Unscripted pull',from_mix=False)
    k.slider_min=-1.
    k.data.foreach_set('co',(v+.00055*pad[:,None]*basis[1]).astype('f').ravel())
    records=[]
    for strength in (-1.,-.5,0.,.5,1.,0.):
        k.value=strength
        bpy.context.view_layer.update()
        u=sample(skin)
        outside=mag(u)[(pad==0)&region].max()
        local=mag(u)[region].max()
        print('Unscripted load, local and neighbouring response in mm',strength,local,outside)
        records.append((local,outside))
        assert abs(u[~region]).max()<.003
    assert records[-1][0]<.001 and records[2][0]<.001
    assert records[0][0]>records[1][0]>0 and records[4][0]>records[3][0]>0
    assert min(records[0][1],records[4][1])>.001
    skin.shape_key_remove(k)


def test_take():
    if 'Fine control' in face:
        scene.frame_set(1)
        old=reference()
        for k,v in old.items():face[k]=v
        face.update_tag()
        bpy.context.view_layer.update()
        assert .001<mag(sample(skin)).max()<.1
    ks=hair.data.shape_keys.key_blocks
    def points(name):
        q=np.empty((len(ks[name].data),3),dtype='f')
        ks[name].data.foreach_get('co',q.ravel())
        return q.reshape(762,28,3)
    basis=points('Basis')
    span=mag(np.diff(basis,axis=1))
    roots=stretch=0.
    tips=[]
    checks=(1,20,41,53,77,98,107,110,129,156,167,192)
    for fr in range(1,193):
        p=points('Wind %05d'%fr)
        roots=max(roots,mag((p-basis)[:,:2]).max())
        stretch=max(stretch,abs(mag(np.diff(p,axis=1))-span).max())
        tips.append((p-basis)[:,-1]*1000.)
        if fr in checks:
            scene.frame_set(fr)
            row=[]
            for ob in (skin,lips):
                a=mag(sample(ob))
                row.append(np.round(np.percentile(a,[95.,100.]),5))
                assert a.max() < (.001 if fr==1 and 'Fine control' not in face else .9)
            print('Surface excursion p95 and peak, skin and lips in mm',fr,*row)
    print('Root and segment drift in mm',roots*1.e3,stretch*1.e3)
    print('Tip step and second difference in mm',
          np.percentile(mag(np.diff(tips,axis=0)),[50,99,100]),
          np.percentile(mag(np.diff(tips,n=2,axis=0)),[50,99,100]))
    assert roots<.000001 and stretch<.00000025
    # Pairs derived from the same authored path must have independent dynamics.
    path=np.asarray(tips)
    spread=np.max(mag(path[:,127:]-np.tile(path[:,:127],(1,5,1))),axis=0)
    print('Same-guide tip differences across take (mm)',np.percentile(spread,[0,50,100]))
    assert spread.min()>.1

if body.animation_data and body.animation_data.action:test_take()
else:test_pull()
print('Quiet rig checks passed')
