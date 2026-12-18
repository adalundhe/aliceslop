"""Compression beneath the eyes and beside the nose on the Nell Detail rig.

Install after nell_forehead and nell_soft_mouth. Keep each resting volume and
its broad lift, replacing only the fixed grooves with moving surface banks.
All distances are sculpt mm. The lid rim and lip seam remain under their
own controls. A fine normal carries the small secondary lines between edges.
"""
import bpy
import numpy as np
from nell_detail import BASE, SPAN, SIDES, add, coordinates, driver, fold, g, ramp, region_drivers


def _guard(w,z):
    # The Vermilion boundary reaches 22.62 laterally and 1532.66 in Z.
    return 1-(1-ramp(23.,28.,w))*(1-ramp(1533.,1538.,z))


def _field(w,z,sign,eye,late,mesh):
    """The recruited length and locus of the returning bank migrate together."""
    if eye:
        t=w-31
        d=z-1569.15-.015*t*t+.20*sign+.19*np.sin(.39*t+.48*sign)-.69*late
        amt=g((t-2-2.4*late)/(8.2+5.2*late))*ramp(13,20,w)*(1-ramp(1571,1574,z))
        # The lateral fan only forms off the corner, outside lash contact.
        u=w-44.
        a=z-1579.4+.245*u+.18*np.sin(.58*u+sign)-.42*late
        fan=ramp(1.8,5.2,u)*g((u-5.-late)/(3.4+2.*late))*(1-ramp(55,61,w))
        if not mesh:
            return (amt*((.025+.023*late)*fold(d,.97-.24*late)
                     +.013*late*fold(d+2.66-.04*t,.65)*g((t-4)/8))+
                    fan*((.015+.017*late)*fold(a,.82)+.013*late*fold(a+2.7+.12*u,.69)))
        r=d/(2.62-.53*late)
        depth=amt*(.12+.103*late)*fold(r,1.)+.094*fan*fold(a,2.06)
        up=(.20+.24*late)*amt*(.26-r)*g(r/1.61)-.14*fan*a/2.*g(a/3.4)
        across=(.068+.11*late)*amt*g(r/1.8)+.08*fan*g(a/3.)
    else:
        # Unfold out from the ala. Stop short of the corner pocket, leaving
        # a broad transition to the moving cheek instead of a pinched end.
        t=1546.-z
        trail=16.1+.69*t-.010*t*t+.30*np.sin(.31*t+.5*sign)
        d=w-trail+.32-.81*late
        amt=(_guard(w,z)*ramp(12,17,w)*ramp(-4.,2.,t)*(1-ramp(12.,22.,t))
             *g((t-4.4-2.8*late)/(5.9+3.4*late)))
        if not mesh:
            return amt*(.012+.016*late)*fold(d,1.12-.26*late)
        r=d/(3.18-.71*late)
        depth=amt*(.088+.096*late)*fold(r,1.)
        across=-(.17+.18*late)*amt*r*g(r/1.64)
        up=amt*(.11+.15*late)*g((r-.73)/1.64)+across*(.53-.016*t)
    # The face turns away laterally. Rotate the inward displacement and
    # along-skin slip together to avoid treating the cheeks as a flat plane.
    slope=(.07+.72*ramp(33,57,w)) if eye else (.21+.17*ramp(20,33,w))
    cs=1./np.sqrt(1.+slope*slope)
    return np.column_stack([(depth-slope*across)*cs,(across+slope*depth)*sign*cs,up])


