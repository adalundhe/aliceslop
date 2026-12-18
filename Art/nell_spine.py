"""Cervical and thoracolumbar motion for the Nell rig, built in Blender.

Angles are small, dimensionless animator efforts and stiffness are tuned to
the character. Moment arms are measured on the bind skeleton. All actuator
channels, passive loading and FK remain native at playback.
"""
import bpy
from pathlib import Path
import humanoid_axial as axial
import numpy as np
from math import radians, erf, exp
from mathutils import Vector, Matrix
from nell_cervical import BASIS, SEGMENTS
from nell_detail import slider
from nell_admission_fit import control
from nell_support import _read, _write, _filter
from nell_controls import BODY, POSTURE, FACE

PROFILE=axial.read(Path(__file__).with_name('Anatomy')/'Nell.json')
LOW=PROFILE['zones'][0]['bones']
CHAIN=axial.names(PROFILE)
HIGH=CHAIN[len(LOW):]
ROT=np.array(BASIS.to_matrix())
assert np.allclose(ROT, np.array(Matrix.Rotation(radians(PROFILE['forward_degrees']),3,'Z')))
LINES={pair['name']:(pair['tip'],pair['base'],pair['strength'],
                     CHAIN.index(pair['attach']) if 'attach' in pair else None)
       for pair in PROFILE['pairs']}
SIDES = [(1,'.L'),(-1,'.R')]
TENDONS = [label+s for label in LINES for _,s in SIDES]


def pose_tracks(body):
    ad=body.animation_data
    return ad.action.layers[0].strips[0].channelbag(ad.action_slot).fcurves


def read_motion(body):
    # The old rig pivots twice and opens a gap at the diaphragm on inhale.
    # Preserve the angles, convert the translation to opposing curves.
    tracks=pose_tracks(body)
    def extract(name,attr):
        path=body.pose.bones[name].path_from_id(attr)
        a=sorted([f for f in tracks if f.data_path==path],key=lambda f:f.array_index)
        v=_read(a)
        for f in a: tracks.remove(f)
        return v
    src=[]
    for name in ('lumbar','ribs'):
        q=extract(name,'rotation_quaternion')
        q[q[:,0]<0]*=-1.
        radius=np.linalg.norm(q[:,1:],axis=1)
        local=np.array(body.data.bones[name].matrix_local.to_3x3())
        src.append((q[:,1:]@local.T@ROT)*(
            2.*np.arctan2(radius,q[:,0])/np.maximum(radius,1.e-10))[:,None])
    breath=extract('ribs','location')@local.T@ROT
    return src,breath


def skeleton(s,b):
    view=bpy.context.view_layer
    bpy.ops.object.select_all(action='DESELECT')
    view.objects.active=b
    b.hide_set(False)
    b.select_set(True)
    for name in ['lumbar','ribs']:
        pb=b.pose.bones[name]
        for con in list(pb.constraints):
            assert con.name.startswith('Posture')
            empty=con.target
            empty.animation_data_clear()
            empty.matrix_basis=Matrix.Identity(4)
            pb.constraints.remove(con)
        pb.matrix_basis=Matrix.Identity(4)
    unchanged={x.name:np.array(x.matrix_local) for x in b.data.bones if x.name not in CHAIN}
    bpy.ops.object.mode_set(mode='EDIT')
    eb=b.data.edit_bones
    kids=[eb[n] for n in ('neck','clavicle.L','clavicle.R')]
    for bone in kids+[eb['ribs']]:
        bone.use_connect=False
        bone.parent=None
    points=[eb['lumbar'].head.copy(),eb['ribs'].head.copy(),eb['ribs'].tail.copy()]
    parent=eb['pelvis']
    col=b.data.collections['Spine']
    forward=BASIS@Vector((1.,0.,0.))
    for part,names in enumerate([LOW,HIGH]):
        # A gentle sagittal reverse curve. Terminal points coincide exactly
        # with the old pelvis, diaphragm and sternum attachments.
        start, end=points[part:part+2]
        roll=eb[names[0]].roll
        for i,n in enumerate(names):
            u=(i+1)/len(names)
            bone=eb.get(n) or eb.new(n)
            bone.head=parent.tail
            bone.tail=start.lerp(end,u)+forward*((.008 if not part else -.010)*4*u*(1-u))
            bone.roll=roll
            bone.parent=parent
            bone.use_connect=True
            bone.head_radius=bone.tail_radius=.006
            col.assign(bone)
            parent=bone
    for bone in kids:
        bone.parent=parent
        bone.use_connect=True
    bpy.ops.object.mode_set(mode='OBJECT')
    for n in CHAIN:
        pb=b.pose.bones[n]
        pb.rotation_mode='QUATERNION'
        pb.matrix_basis=Matrix.Identity(4)
    assert max(np.abs(np.array(b.data.bones[n].matrix_local)-m).max() for n,m in unchanged.items())<1.e-5
    b.select_set(False)
    view.objects.active=s.objects[POSTURE]
    view.update()


