"""Response of the skin above the eyes on the Nell-Detail rig.

Build once on either saved rig. The packed shader and deformation controls
then need no Python at playback. Positions in the sculpt chart are mm.
"""
import bpy
import numpy as np
from nell_detail import BASE, SPAN, SIDES, add, coordinates, driver, g, ramp, region_drivers

TRAVEL = ((.065,.44),(.32,.87))


def _rest_pores():
    """Recreate the pore component of nell_dermis on just the top of Rest.

    This separate patch keeps the underlying normal map in all other regions.
    No static horizontal grooves are included here. Align the sampling grid
    and random sequence to the original material so the fine pores agree.
    """
    size, rows = 2048, 768
    pitch = 180. / size
    rng = np.random.default_rng(93171)
    a = np.arange(size, dtype='f') + .5
    y = (a[None, :] - size * .5) * pitch
    z = 1658 - a[:rows, None] * pitch

    def noise(scale, skip=False):
        n = max(3, round(180 / scale))
        data = rng.standard_normal((n+1, n+1), dtype='f')
        if skip:
            return
        p = a * (n / size)
        i = p.astype('i')
        t = ramp(0, 1, p-i)
        u = data[:i[rows-1]+2, i]*(1-t) + data[:i[rows-1]+2, i+1]*t
        return (u[i[:rows]]*(1-t[:rows, None]) + u[i[:rows]+1]*t[:rows, None])*1.31

    h = .0031*noise(.14) + .0048*noise(.33)
    noise(1.52, True)
    h += .011*noise(3.5)
    noise(8, True)
    noise(.59, True)
    pore = np.clip((noise(.23)-1.23)*.96, 0, 1)
    oil = .31*g(y/39)*g((z-1614)/20) + .64*g(y/12)*g((z-1563)/25)
    h += .0055*noise(.8) - (.014+.015*oil)*pore
    dv, du = np.gradient(h, pitch)
    mag = .5/np.sqrt(1+du*du+dv*dv)
    mask = ramp(1600.,1605.,z)*(1-ramp(1627.,1636.,z))*(1-ramp(46.,72.,abs(y)))
    return np.stack([.5-du*mag,.5+dv*mag,.5+mag,mask],axis=2)[::-1].copy()


def _fields(sign,y,z,skin=False):
    """Sample the same moving lines on the mesh and the finer Rest chart."""
    x = y*sign
    edge = ramp(-5., 5., x)*(1-ramp(34.,44.,x))*ramp(1585,1590,z)*(1-ramp(1622,1631,z))
    # Both sides use the same path at the centre of the forehead.
    h = z-1607.4+.0022*y*y+.31*np.sin(.29*y+.6)+.15*np.sin(.71*y)+.055*np.sin(1.49*y+.2)
    breakup = .82+.11*np.sin(.47*y+1.2)+.072*np.sin(.99*y-.45)
    def valley(d,width):
        u = d/width
        return .36*g((u+1.28)/1.48)+.22*g((u-1.74)/1.64)-g(u)
    def arc(shift, width, length, depth, secondary):
        low = h-shift
        local = g((x-6.5-.9*sign)/length)
        hi = h-4.1-.47*np.sin(.204*y)-.55*shift
        if skin:
            # A typical vertical edge spans 1.2 mm. Carry a rounded bank
            # across several rows, leaving the sub-mm trough to the normal.
            w = 1.50+1.18*width
            main = edge*local*(.90+.085*np.sin(.27*y+.1))
            upper = edge*secondary*g((y+3.6)/(.83*length))
            relief = 3.9*depth*(main*valley(low,w)+upper*valley(hi,.93*w))
            # Opposite banks draw in and travel upward at different rates.
            # The displaced skin carries pigment and fine normals with it.
            def slip(d):
                return (.27-1.24*d/w)*g(d/(1.72*w))
            vertical = 6.3*depth*(main*slip(low)+upper*slip(hi))
            across = -.19*sign*main*g(low/(1.8*w))*depth/.09
            return relief,across,vertical
        roll = valley(low,width*(1+.09*np.sin(.37*y)))
        echo = valley(hi,.79*width)*g((y+3.6)/(.83*length))
        return edge*depth*(local*roll*breakup+secondary*echo*(.81+.16*np.cos(.41*y)))
    gentle = arc(-.37,1.25,7.,.029,.0)
    working = arc(.03,.94,13.+sign,.064,.23)
    strong = arc(.43,.74,20.+sign,.09,.46)
    a = z-1596.8
    u = x-4.8-.48*sign-.067*a+.20*np.sin(.63*a+.7*sign)
    if skin:
        amount = edge*g((a-.5*sign)/5.4)
        knit = (.155*amount*valley(u,2.25),
                -.26*amount*sign*(u/2.5)*g(u/3.9),
                -.064*amount*g(u/4.))
        return gentle,working,strong,knit
    knit = edge*(.052+.008*sign)*valley(u,1.14)*g((a-.5*sign)/4.95)
    return gentle,working,strong,knit