def _release(skin,p,d,basis):
    """Cancel the sharp portion of four older sculpts, preserving broad muscle motion."""
    x,y,z=d.T
    w=abs(y)
    keys=skin.data.shape_keys.key_blocks
    def ease(name,gain,a,b=0.,c=0.):
        key=keys[name+side]
        q=np.empty_like(p)
        key.data.foreach_get('co',q.ravel())
        delta=np.column_stack([gain*v for v in (a,b,c)])
        key.data.foreach_set('co',(q-.001*(delta@basis)).astype('f').ravel())
    for sign,side in SIDES:
        face=ramp(36,65,x)*ramp(-4,4,sign*y)
        h=z-1569.4-.018*(w-31)**2+.21*sign
        ease('Lid fold',face*(1-ramp(1572,1575,z)),.32*fold(h,1.64)*g((w-33)/12.7))
        t=w-44.
        rays=sum(strength*fold(z-1581-shift-slope*t-.29*np.sin(.64*t+sign),.91)
                 for strength,slope,shift in [(.26,.26,1.3),(.35,-.16,-.9),(.26,-.52,-2.4)])
        bag=fold(z-1570.2-.020*(w-30)**2+.25*sign,1.23)*g((w-32)/12)
        fan=ramp(0,4,t)*(1-ramp(8,16,t))
        old=ramp(31,61,x)*ramp(-2,3,y*sign)
        ease('Eye compression',old,.93*rays*fan+.49*bag,.40*sign*rays*fan)
        t=1546-z
        q=w-(16.1+.69*t-.010*t*t+.34*np.sin(.31*t+.5*sign))
        cheek=face*_guard(w,z)
        ease('Cheek roll',cheek*ramp(11,16,w)*fold(q+.19,1.9)*g((t-6)/7.4),.24,sign*.20,.21)
        band=fold(q,1.49)*ramp(-4,5,t)*(1-ramp(16,28,t))
        ease('Cheek fold',old*_guard(w,z)*band,.49,sign*.25)


def _orbital_pores(node,nodes,link):
    # Regenerate the pore layer over the eyes in the original Rest basis,
    # without the old static fan and troughs in nell_dermis. Retain a faint
    # resting line in the lower lid, leaving the canthus and lashes intact.
    size=2048
    pitch=180./size
    rows=np.arange(736,1120,dtype='f')+.5
    cols=np.arange(256,1792,dtype='f')+.5
    z=1658.-rows[:,None]*pitch
    y=(cols[None,:]-1024.)*pitch
    w=abs(y)
    rng=np.random.default_rng(93171)
    def noise(scale,skip=False):
        n=max(3,round(180./scale))
        a=rng.standard_normal((n+1,n+1),dtype='f')
        if skip:return
        u,v=cols*(n/size),rows*(n/size)
        i,j=u.astype('i'),v.astype('i')
        rx,ry=ramp(0.,1.,u-i),ramp(0.,1.,v-j)[:,None]
        r=a[j.min():j.max()+2]
        j-=j.min()
        t=r[:,i]*(1-rx)+r[:,i+1]*rx
        return (t[j]*(1-ry)+t[j+1]*ry)*1.31
    h=.0031*noise(.14)+.0048*noise(.33)
    noise(1.52,True)
    h+=.011*noise(3.5)
    noise(8,True)
    noise(.59,True)
    pore=np.clip((noise(.23)-1.23)*.96,0.,1.)
    orbit=g((w-30)/19)*g((z-1581-.1*(w-26))/11)
    oil=(.28*g((w-37)/22)*g((z-1555-.22*(w-30))/16)
         +.64*g(y/12)*g((z-1563)/25)+.31*g(y/39)*g((z-1614)/20))
    h=(h+.0055*noise(.8)-(.014+.015*oil)*pore)*(1-.47*orbit)
    v,u=np.gradient(h,pitch)
    mag=.5/np.sqrt(1+u*u+v*v)
    under=(1-ramp(1573.5,1575.5,z))*ramp(1565,1569,z)*ramp(10,18,w)
    fan=ramp(41,46,w)*ramp(1567.,1573.,z)*(1-ramp(1584.,1588.,z))
    mask=np.maximum(.79*under,.92*fan)*(1-ramp(55.,63.,w))
    image=bpy.data.images.new('Nell · Orbital pores',1536,384,alpha=True,float_buffer=True)
    image.alpha_mode='CHANNEL_PACKED'
    image.colorspace_settings.name='Non-Color'
    values=np.stack([.5-u*mag,.5+v*mag,.5+mag,mask],axis=2)
    image.pixels.foreach_set(values[::-1].astype('f').ravel())
    image.update()
    image.pack()
    uv=node('VectorMath','Orbital Rest chart',-1650,330)
    uv.operation='MULTIPLY_ADD'
    link(nodes['Resting forehead'].outputs['UV'],uv.inputs[0])
    uv.inputs[1].default_value=(2048/1536,2048/384,1.)
    uv.inputs[2].default_value=(-256/1536,1-1312/384,0.)
    tex=node('TexImage','Orbital pores',-1410,330)
    tex.image=image
    tex.extension='EXTEND'
    tex.interpolation='Cubic'
    link(uv.outputs[0],tex.inputs[0])
    mix=node('MixRGB','Relaxed lower lid',-910,330)
    normal=nodes['Normal Map'].inputs['Color']
    link(tex.outputs['Alpha'],mix.inputs[0])
    link(normal.links[0].from_socket,mix.inputs[1])
    link(tex.outputs[0],mix.inputs[2])
    link(mix.outputs[0],normal)


