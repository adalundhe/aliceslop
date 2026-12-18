"""Quasi-static skin solve after the face and skull deformers, native Geometry Nodes.

The reference state stores positions, local mobility and neighbourhoods.
No expression values or painted wrinkle paths enter the solver.
"""
import bpy
from mathutils.kdtree import KDTree
import numpy as np
from nell_admission_fit import coordinates, ramp, g
from nell_strain import REFERENCE
from nell_vermilion import _outer_skin

NEIGHBORS=('Lateral +','Lateral -','Vertical +','Vertical -')
BIND='Tissue reference'
MOBILITY='Tissue compliance'
ANCHOR='Muscle attachment'
DRAW='Tissue shift'
THICK='Mobile thickness'


def bind(ob,face,lip):
    # Material coordinates used only in constructing stencils. All constraints
    # use distances in the original and current three-dimensional mesh.
    mesh=ob.data
    p,d,basis=coordinates(ob,face)
    x,y,z=d.T
    w=abs(y)
    ids=np.arange(len(p),dtype='i')
    if lip:
        from nell_tissue import ROOF,SILL
        high=1520.+np.interp(w,np.arange(len(ROOF)),ROOF)
        low=1520.+np.interp(w,np.arange(len(SILL)),SILL)
        edge=np.maximum(z-high,low-z)
        mobile=_outer_skin(mesh,d)*ramp(.75,1.88,edge)*(1-ramp(14.,18.,w))
        mobile*=1-ramp(.56,.85,(w/22.8)**2+((z-1522.2)/10.4)**2)
        span=np.full(len(p),.78)
        bulk=.49
    else:
        # Keep both cut margins, dental contacts and the orbital rim anchored.
        above=ramp(1584,1596,z)*(1-ramp(1624,1634,z))*(1-ramp(40,58,w))
        lid=ramp(13,21,w)*(1-ramp(48,63,w))*ramp(1543,1561,z)*(1-ramp(1567,1574,z))
        brow=g(y/12.)*g((z-1594)/11.)
        cushion=ramp(1499,1518,z)*(1-ramp(1550,1567,z))*ramp(12,26,w)*(1-ramp(41,62,w))
        chin=g(y/20)*g((z-1504)/5.8)
        nose=.44*g((w-11.)/6.2)*g((z-1557)/7.5)
        mobile=ramp(34,66,x)*np.maximum.reduce([above,.71*lid,.98*brow,.84*cushion,.38*chin,nose])
        mouth=ramp(1.,1.32,(y/22.9)**2+((z-1522.5)/11.7)**2)
        mobile*=mouth
        span=1.68+.96*ramp(1576,1600,z)
        bulk=1.24
    graph=bpy.context.evaluated_depsgraph_get()
    neutral=ob.evaluated_get(graph).data
    ref=np.empty_like(p)
    neutral.vertices.foreach_get('co',ref.ravel())
    area=np.empty(len(neutral.polygons),dtype='f')
    neutral.polygons.foreach_get('area',area)
    mesh.attributes[REFERENCE].data.foreach_set('value',area)

    def put(name,key,a):
        attr=mesh.attributes.new(name,key,'POINT')
        attr.data.foreach_set('vector' if key=='FLOAT_VECTOR' else 'value',a.ravel())
    put(BIND,'FLOAT_VECTOR',ref)
    active=ids[mobile>.0001]
    tree=KDTree(len(active))
    for i in active:tree.insert(d[i],int(i))
    tree.balance()
    # A centred four-point material stencil. Use 3D neighbours so folds and
    # the inner returns at the meeting edges of the lips stay separate.
    for name,direction in zip(NEIGHBORS,[(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)]):
        q=ids.copy()
        targets=d[active]+np.outer(span[active],direction)
        for i,v in zip(active,targets):
            _,j,dist=tree.find(v)
            if dist<.86*span[i] and np.linalg.norm(d[i]-d[j])>.32*span[i]:
                q[i]=j
        put(name,'INT',q)
    put(MOBILITY,'FLOAT',mobile.astype('f'))
    put(THICK,'FLOAT',(np.broadcast_to(bulk,len(p))*.001).astype('f'))
    mesh.update()
    print('Tissue vertices',ob.name,len(active),flush=True)