def _profiles(sign):
    y = (np.arange(960, dtype='f')[None, :]+.5)*.1-48
    z = (np.arange(480, dtype='f')[:, None]+.5)*.1+1584
    return .5+2.*np.stack(_fields(sign,y,z),axis=2)


def _compression(skin,face):
    """Tangent and normal motion in bind space, before both armatures."""
    p,d,basis = coordinates(skin,face)
    x,y,z = d.T
    take = (x>66)&(abs(y)<45)&(z>1585)&(z<1631)
    x,y,z = d[take].T
    # Fit a gently curved frame to the forehead, so a slide around the
    # temples follows the surface without amplifying triangulation noise.
    t=z-1607
    fit=(x>74)&(abs(y)<32)&(abs(t)<10)
    chart=np.column_stack([np.ones_like(y),y,t,y*y,y*t,t*t])
    _,b,c,yy,yt,tt=np.linalg.lstsq(chart[fit],x[fit],rcond=None)[0]
    sy=b+2*yy*y+yt*t
    sz=c+yt*y+2*tt*t
    unit=1./np.sqrt(1+sy*sy+sz*sz)
    mask=ramp(66,78,x)*ramp(1589,1593,z)
    for sign,side in SIDES:
        (_,v,props),(_,k,knit_props),*_ = region_drivers(side)
        # Match the shader's nested mixes exactly. The three weights sum
        # to v, with continuous first derivatives through both transitions.
        a,b=(f'smoothstep({lo},{hi},{v})' for lo,hi in TRAVEL)
        weights=(f'{v}*(1-{a})*(1-{b})',f'{v}*{a}*(1-{b})',f'{v}*{b}',k)
        names=('Brow onset','Brow travel','Brow compression','Knit compression')
        for name,expr,(normal,across,up) in zip(names,weights,_fields(sign,y,z,True)):
            push = normal*unit
            delta = np.column_stack([push+across*sy+up*sz,across-push*sy,up-push*sz])
            vtx = np.zeros_like(p)
            vtx[take] = (mask[:,None]*delta) @ basis
            key=add(skin,p,vtx,name+side)
            key.value=0.
            driver(key,face,expr,**(knit_props if expr==k else props))


def _soften(ob,face):
    # Retain the vertical and tangential movement that compresses the skin.
    # Replace the deep fixed transverse ridges with the volume of the pad.
    p, d, basis = coordinates(ob,face)
    x,y,z = d.T
    keys = ob.data.shape_keys.key_blocks
    for sign, side in SIDES:
        local = ramp(-4,4,y*sign)*ramp(36,65,x)
        pad = g((abs(y)-10.)/14.5)*g((z-1600.)/7.9)*local
        knit = g((abs(y)-9.4)/6.1)*g((z-1596.)/6.5)*local
        for name, retain, volume in (
            ('Forehead', 0., .07*pad),
            ('Forehead gather', 0., .36*pad),
            ('Brow gather', .10, .67*knit),
            ('Bridge gather', .10, .80*knit),
        ):
            key = keys.get(name+side)
            if not key:
                continue
            q = np.empty_like(p)
            key.data.foreach_get('co',q.ravel())
            forward = ((q-p)@basis[0])*1000.
            support = ramp(1588,1592,z)
            if ob.name=='head · Chestnut':
                # Keep only the existing brow strands in the corrective.
                support *= (np.abs(q-p).max(1)>1.e-8)*(1-ramp(1602,1607,z))
            correction = support*(volume-(1-retain)*forward)
            key.data.foreach_set('co',(q+correction[:,None]*basis[0]*.001).astype('f').ravel())


