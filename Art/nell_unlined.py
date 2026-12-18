"""Prepare Arc for post-skinning deformation.

Replace animated troughs by broad muscle travel, without editing rest meshes,
actions, pose controls or the existing area measurement. The facial scar stays
in pigment only. Install once on an unmodified Arc or Arc-Live scene.
"""
import bpy
import numpy as np
from nell_detail import SIDES, coordinates, fold, g, ramp, ROOF, SILL
from nell_vermilion import _outer_skin


def _pores():
    # Reproduce the Rest-chart pore and grain layers of nell_dermis at their
    # original samples. Stop before its static brow, orbital and lip cuts.
    size=2048
    pitch=180./size
    rng=np.random.default_rng(93171)
    a=np.arange(size,dtype='f')+.5
    y=(a[None,:]-1024.)*pitch
    z=1658.-a[:,None]*pitch
    w=abs(y)
    def noise(scale,skip=False):
        n=max(3,round(180./scale))
        q=rng.standard_normal((n+1,n+1),dtype='f')
        if skip:return
        p=a*(n/size)
        i=p.astype('i')
        t=ramp(0.,1.,p-i).astype('f')
        r=q[:,i]*(1-t)+q[:,i+1]*t
        return (r[i]*(1-t[:,None])+r[i+1]*t[:,None])*1.31
    grain=noise(.14)*.0031
    coarse=noise(.33)
    grain+=.0048*coarse
    medium=noise(1.52)
    grain+=.011*noise(3.5)
    noise(8,True)
    noise(.59,True)
    pore=np.clip((noise(.23)-1.23)*.96,0.,1.)
    grain+=.0055*noise(.8)
    oil=(.67*g(y/15)*g((z-1550)/10)+.64*g(y/12)*g((z-1563)/25)
         +.31*g(y/39)*g((z-1614)/20)+.28*g(y/25)*g((z-1501)/11)
         +.28*g((w-37)/22)*g((z-1555-.22*(w-30))/16))
    grain-=(.014+.015*np.clip(oil,0,1))*pore
    orbital=g((w-30)/19)*g((z-1581-.1*(w-26))/11)
    top=1530.6+1.42*g((w-5)/3)-.022*w*w-.63*g(w/3.2)
    bottom=1512.1+.018*w*w
    lip=ramp(bottom-1.7,bottom+1.2,z+.13*coarse)*ramp(top+1.55,top-.45,z+.15*medium)*ramp(23,19,w)
    grain*=1-.69*lip-.47*orbital
    dv,du=np.gradient(grain,pitch)
    mag=.5/np.sqrt(1+du*du+dv*dv)
    im=bpy.data.images.new('Nell · Rest grain and pores',size,size,alpha=False,float_buffer=False)
    im.colorspace_settings.name='Non-Color'
    rgba=np.stack([.5-du*mag,.5+dv*mag,.5+mag,np.ones_like(mag)],axis=2)
    im.pixels.foreach_set(rgba[::-1].astype('f').ravel())
    im.update()
    im.pack()
    return im


def _material(ob,im):
    tree=ob.data.materials[0].node_tree
    nodes=tree.nodes
    bs=nodes['Principled BSDF']
    nm=nodes['Normal Map']
    tex=nodes['Image Texture.003']
    tex.image=im
    tex.label='Rest grain and pores'
    tree.links.new(tex.outputs[0],nm.inputs['Color'])
    for dest in ('Normal','Coat Normal'):
        tree.links.new(nm.outputs[0],bs.inputs[dest])
    # Remove the now detached height atlases, controls and their F-curves.
    # Leave the scar pigment and area-driven optical controls connected.
    live=set()
    todo=[nodes['Material Output']]
    while todo:
        n=todo.pop()
        if n.name in live:continue
        live.add(n.name)
        todo.extend(link.from_node for sock in n.inputs for link in sock.links)
    unused=[n for n in nodes if n.name not in live]
    anim=tree.animation_data
    if anim:
        drop=tuple(n.path_from_id()+'.' for n in unused)
        for fc in list(anim.drivers):
            if fc.data_path.startswith(drop):
                anim.drivers.remove(fc)
    for n in unused:nodes.remove(n)
    for n in nodes:
        if n.label.startswith('Fine folds'):
            n.label=n.label.replace('Fine folds','Pore response')


