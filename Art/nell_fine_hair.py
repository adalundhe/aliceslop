"""Secondary fibres on Arc's simulated guides. Native geometry after the keys.

The existing solver handles gravity, motion, wind, length and head contact on
each guide. Children respond to the measured transverse deflection and twist.
They do not have their own time integrator or independent collision solve.
"""
import bpy
import numpy as np

COPIES=6     # one original and five finer fibres
SIDES=6


def _sampling_table(scene,ob,n,w):
    """Per-station data in the guide's local space, indexed in duplicate order."""
    sp=ob.data.splines
    rng=np.random.default_rng(54007)
    p=np.empty((n*w,3),dtype='f')
    ob.data.shape_keys.key_blocks['Basis'].data.foreach_get('co',p.ravel())
    p=p.reshape(n,1,w,3)
    u=np.linspace(0.,1.,w)[None,None,:,None]
    # Clamp roots. Long back strands part company further than temple wisps.
    loose=np.clip((u-.06)/.94,0.,1.)**1.48
    back=(p[:,:,:1,0:1]<0.)
    spread=np.where(back,1.9,1.)
    def draw(a,b):return rng.uniform(a,b,(n,COPIES,1,1))
    def unit(a):return a/np.maximum(np.linalg.norm(a,axis=-1,keepdims=True),1.e-9)
    tangent=unit(np.gradient(p,axis=2))
    side=unit(np.cross(tangent,[1.,0.,0.]))
    radial=np.cross(tangent,side)
    angle=draw(0.,2*np.pi)+u*draw(-2.2,2.2)+.38*np.sin(u*7.+draw(0.,6.28))
    wave=draw(.14,.39)*np.sin(u*draw(6.,13.)+draw(-3.,3.))
    fly=draw(0.,1.)>.86
    # One slow variation per shaft. A minority lift away from the main bundle.
    spread=spread*(1.+.67*fly)
    length=.001*spread*(draw(.14,.54)*np.sin(u*2.04)+loose*(draw(.17,1.07)+wave))
    offset=length*(np.cos(angle)*side+np.sin(angle)*radial)
    hold=draw(-.064,.085)*(1.+.43*fly)*loose
    twist=draw(-.043,.047)*(1.+.45*fly)*loose*np.cos(1.3*u+draw(-1.,1.))
    # Child diameters near the roots are 38–74 micrometres. Fade to a fine point.
    radii=draw(.19,.37)*(1.-.96*u**draw(1.5,3.4))*(1.+.037*np.sin(u*8.7+draw(0.,6.28)))
    colors=np.asarray([s.material_index for s in sp],dtype='f')[:,None,None,None]
    tone=np.where(draw(0.,1.)<.71,colors,rng.choice([0,0,1,1,3],(n,COPIES,1,1)))
    for a in (offset,hold,twist):a[:,0]=0
    radii[:,0,:,0]=np.asarray([[q.radius for q in s.points] for s in sp])
    tone[:,0]=colors[:,0]
    mesh=bpy.data.meshes.new('Nell · Fibre rest samples')
    mesh.vertices.add(n*COPIES*w)
    rest=np.repeat(p,COPIES,axis=1)
    mesh.vertices.foreach_set('co',rest.ravel())
    for name,value in [('Root curl',offset),('Yield',hold),('Swirl',twist),
                       ('Fibre radius',radii),('Pigment',np.broadcast_to(tone,radii.shape))]:
        vector=value.shape[-1]==3
        attr=mesh.attributes.new(name,'FLOAT_VECTOR' if vector else 'FLOAT','POINT')
        attr.data.foreach_set('vector' if vector else 'value',value.astype('f').ravel())
    mesh.update()
    obj=bpy.data.objects.new('Nell · Fibre response table',mesh)
    scene.collection.objects.link(obj)
    obj.hide_render=True
    obj.hide_set(True)
    obj.hide_select=True
    return obj