def install(scene):
    face = scene.objects['Nell | Face controls']
    skin = scene.objects['head · Complexion']
    tree = skin.data.materials[0].node_tree
    nodes = tree.nodes
    link = tree.links.new
    assert 'Quiet pores' not in nodes
    for ob in (skin,scene.objects['head · Chestnut']):
        _soften(ob,face)
    _compression(skin,face)

    def node(kind,name,x,y):
        obj = nodes.new('ShaderNode'+kind)
        obj.label = obj.name = name
        obj.location = (x,y)
        return obj

    def packed(name,pixels,uv,scale,offset,x,y):
        h,w = pixels.shape[:2]
        image = bpy.data.images.new('Nell · '+name,w,h,alpha=True,float_buffer=True)
        image.alpha_mode='CHANNEL_PACKED'
        image.colorspace_settings.name='Non-Color'
        image.pixels.foreach_set(pixels.astype('f').ravel())
        image.update()
        image.pack()
        warp = node('VectorMath',name+' chart',x-250,y)
        warp.operation='MULTIPLY_ADD'
        link(uv,warp.inputs[0])
        warp.inputs[1].default_value = scale
        warp.inputs[2].default_value = offset
        tex = node('TexImage',name,x,y)
        tex.image=image
        tex.interpolation='Cubic'
        tex.extension='EXTEND'
        link(warp.outputs[0],tex.inputs['Vector'])
        return tex

    # In the same Rest UV basis as the old normal map.
    uv = node('UVMap','Resting forehead',-1960,-240)
    uv.uv_map='Rest'
    pores = packed('Quiet pores',_rest_pores(),uv.outputs['UV'],
                   (1.,2048/768,1.),(0.,1.-2048/768,0.),-1410,-240)
    normal = nodes['Normal Map'].inputs['Color']
    mix = node('MixRGB','Uncreased rest skin',-908,-346)
    link(pores.outputs['Alpha'],mix.inputs[0])
    link(normal.links[0].from_socket,mix.inputs[1])
    link(pores.outputs[0],mix.inputs[2])
    link(mix.outputs[0],normal)

    for sign,side in SIDES:
        y=-3670 if sign>0 else -4540
        data=packed('Expression banks'+side,_profiles(sign),nodes['Bind coordinates'].outputs[0],
                    (SPAN/96.,SPAN/48.,1.),(.5-SPAN/192.,(BASE-1584.)/48.,0.),-2520,y)
        channels=node('SeparateColor','Recruitment'+side,-2130,y)
        link(data.outputs[0],channels.inputs[0])
        # A native driver reads the same facial inputs as the geometry and
        # the existing depth control. No history buffer, handler or frame lag.
        v=node('Value','Recruitment stimulus'+side,-2110,y-240)
        _,expression,props=next(region_drivers(side))
        dr=v.outputs[0].driver_add('default_value').driver
        dr.type='SCRIPTED'
        for key,prop in props.items():
            var=dr.variables.new()
            var.type='SINGLE_PROP'
            var.name=key
            var.targets[0].id=face
            var.targets[0].data_path='["'+prop+'"]'
        dr.expression=expression
        source=channels.outputs[0]
        for i,(low,high) in enumerate(TRAVEL):
            inc=node('MapRange',('Inner onset' if i==0 else 'Outward travel')+side,-1880+250*i,y-290)
            inc.interpolation_type='SMOOTHSTEP'
            inc.clamp=True
            link(v.outputs[0],inc.inputs['Value'])
            inc.inputs['From Min'].default_value=low
            inc.inputs['From Max'].default_value=high
            blend=node('MixRGB',('Gather' if i==0 else 'Narrow')+' arc'+side,-1800+265*i,y)
            link(inc.outputs[0],blend.inputs[0])
            link(source,blend.inputs[1])
            link(channels.outputs[i+1],blend.inputs[2])
            source=blend.outputs[0]
        link(source,nodes['Signed relief 0'+side].inputs[0])
        link(data.outputs['Alpha'],nodes['Signed relief 1'+side].inputs[0])

    # A shallow irregularity should follow the forehead without casting a
    # long, dark line across the short-lived horizontal movement.
    nodes['Local pigmentation'].inputs[2].default_value=(.924,.86,.835,1.)
    depth=node('Math','Shallow mark',-836,-3110)
    depth.operation='MULTIPLY'
    depth.inputs[1].default_value=.21
    link(nodes['Recess'].outputs[0],depth.inputs[0])
    link(depth.outputs[0],nodes['Skin profile'].inputs[1])
    face.update_tag()
    bpy.context.view_layer.update()