def var(d,name,ob,key):
    x=d.variables.new()
    x.type='SINGLE_PROP'
    x.name=name
    x.targets[0].id=ob
    x.targets[0].data_path='["'+key+'"]'


def helper(s,pb,label):
    ob=s.objects.get(label)
    if ob is None:
        ob=bpy.data.objects.new(label,None)
        bpy.data.collections['Nell · Mechanical response'].objects.link(ob)
        ob.hide_render=ob.hide_select=True
        ob.hide_set(True)
        ob.empty_display_size=.003
    c=pb.constraints.new('COPY_ROTATION')
    c.name=label
    c.target=ob
    c.target_space='WORLD'
    c.owner_space='LOCAL'
    c.mix_mode='BEFORE'
    return ob


def angles(h,posture,bone,terms,muscle=False):
    # Convert stance axes to bone-local XYZ. Rotation inputs are radians.
    m=np.array(bone.matrix_local.to_3x3()).T@ROT
    vectors=np.array(list(terms.values()))@m.T
    for axis,weights in enumerate(vectors.T):
        d=h.driver_add('rotation_euler',axis).driver
        d.type='SCRIPTED'
        parts=[]
        for i,(name,w) in enumerate(zip(terms,weights)):
            if abs(w)<1.e-9 and not muscle: continue
            token='a'+str(i)
            var(d,token,posture,name)
            if abs(w)>1.e-9:parts.append('%.7g*%s'%(w,token))
        expr='+'.join(parts) or '0'
        if muscle:
            # Coactivation increases impedance. Equal and opposite moments
            # cancel but still stiffen the response to another line of pull.
            var(d,'b',posture,'Brace')
            expr='('+expr+')/(1+.98*b+.24*('+'+'.join('a%d'%i for i in range(len(terms)))+'))'
        assert len(expr)<255,expr
        d.expression=expr
        assert d.is_simple_expression


def geometry(b):
    joints=[b.data.bones[n].head_local for n in CHAIN]+[b.data.bones[HIGH[-1]].tail_local]
    return (np.array(joints)-np.array(joints[0]))@ROT*1000.


