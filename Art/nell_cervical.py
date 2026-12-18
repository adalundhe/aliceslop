"""Distribute support from sternum to skull. Preserve facial attachments."""
from math import radians, erf, exp
import bpy
import numpy as np
from mathutils import Vector, Euler, Matrix
from nell_admission_fit import coordinates, ramp
BASIS = Matrix.Rotation(radians(34.6), 3, 'Z').to_quaternion()
SEGMENTS = ['neck'] + ['cervical.%02d'%i for i in range(6,0,-1)] + ['skull cradle']
TURN = np.array([.05,.065,.075,.08,.09,.115,.435,.09])
TILT = np.array([.09,.12,.12,.12,.11,.10,.12,.22])
NOD = np.array([.04,.055,.08,.08,.085,.09,.13,.44])
REACH = np.array([.25,.33,.26,.16,-.06,-.14,-.29,-.51])
CONTROLS = {
    'Neck reach':'Glide forward through a low bend and high counterbend.',
    'Neck sway':'Carry the head sideways and recover the horizon at the skull.',
    'Chin dip':'Small nod at the skull without turning the shoulders.',
    'Upper turn':'Turn below the ear while the lower neck holds.',
    'Neck turn':'Start a turn down at the base of the neck.',
}


def rig(s,b,shot):
    if shot:
        a=b.animation_data.action
        fc=a.layers[0].strips[0].channelbag(b.animation_data.action_slot).fcurves
        for c in list(fc):
            if c.data_path.startswith(('pose.bones["head"].','pose.bones["neck"].')):
                fc.remove(c)
    for name in ['head','neck']:
        bone=b.pose.bones[name]
        constraint=bone.constraints['Posture · rotation']
        empty=constraint.target
        bone.constraints.remove(constraint)
        bpy.data.objects.remove(empty,do_unlink=True)
        bone.matrix_basis=Matrix.Identity(4)
    pivot=s.objects['Nell | Face controls'].matrix_world @ Vector((.002,0.,0.))
    view=bpy.context.view_layer
    view.objects.active=b
    b.hide_set(False)
    b.select_set(True)
    before=b.data.bones['head'].matrix_local.copy()
    bpy.ops.object.mode_set(mode='EDIT')
    eb=b.data.edit_bones
    head=eb['head']
    keep=(head.head.copy(),head.tail.copy(),head.roll)
    head.use_connect=False
    head.parent=None
    parent=eb['ribs']
    parent.use_connect=False
    root=parent.tail.copy()
    for i,name in enumerate(SEGMENTS):
        seg=eb.new(name) if i else eb[name]
        seg.head=parent.tail
        if i<7:
            t=[.19,.35,.50,.64,.77,.89,1.][i]
            seg.tail=root.lerp(pivot,t)+BASIS@Vector((.007*4*t*(1-t),0,0))
        else:
            seg.tail=pivot+Vector((0.,0.,.038))
        seg.parent=parent
        seg.use_connect=True
        seg.align_roll(BASIS@Vector((1,0,0)))
        seg.head_radius=seg.tail_radius=.006
        parent=seg
    head.parent=parent
    head.head,head.tail,head.roll=keep
    bpy.ops.object.mode_set(mode='OBJECT')
    assert np.max(abs(np.array(b.data.bones['head'].matrix_local)-np.array(before)))<1.e-5
    for n in SEGMENTS+['head']:
        b.pose.bones[n].matrix_basis=Matrix.Identity(4)
        b.pose.bones[n].rotation_mode='QUATERNION'
    b.select_set(False)
    view.objects.active=s.objects['Nell · Posture']


