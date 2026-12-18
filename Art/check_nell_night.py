"""Inspect evaluated local responses, skin, light paths and particle attachment."""
from pathlib import Path
import sys,bpy,numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).parent))
from nell_rain import SKIN,FACE,FREE,LOCKS,verts,coordinates,lip_clearance
from nell_controls import channels,path
from nell_nuance import CENTRAL,REGIONAL
from nell_spine import BODY,CHAIN,ROT
s=bpy.context.scene
f=s.objects[FACE]
b=s.objects[BODY]
o=s.objects['Nell · Expression response']
active=s.objects['Nell · Exposure']
skin=s.objects[SKIN]
assert b and f
def refresh(ob):
    ob.update_tag()
    bpy.context.view_layer.update()
def ev(ob):
    return ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
def points(ob):
    return verts(ev(ob).data).astype(float)
def mm(v):return np.linalg.norm(v,axis=-1)*1000.
for ob in [*s.objects,*bpy.data.shape_keys,*bpy.data.node_groups,*[m.node_tree for m in bpy.data.materials if m.node_tree]]:
    if ob.animation_data:
        for c in ob.animation_data.drivers:
            d=c.driver
            assert d.is_valid and (d.type!='SCRIPTED' or d.is_simple_expression),(ob.name,c.data_path)
assert len(s.objects[FREE].data.splines)==762
assert all(s.objects[n].visible_shadow for n in (*LOCKS,FREE,'Nell · Feathered roots'))
assert not any(ob.data.animation_data and ob.data.animation_data.action for ob in s.objects if ob.type=='LIGHT' and not ob.hide_render)
props={k for rows in channels(f).values() for _,group in rows for k in group}
keys={stem+suff for names,ss in [(REGIONAL,('.L','.R')),(CENTRAL,('',))] for stem in names for suff in ss}
assert keys|{'Trim '+k for k in keys}<=props
print('Response channels',len(keys),'scalar plus paired trims',len(props),'face properties')
if s.objects.get('Nell · Fingers'):
    hands=s.objects['Nell · Fingers']
    assert sum(len(group) for rows in channels(hands).values() for _,group in rows)==38
if not b.animation_data or not b.animation_data.action:
    for stem,(_,src,_) in list(REGIONAL.items())+list(CENTRAL.items()):
        for suf in ('.L','.R') if stem in REGIONAL else ('',):
            key=stem+suf
            origin=src+suf
            old=f[origin]
            default=f[key]
            f[origin]=.52
            refresh(f)
            before={k:o[k] for k in o.keys()}
            f['Trim '+key]=.45
            refresh(f)
            changed=[k for k in o.keys() if abs(o[k]-before[k])>1.e-6]
            assert changed==[origin],(key,changed)
            f['Trim '+key]=0.
            f[key]=1.
            refresh(f)
            assert abs(o[origin]-.52)<.00001,(key,o[origin])
            f[origin]=old;f[key]=default
    f['Blink.L']=1.
    f['Lower lid.L']=1.
    p=coordinates(skin,f)[1]
    eye=(p[:,0]>46.)&(abs(abs(p[:,1])-31.)<10.)&(abs(p[:,2]-1564.)<4.)
    if 'Nell · Attention' in s.objects:
        # Positive corner lift recruits the eye compression corrective when
        # cheek and lid tension are already active. Test this combination
        # separately from the original isolated trim at bind tone.
        import nell_attention as a
        refresh(f)
        held=points(skin)
        for amount,limit in ((-.5,.001),(.5,.001),(1.,.008)):
            f['Trim Corner height.L']=amount
            refresh(f)
            shift=mm(points(skin)-held)
            print('Resting intent, corner trim and orbital travel in mm',amount,shift[eye].max())
            assert shift.max()>.1 and shift[eye].max()<limit
        f['Trim Corner height.L']=0.
        for k in a.pose(a.create(s),0.,s.objects[a.DIRECTOR])[FACE]:
            f[k]=.33 if k=='Brow effort' else 0.
        f['Blink.L']=f['Lower lid.L']=1.
    refresh(f)
    x=points(skin)
    f['Trim Corner height.L']=1.
    refresh(f)
    change=mm(points(skin)-x)
    print('Corner trim peak mm full and orbital',change.max(),change[eye].max())
    assert change.max()>.006 and change[eye].max()<.005
    print('All independent response checks passed')