def macros(s,b):
    p=s.objects[POSTURE]
    for key,desc in zip(('Erector','Flank','Internal oblique','External oblique','Multifidus'),[
            'Straighten the back and incline toward this side.',
            'Draw the lowest rib toward the same hip.',
            'Turn the ribs toward this side and close the waist.',
            'Turn the ribs to the opposite side over a fixed pelvis.',
            'Engage short deep slips between neighbouring spinal levels.']):
        for _,suf in SIDES: slider(p,key+suf,0.,desc)
    control(p,'Side bend','Let an ear approach its shoulder. Positive tips toward Nell’s right. Upper neck unwinds against the lower neck.')
    p.update_tag()
    bpy.context.view_layer.update()
    lower={'Shift':(2.75,0,1.2),'Yield':(0,4.5,0),'Incline':(1.,4.,0),
           'Face turn':(0,0,2.3),'Recovery':(0,2.3,0)}
    upper={'Shift':(-.92,0,0),'Incline':(0,6.5,0),'Face turn':(0,0,6.8),
           'Inhale':(0,-1.26,0),'Brace':(0,1.71,0),'Recovery':(-1.24,3.21,.69)}
    coeff=axial.response(PROFILE,geometry(b))
    for k,v in coeff.items():
        print(k,'unopposed moment response in degrees',np.degrees(v.sum(axis=0)).round(3))
    weights=[]
    for names,inputs in [(LOW,lower),(HIGH,upper)]:
        u=np.linspace(0.,1.,len(names))
        curve=np.column_stack([1.21-.40*u,.9+.24*np.cos(u*4.),.63+.58*u])
        curve/=curve.sum(axis=0)
        weights.append(curve)
        for i,name in enumerate(names):
            bone=b.pose.bones[name]
            actions={k:np.radians(v)*curve[i] for k,v in inputs.items()}
            # Enlarge the rib cage with the existing expansion shapes.
            # Pitch from diaphragmatic lift is recovered at the upper ribs.
            if names==HIGH:
                actions['Inhale'][1]+=radians(.34*(.5-u[i]))
            angles(helper(s,bone,'Load · '+name),p,bone.bone,actions)
            efforts={k:val[CHAIN.index(name)] for k,val in coeff.items()}
            angles(helper(s,bone,'Torque · '+name),p,bone.bone,efforts,True)
    # A lateral bend is distributed separately from a pure roll trim.
    # Opposing yaw below and above the atlas allows visual fixation.
    for i,n in enumerate(SEGMENTS):
        a=(.68,1.03,1.52,1.78,1.64,1.37,1.01,2.97)[i]
        t=(.04,-.32,-.54,-.54,-.4,-.26,2.35,.26)[i]
        f=(.08,.16,.28,.29,.12,.04,-.14,-.98)[i]
        bone=b.pose.bones[n]
        local=bone.bone.matrix_local.to_quaternion().inverted()@BASIS
        h=helper(s,bone,'Inclination · '+n)
        for index in range(3):
            d=h.driver_add('rotation_euler',index).driver
            d.type='SCRIPTED'
            var(d,'u',p,'Side bend')
            r=radians((local@Vector((a,0,t)))[index])
            q=radians((local@Vector((0,f,0)))[index])
            d.expression=f'{r:.9g}*u+{q:.9g}*u*u'
            assert d.is_simple_expression
    return weights


def movement(b,source,weights,fps):
    # Carry angular impulse through the torso. Preserve the parent-relative
    # integrated angle of each group while letting different levels lead.
    src,breath=source
    tracks=pose_tracks(b)
    for part,names in enumerate((LOW,HIGH)):
        samples=src[part]
        motion=[]
        for i,w in enumerate(weights[part]):
            u=i/(len(names)-1.)
            out=_filter(samples,fps,.044,.046*(.55-u))
            out[:,2]=_filter(samples[:,2],fps,.043,.071*(.54-u))
            motion.append(out*w)
        motion=np.array(motion)
        motion+=weights[part][:,None,:]*(samples-motion.sum(axis=0))
        # Opposed bends convert the former free-floating diaphragm offset
        # into a connected arc. Rigid segment lengths are conserved.
        osc=np.linspace(1,-1,len(names))
        osc/=osc[osc>0].sum()
        motion[:,:,1]+=osc[:,None]*(breath[:,0]+.30*breath[:,2])*(2.0 if part else 1.1)
        motion[:,:,0]-=osc[:,None]*breath[:,1]*1.5
        for n,xyz in zip(names,motion):
            pb=b.pose.bones[n]
            path=pb.path_from_id('rotation_quaternion')
            radius=np.linalg.norm(xyz,axis=1,keepdims=True)/2
            basis=ROT.T@np.array(pb.bone.matrix_local.to_3x3())
            q=np.c_[np.cos(radius),.5*np.sinc(radius/np.pi)*(xyz@basis)]
            pb.keyframe_insert('rotation_quaternion',frame=1,group=n)
            group=sorted([f for f in tracks if f.data_path==path],key=lambda f:f.array_index)
            for f in group:
                f.keyframe_points.add(len(q)-1)
                f.keyframe_points.foreach_set('co',np.column_stack((np.arange(1,len(q)+1),q[:,f.array_index])).astype('f').ravel())
            _write(group,q)