def layer(s,b):
    posture=s.objects['Nell · Posture']
    coll=bpy.data.collections['Nell · Mechanical response']
    for key,desc in CONTROLS.items():
        posture[key]=0.
        posture.id_properties_ui(key).update(min=-1.,max=1.,description=desc)
    for i,name in enumerate(SEGMENTS):
        t,r,p,w=TURN[i],TILT[i],NOD[i],REACH[i]
        actions={'Face turn':(0,0,27.9*t),'Nod':(0,15.3*p,0),'Head roll':(14*r,0,0),
                 'Incline':(0,-7*p,0),'Recovery':(.74*r,1.21*p,0),'Brace':(0,-.90*r,0),
                 'Inhale':(0,.59*r,0),'Neck reach':(0,8*w,0),'Neck sway':(-7*w,0,0),
                 'Chin dip':(0,8.*(i==7),0),'Upper turn':(0,0,11.*(i==6)),
                 'Neck turn':(0,0,12.*max(w,0.))}
        bone=b.pose.bones[name]
        local=bone.bone.matrix_local.to_quaternion().inverted()@BASIS
        empty=bpy.data.objects.new('Load · '+name,None)
        coll.objects.link(empty)
        empty.hide_render=empty.hide_select=True
        empty.hide_set(True)
        empty.empty_display_size=.003
        for axis in range(3):
            d=empty.driver_add('rotation_euler',axis).driver
            d.type='SCRIPTED'
            terms=[]
            for k,vec in actions.items():
                angle=radians((local@Vector(vec))[axis])
                if abs(angle)<1.e-7:continue
                v=d.variables.new()
                v.type='SINGLE_PROP'
                v.name='u%d'%len(terms)
                v.targets[0].id=posture
                v.targets[0].data_path='["'+k+'"]'
                terms.append('%.8f*%s'%(angle,v.name))
            d.expression='+'.join(terms) or '0'
        c=bone.constraints.new('COPY_ROTATION')
        c.name='Posture · rotation'
        c.target=empty
        c.target_space='WORLD'
        c.owner_space='LOCAL'
        c.mix_mode='BEFORE'
    posture.update_tag()
    bpy.context.view_layer.update()


def assign(ob,ids,names,weights):
    # Round the cumulative mass once so the weights sum to exactly one.
    edges=np.rint(512.*np.cumsum(weights,axis=1)).astype('i')
    quant=np.diff(edges,axis=1,prepend=0)
    for name,w in zip(names,quant.T):
        group=ob.vertex_groups.get(name)
        if group:group.remove(ids.tolist())
        else:group=ob.vertex_groups.new(name=name)
        for v in np.unique(w):
            if v>0:group.add(ids[w==v].tolist(),float(v)/512.,'REPLACE')


def skin(s):
    ob=s.objects['head · Complexion']
    p,d,_=coordinates(ob,s.objects['Nell | Face controls'])
    x,y,z=d.T
    # Keep the mandible, lip seam and ear attachments off the flexible throat.
    neck=(1-ramp(1480,1542,z))*(1-ramp(4,44,x)*ramp(1468,1499,z))
    ids=np.flatnonzero((neck>0)|(p[:,2]<1.482))
    h=p[ids,2]*1.e3
    knots=np.array([1365,1390,1413,1436,1456,1473,1492])
    w=np.exp(-((h[:,None]-knots)/24.)**2)
    w*=neck[ids,None]/w.sum(1,keepdims=True)
    assign(ob,ids,SEGMENTS[:-1]+['head'],np.column_stack((w,1-neck[ids])))
    for mat in ('Jacquard','Cotton lawn','Wine silk','Patinated brass'):
        ob=s.objects['body · '+mat]
        group=ob.vertex_groups['ribs'].index
        ids=np.array([v.index for v in ob.data.vertices if v.co.z>1.38 and
                      any(g.group==group and g.weight>.9999 for g in v.groups)],dtype=int)
        if not len(ids):continue
        p=np.empty((len(ob.data.vertices),3),dtype='f')
        ob.data.vertices.foreach_get('co',p.ravel())
        x,y,z=(p[ids]*1000).T
        f=.43*ramp(1380,1460,z)*(1-ramp(74,112,np.hypot(x-36,y+16)))
        assign(ob,ids,['ribs']+SEGMENTS[:3],np.column_stack((1-f,.54*f,.32*f,.14*f)))