elif s.objects.get('Nell · Water beads and cinders'):
    # Test real light paths across the same material points. The light is
    # finite, so these centre rays are a diagnostic, not a shadow mask.
    pos=coordinates(skin,f)[1]
    x,y,z=pos.T
    ids=np.where((x>56)&(abs(y)>18)&(z>1528)&(z<1623))[0][::9]
    src=s.objects['Window · unlit platform']
    beads=s.objects['Nell · Water beads and cinders']
    margin=lip_clearance(s)
    drift=np.empty(len(margin),'f')
    skin.data.attributes['Drift'].data.foreach_get('value',drift)
    assert np.max(drift[margin<=4.])==0. and drift.max()>.1
    pins=np.asarray([v.value for v in list(beads.data.attributes["Skin vertex"].data)[::42]],int)
    assert len(pins)==166
    print('Closest pinned bead / dust to lip in rest mm',margin[pins[2:106]].min(),margin[pins[106:]].min())
    assert margin[pins[2:106]].min()>9. and margin[pins[106:]].min()>15.
    # Include running beads. Check the closest point on the posed lip
    # triangles, allowing for the maximum radius of each irregular speck.
    distances=[]
    for frame in range(1,s.frame_end+1):
        s.frame_set(frame)
        lip=BVHTree.FromObject(s.objects['head · Vermilion'],bpy.context.evaluated_depsgraph_get())
        caps=points(beads).reshape(len(pins),42,3)
        centres=caps.mean(1)
        gap=np.array([lip.find_nearest(q)[3] for q in centres])*1000.-mm(caps-centres[:,None]).max(1)
        distances.append([gap[:2].min(),gap[2:106].min(),gap[106:].min()])
    nearest=np.min(distances,axis=0)
    print(len(distances),'frames, min clearance mm for moving rain, fixed rain and specks',nearest)
    assert np.all(nearest>[5.,7.,10.]),nearest
    line=[]
    for fr in (1,53,73,107,169):
        s.frame_set(fr)
        verts_now=points(skin)[ids]
        hit=np.zeros(len(ids),bool)
        for n in LOCKS:
            tree=BVHTree.FromObject(s.objects[n],bpy.context.evaluated_depsgraph_get())
            for j,q in enumerate(verts_now):
                origin=Vector(q)
                a,_,_,_=tree.ray_cast(origin,src.location-origin,.4)
                hit[j]|=a is not None
        line.append(hit)
        mesh=points(beads).reshape(-1,42,3)
        tree=BVHTree.FromObject(skin,bpy.context.evaluated_depsgraph_get())
        gaps=np.array([tree.find_nearest(p)[3] for p in mesh.mean(1)])*1000
        assert np.percentile(gaps,95)<.3 and np.max(gaps)<1.4,(fr,gaps.max())
        posture=np.array([b.pose.bones[k].tail[:] for k in ['pelvis',*CHAIN]])@ROT*1.e3
        posture-=posture[0].copy()
        offset=posture-posture[-1]*posture[:,2:]/posture[-1,2]
        print('Frame',fr,'pelvis to T1 lateral departure mm',offset[:,1].max(),
              'ray hits',hit.sum(),'bead distance mm p95 and peak',np.percentile(gaps,[95,100]))
    toggles=np.any(np.array(line)!=line[0],axis=0).sum()
    print('Material points with changed visibility',toggles,'of',len(ids))
    assert toggles>.01*len(ids)
    old=points(beads).reshape(-1,42,3)
    strength=active['Dust specks']
    active['Dust specks']=0.
    refresh(active)
    clean=points(beads).reshape(old.shape)
    assert np.max(abs(clean[:106]-old[:106]))<.000001
    assert np.ptp(clean[106:],axis=1).max()<.000001
    assert np.ptp(old[106:],axis=1).max()>.00003
    active['Dust specks']=strength
    active['Rain']=0.
    refresh(active)
    new=points(beads).reshape(old.shape)
    assert np.max(abs(new[106:]-old[106:]))<.000001
    assert np.ptp(new[:106],axis=1).max()<.000001
    print('Water and particle isolation passed')