def directing(t):
    # Distinct events in the listener's attention, not pulses on syllables.
    def path(*moves):
        return sum(a*.5*(1.+erf((t-at)/(1.41421356*w))) for at,w,a in moves)
    def pulse(at,w):
        return exp(-.5*((t-at)/w)**2)
    # A very brief orienting shift, a more sustained lean, and the weight
    # that remains after she has found the listener again.
    tilt=path((.92,.155,.65),(1.46,.32,2.81),(2.23,.24,-.87),
              (2.99,.31,-4.69),(3.79,.24,-.61),(4.26,.33,2.36),
              (4.97,.33,1.20),(5.89,.35,-1.10),(6.37,.345,-3.86),
              (7.36,.36,1.68))
    sway=.16*pulse(1.16,.245)-.19*pulse(3.19,.31)+.12*pulse(4.27,.42)-.12*pulse(6.31,.42)
    reach=.082*pulse(1.54,.41)-.08*pulse(2.87,.34)+.094*pulse(4.44,.48)-.12*pulse(6.68,.55)
    out={'Side bend':tilt/12.,'Neck sway':sway,'Neck reach':reach,
         'Chin dip':-.055*pulse(1.32,.3)+.070*pulse(3.6,.28)-.07*pulse(6.58,.48)}
    # Tonic loading ramps into the first turn. The response arrives at
    # opposite hips on different timings. A quieter co-contraction holds
    # her through the breath before the admission.
    hold=.13*pulse(1.12,.31)+.19*pulse(3.82,.49)+.11*pulse(5.46,.67)
    carry=.081*pulse(1.64,.48)-.062*pulse(3.56,.47)-.068*pulse(6.56,.63)
    turn=.077*pulse(.96,.36)-.056*pulse(2.99,.42)+.033*pulse(4.19,.41)-.049*pulse(7.22,.49)
    for j,suffix in SIDES:
        out['Shoulder'+suffix]=j*(-.058*pulse(1.55,.42)+.046*pulse(3.6,.64)+.071*pulse(6.72,.55))
        out['Flank'+suffix]=max(0.,.057+.31*hold+.51*j*carry)
        out['Multifidus'+suffix]=.061+.65*hold+.15*j*carry
        out['Erector'+suffix]=.053+.31*hold+.037*pulse(4.70,.56)+j*(.27*carry+.13*turn)
        out['Internal oblique'+suffix]=.043+.19*hold+j*(.40*turn+.09*carry)
        out['External oblique'+suffix]=.041+.14*hold+j*(-.46*turn+.10*carry)
    return out


def performance(s):
    p=s.objects[POSTURE]
    assert not (p.animation_data and p.animation_data.action)
    fps=s.render.fps/s.render.fps_base
    # Paired effort curves integrate a faster activation and slower release.
    # The offsets are deliberate. Never fire all the stabilisers on one frame.
    state={}
    for fr in range(1,s.frame_end+1):
        for k,v in directing((fr-1)/fps).items():
            if k in TENDONS:
                old=state.get(k,v)
                tau=(.049 if v>old else .123)+.015*k.endswith('.L')+.029*k.startswith('Flank')
                v=state[k]=old+(1.-exp(-1./(fps*tau)))*(v-old)
            p[k]=float(v)
            p.keyframe_insert(data_path='["'+k+'"]',frame=fr,group='Muscle effort' if k in TENDONS else 'Listening')
    p.animation_data.action.name='Nell · Where she holds her breath'
    curves=list(pose_tracks(p))
    _write(curves,_read(curves))
    p.update_tag()


def install(s,shot):
    import nell_trunk_skin
    b=s.objects[BODY]
    source=read_motion(b) if shot else None
    skeleton(s,b)
    weights=macros(s,b)
    nell_trunk_skin.install(s)
    if shot:
        movement(b,source,weights,s.render.fps/s.render.fps_base)
        performance(s)
    b.update_tag()
    s.frame_set(1)
    bpy.context.view_layer.update()