def _motion(ob,face,lip):
    p,d,basis=coordinates(ob,face)
    x,y,z=d.T
    w=abs(y)
    keys=ob.data.shape_keys.key_blocks
    def xyz(mask,a,b,c):
        return np.column_stack([mask*v for v in (a,b,c)])
    def set_key(name,delta,modify=False):
        k=keys.get(name+side)
        if not k:return
        base=p
        if modify:
            base=np.empty_like(p)
            k.data.foreach_get('co',base.ravel())
        k.data.foreach_set('co',(base+.001*(delta@basis)).astype('f').ravel())

    if not lip:
        for _,side in SIDES:
            for label in ('Brow onset','Brow travel','Brow compression','Knit compression',
                          'Lid fold onset','Lid fold travel','Cheek roll onset','Cheek roll travel'):
                key=keys[label+side]
                key.driver_remove('value')
                ob.shape_key_remove(key)
    else:
        exposed=_outer_skin(ob.data,d)
    low=1520+np.interp(w,np.arange(len(SILL)),SILL)
    roof=1520+np.interp(w,np.arange(len(ROOF)),ROOF)
    h=z-.5*(low+roof)
    for sign,side in SIDES:
        front=ramp(36,65,x)*ramp(-4,4,sign*y)
        old=ramp(31,61,x)*ramp(-2,3,sign*y)
        if not lip:
            # Muscle forces have broad attachments. Travel decreases toward
            # the scalp, the eye socket and the nasal side wall. There is no
            # line of normal displacement or locus for a wrinkle prescribed.
            v=g((w-12)/16)*g((z-1599)/8.3)
            set_key('Forehead gather',xyz(front,.36*v,-.24*sign*v,1.31*v))
            b=g((w-9.6)/5.9)*g((z-1596.)/6.5)
            set_key('Bridge gather',xyz(front,.84*b,-1.22*sign*b,-.51*b))
            pad=g((w-10.)/6.1)*g((z-1594.)/6.4)
            set_key('Brow gather',xyz(old,.74*pad,-sign*.89*pad,.56*pad))
            shelf=g((w-34)/13.7)*g((z-1565.8)/5.9)
            set_key('Lid fold',xyz(front*(1-ramp(1572,1575,z)),.74*shelf,.37*sign*shelf,1.28*shelf))
            cheek=g((w-40)/15)*g((z-1558-.26*(w-32))/11)
            orbit=g((w-33)/11)*g((z-1571.6)/3.7)
            set_key('Eye compression',xyz(old,.98*cheek+.34*orbit,.45*sign*cheek,1.56*cheek+.74*orbit))
        else:
            # Keep the wet-edge contact untouched. Replace individual lip
            # furrows with smooth horizontal take-up and an outward roll.
            for direction,name in ((1,'Upper'),(-1,'Lower')):
                m=direction*(z-(roof if direction>0 else low))
                span=exposed*ramp(.64,1.65,m)*(1-ramp(15.2,18.5,w))*ramp(-3,3,sign*y)
                span*=1-ramp(.70,.86,(y/22.8)**2+((z-1522.2)/10.4)**2)
                swell=g((w-(4.6 if direction>0 else 6.7))/5.8)
                arc=(m-2.45-.48*swell)/1.63
                pad=span*swell*g(arc/1.26)
                for action,delta in (
                    ('gather',xyz(pad,0.,-.021*y,-.09*direction)),
                    ('stretch',xyz(pad,0.,.017*y,.035*direction)),
                    ('turn',xyz(pad,.13*arc,0.,direction*.105))):
                    label=name+' lip '+action
                    set_key(label,delta)
                    keys[label+side].name=name+' pad '+action+side

        # Shared broad offsets on both sides of the material boundary.
        cushion=g((w-25.4+.38*(z-1540))/7.7)*g((z-1540)/9.1)
        set_key('Cheek roll',xyz(front*ramp(11,16,w),.64*cushion,-.49*sign*cushion,1.28*cushion))
        mound=g((w-26.)/6.7)*g((z-1536.)/10.)
        set_key('Cheek fold',xyz(old,.68*mound,-.48*sign*mound,
                               .84*mound+.72*g((w-13)/6.5)*g((z-1542.)/7)))
        flank=ramp(-2,7,sign*y)*ramp(38,64,x)
        nose=g((w-10)/7.5)*g((z-1550)/10)
        set_key('Nose wrinkle',xyz(flank*nose,.84,-.43*sign,2.13))
        pad=g((w-29)/14)*g((z-1538)/15)
        set_key('Muzzle',xyz(flank*pad,1.,1.36*sign,2.17))
        skin=ramp(42,71,x)*ramp(1497,1509,z)*(1-ramp(1537,1547,z))
        mask=skin*ramp(5.,13.,sign*y)
        set_key('Ease cheek junction',xyz(mask*pad,-.23,-.32*sign,-.59))
        # Subtract only the narrow cut, and also remove its compensating
        # component in the oral softness key. Preserve all phoneme travel.
        dimple=fold(w-23-.26*(z-1522),1.35)*g((z-1522)/5)
        set_key('Commissure',xyz(old,-.35*dimple,0.,0.),True)
        cheek=ramp(39,74,x)
        cut=fold(w-24-.17*h,1.37)*g(h/5)
        set_key('Spread',xyz(cheek*ramp(-1.5,5.,sign*y),-.46*cut,0.,0.),True)
        set_key('Ease spread crease',xyz(mask,.36*cut,0.,0.),True)
        lift=fold(w-(23.6-.39*h),1.74)*g((h-10.)/11.)
        remove=xyz(cheek*ramp(-4.,5.,sign*y),-.72*lift,0.,0.)
        set_key('Lift',remove,True)
        set_key('End lift',-(skin*ramp(18.8,21.6,w))[:,None]*remove,True)
        set_key('Ease upper lip crease',np.zeros_like(p))


def install(scene):
    face=scene.objects['Nell | Face controls']
    im=_pores()
    for lip,name in enumerate(('Complexion','Vermilion')):
        ob=scene.objects['head · '+name]
        _motion(ob,face,lip)
        _material(ob,im)
    face.update_tag()
    bpy.context.view_layer.update()