def gesture(t):
    # Overlapping velocity profiles let each shift of attention finish on
    # its own time without locking to accents in the speech.
    def path(start,*changes):
        return start+sum(amount*.5*(1.+erf((t-at)/(1.41421356*width))) for at,width,amount in changes)
    yaw=path(-4.15,(.41,.23,.36),(1.044,.163,16.42),(1.42,.15,-.65),
             (1.91,.32,2.28),(2.62,.29,-.45),(3.16,.234,-7.89),
             (3.68,.21,.64),(4.32,.242,4.49),(4.88,.27,.4),
             (5.44,.31,2.34),(6.31,.32,-.35),(7.39,.399,-5.46))
    pitch=path(2.43,(.54,.26,.39),(1.123,.201,-9.09),(1.85,.31,3.29),
               (2.45,.22,-.60),(3.18,.254,5.66),(3.76,.235,-4.56),
               (4.48,.22,.73),(5.118,.297,-2.41),(5.93,.31,1.37),
               (6.62,.28,.93),(7.30,.344,4.98))
    roll=path(-5.28,(.88,.25,-.28),(1.65,.41,1.96),(2.97,.363,-3.91),
              (3.78,.29,-.23),(4.56,.39,1.92),(5.71,.4,-.95),
              (6.61,.43,-1.02),(7.69,.4,.61))
    return np.array([roll,pitch,yaw])


def perform(s,b):
    fps=s.render.fps/s.render.fps_base
    bones=b.pose.bones
    for frame in range(s.frame_start,s.frame_end+1):
        t=(frame-1)/fps
        s.frame_set(frame)
        ribs=bones['ribs']
        parent=ribs.matrix.to_quaternion()@ribs.bone.matrix_local.to_quaternion().inverted()
        torso=np.degrees((BASIS.inverted()@parent@BASIS).to_euler())
        def pulse(at,width):return exp(-.5*((t-at)/width)**2)
        forward=(.35+1.22*pulse(1.36,.39)-.77*pulse(2.37,.4)+1.57*pulse(3.46,.5)
                 +.62*pulse(4.89,.59)-.83*pulse(6.29,.51)+.52*pulse(7.69,.48))
        side=-.43*pulse(1.48,.42)+.62*pulse(3.68,.7)-.49*pulse(5.6,.65)
        target=BASIS@Euler(np.radians(gesture(t))).to_quaternion()@BASIS.inverted()
        for i,name in enumerate(SEGMENTS):
            bone=bones[name]
            rest=bone.bone.matrix_local.to_quaternion()
            if i==7:
                q=rest.inverted()@parent.inverted()@target@rest
            else:
                lag=(.154,.129,.108,.091,.074,.047,-.053)[i]
                angles=(gesture(t-lag)-torso)*[TILT[i],NOD[i],TURN[i]]
                angles+=REACH[i]*np.array([side,forward,0.])
                delta=Euler(np.radians(angles)).to_quaternion()
                local=rest.inverted()@BASIS
                q=local@delta@local.inverted()
                parent=parent@rest@q@rest.inverted()
            bone.rotation_quaternion=q
            bone.keyframe_insert('rotation_quaternion',frame=frame,group=name)
    s.frame_set(1)


def install(s,shot):
    b=s.objects['Nell · Performance']
    rig(s,b,shot)
    layer(s,b)
    skin(s)
    if shot:
        import nell_support
        nell_support.perform(s,b)
        perform(s,b)
        action=b.animation_data
        bag=action.action.layers[0].strips[0].channelbag(action.action_slot)
        for name in SEGMENTS:
            path=b.pose.bones[name].path_from_id('rotation_quaternion')
            tracks=[c for c in bag.fcurves if c.data_path==path]
            nell_support._write(tracks,nell_support._read(tracks))
