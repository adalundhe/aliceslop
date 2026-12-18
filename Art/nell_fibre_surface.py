"""Grow fine Cycles curves along deforming guide surfaces, in material space."""
import bpy
import numpy as np
from nell_rain import LOCKS, FACE
from nell_lock_guides import _rest, _sections, _grid

def sample(source, face, seed):
    rest, xyz = _rest(source, face)
    parts, station, u = _sections(source.data, rest)
    rng=np.random.default_rng(seed)
    lengths, rows=[], []
    strands=0
    for ids,k,n in parts:
        if k<=3: continue
        grid=_grid(ids,k,n,station,u)
        ring=xyz[grid]
        radial=np.linalg.norm(ring-ring.mean(axis=1,keepdims=True),axis=-1)
        count=int(np.clip(np.percentile(radial,74)*12200,18,176))
        t=np.linspace(0.,1.,n)[None,:]
        wave=rng.uniform(size=(count,4,1))
        # Neighbouring filaments drift by different fractions of a section
        # and occasionally leave the lock before falling back into it.
        angle=wave[:,0]*k + .38*np.sin(8*t+wave[:,1]*6.28)+.1*np.sin(21*t+wave[:,2]*6.28)
        a=np.floor(angle).astype('i')%k
        b=(a+1)%k
        cut=(a+k//2)%k
        j=np.arange(n)
        offset=.00023+.00046*wave[:,1]+.00081*(.5+.5*np.sin(14*t+wave[:,2]*6.28))
        offset+=.0042*wave[:,3]**12*np.sin(np.pi*t)**2
        offset*=np.clip(t*11,0,1)*np.clip((1-t)*8,0,1)
        lift=np.minimum(.19,offset/(.0002+2*radial[j,a]))
        mix=angle%1
        radius=rng.uniform(.000028,.000054,size=(count,1))*np.clip((1-t)*5,.07,1.)**.62
        rows.append(np.stack((grid[j,a],grid[j,b],grid[j,cut],
                    (1+lift)*(1-mix),(1+lift)*mix,-lift,radius),axis=-1).reshape(-1,7))
        lengths.extend([n]*count)
        strands+=count
    return np.concatenate(rows),lengths,strands


def build(source,face,material,seed):
    rows,lengths,count=sample(source,face,seed)
    name='Nell · '+('Flyaways on the drape' if seed==19 else 'Flyaways on the crown')
    bind(source,name,material,rows,lengths,count)


def bind(source,name,material,rows,lengths,count):
    mesh=bpy.data.hair_curves.new(name)
    mesh.add_curves(lengths)
    mesh.set_types(type='CATMULL_ROM')
    keys = 'ABC' if rows.shape[1]==7 else 'ABCD'
    attributes=list(keys)+['Weight '+k for k in keys]+['Gauge']
    for j,key in enumerate(attributes):
        attr=mesh.attributes.new(key,'INT' if j<len(keys) else 'FLOAT','POINT')
        attr.data.foreach_set('value',rows[:,j].astype('i' if j<len(keys) else 'f'))
    mesh.update_tag()
    ob=bpy.data.objects.new(name,mesh)
    source.users_collection[0].objects.link(ob)
    ob['Follower strands']=count
    ob.data.materials.append(material)
    group=bpy.data.node_groups.new(name,'GeometryNodeTree')
    for io in ['INPUT','OUTPUT']:
        group.interface.new_socket(name='Geometry',in_out=io,socket_type='NodeSocketGeometry')
    def new(kind,x,y):
        node=group.nodes.new(kind)
        node.location=(x*219,y*212)
        return node
    link=group.links.new
    start=new('NodeGroupInput',-1,1)
    end=new('NodeGroupOutput',10,1)
    src=new('GeometryNodeObjectInfo',-1,-.1)
    src.transform_space='RELATIVE'
    src.inputs['Object'].default_value=source
    position=new('GeometryNodeInputPosition',-1,-2.)
    def attribute(label,x,y,typ='FLOAT'):
        n=new('GeometryNodeInputNamedAttribute',x,y)
        n.data_type=typ
        n.inputs['Name'].default_value=label
        return n.outputs['Attribute']
    total=None
    for j,key in enumerate(keys):
        y=-1.8*j
        take=new('GeometryNodeSampleIndex',1,y)
        take.data_type='FLOAT_VECTOR'
        link(src.outputs['Geometry'],take.inputs['Geometry'])
        link(position.outputs[0],take.inputs['Value'])
        link(attribute(key,0,y-.4,'INT'),take.inputs['Index'])
        mul=new('ShaderNodeVectorMath',2,y)
        mul.operation='SCALE'
        link(take.outputs[0],mul.inputs[0])
        link(attribute('Weight '+key,1,y-.99),mul.inputs['Scale'])
        if total is None:
            total=mul.outputs[0]
        else:
            add=new('ShaderNodeVectorMath',2+j,y+.63)
            add.operation='ADD'
            link(total,add.inputs[0])
            link(mul.outputs[0],add.inputs[1])
            total=add.outputs[0]
    fit=new('GeometryNodeSetPosition',5,1)
    link(start.outputs[0],fit.inputs[0])
    link(total,fit.inputs['Position'])
    radius=new('GeometryNodeSetCurveRadius',7,1)
    link(fit.outputs[0],radius.inputs[0])
    link(attribute('Gauge',6,0),radius.inputs['Radius'])
    finish=new('GeometryNodeSetMaterial',8,1)
    finish.inputs['Material'].default_value=material
    link(radius.outputs[0],finish.inputs[0])
    link(finish.outputs[0],end.inputs[0])
    ob.modifiers.new('Follow the moving lock','NODES').node_group=group
    print(name,count,'fibres',len(rows),'points',flush=True)


def install(scene):
    if scene.objects.get('Nell · Flyaways on the crown'): return
    material=bpy.data.materials.new('Chestnut · Scattered fibres')
    tree=material.node_tree
    hair=tree.nodes.new('ShaderNodeBsdfHairPrincipled')
    hair.model='CHIANG'
    hair.parametrization='COLOR'
    hair.location=(-300,240)
    hair.inputs['Color'].default_value=(.045,.013,.006,1.)
    hair.inputs['Roughness'].default_value=.383
    hair.inputs['Radial Roughness'].default_value=.475
    hair.inputs['Random Roughness'].default_value=.18
    hair.inputs['Coat'].default_value=0.
    out=next(n for n in tree.nodes if n.type=='OUTPUT_MATERIAL')
    tree.links.new(hair.outputs[0],out.inputs['Surface'])
    for source,seed in zip(LOCKS,[19,23]):
        build(scene.objects[source],scene.objects[FACE],material,seed)
    bpy.context.view_layer.update()