def install(scene):
    skin=scene.objects['head · Complexion']
    face=scene.objects['Nell | Face controls']
    tree=skin.data.materials[0].node_tree
    nodes=tree.nodes
    link=tree.links.new
    assert 'Malar banks.L' not in nodes
    p,d,basis=coordinates(skin,face)
    _release(skin,p,d,basis)
    x,y,z=d.T
    w=(np.arange(640,dtype='f')[None,:]+.5)*.1
    h=(np.arange(800,dtype='f')[:,None]+.5)*.1+1512.
    def node(kind,label,x,y):
        obj=nodes.new('ShaderNode'+kind)
        obj.label=obj.name=label
        obj.location=(x,y)
        return obj
    _orbital_pores(node,nodes,link)
    for sign,side in SIDES:
        row=-5300 if sign>0 else -5900
        uv=node('VectorMath','Malar coordinates'+side,-2500,row)
        uv.operation='MULTIPLY_ADD'
        link(nodes['Bind coordinates'].outputs[0],uv.inputs[0])
        uv.inputs[1].default_value=(sign*SPAN/64.,SPAN/80.,1.)
        uv.inputs[2].default_value=(-sign*SPAN/128.,(BASE-1512.)/80.,0.)
        tex=node('TexImage','Malar banks'+side,-2250,row)
        tex.extension='EXTEND'
        tex.interpolation='Cubic'
        link(uv.outputs[0],tex.inputs[0])
        channels=node('SeparateColor','Malar channels'+side,-1850,row)
        link(tex.outputs[0],channels.inputs[0])
        fields=[]
        take=(x>43)&(y*sign>10)&(y*sign<64)&(z>1512)&(z<1592)
        front=ramp(43,62,x[take])
        for j,(name,stim,props) in enumerate(list(region_drivers(side))[2:]):
            eye=j==0
            hi=.76 if eye else .65
            alpha=f'smoothstep(.08,{hi},{stim})'
            for late in (0,1):
                fields.append(_field(w,h,sign,eye,late,False))
                delta=_field(y[take]*sign,z[take],sign,eye,late,True)
                disp=np.zeros_like(p)
                disp[take]=(front[:,None]*delta)@basis
                key=add(skin,p,disp,name+(' travel' if late else ' onset')+side)
                key.value=0.
                driver(key,face,stim+('*'+alpha if late else '*(1-'+alpha+')'),**props)
            mix=node('MixRGB',name+' compression'+side,-1520,row-240*j)
            link(channels.outputs[2*j],mix.inputs[1])
            link(tex.outputs['Alpha'] if j else channels.outputs[1],mix.inputs[2])
            dr=mix.inputs[0].driver_add('default_value').driver
            dr.type='SCRIPTED'
            for short,prop in props.items():
                var=dr.variables.new()
                var.name=short
                var.type='SINGLE_PROP'
                var.targets[0].id=face
                var.targets[0].data_path='["'+prop+'"]'
            dr.expression=alpha
            # Retain the Corner softness gain downstream of the signed field.
            link(mix.outputs[0],nodes['Signed relief '+str(2+j)+side].inputs[0])
        image=bpy.data.images.new('Nell · Malar banks'+side,640,800,alpha=True,float_buffer=True)
        image.alpha_mode='CHANNEL_PACKED'
        image.colorspace_settings.name='Non-Color'
        image.pixels.foreach_set((.5+2*np.stack(fields,axis=2)).astype('f').ravel())
        image.update()
        image.pack()
        tex.image=image
    face.update_tag()
    bpy.context.view_layer.update()
