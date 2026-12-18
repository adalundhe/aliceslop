"""Blender -b Art/Nell-Night-Listening.blend --threads 2 --python-exit-code 1 -P Art/check_yard_topology.py

Capture head geometry from a RENDER depsgraph without shading, rendering pixels
or writing the scene. Then run python3 Tools/check-nell-topology.py listening.
Generated references and masks live in AliceSlop/Saved/NellTopology.
"""
from pathlib import Path
import json
import struct
import sys
import traceback
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_yard_jaw import GAME, FACE, STAGE, SCENE, regions
from export_yard_groom import head
from nell_admission_fit import coordinates
from nell_blink import fibres
from nell_fibre_mask import MASK, OUTPUTS

OUT = GAME / 'Saved' / 'NellTopology'
NAMES = tuple('head · ' + name for name in
              ('Complexion','Vermilion','Skin','Cornea','Chestnut','Patinated brass','Moonstone','Chestnut.001'))
TONGUE = 'Nell · Tongue'
CURVES = tuple('Nell · ' + name for name in ('Hair lengths','Hair crown','Flyaways on the drape',
                'Flyaways on the crown','Free fibres','Feathered roots'))
TAKES = {0:97., 108:140.2, 145:155., 170:165., 171:165.4, 208:180.2, 255:199.}
SLOTS = (0,1,2,3,'tongue')


def tri(mesh):
    t = np.empty((len(mesh.loop_triangles),3), '<i4')
    mesh.loop_triangles.foreach_get('vertices', t.ravel())
    return t


def signature(name, vertices, indices):
    return dict(name=name,vertices=vertices,indices=indices.size,
                crc=zlib.crc32(indices.astype('<u4',copy=False).tobytes()))


def drape():
    # ND01 says which of the *retained* filaments move into section 8.
    # The Blender Geometry Nodes output determines visibility independently.
    data = (GAME/'Content/Orra/nell_drape.orra').read_bytes()
    fmt,chains,points,bones,volumes = struct.unpack_from('<4s4i',data)
    assert fmt == b'ND01'
    p = 20+4*(6+3+3*bones)+28*volumes+16*chains+40*points
    for n in (180487,416322):
        size,count = struct.unpack_from('<ii',data,p)
        assert n == size
        moving = np.zeros(n,bool)
        moving[np.frombuffer(data,'<i4',2*count,p+8)[::2]] = True
        p += 8+20*count
        yield moving


def orbital_fibres(n,original,retained):
    # Reconstruct the same sculpt coordinates that the blink rig uses.
    # A box around the orbital rim also catches hair crossing the temples.
    points,tags,_=head()
    kind=tags&255
    source=(kind==14)|((kind==10)&(tags!=266))
    assert original.size==np.count_nonzero(source)
    facial=original[(tags[source].reshape(-1,3)[:,0]>>8)==0]
    rest=np.zeros((n,3))
    rest[facial]=points[source&(tags>>8==0),:3].reshape(-1,3,3)
    in_face=np.zeros(n,bool)
    in_face[facial]=True
    assert np.array_equal(facial,retained[in_face[retained[:,0]]])
    assert in_face.sum()==34234
    lashes,rims=np.zeros(n,bool),np.zeros(n,bool)
    counts={20:0,246:0}
    for ids,path in fibres(rest,facial):
        counts[len(path)]+=1
        (lashes if len(path)==20 else rims)[ids]=True
    assert counts=={20:162,246:4},counts
    return {'eyebrows':in_face&~(lashes|rims),'lashes':lashes,'wet_lid_rims':rims}


