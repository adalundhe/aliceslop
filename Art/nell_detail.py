"""Add local, expression-driven tissue response to the saved admission or unkeyed rig.
Build derivatives. The original performance, bind geometry and stage stay intact.
"""
from pathlib import Path
import sys

import bpy
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_tissue import ramp, fold, g, SILL, ROOF, driver
from nell_admission_fit import coordinates, add

SIDES = ((1, '.L'), (-1, '.R'))
CHANNELS = {
    'Forehead gather': 'Compress the lower forehead above a lifting brow.',
    'Bridge gather': 'Draw the inside of the brow toward the bridge of the nose.',
    'Lid fold': 'Gather tissue below the eye under sustained tension.',
    'Cheek roll': 'Lift the cheek beside the nose and release it on rounding.',
}
UV = 'Expression chart'
GATE = 'Facial surface'
SIZE = 1280
SPAN = 144.
BASE = 1496.


def slider(face, name, default, description):
    assert name not in face
    face[name] = default
    face.id_properties_ui(name).update(min=0., max=1., default=default, description=description)


def activation(side):
    # Gain trims are independent on each side. Subtract quiet tone before easing
    # into compression. Saturate simultaneous actions and allow a complete release.
    t = side
    def ease(x):
        return 'gain*rel*pow(min(1,max(0,'+x+')),1.32)'
    return (
        (ease('1.10*i+.90*b+.18*max(0,a)-.185'),
         dict(i='Inner brow'+t,b='Brow'+t,a='Brow tail'+t)),
        (ease('1.46*k+.45*n-.20'),
         dict(k='Knit'+t,n='Nose wrinkle'+t)),
        (ease('1.10*l+.98*c+.29*max(0,u)-.266'),
         dict(l='Lid tension'+t,c='Cheek'+t,u='Corner'+t)),
        (ease('1.01*m+.69*max(0,u)+.42*p+.48*s+.39*n-.33*r-.044'),
         dict(m='Muzzle'+t,u='Corner'+t,p='Lift'+t,s='Smile crease'+t,
              n='Nose wrinkle'+t,r='Round')),
    )


def region_drivers(side):
    for name,(formula,kw) in zip(CHANNELS,activation(side)):
        yield name,formula,dict(kw,gain=name+side,rel='Relief')


def rebalance(ob,face,side):
    # When a trim is zero the corresponding inherited shape has its old
    # behaviour. Reuse the broad rolls, de-couple pressure from a smile.
    ks=ob.data.shape_keys.key_blocks
    def replace(label,zone,old,new,**inputs):
        if label+side not in ks:return
        key=ks[label+side]
        key.driver_remove('value')
        driver(key,face,'rel*((1-gain)*('+old+')+gain*('+new+'))',
               rel='Relief',gain=zone+side,**inputs)
    replace('Cheek fold','Cheek roll','min(1,max(0,c)*.7+abs(v)*.65+.4*max(0,p))',
            'min(1,max(0,.31*c+.47*max(0,v)+.38*m+.11*l-.20*r))',
            c='Cheek'+side,v='Corner'+side,p='Lip pressure',l='Lift'+side,
            r='Round',m='Muzzle'+side)
    replace('Eye compression','Lid fold','min(1,max(0,v)+.23*b)',
            'min(1,max(0,.83*v+.36*l+.09*b+.12*max(0,c)-.035))',
            v='Cheek'+side,b='Blink support'+side,l='Lid tension'+side,c='Corner'+side)
    replace('Forehead','Forehead gather','max(0,b)',
            'min(1,max(0,.66*b+.14*i+.29*a))',
            i='Inner brow'+side,b='Brow'+side,a='Brow tail'+side)


