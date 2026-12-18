"""Nell's lip volumes and strain-dependent surface, in sculpt millimetres.
Install on a finished Night scene. Preserve the split indices and seal.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_admission_fit import coordinates,add
from nell_tissue import g,ramp,SILL,ROOF,driver
from nell_detail import slider
from nell_membrane import MOBILITY,THICK
from nell_strain import FIELD

FORM='Vermilion profile'
RELIEF='Lip furrows'
COAT='Inner lip moisture'
UPPER='Upper pad yield'
LOWER='Lower pad yield'
FACE='Nell | Face controls'


def anatomy(ob,face):
    # Work on the cutaneous envelope and red surface from the same landmarks.
    rest,p,basis=coordinates(ob,face)
    x,y,z=p.T
    w=abs(y)
    front=ramp(64.,79.,x)*(1-ramp(19.,28.,w))
    t=z-1522.35
    bow=1530.6+1.42*g((w-5.)/3.)-.022*w*w-.63*g(w/3.2)
    shoulder=1512.1+.018*w*w
    body=g((t+.007*w*w)/4.6)
    crown=g((z-bow+.04)/.89)*(1-ramp(7.,18.5,w))
    centre=g((y-.27)/4.5)*g((t-2.1)/2.63)
    wings=g((w-8.3)/4.9)*g((t-3.86)/2.28)
    philtrum=(g((w-4.9)/1.96)-.48*g(y/2.36))*g((z-1532.)/3.5)
    pair=(.91*g((y+6.1)/5.)+g((y-5.36)/4.86))*g((t+4.11)/3.35)
    under=g((z-shoulder+1.68)/2.33)*g(y/13.8)
    angle=g((w-18.65)/4.18)*g((t+1.48)/3.59)
    # Shift the meeting line coherently through both lips. No independent
    # vertical offsets on opposite sides of a sealed mouth.
    travel=-.46*g((y-.35)/4.24)+.14*g((w-8.)/4.15)-.062*g((y+12.)/4.)
    dx=.46*centre+.24*wings+.165*crown+.146*philtrum+.64*pair-.135*under
    dx-=.105*g(y/2.)*g((t+4.3)/2.37)+.14*angle
    dy=.46*np.tanh(.36*y)*angle+.073*np.sin(y*.41)*body
    dz=travel*body+.15*pair-.42*g((z-bow)/1.53)*g((w-4.9)/3.1)+.41*angle
    k=add(ob,rest,(np.column_stack((dx,dy,dz))*front[:,None])@basis,FORM)
    driver(k,face,'f',f=FORM)
    if ob.name!='head · Vermilion':return
    m=ob.data
    move=np.empty(len(p),'f')
    m.attributes[MOBILITY].data.foreach_get('value',move)
    furrow=np.zeros(len(p))
    film=np.zeros(len(p))
    # Start at the two distinct curved boundaries of the opening. Lines
    # fan out, bend, occasionally fork, then die out before reaching skin.
    for sign,name,curve,control in [(1,'Upper',ROOF,UPPER),(-1,'Lower',SILL,LOWER)]:
        u=sign*(z-1520.-np.interp(w,np.arange(len(curve)),curve))
        span=move*ramp(.68,1.73,u)
        film+=ramp(-.95,.15,u)*(1.-ramp(.33,2.92,u))
        pad=g((u-2.96)/2.3)*span
        # The material above a tightening edge thickens and turns while
        # the wet edge stays anchored. A lateral draw flattens the same pad.
        for hand,side in [(1,'.L'),(-1,'.R')]:
            portion=pad*ramp(-2.2,2.2,hand*y)
            delta=np.column_stack([.34+.09*g((w-6.)/3.),-.037*y,
                                   sign*(.18+.17*np.tanh((u-3.)/1.3))])
            k=add(ob,rest,(delta*portion[:,None])@basis,name+' lip load'+side)
            k.slider_min=-1.
            driver(k,face,'k*min(1,max(-1,.50*c+.72*p+.47*r+.33*t-.94*s-.38*a-.26*v))',
                   k=control,c='Lip contact',p='Lip pressure',r='Round',t=name+' tuck',
                   s='Spread'+side,a=('Lift' if sign>0 else 'Depressor')+side,v='Vowel')
        rng=np.random.default_rng(529+sign)
        for j,centre_y in enumerate(np.linspace(-16.,16.,27)):
            start=centre_y+rng.uniform(-.31,.31)
            sway=.079*np.sign(start)+rng.uniform(-.14,.14)
            bend=rng.uniform(-.018,.018)
            phi=rng.uniform(0.,6.28)
            length=rng.uniform(4.8,8.9) if sign<0 else rng.uniform(3.,5.75)
            width=rng.uniform(.155,.31)
            strength=rng.uniform(.058,.146)*(.62 if sign>0 else 1.35)
            d=y-start-u*(sway+bend*u)-.128*np.sin(.91*u+phi)
            shape=ramp(rng.uniform(.15,1.55),2.2,u)*(1-ramp(length*.56,length+.68,u))
            shape*=.88+.12*np.sin(u*2.3+phi)
            # Paired shoulders return material on either side of the trough.
            track=.51*g(d/(2.04*width))-1.36*g(d/width)
            if j%3==0 or (sign<0 and j%2):
                branch=d+(.37 if j%2 else -.32)*(u-2.42)
                track-=.48*ramp(2.26,3.8,u)*g(branch/(width*.84))
            fine=(.058 if sign>0 else .104)*np.sin((7.85+.93*np.cos(phi))*d+.51*np.sin(2.2*u+phi)+phi)
            if sign>0:shape*=.84+.13*np.cos(phi+.71*u)
            furrow+=strength*(track+fine)*shape*span
    # A spatially varying bulge response feeds the existing iterative
    # membrane. Compression and loss of contact differ across the pads.
    bulk=(.49+.235*g((w-5.8)/6.42)*g((t+4.1)/3.75)+.138*g(y/5.4)*g((t-3.)/2.9))
    m.attributes[THICK].data.foreach_set('value',(bulk*.001).astype('f'))
    for label,values in [('Red lip relief',furrow*.001),('Wet margin',np.clip(film,0.,1.)*(1.-ramp(17.,21.,w)))]:
        attr=m.attributes.new(label,'FLOAT','POINT')
        attr.data.foreach_set('value',values.astype('f'))
    m.update()


def relief(ob,f):
    # Use the measured area strain *after* the existing tissue solve.
    # Incoming face controls have already changed the triangle spacing.
    mod=ob.modifiers.new('Nell · Vermilion relief','NODES')
    group=bpy.data.node_groups.new('Nell · Lip compression','GeometryNodeTree')
    mod.node_group=group
    for d in ('INPUT','OUTPUT'):
        group.interface.new_socket(name='Geometry',in_out=d,socket_type='NodeSocketGeometry')
    def new(kind,name,x,y):
        a=group.nodes.new(kind)
        a.name=a.label=name
        a.location=x,y
        return a
    link=group.links.new
    def read(key,y):
        a=new('GeometryNodeInputNamedAttribute',key,-980,y)
        a.data_type='FLOAT'
        a.inputs['Name'].default_value=key
        return a.outputs['Attribute']
    def math(op,a,b,x,y):
        m=new('ShaderNodeMath',op.title(),x,y)
        m.operation=op
        for pin,v in zip(m.inputs,(a,b)):
            if isinstance(v,float):pin.default_value=v
            else:link(v,pin)
        return m.outputs[0]
    entry=new('NodeGroupInput','Relaxed lip',-320,280)
    out=new('NodeGroupOutput','Visible lip',870,260)
    gain=new('ShaderNodeValue','Furrow depth',-710,-505).outputs[0]
    gain.default_value=1.
    d=gain.driver_add('default_value').driver
    v=d.variables.new()
    v.name='amount'
    v.targets[0].id=f
    v.targets[0].data_path='["'+RELIEF+'"]'
    d.expression='amount'
    measured=read(FIELD,-50)
    height=read('Red lip relief',-316)
    amount=math('ADD',1.,math('MULTIPLY',measured,.64,-735,-29),-535,-29)
    reach=math('MULTIPLY',amount,math('MULTIPLY',gain,height,-505,-327),-287,-55)
    n=new('GeometryNodeInputNormal','Deformed normal',-156,109)
    distance=new('ShaderNodeVectorMath','Gather and release',14,38)
    distance.operation='SCALE'
    link(n.outputs[0],distance.inputs[0])
    link(reach,distance.inputs['Scale'])
    offset=new('GeometryNodeSetPosition','Move lip vertices',353,257)
    link(entry.outputs[0],offset.inputs['Geometry'])
    link(distance.outputs[0],offset.inputs['Offset'])
    # The red surface and facial skin have separate materials and armature
    # weights. Follow each coincident bind vertex after both are deformed.
    # A small gap here catches grazing light like an engraved oval.
    skin=bpy.data.objects['head · Complexion']
    def lookup(mesh):
        p=np.empty((len(mesh.vertices),3),'f')
        mesh.vertices.foreach_get('co',p.ravel())
        return p.view('V12').ravel()
    _,src,dst=np.intersect1d(lookup(skin.data),lookup(ob.data),return_indices=True)
    assert len(src)>1000
    ids=np.full(len(ob.data.vertices),-1,'i')
    ids[dst]=src
    ob.data.attributes.new('Shared lip edge','INT','POINT').data.foreach_set('value',ids)
    index=new('GeometryNodeInputNamedAttribute','Paired boundary',490,-126)
    index.data_type='INT'
    index.inputs['Name'].default_value='Shared lip edge'
    on_edge=math('GREATER_THAN',index.outputs['Attribute'],-.5,760,-343)
    ref=new('GeometryNodeObjectInfo','Posed face',334,-595)
    ref.transform_space='RELATIVE'
    ref.inputs['Object'].default_value=skin
    def matching(label,field,y):
        sample=new('GeometryNodeSampleIndex',label,755,y)
        sample.data_type='FLOAT_VECTOR'
        sample.domain='POINT'
        link(ref.outputs['Geometry'],sample.inputs['Geometry'])
        link(field,sample.inputs['Value'])
        link(index.outputs['Attribute'],sample.inputs['Index'])
        return sample.outputs['Value']
    position=new('GeometryNodeInputPosition','Position',490,-482)
    meet=new('GeometryNodeSetPosition','Join moving border',1045,245)
    link(offset.outputs[0],meet.inputs['Geometry'])
    link(on_edge,meet.inputs['Selection'])
    link(matching('Skin position',position.outputs[0],-34),meet.inputs['Position'])
    # Compute the normals from the actual relief, restoring the skin normal
    # only on the shared loop. The wet return stays independent.
    norm=new('GeometryNodeInputNormal','Posed normal',481,-798)
    choose=new('GeometryNodeSwitch','Follow face at edge',1072,-165)
    choose.input_type='VECTOR'
    link(on_edge,choose.inputs['Switch'])
    link(norm.outputs[0],choose.inputs['False'])
    link(matching('Skin normal',norm.outputs[0],-592),choose.inputs['True'])
    setn=new('GeometryNodeSetMeshNormal','Continuous surface',1313,245)
    setn.mode='FREE'
    setn.domain='POINT'
    link(meet.outputs[0],setn.inputs[0])
    link(choose.outputs[0],next(i for i in setn.inputs if i.type=='VECTOR' and i.enabled))
    out.location=(1600,245)
    link(setn.outputs[0],out.inputs[0])


def install(s):
    from nell_rain import Surface
    f=s.objects[FACE]
    if FORM in f:return
    for label,val,desc in [(FORM,.94,'Shared upper bow, lower pads and corners.'),
            (UPPER,.62,'How much the upper pad yields to pressure and lateral pull.'),
            (LOWER,.69,'How much the lower pads yield to pressure and lateral pull.'),
            (RELIEF,.89,'Depth of the small folds as local surface area changes.'),
            (COAT,.76,'Saliva along the inner edge, independent of rainfall.')]:
        slider(f,label,val,desc)
    for label in ('Complexion','Vermilion'):anatomy(s.objects['head · '+label],f)
    relief(s.objects['head · Vermilion'],f)
    a=Surface('Vermilion',f)
    a.layer.label='Lip · exposed red surface and inner return'
    wet=a.mul(a.field('Wet margin'),a.value(COAT))
    a.set('Coat Roughness',a.math('SUBTRACT',.252,a.mul(.151,wet)))
    a.set('Roughness',a.mul(a.get('Roughness'),a.math('SUBTRACT',1.08,a.mul(.285,wet))))
    a.set('Coat Weight',a.add(a.mul(.52,a.get('Coat Weight')),a.mul(.54,wet)))
    f.update_tag()
    bpy.context.view_layer.update()

