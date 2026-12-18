"""Blend a coordinated fist into the open controls of the Night hands.
All angles below are additions to the individually fitted bind poses.
"""
from pathlib import Path
import sys, math
import bpy
import numpy as np

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
from nell_hand_response import BODY, INPUT, OUTPUT, DIGITS, linear_map, var, path
from nell_hand_pose import landmarks
from nell_hands import points, unit, ramp, gauss
from nell_digit_folds import apply as skin_folds
from humanoid_hand import load

MIX='Nell · Closure'
RAD=math.pi/180.
LABELS={'Fist':'Close the four rays in sequence and bring the thumb around last.',
        'Thumb clearance':'Lift the thumb out of the finger path.',
        'Thumb wrap':'Bring the lifted thumb across the index and middle.',
        **{d+' curl':'Full independent three-joint curl of the '+d.lower()+' finger.' for d in DIGITS[1:]}}

def find_driver(obj,p,idx=0):
    return next((fc.driver for fc in obj.animation_data.drivers
                 if fc.data_path==p and fc.array_index==idx),None)

def add_driver(obj,p,idx=None):
    fc=obj.driver_add(p) if idx is None else obj.driver_add(p,idx)
    linear_map(fc)
    fc.driver.type='SCRIPTED'
    return fc.driver

def assign(d,formula):
    assert len(formula)<256,formula
    d.expression=formula
    assert d.is_simple_expression,formula

def rig(s,mix,side):
    body,h,out=s.objects[BODY],s.objects[INPUT],s.objects[OUTPUT]
    original=load()
    profile=original['closure']
    z='.'+side
    for key,hint in LABELS.items():
        h[key+z]=0.
        h.id_properties_ui(key+z).update(min=0.,max=1.,default=0.,description=hint)
    def drive(k,expr):
        mix[k+z]=0.
        d=add_driver(mix,path(k+z))
        var(d,'f',h,'Fist'+z)
        var(d,'u',h,k+z)
        assign(d,'min(1,u+'+expr+')')
    drive('Thumb clearance','smoothstep(0,.49,f)')
    if side=='R':
        protect_index(s)
    drive('Thumb wrap','smoothstep(.76,1,f)')
    for j,digit in enumerate(DIGITS[1:]):
        drive(digit+' curl','smoothstep(%.6g,%.6g,f)'%tuple(profile['intervals'][j]))
    # Do not erase the artist's tendon pulls. Add closure before each
    # response cap so both the glove pressure and skin glide see the bend.
    def blend(key,source,amount):
        d=find_driver(out,path(key+z))
        var(d,'fold',mix,source+z)
        assign(d,'min(1,max(-1,('+d.expression+')+'+amount+'))')
    def bone(label,axis):
        pb=body.pose.bones[label+z]
        return find_driver(body,pb.path_from_id('rotation_euler'),axis) or add_driver(pb,'rotation_euler',axis)
    old=original['positive_'+('left' if side=='L' else 'right')]
    ext=original['negative_'+('left' if side=='L' else 'right')]
    for digit,fit in zip(DIGITS[1:],profile[side]['curl']):
        name=digit+' curl'
        for i,j in enumerate(('Base','Middle','Tip')):
            key=digit+' '+j
            # Middle joint leads. The pad follows before the palm closes.
            blend(key,name,'fold%+.6g*fold*(1-fold)'%profile['lead'][i])
            d=bone(key,0)
            # Preserve fine travel at small values, then open up the larger
            # arc with a continuous transition to the grasp limit.
            assign(d,'amount*(%.9g+%.9g*amount*amount if amount>0 else %.9g)'%
                   (-RAD*old[i],-RAD*(fit[i]-old[i]),-RAD*ext[i]))
        for axis,v in ((1,fit[3]),(2,fit[4])):
            if v:
                d=bone(digit+' Base',axis)
                var(d,'fold',mix,name+z)
                before=d.expression if axis==2 else '0'
                assign(d,'('+before+')+fold*%.9g'%(RAD*v))
    # Thumb angles follow the metacarpal XYZ, proximal XYZ and IP hinge.
    a,b=profile[side]['clear'],profile[side]['wrap']
    # The IP skin and leather see the corresponding fraction of the bend.
    for j,i,norm in [('Base',3,36.),('Tip',6,79.)]:
        d=find_driver(out,path('Thumb '+j+z))
        var(d,'c',mix,'Thumb clearance'+z)
        var(d,'v',mix,'Thumb wrap'+z)
        assign(d,'min(1,max(-1,('+d.expression+')+c*(%.7g+v*%.7g)))'%(-a[i]/norm,(a[i]-b[i])/norm))
    for i,(label,axis) in enumerate([('metacarpal',0),('metacarpal',1),('metacarpal',2),
                                      ('Base',0),('Base',1),('Base',2),('Tip',0)]):
        d=bone('Thumb '+label,axis)
        previous=d.expression if len(d.variables) else '0'
        var(d,'c',mix,'Thumb clearance'+z)
        var(d,'v',mix,'Thumb wrap'+z)
        moving='c*(%.8g+v*%.8g)'%(RAD*a[i],RAD*(b[i]-a[i]))
        if i in (3,6):
            # Keep independent signed trims even with the thumb opposed.
            norm=36 if i==3 else 79
            moving='-amount*%.8g'%(norm*RAD)
            previous='0'
        assign(d,'('+previous+')+'+moving)