def volumes(ob,face):
    # Local sculpt millimetres. Apply shared fields on both sides of the lip seam.
    p,d,R=coordinates(ob,face)
    x,y,z=d.T
    w=np.abs(y)
    front=ramp(36,65,x)
    def sculpt(name,mask,dx,dy,dz,expr,kw):
        delta=np.column_stack([mask*v for v in (dx,dy,dz)])
        if np.max(np.abs(delta))<.0005:return
        key=add(ob,p,delta@R,name)
        key.value=0.
        driver(key,face,expr,**kw)

    if ob.name!='head · Chestnut':
        sill=1520+np.interp(w,np.arange(len(SILL)),SILL)
        roof=1520+np.interp(w,np.arange(len(ROOF)),ROOF)
        rim=ramp(sill-.12,roof+.12,z)*(1-ramp(15,21,w))*front
        fall=g((z-roof-.6)/4.1)*(.83+.17*g((w-7.8)/4.6))
        # Drape the wet edge a fraction of a mm. Leave labiodental contact
        # readable and release the action as the lips form a full seal.
        sculpt('Speaking edge',rim,.14*fall,0.,-.52*fall,
               'a*(1-min(1,max(0,c)))*min(1,.22+1.45*j+.58*v+.42*(l+r)+.51*f)',
               dict(a='Lip coverage',c='Lip contact',j='Jaw open',v='Vowel',
                    l='Spread.L',r='Spread.R',f='Labiodental'))

    for sign,side in SIDES:
        if ob.name!='head · Chestnut':rebalance(ob,face,side)
        surface=front*ramp(-4,4,sign*y)
        brow=surface if ob.name!='head · Chestnut' else surface*ramp(1588,1591,z)*(1-ramp(1602,1607,z))
        (fore,bridge,lid,cheek)=list(region_drivers(side))
        def volume(zone,mask,dx,dy,dz):
            name,expr,kw=zone
            sculpt(name+side,mask,dx,dy,dz,expr,kw)
        # A lift moves the bottom bank upward. The tissue immediately above
        # yields less, compressing the interval between the two landmarks.
        h=z-1607+.007*(w-8)**2+.22*np.sin(.41*y)
        block=g((w-11)/16)
        tension=g((z-1599)/7.1)*block
        volume(fore,brow,.65*block*fold(h,1.95)+.37*tension,
               -.24*sign*tension,1.07*tension-.22*block*g((h-3)/4.6))
        # Glabellar pad and the much shorter vertical crease at its inner edge.
        a=z-1595.
        bridge_pad=g((w-9.6)/5.3)*g((a-1.4)/6.)
        ridge=g((a-2)/7.5)*fold(w-3.85-.137*a-.21*sign,1.73)
        volume(bridge,brow,1.05*bridge_pad+.53*ridge,-1.06*sign*bridge_pad,
               -.54*bridge_pad+.19*g(w/5.6)*g((a+1)/4.))
        if ob.name=='head · Chestnut':continue
        # Keep the actual lid margin, lashes and blink contact untouched.
        h=z-1569.4-.018*(w-31)**2+.21*sign
        shelf=g((w-34)/13.7)*g((h+3.7)/5.25)
        shelf_edge=fold(h,1.64)*g((w-33)/12.7)
        volume(lid,surface*(1-ramp(1572,1575,z)),.77*shelf+.32*shelf_edge,
               .28*sign*shelf,1.05*shelf)
        distance=1546-z
        track=16.1+.69*distance-.010*distance**2+.34*np.sin(.31*distance+.5*sign)
        d=w-track
        cushion=g((d-4.7)/6.4)*g((distance-6)/8.75)
        trough=fold(d+.19,1.9)*g((distance-6)/7.4)
        volume(cheek,surface*ramp(11,16,w),.64*cushion+.24*trough,
               sign*(.20*trough-.36*cushion),1.19*cushion+.21*trough)


def plates(sign):
    """Four channels of signed height in mm, attached to the rest surface.
    Shallow off-centre returns leave the opposite side of a fold in light.
    No dye, painted occlusion or camera-space projections.
    """
    y=((np.arange(SIZE,dtype='f')+.5)/SIZE-.5)*SPAN
    z=(y+BASE+.5*SPAN)[:,None]
    w=np.abs(y)
    fade=ramp(-3.5,3.5,sign*y)
    def line(d,width):
        return .34*g((d+1.57*width)/(1.42*width))+.23*g((d-1.73*width)/(1.42*width))-g(d/width)
    # Two mismatched arcs, strongest just inboard of the raised brow.
    h=z-1607.8+.0037*y*y+.35*np.sin(.25*y+.7)+.07*np.sin(.96*y)
    arc=(.64+.36*g((w-9)/8.))*(1-ramp(12.,32.,w))
    fore=.109*line(h,.64)*arc+.065*line(h-4.45-.54*np.sin(.20*y),.48)*g((y+4)/17.7)
    fore+=.037*line(h-8.52+.44*np.cos(y*.19),.42)*g((y-4)/11.)
    a=z-1596.
    u=w-4.35-.11*a-.009*a*a-.45*sign+.19*np.sin(a*.7+.42*sign)
    bridge=(.138+.021*sign)*line(u,.76)*g((a-1.52-.7*sign)/6.)
    bridge+=.085*line(u-5.4+.16*a,.57)*g((a-.88+sign)/4.64)
    bridge+=.066*line(z-1591.45-.022*y*y,.55)*g(y/5.6)
    t=w-30
    h=z-1569.17-.018*t*t+.20*sign+.16*np.sin(.43*t)
    lid=.094*line(h,.53)*g((t-2)/11)+.047*line(h+2.42-.046*t,.41)*g((t-7)/7)
    t=w-44.
    for length,intercept,slope,amp in [(6.2,1.4,.26,.041),(8.,-.89,-.145,.085),(5.7,-2.7,-.5,.057)]:
        q=z-1581-intercept-slope*t-.19*np.sin(.7*t+sign)
        lid+=amp*line(q,.45)*g((t-length*.74)/(.60*length))*ramp(.1,3.,t)
    a=1546.-z
    d=w-(16.1+.69*a-.010*a*a+.34*np.sin(.31*a+.5*sign))
    cheek=.026*line(d,.77)*g((a-5)/6.9)*ramp(-2.6,3.,a)*(1-ramp(13,22,a))
    cheek+=.013*line(d-2.53+.04*a,.48)*g((a-6.8)/4.85)
    cheek+=.021*line(w-23.7-.23*(z-1521),.6)*g((z-1523)/4.4)*ramp(21.8,23.,w)
    return np.stack([fade*item for item in (fore,bridge,lid,cheek)],axis=2).astype('f')