def install(scene):
    """Optional low-cost alternative for the original Arc 127-guide asset."""
    ob=scene.objects['Nell · Free fibres']
    n=len(ob.data.splines)
    if n!=127:
        raise ValueError('Use the original 127 guides, before independent strand expansion.')
    w=len(ob.data.splines[0].points)
    assert ob.data.bevel_depth>0 and all(len(s.points)==w for s in ob.data.splines)
    table=_sampling_table(scene,ob,n,w)
    tree=bpy.data.node_groups.new('Nell · Fine fibres','GeometryNodeTree')
    for direction in ('INPUT','OUTPUT'):
        tree.interface.new_socket(name='Geometry',in_out=direction,socket_type='NodeSocketGeometry')
    def node(kind,label,x,y):
        k=tree.nodes.new(kind)
        k.name=k.label=label
        k.location=(x,y)
        return k
    link=tree.links.new
    source=node('NodeGroupInput','After guide solve',-1200,800)
    copies=node('GeometryNodeDuplicateElements','Fine neighbours',-980,800)
    copies.domain='SPLINE'
    copies.inputs['Amount'].default_value=COPIES
    link(source.outputs[0],copies.inputs[0])
    info=node('GeometryNodeObjectInfo','Rest and flexibility',-1690,-50)
    info.inputs['Object'].default_value=table
    ix=node('GeometryNodeInputIndex','Station index',-1690,-440)
    pos=node('GeometryNodeInputPosition','Solved position',-1230,420)
    tangent=node('GeometryNodeInputTangent','Shaft direction',-980,215)
    def sample(name,row,vector=False,index=None):
        y=145-260*row
        kind='FLOAT_VECTOR' if vector else 'FLOAT'
        if name=='Rest':
            value=pos.outputs[0]
        else:
            attr=node('GeometryNodeInputNamedAttribute',name,-1310,y)
            attr.data_type=kind
            attr.inputs['Name'].default_value=name
            value=attr.outputs['Attribute']
        reader=node('GeometryNodeSampleIndex','Read '+name,-1060,y)
        reader.data_type=kind
        reader.domain='POINT'
        link(info.outputs['Geometry'],reader.inputs['Geometry'])
        link(value,reader.inputs['Value'])
        link(ix.outputs[0] if index is None else index,reader.inputs['Index'])
        return reader.outputs[0]
    def vec(op,label,a,b,x,y):
        m=node('ShaderNodeVectorMath',label,x,y)
        m.operation=op
        link(a,m.inputs[0])
        link(b,m.inputs['Scale' if op=='SCALE' else 1])
        return m.outputs[0]
    delta=vec('SUBTRACT','Deflection',pos.outputs[0],sample('Rest',0,True),-720,440)
    axial=vec('PROJECT','Along shaft',delta,tangent.outputs[0],-490,430)
    bend=vec('SUBTRACT','Transverse bend',delta,axial,-255,430)
    turn=vec('CROSS_PRODUCT','Torsional response',tangent.outputs[0],delta,-465,70)
    lag=vec('SCALE','Flexible tip',bend,sample('Yield',1),-35,430)
    curl=vec('SCALE','Different twist',turn,sample('Swirl',2),-35,80)
    change=vec('ADD','Deflected offset',lag,curl,190,420)
    offset=vec('ADD','Rooted separation',change,sample('Root curl',3,True),420,410)
    setpos=node('GeometryNodeSetPosition','Guide and flyaways',670,800)
    link(copies.outputs[0],setpos.inputs[0])
    link(offset,setpos.inputs['Offset'])
    # Moving bevel into GN exposes legacy POLY splines to the modifier.
    profile=node('GeometryNodeCurvePrimitiveCircle','Original profile',650,185)
    profile.inputs['Radius'].default_value=ob.data.bevel_depth
    profile.inputs['Resolution'].default_value=SIDES
    tube=node('GeometryNodeCurveToMesh','Taper each shaft',905,800)
    link(setpos.outputs[0],tube.inputs['Curve'])
    link(profile.outputs[0],tube.inputs['Profile Curve'])
    link(sample('Fibre radius',4),tube.inputs['Scale'])
    # Material lookup takes place on quads, after expansion of the shaft.
    # Every open POLY spline evaluates to (w-1)*SIDES quads, in spline order.
    face=node('ShaderNodeMath','Shaft number',-1730,-1070)
    face.operation='DIVIDE'
    link(ix.outputs[0],face.inputs[0])
    face.inputs[1].default_value=(w-1)*SIDES
    floor=node('ShaderNodeMath','Whole shaft',-1730,-1250)
    floor.operation='FLOOR'
    link(face.outputs[0],floor.inputs[0])
    pick=node('ShaderNodeMath','First station',-1540,-1280)
    pick.operation='MULTIPLY'
    pick.inputs[1].default_value=w
    link(floor.outputs[0],pick.inputs[0])
    color=node('GeometryNodeSetMaterialIndex','Inherited auburn',1150,800)
    link(tube.outputs[0],color.inputs[0])
    link(sample('Pigment',5,index=pick.outputs[0]),color.inputs['Material Index'])
    smooth=node('GeometryNodeSetShadeSmooth','Soft highlights',1390,800)
    smooth.domain='FACE'
    link(color.outputs[0],smooth.inputs[0])
    out=node('NodeGroupOutput','Finished fibres',1610,800)
    link(smooth.outputs[0],out.inputs[0])
    ob.data.bevel_depth=0.
    ob.modifiers.new('Nell · Fine fibres','NODES').node_group=tree
    bpy.context.view_layer.update()