def protect_index(s):
    # The right thumb rests *inside* the index arc. Lead a deep solo
    # curl with enough clearance. Preserve the independent thumb trims.
    d=find_driver(s.objects[MIX],path('Thumb clearance.R'))
    if not d.variables.get('indexcurl'):
        var(d,'indexcurl',s.objects[INPUT],'Index curl.R')
    assign(d,'max(min(1,u+smoothstep(0,.49,f)),smoothstep(.50,.87,indexcurl))')

def apply(s):
    if MIX in s.objects:return
    mix=bpy.data.objects.new(MIX,None)
    s.collection.objects.link(mix)
    mix.hide_render=True
    mix.hide_set(True)
    skin_folds(s)
    for side in 'LR':
        rig(s,mix,side)
        leather(s,side)
    for name in (INPUT,BODY,OUTPUT,MIX):s.objects[name].update_tag()
    bpy.context.view_layer.update()
    for obj in (s.objects[BODY],s.objects[OUTPUT],mix):
        assert all(d.driver.is_valid for d in obj.animation_data.drivers)
    ui=bpy.data.texts.get('nell_controls.py')
    if ui:
        ui.clear()
        ui.write((ROOT/'nell_controls.py').read_text())

def leather(s,side):
    """Relieve the dorsal humps, form restrained folds and let them draw out."""
    from nell_knuckles import M,N
    from nell_load import fibres
    out=s.objects[OUTPUT]
    palm=s.objects['arm'+side+' · Fitted palm']
    sleeve=s.objects['arm'+side+' · Leather fingers']
    old=s.objects['arm'+side+' · Kid leather']
    spec=list(landmarks(s,side))
    roots=np.array([d[2][0] for d in spec[1:]])
    centre=np.array(s.objects[BODY].data.bones['hand.'+side].head_local)*1000.
    along=unit(roots.mean(0)-centre)
    across=unit(roots[0]-roots[-1]-along*(roots[0]-roots[-1]).dot(along))
    up=np.cross(across,along)
    if up.dot(spec[2][3][0])<0:up=-up
    axes=np.column_stack([across,along,up])
    p=points(palm)
    x,y,z=((p-centre)@axes).reshape(M,N,3).transpose(2,0,1)
    roots=(roots-centre)@axes
    t,a=np.meshgrid(np.linspace(0.,40.,M),np.arange(N)*2.*np.pi/N,indexing='ij')
    back=ramp(-.18,.31,np.sin(a))*ramp(29,16,t)
    # The old insert is a static capped drum at the thumb saddle.
    # The replacement is part of the same deformable palm surface.
    orig=points(old)
    shells=sorted(fibres(old,orig),key=min)
    idx=next(i for i,j in enumerate(shells) if len(np.unique(orig[j],axis=0))==1640)
    old.vertex_groups['Original glove cut'].add(shells[idx+1].tolist(),1.,'REPLACE')
    def shape(ob,label,base,mm,digit=None):
        k=ob.shape_key_add(name=label,from_mix=False)
        k.data.foreach_set('co',((base+mm)*.001).astype('f').ravel())
        if not digit:
            k.value=1.
            return
        dr=add_driver(k,'value')
        var(dr,'m',out,digit+' Base.'+side)
        var(dr,'n',out,digit+(' Tip.' if digit=='Thumb' else ' Middle.')+side)
        assign(dr,'smoothstep(0,1,.74*m+.34*n)')
    def offsets(height):
        return height.reshape(-1,1)*up
    static=np.zeros_like(x)
    for i,(digit,(rx,ry,rz)) in enumerate(zip(DIGITS[1:],roots)):
        u=ry-y
        w=(7.9,8.5,7.7,6.9)[i]
        b=x-rx+(rx*.56-1.4)*ramp(0.,74.,u)
        prominence=gauss(b/w)*gauss((u-6.75)/9.2)
        web=(gauss(b/(w*1.85))-gauss(b/w))*gauss((u-4.5)/12.)
        cord=(gauss(b/3.85)-.31*gauss(b/7.2))*gauss((u-28.)/23.)
        relief=(2.8,3.15,2.62,2.17)[i]*prominence-1.65*web+1.26*cord
        static-=back*ramp(0.,4.,t)*.64*relief
        # Several offset crescents, each ending before the next ray.
        # Move real rows towards the tension axis as the leather tightens.
        v=u+.036*b*b+.22*np.sin(b*.71+i*2.5)+.48*np.sin(b*.25+i)
        fold=np.zeros_like(x)
        for j,h in enumerate((7.7,10.4,14.2,17.)):
            q=v-h-.48*np.sin(j+i*4.)-.14*b*np.cos(j+i)
            edge=gauss((b+2.7*np.sin(i+j))/(6.3+.7*np.sin(3*j)))
            fold+=edge*(.27*gauss((q-.92)/.83)-.34*gauss(q/.69)+.09*gauss((q+1.2)/.7))
        fold*=back*ramp(0.,3.3,t)*(.68+.21*np.cos(i+.31*u))
        static+=fold
        key=palm.data.shape_keys.key_blocks['Extensor · '+digit]
        data=np.empty_like(p,dtype='f')
        key.data.foreach_get('co',data.ravel())
        d=(data*1000.-p)@axes
        d*=np.array([.61,.69,.38])
        key.data.foreach_set('co',((p+d@axes.T)*.001).astype('f').ravel())
        draw=back*gauss(b/7.6)*gauss((u-14.)/7.7)
        shape(palm,'Draw · '+digit,p,offsets(-.73*fold+.19*draw)+.62*draw.reshape(-1,1)*along,digit)
    # Three narrow raised points run back from the webs and taper into
    # the wrist. Cut these directly in the shell so they track the draw.
    seam=np.zeros_like(x)
    for j in (-1,0,1):
        span=ramp(7.,12.,t)*ramp(23.4,19.,t)*ramp(.13,.61,np.sin(a))
        delta=x-(j*(16.-.44*(t-10.))+.39+.14*(t-15.))
        offset=delta/(.93+.38*span)
        static+=span*(.58*gauss(offset)-.21*gauss((abs(offset)-1.3)/.75))
        seam+=span*gauss(offset)
    color=palm.data.color_attributes['Pigment']
    rgba=np.empty((len(p),4),'f')
    color.data.foreach_get('color',rgba.ravel())
    rgba[:,:3]+=seam.reshape(-1,1)*np.array([.037,.014,.009])
    color.data.foreach_set('color',rgba.ravel())
    saddle=ramp(3.,-8.,z)*gauss((x-26.)/12.3)*gauss((y-54.)/12.7)
    static-=2.9*saddle
    shape(palm,'Broken-in leather',p,offsets(static)+1.8*saddle.reshape(-1,1)*across)
    shape(palm,'Thumb saddle',p,offsets(-1.4*saddle), 'Thumb')
    # Shorter wrinkles around the side of the sheaths. The turned edge and
    # internal wall stay in contact with the skin during a deep bend.
    base=points(sleeve)
    rest=np.zeros_like(base)
    j=0
    for i,count in enumerate((17,15,15,14,13)):
        ring=base[j:j+48*80].reshape(48,80,3)
        normal=unit(ring-ring.mean(1,keepdims=True))
        r,b=np.meshgrid(np.arange(48),np.arange(80)*np.pi/40.,indexing='ij')
        d=r+.99*np.sin(3*b+.91*i)+1.15*np.sin(2*b+i)+.41*np.sin(6*b+.63*i)
        crease=sum((.25*gauss((d-u-1.34)/1.17)-.27*gauss((d-u)/.88))*
                   (.55+.45*np.cos(b*2.+u+i)) for u in (17.,21.8,27.4,30.4))
        crease*=ramp(12.,19.,r)*ramp(35.,31.,r)
        rest[j:j+48*80]=(normal*crease[...,None]).reshape(-1,3)
        shift=np.zeros_like(base)
        shift[j:j+48*80]=(normal*(crease*(.26-.92*np.cos(b)))[...,None]).reshape(-1,3)
        shape(sleeve,'Gather · '+DIGITS[i],base,shift,DIGITS[i])
        j+=106*80+count*70+462
    assert j==len(base)
    shape(sleeve,'Set creases',base,rest)
    for node in sleeve.data.materials[0].node_tree.nodes:
        if node.label=='Fine hide':
            node.inputs['Strength'].default_value=.56
            node.inputs['Distance'].default_value=.000103
    for ob in (old,palm,sleeve):ob.update_tag()
    seat_edges(s,side)