def brow_mark(face):
    # Preserve the tiny vertical mark in nell_face.py. A rigid raised strip
    # intersected the gathering forehead. Tuck just that island underneath
    # and rebind the colour and profile to the facial surface.
    ob=bpy.data.objects['head · Skin']
    p,d,R=coordinates(ob,face)
    x,y,z=d.T
    mark=(x>80)&(abs(y-17)<2.5)&(z>1601)&(z<1615)
    assert mark.sum()==178
    delta=np.zeros_like(d)
    delta[mark,0]=-5.
    add(ob,p,delta@R,'Recess original brow mark')
    y=((np.arange(SIZE)+.5)/SIZE-.5)*SPAN
    z=(y+BASE+.5*SPAN)[:,None]
    dx=y-16.52-.036*(z-1606.4)**2
    taper=g((z-1607.4)/4.)
    pigment=g(dx/(.16+.38*taper))*taper
    profile=fold(dx,.33)*taper
    im=bpy.data.images.new('Nell · Brow mark',SIZE,SIZE,alpha=False,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(np.stack([pigment,.5+.035*profile,0*profile,np.ones_like(profile)],axis=2).astype('f').ravel())
    im.update()
    im.pack()
    return im


def bind_height(ob,face):
    """Reuse existing pore normals. Each control drives geometry and its own
    packed height channel, so it can be inspected independently of the light.
    """
    mesh=ob.data
    _,p,_=coordinates(ob,face)
    uv=mesh.uv_layers.new(name=UV,do_init=False)
    ids=np.empty(len(mesh.loops),dtype='i')
    mesh.loops.foreach_get('vertex_index',ids)
    coords=(p[:,1:]-[0.,BASE])/SPAN+[.5,0.]
    uv.data.foreach_set('uv',coords[ids].astype('f').ravel())
    mesh.uv_layers.active=mesh.uv_layers['Rest']
    mesh.uv_layers['Rest'].active_render=True
    attr=mesh.attributes.new(GATE,'FLOAT','POINT')
    attr.data.foreach_set('value',ramp(34,60,p[:,0]).astype('f'))
    tree=ob.data.materials[0].node_tree
    def node(kind,label,x,y):
        n=tree.nodes.new('ShaderNode'+kind)
        n.name=n.label=label
        n.location=(x,y)
        return n
    def wire(output,socket):
        tree.links.new(output,socket)
    def math(op,name,a,b,x,y):
        n=node('Math',name,x,y)
        n.operation=op
        wire(a,n.inputs[0])
        if isinstance(b,float):n.inputs[1].default_value=b
        else:wire(b,n.inputs[1])
        return n.outputs[0]
    tex=node('UVMap','Bind coordinates',-2600,-1590)
    tex.uv_map=UV
    results=[]
    for sign,side in SIDES:
        y=-1030 if sign>0 else -2130
        img=bpy.data.images.new('Nell · Skin folds'+side,SIZE,SIZE,alpha=True,float_buffer=True)
        img.alpha_mode='CHANNEL_PACKED'
        img.colorspace_settings.name='Non-Color'
        values=plates(sign)
        assert abs(values).max()<.24
        img.pixels.foreach_set((.5+2.*values).ravel())
        img.update()
        img.pack()
        atlas=node('TexImage','Lift · knit · lid · cheek'+side,-2330,y)
        atlas.image=img
        atlas.extension='EXTEND'
        atlas.interpolation='Cubic'
        wire(tex.outputs['UV'],atlas.inputs['Vector'])
        bands=node('SeparateColor','Regions'+side,-1950,y)
        wire(atlas.outputs[0],bands.inputs[0])
        channels=[*bands.outputs[:3],atlas.outputs['Alpha']]
        row=[]
        for i,(name,expr,kw) in enumerate(region_drivers(side)):
            sy=y-246*i
            v=math('SUBTRACT','Signed relief '+str(i)+side,channels[i],.5,-1710,sy)
            out=math('MULTIPLY',name+side,v,0.,-1470,sy)
            sock=out.node.inputs[1]
            d=sock.driver_add('default_value').driver
            d.type='SCRIPTED'
            for var,prop in kw.items():
                a=d.variables.new()
                a.name=var;a.type='SINGLE_PROP'
                a.targets[0].id=face
                a.targets[0].data_path='["'+prop+'"]'
            d.expression=expr
            row.append(out)
        top=math('ADD','Brow response'+side,*row[:2],-1190,y-136)
        lo=math('ADD','Cheek response'+side,*row[2:],-1190,y-590)
        results.append(math('ADD','Gather'+side,top,lo,-946,y-350))
    total=math('ADD','Both sides',*results,-713,-1870)
    imprint=node('TexImage','Healed mark',-1625,-3140)
    imprint.image=brow_mark(face)
    wire(tex.outputs['UV'],imprint.inputs['Vector'])
    fields=node('SeparateColor','Mark profile',-1280,-3140)
    wire(imprint.outputs[0],fields.inputs[0])
    relief=math('SUBTRACT','Recess',fields.outputs[1],.5,-1060,-3060)
    total=math('ADD','Skin profile',total,relief,-430,-2510)
    surface=node('Attribute',GATE,-695,-2140)
    surface.attribute_name=GATE
    height=math('MULTIPLY','Limit to face',total,surface.outputs['Fac'],-442,-1900)
    bump=node('Bump','Fine expression folds',-116,-892)
    bump.inputs['Strength'].default_value=1.
    bump.inputs['Distance'].default_value=.0017
    wire(height,bump.inputs['Height'])
    bs=tree.nodes['Principled BSDF']
    mark=math('MULTIPLY','Scar pigment',fields.outputs[0],surface.outputs['Fac'],-625,-2860)
    tint=node('MixRGB','Local pigmentation',-58,1050)
    tint.blend_type='MULTIPLY'
    tint.inputs[2].default_value=(.72,.52,.47,1.)
    wire(mark,tint.inputs[0])
    wire(bs.inputs['Base Color'].links[0].from_socket,tint.inputs[1])
    wire(tint.outputs[0],bs.inputs['Base Color'])
    wire(bs.inputs['Normal'].links[0].from_socket,bump.inputs['Normal'])
    wire(bump.outputs[0],bs.inputs['Normal'])


def install():
    face=bpy.data.objects['Nell | Face controls']
    slider(face,'Lip coverage',.47,'Let the upper lip cover more of the incisors while speaking. Leaves closed lips and dental positions unchanged.')
    for _,side in SIDES:
        for name,desc in CHANNELS.items():
            slider(face,name+side,.88,desc+' Zero restores the earlier response.')
    for name in ('Complexion','Vermilion','Chestnut'):
        volumes(bpy.data.objects['head · '+name],face)
    bind_height(bpy.data.objects['head · Complexion'],face)
    text=bpy.data.texts['nell_controls.py']
    text.clear()
    text.write((ART/'nell_controls.py').read_text())
    bpy.data.texts['Nell | How to pose'].write(
        '\nSkin response has separate left and right trims. Use Lip coverage to soften tooth exposure.\n')
    face.update_tag()
    bpy.context.view_layer.update()


def main():
    s=bpy.context.scene
    filename=Path(bpy.data.filepath).name
    assert filename in ('Nell-Live.blend','Nell-Admission.blend')
    shot=filename=='Nell-Admission.blend'
    install()
    s.frame_set(1)
    if shot:s.render.filepath='//../AliceSlop/Saved/NellDetail/shot'
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/('Nell-Detail.blend' if shot else 'Nell-Detail-Live.blend')),compress=True)

if __name__=='__main__':main()