def solver():
    group=bpy.data.node_groups.new('Nell · Attached skin','GeometryNodeTree')
    for io in ['INPUT','OUTPUT']:
        group.interface.new_socket(name='Geometry',in_out=io,socket_type='NodeSocketGeometry')
    def node(kind,label,x,y):
        a=group.nodes.new(kind)
        a.label=a.name=label
        a.location=(x,y)
        return a
    def set_input(n,k,v):
        if isinstance(v,bpy.types.NodeSocket):group.links.new(v,n.inputs[k])
        else:n.inputs[k].default_value=v
    def attr(name,kind,x,y):
        n=node('GeometryNodeInputNamedAttribute',name,x,y)
        n.data_type=kind
        n.inputs['Name'].default_value=name
        return n.outputs['Attribute']
    def write(geo,name,src,x,y):
        n=node('GeometryNodeStoreNamedAttribute',name,x,y)
        n.domain='POINT'
        n.data_type='FLOAT_VECTOR'
        set_input(n,'Geometry',geo)
        set_input(n,'Name',name)
        set_input(n,'Value',src)
        return n.outputs[0]
    def op(kind,label,v,w,x,y):
        n=node('ShaderNodeMath',label,x,y)
        n.operation=kind
        set_input(n,0,v)
        set_input(n,1,w)
        return n.outputs[0]
    def vec(kind,label,v,w,x,y):
        n=node('ShaderNodeVectorMath',label,x,y)
        n.operation=kind
        set_input(n,0,v)
        if w is not None:set_input(n,3 if kind=='SCALE' else 1,w)
        return n.outputs['Value' if kind in ('LENGTH','DOT_PRODUCT','DISTANCE') else 'Vector']
    def sample(value,index,x,y):
        n=node('GeometryNodeFieldAtIndex','Paired point',x,y)
        n.data_type='FLOAT_VECTOR'
        n.domain='POINT'
        set_input(n,'Value',value)
        set_input(n,'Index',index)
        return n.outputs['Value']
    def smooth(value,count,x,y):
        n=node('GeometryNodeBlurAttribute','Bending resistance',x,y)
        n.data_type='FLOAT_VECTOR'
        set_input(n,'Value',value)
        set_input(n,'Iterations',count)
        return n.outputs['Value']
    def shift(geo,delta,x,y):
        n=node('GeometryNodeSetPosition','Relax surface',x,y)
        set_input(n,'Geometry',geo)
        set_input(n,'Offset',delta)
        return n.outputs['Geometry']

    geo=node('NodeGroupInput','Posed face',-2370,860).outputs[0]
    pos=node('GeometryNodeInputPosition','Skin point',-2320,300).outputs[0]
    geo=write(geo,ANCHOR,pos,-2130,860)
    # Material conservation. A small patch of constant volume gains
    # thickness as it loses projected area. Mobile fraction in metres.
    rest=attr(REFERENCE,'FLOAT',-2180,-280)
    now=node('GeometryNodeInputMeshFaceArea','Current area',-2240,-500).outputs[0]
    ratio=op('DIVIDE','Inverse area',rest,now,-1940,-260)
    area=op('SUBTRACT','Change of thickness',ratio,1.,-1740,-200)
    valid=op('GREATER_THAN','Exclude slivers',rest,1.e-9,-1730,-480)
    bounded=node('ShaderNodeClamp','Bound local bulge',-1520,-165)
    set_input(bounded,0,area)
    set_input(bounded,1,-.25)
    set_input(bounded,2,.29)
    d=op('MULTIPLY','Effective strain',bounded.outputs[0],valid,-1320,-235)
    face=node('GeometryNodeFieldOnDomain','Triangle area',-1110,-186)
    face.data_type='FLOAT'
    face.domain='FACE'
    set_input(face,'Value',d)
    thick=attr(THICK,'FLOAT',-1100,70)
    expand=op('MULTIPLY','Outward travel',face.outputs[0],thick,-870,110)
    normal=node('GeometryNodeInputNormal','Surface normal',-900,350).outputs['Normal']
    normal=smooth(normal,2,-680,350)
    bulk=vec('SCALE','Skin volume',normal,expand,-430,300)
    amount=attr(MOBILITY,'FLOAT',-355,-120)
    bulk=vec('SCALE','Regional mobility',smooth(bulk,2,-215,300),amount,0,405)
    geo=shift(geo,bulk,240,860)
    geo=write(geo,'Tissue volume target',pos,490,860)
    enter=node('GeometryNodeRepeatInput','Elastic solve',780,860)
    leave=node('GeometryNodeRepeatOutput','Equilibrium',3575,860)
    enter.pair_with_output(leave)
    set_input(enter,'Iterations',5)
    set_input(enter,'Geometry',geo)
    # Damped distance projection in four material directions. Restoring
    # extension pulls neighbouring points toward each other. Shortening
    # makes them push apart, including out of plane on a curved patch.
    point=node('GeometryNodeInputPosition','Current iterate',900,335).outputs[0]
    bind=attr(BIND,'FLOAT_VECTOR',920,90)
    forces=[]
    for i,key in enumerate(NEIGHBORS):
        y=-250-i*590
        index=attr(key,'INT',930,y)
        r=sample(bind,index,1140,y-184)
        v=sample(point,index,1140,y+58)
        length=vec('DISTANCE','Rest chord',bind,r,1350,y-200)
        diff=vec('SUBTRACT','Relative position',point,v,1350,y+60)
        current=vec('LENGTH','Current chord',diff,None,1550,y)
        scale=op('DIVIDE','Stretch ratio',length,current,1740,y-73)
        # A self neighbour is a clamped boundary and has zero chord.
        force=op('SUBTRACT','Length error',scale,1.,1940,y-52)
        clamp=node('ShaderNodeClamp','Bound spring correction',2130,y-42)
        set_input(clamp,0,force)
        set_input(clamp,1,-.38)
        set_input(clamp,2,.38)
        forces.append(vec('SCALE',key+' force',diff,clamp.outputs[0],2340,y))
    force=forces[0]
    for i,v in enumerate(forces[1:]):
        force=vec('ADD','Spring sum',force,v,2540+i*77,-248-i*346)
    response=vec('SCALE','Jacobi step',force,.192,2790,-148)
    target=attr('Tissue volume target','FLOAT_VECTOR',2210,535)
    drift=vec('SUBTRACT','Foundation extension',point,target,2450,535)
    elastic=vec('SCALE','Attachment force',drift,-.205,2670,535)
    total=vec('ADD','Net force',response,elastic,2880,470)
    # Resist kinks and reduce integration error at unevenly spaced samples.
    delta=vec('SCALE','Tissue slide',smooth(total,1,3070,325),amount,3270,355)
    geo=shift(enter.outputs['Geometry'],delta,3350,860)
    set_input(leave,'Geometry',geo)
    base=attr(ANCHOR,'FLOAT_VECTOR',3730,370)
    move=vec('SUBTRACT','Final excursion',pos,base,3920,505)
    geo=write(leave.outputs['Geometry'],DRAW,move,4140,850)
    for i,key in enumerate((ANCHOR,'Tissue volume target')):
        remove=node('GeometryNodeRemoveAttribute','Release temporary field',4380+220*i,850)
        set_input(remove,'Geometry',geo)
        set_input(remove,'Name',key)
        geo=remove.outputs[0]
    end=node('NodeGroupOutput','Relaxed surface',4870,850)
    set_input(end,'Geometry',geo)
    return group


def install(s):
    s.frame_set(1)
    bpy.context.view_layer.update()
    group=solver()
    for name in ('Complexion','Vermilion'):
        ob=s.objects['head · '+name]
        bind(ob,s.objects['Nell | Face controls'],name=='Vermilion')
        mod=ob.modifiers.new('Nell · Tissue mechanics','NODES')
        mod.node_group=group
        ob.modifiers.move(len(ob.modifiers)-1,len(ob.modifiers)-2)
        bpy.context.view_layer.update()