def seat_edges(s,side):
    """Check the original turned edge against the softened leather at bind.
    Move only the buried rows where the new palm leaves too little overlap.
    """
    from mathutils.bvhtree import BVHTree
    sleeve=s.objects['arm'+side+' · Leather fingers']
    palm=s.objects['arm'+side+' · Fitted palm']
    keys=sleeve.data.shape_keys.key_blocks
    if 'Inset after fitting' in keys:return
    def mm(key):
        v=np.empty((len(key.data),3),'f')
        key.data.foreach_get('co',v.ravel())
        return v*1000.
    surface=BVHTree.FromPolygons(mm(palm.data.shape_keys.key_blocks['Broken-in leather']).tolist(),
                                 [list(f.vertices) for f in palm.data.polygons])
    base=mm(keys['Turned under the palm'])
    change=np.zeros_like(base)
    j=0
    for n in (17,15,15,14,13):
        ring=base[j:j+80]
        correction=np.zeros_like(ring)
        for i,p in enumerate(ring):
            q,normal,_,_=surface.find_nearest(p)
            correction[i]=-np.asarray(normal)*max(0.,normal.dot(p-q)+.73)
        correction=sum(np.roll(correction,k,axis=0) for k in range(-2,3))*.2
        shell=change[j:j+106*80].reshape(106,80,3)
        shell[:7]=ramp(6.,0.,np.arange(7))[:,None,None]*correction
        shell[::-1][:7]=shell[:7]
        j+=106*80+n*70+462
    if np.any(change):
        key=sleeve.shape_key_add(name='Inset after fitting',from_mix=False)
        key.data.foreach_set('co',((points(sleeve)+change)*.001).astype('f').ravel())
        key.value=1.
        sleeve.update_tag()