def geometry(graph):
    assert graph.mode == 'RENDER'
    stats,counts,partitions = {},{},{}
    report = dict(source=Path(bpy.data.filepath).name,mode=graph.mode,frames=TAKES,
                  objects=stats,sections=counts,regions=partitions)
    names = set(NAMES+(TONGUE,)+OUTPUTS+CURVES)
    for ob in SCENE.objects:
        if ob.type not in ('MESH','CURVE','CURVES'): continue
        if ob.name not in names and not ob.name.startswith(('head · ','Nell · ')):continue
        obj = ob.evaluated_get(graph)
        data = obj.data
        mods = []
        for m in ob.modifiers:
            mods.append(dict(name=m.name,type=m.type,render=m.show_render,viewport=m.show_viewport,
                             levels=getattr(m,'levels',None),render_levels=getattr(m,'render_levels',None)))
        entry = dict(type=ob.type,hidden=ob.hide_render,camera=ob.visible_camera,modifiers=mods)
        stats[ob.name]=entry
        if ob.type=='MESH':
            entry.update(base=len(ob.data.polygons),polygons=len(data.polygons),
                         vertices=len(data.vertices),triangles=len(data.loop_triangles))
        elif ob.type=='CURVES':
            entry.update(curves=len(data.curves),points=len(data.points))
        else:
            entry.update(curves=len(data.splines),points=sum(len(sp.points) for sp in data.splines))
    assert names <= set(stats), names-set(stats)
    for name in names:
        if name not in (NAMES[4],NAMES[7]):
            assert not stats[name]['hidden'] and stats[name]['camera'], name

    def record(label,slot,mask,faces):
        # Count every face touching the region. Boundaries overlap deliberately.
        ids = np.flatnonzero(mask).astype('<u4')
        assert len(ids), label
        ids.tofile(OUT/(label+'.ids'))
        partitions[label] = dict(slot=slot,vertices=len(ids),
                                  triangles=int(np.count_nonzero(mask[faces].any(axis=1))))

    skin,lips=regions()
    x,y,z=coordinates(SCENE.objects[NAMES[0]],FACE)[1].T
    w=abs(y)
    skin.update(eye_area=(x>31)&(w>=8)&(w<=56)&(z>=1564)&(z<=1605),
                eyelids=(x>47)&(w>=13)&(w<=49)&(z>=1571)&(z<=1590),
                nose=(x>58)&(w<=18)&(z>=1536)&(z<=1586),
                cheeks=(x>15)&(w>=17)&(w<=68)&(z>=1511)&(z<=1572),
                jaw=(x>=-10)&(z>=1460)&(z<=1525+.25*w),
                forehead=(x>28)&(z>=1600)&(z<=1650)&(w<=54))
    oral=SCENE.objects[NAMES[2]]
    arch=oral.vertex_groups['Upper dental arch'].index
    dental=np.fromiter((any(g.group==arch and g.weight>0 for g in v.groups)
                         for v in oral.data.vertices),bool)
    oz=coordinates(oral,FACE)[1][:,2]
    ey=coordinates(SCENE.objects[NAMES[3]],FACE)[1][:,1]
    regions_by_slot={0:skin,1:lips,2:{'upper_teeth':dental,'oral_cavity':~dental&(oz<1535),
                                      'tear_ducts':(oz>=1560)&(oz<1590),'forehead_scar':oz>=1590,
                                      'cheek_mole':(oz>=1535)&(oz<1560)},
                     3:{'eyes_positive_y':ey>0,'eyes_negative_y':ey<=0}}
    base=0
    moved=[]
    layers=drape()
    for slot,name in list(enumerate(NAMES))+[('tongue',TONGUE)]:
        ob=SCENE.objects[name]
        mesh=ob.evaluated_get(graph).data
        n=len(mesh.vertices)
        faces=tri(mesh)
        if slot in (4,7):
            layer=int(slot==7)
            source=ob.data
            n=len(source.vertices)
            original=tri(source)
            mask=np.empty(n,'?')
            source.attributes[MASK].data.foreach_get('value',mask)
            assert (mask[original]==mask[original[:,0],None]).all()
            retained=original[mask[original[:,0]]]
            output=SCENE.objects[OUTPUTS[layer]].evaluated_get(graph).data
            assert np.count_nonzero(mask)==len(output.vertices)
            assert np.array_equal((np.cumsum(mask)-1)[retained],tri(output)),OUTPUTS[layer]
            moving=next(layers)[retained].any(axis=1)
            faces=retained[~moving]
            # Extract uses first appearance after filtering, per layer.
            _,first,inverse=np.unique(retained[moving].ravel(),return_index=True,return_inverse=True)
            moved.append(base+first.argsort().argsort()[inverse.ravel()])
            base+=len(first)
            if slot==4:
                for label,subset in orbital_fibres(n,original,faces).items():
                    record(label,slot,subset,faces)
        elif slot=='tongue':
            # The UE attachment tessellates once at bind. Count quads and
            # vertices after render evaluation and compare its bind diagonals.
            assert len(ob.data.polygons)==len(mesh.polygons) and len(ob.data.vertices)==n
            faces=tri(ob.data)
        counts[slot]=signature(name,n,faces)
        for label,mask in regions_by_slot.get(slot,{}).items():
            record(label,slot,mask,faces)
    counts[8]=signature('Moving filaments',base,np.concatenate(moved))
    return report


def positions(graph,k):
    for slot in SLOTS:
        name=TONGUE if slot=='tongue' else NAMES[slot]
        ob=SCENE.objects[name].evaluated_get(graph)
        points=np.empty((len(ob.data.vertices),3),'f')
        ob.data.vertices.foreach_get('co',points.ravel())
        world=np.asarray(ob.matrix_world)
        xyz=(points@world[:3,:3].T+world[:3,3])@STAGE.T*100.
        assert np.isfinite(xyz).all()
        xyz.astype('<f4').tofile(OUT/f'face{k}_{slot}.bin')


def main():
    OUT.mkdir(exist_ok=True,parents=True)
    report={}
    faults=[]
    class TopologyEngine(bpy.types.RenderEngine):
        bl_idname='NELL_TOPOLOGY'
        bl_label='Nell geometry audit'
        def render(self,graph):
            try:
                report.update(geometry(graph))
                positions(graph,0)
            except Exception:
                faults.append(traceback.format_exc())
    SCENE.frame_set(97)
    # Saved Night files predate the temple fit. Run its authoring step
    # against the actual Listening rig before counting the rendered curves.
    from nell_temples import install
    install(SCENE)
    old=SCENE.render.engine
    bpy.utils.register_class(TopologyEngine)
    try:
        SCENE.render.engine='NELL_TOPOLOGY'
        bpy.ops.render.render(write_still=False)
    finally:
        SCENE.render.engine=old
        bpy.utils.unregister_class(TopologyEngine)
    if faults: raise RuntimeError(faults[0])
    assert report
    for k,f in TAKES.items():
        if not k:continue
        SCENE.frame_set(int(f),subframe=f-int(f))
        graph=bpy.context.evaluated_depsgraph_get()
        # Only reuse viewport poses for surfaces with identical modifiers.
        for slot in SLOTS:
            obj=report['objects'][report['sections'][slot]['name']]
            assert all(m['viewport']==m['render'] and m['levels']==m['render_levels'] for m in obj['modifiers'])
        positions(graph,k)
    (OUT/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print('RENDER',report['sections'])
    print('REGIONS',report['regions'])


if __name__=='__main__':
    main()
