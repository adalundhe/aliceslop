"""Build Nell's editable Bell Street idle in Blender 5.
blender -b Art/Nell-Figure.blend --python-exit-code 1 -P Art/nell_body_rig.py
Append -- --check to exercise the rig in memory without saving.
The posed capture is the bind pose. The original figure file is never saved.
"""
from pathlib import Path
from math import radians, sin, cos, tau
import sys
import bpy
import numpy as np
from mathutils import Euler, Vector

ART = Path(__file__).resolve().parent
if Path(bpy.data.filepath).name != 'Nell-Figure.blend':
    raise ValueError('Load Art/Nell-Figure.blend first')
scene = bpy.context.scene
scene.frame_set(1)
bpy.context.preferences.filepaths.save_version=0
source = [o for o in scene.objects if o.type == 'MESH' and ' · ' in o.name]
assert source and all(o.matrix_world.is_identity and not o.vertex_groups for o in source)
# Keep the first portrait light rig and lens throughout the performance.
scene.camera = bpy.data.objects['Nell-Figure']
scene.timeline_markers.clear()
for ob in scene.objects:
    if ob.type == 'LIGHT':
        ob.data.animation_data_clear()
    if ob.name == 'Slate sweep':
        ob.animation_data_clear()
# The studio is fixed. A small reflected window survives in both eyes
# as the face turns away from the larger warm key.
for lamp,power in [('Street lamp',64),('Softbox',21),('Sky',6.7),('Window',35),('Threshold',5.2)]:
    bpy.data.lights[lamp].energy=power
fan=bpy.data.objects['Fanlight']
fan.location=(.77,.76,1.684)
fan.rotation_euler=(Vector((.107,.01,1.525))-fan.location).to_track_quat('-Z','Y').to_euler()
fan.data.energy=2.3
fan.data.size=.103
fan.data.size_y=.141
cornea=bpy.data.materials['Cornea'].node_tree.nodes.get('Principled BSDF')
for input_name,value in [('Coat Weight',.55),('Coat Roughness',.06),('Roughness',.085),
                        ('Specular IOR Level',.47)]:
    cornea.inputs[input_name].default_value=value
scene.render.fps, scene.render.fps_base = 30, 1.
scene.frame_start, scene.frame_end = 1, 240
scene.render.filepath = '//../Previews/Rig/Idle-'
arm = bpy.data.armatures.new('Nell · Bell Street')
rig = bpy.data.objects.new('Nell · Performance', arm)
scene.collection.objects.link(rig)
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
rig.show_in_front = True
arm.display_type = 'STICK'
arm.show_names = False
rig['Notes'] = 'Bind is the original posed figure. Move foot targets for IK. Rotate upper limbs in FK. Use the Armoury collection to adjust the sword grip.'
rig['Cycle'] = 'Eight seconds at 30 fps. Frame 241 repeats frame 1.'
bpy.ops.object.mode_set(mode='EDIT')
groups = {}
def bone(name, start, end, parent=None, group='Spine', deform=True):
    b = arm.edit_bones.new(name)
    b.head, b.tail = Vector(start)/1000, Vector(end)/1000
    b.use_deform = deform
    if parent:
        b.parent = arm.edit_bones[parent]
        b.use_connect = (b.head-b.parent.tail).length < 1.e-6
    groups[name] = group

# Millimetres in the captured pose. Values recovered from rigid triangle
# centres in the cuffs, sleeves, gloves and both lower legs (check_nell_pose).
arms = {
 'L': [(-95.367,87.588,1361.354),(-183.367,153.545,1096.067),(45.773,153.021,1084.682),(101.293,84.648,1047.512)],
 'R': [(129.005,-131.608,1331.75),(122.435,-292.922,1094.251),(213.151,-339.565,888.752),(187.083,-352.226,797.652)]}
legs = {
 'L': [(-26.41,49.33,844.93),(50.02,85,487.55),(34.117,24.79,99),(139.73,129.94,42.87)],
 'R': [(72.11,-95.866,858.636),(72.3,-83.072,491.66),(-106.987,-246.528,181.844),(-36.49,-176.51,57.39)]}
bone('root',(0,0,0),(0,200,0),group='Ground',deform=False)
bone('pelvis',(23,-23,852),(18,-23,1006),'root')
bone('lumbar',(18,-23,1006),(12,-22,1160),'pelvis')
bone('ribs',(12,-22,1160),(16,-23,1345),'lumbar')
bone('neck',(16,-23,1345),(41,-15,1460),'ribs')
bone('head',(41,-15,1460),(67,-21,1620),'neck')
for side in ('L','R'):
    a,b,c,d = arms[side]
    bone('clavicle.'+side,(16,-23,1345),a,'ribs','Arms')
    bone('upper_arm.'+side,a,b,'clavicle.'+side,'Arms')
    bone('forearm.'+side,b,c,'upper_arm.'+side,'Arms')
    bone('hand.'+side,c,d,'forearm.'+side,'Arms')
    h,k,f,t = legs[side]
    bone('thigh.'+side,h,k,'pelvis','Legs')
    bone('shin.'+side,k,f,'thigh.'+side,'Legs')
    bone('boot.'+side,f,t,'shin.'+side,'Legs')
    bone('foot_target.'+side,f,t,'root','Ground',False)
bone('sword',arms['R'][-1],(758,-566,305),'hand.R','Armoury')
# The local skull basis distinguishes hair near the cheek from the nape.
skull = np.array([[.818111,-.553305,.156678],[.564329,.824861,-.033729],[-.110575,.116012,.987074]])
origin = np.array([-182.986,40.673,1.508])
def cranial(x,y,z):
    return origin+skull@np.array([x,y,z])
for lane,y in [('L',75),('C',0),('R',-75)]:
    bone('locks.'+lane,cranial(-91,y,1540),cranial(-159,y-12,1340),'head','Hair')
    bone('ends.'+lane,cranial(-159,y-12,1340),cranial(-226,y-51,1120),'locks.'+lane,'Hair')
    bone('fold.'+lane,(20-y,-22+y,1000),(4-2*y,-66+2*y,661),'pelvis','Dress')
    bone('hem.'+lane,(4-2*y,-66+2*y,661),(-20-2.8*y,-91+2.8*y,265),'fold.'+lane,'Dress')
    if y:
        bone('temple.'+lane,cranial(60,y,1585),cranial(68,y,1456),'head','Hair')
bpy.ops.object.mode_set(mode='OBJECT')
for group,palette in [('Ground','THEME04'),('Spine','THEME03'),('Legs','THEME06'),
                      ('Arms','THEME02'),('Armoury','THEME09'),('Hair','THEME05'),('Dress','THEME10')]:
    col = arm.collections.new(group)
    for name,g in groups.items():
        if g == group:
            col.assign(arm.bones[name])
            arm.bones[name].color.palette = palette
for side in ('L','R'):
    ik = rig.pose.bones['shin.'+side].constraints.new('IK')
    ik.target, ik.subtarget = rig,'foot_target.'+side
    ik.chain_count, ik.use_stretch, ik.iterations = 2,False,80
    seat = rig.pose.bones['boot.'+side].constraints.new('COPY_ROTATION')
    seat.target, seat.subtarget = rig,'foot_target.'+side
    seat.owner_space = seat.target_space = 'POSE'

def fade(x,a,b):
    t = np.clip((x-a)/(b-a),0,1)
    return t*t*(3-2*t)

def divide(u):
    # Partition of unity across the left, centre and right groups.
    l,r = fade(u,.0,1.),fade(-u,.0,1.)
    return [('L',l),('C',1-l-r),('R',r)]

def weights(ob,p):
    part,mat = ob.name.split(' · ')
    x,y,z = p.T
    whole = np.ones_like(z)
    if part == 'sword':
        return {'sword':whole}
    if part == 'body':
        lower,upper = fade(z,1045,1148),fade(z,1138,1285)
        return {'pelvis':1-lower,'lumbar':lower*(1-upper),'ribs':lower*upper}
    if part == 'head':
        u,v,h = ((p-origin)@skull).T
        if mat == 'Complexion':
            # Keep the jaw and all facial features in the skull frame.
            n = (1-fade(h,1410,1485))*(1-fade(u,6,48))
            return {'neck':n,'head':1-n}
        if mat != 'Chestnut': # .001 contains pinned scalp fibres
            return {'head':whole}
        front = fade(u,-6,33)
        tips = 1-fade(h,1230,1430)
        long = (1-front)*(1-fade(h,1360,1545))
        short = front*(1-fade(h,1462,1585))
        w = {'head':1-long-short,'temple.L':short*(v>=0),'temple.R':short*(v<0)}
        for side,q in divide((v+np.maximum(0,1470-h)*.10)/94):
            w['locks.'+side] = q*long*(1-tips)
            w['ends.'+side] = q*long*tips
        return w
    if part == 'skirt':
        fall,hem = 1-fade(z,745,1012),1-fade(z,445,738)
        w = {'pelvis':1-fall}
        for side,q in divide((-.56*(x-18)+.827*(y+23))/(145+.16*(1020-z))):
            w['fold.'+side] = q*fall*(1-hem)
            w['hem.'+side] = q*fall*hem
        return w
    side = part[-1]
    if part.startswith('arm'):
        a,b,c,d = np.array(arms[side])
        axis = (c-b)/np.linalg.norm(c-b)
        elbow = fade((p-b)@((c-a)/np.linalg.norm(c-a)),-47,49)
        wrist = fade((p-c)@axis,-15,24)
        shoulder = .6*(1-fade((p-a)@((b-a)/np.linalg.norm(b-a)),-40,58))
        if mat == 'Skin':
            return {'hand.'+side:whole}
        if mat == 'Patinated brass':
            # The buckler and reel are rigid on the forearm. Only the small
            # studs in the leather glove follow the wrist.
            glove = ((p-c)@axis>14)&(np.linalg.norm(p-c,axis=1)<84)
            return {'forearm.'+side:1.-glove,'hand.'+side:glove*1.}
        if mat == 'Kid leather':
            elbow = whole
        return {'clavicle.'+side:(1-elbow)*shoulder,'upper_arm.'+side:(1-elbow)*(1-shoulder),
                'forearm.'+side:elbow*(1-wrist),'hand.'+side:elbow*wrist}
    if part.startswith('leg'):
        h,k,f,t = np.array(legs[side])
        thigh = fade(z,k[2]-65,k[2]+65)
        boot = 1-fade((p-f)@((k-f)/np.linalg.norm(k-f)),3,118)
        return {'thigh.'+side:thigh,'shin.'+side:(1-thigh)*(1-boot),'boot.'+side:(1-thigh)*boot}
    raise ValueError(part)

# Bucket quantisation avoids a Python API call for every vertex. Assign
# residuals cumulatively so the sum is exactly one even in 4-way blends.
for ob in source:
    n = len(ob.data.vertices)
    coords = np.empty(3*n,dtype=np.float32)
    ob.data.vertices.foreach_get('co',coords)
    if ob.name=='head · Chestnut.001':
        # Older frozen figures predate the tucked temple in nell_groom.
        # Match the original eight endpoints only. New captures are fitted.
        pts=coords.reshape(-1,3)
        u,v,h=((pts*1000-origin)@skull).T
        for x,y,z in [(12.955,-65.688,1540.170),(16.669,-65.172,1547.220),
                      (13.054,-68.974,1546.675),(16.933,-68.250,1553.124),
                      (16.637,65.109,1546.545),(13.492,65.146,1537.246),
                      (16.737,68.276,1552.742),(13.272,68.672,1544.426)]:
            m=(u-x)**2+(v-y)**2+(h-z)**2<.04
            pts[m]-=np.sign(y)*(.005 if x<15 else .002)*skull[:,1]
        ob.data.vertices.foreach_set('co',coords)
        ob.data.update()
    total = np.zeros(n)
    last = np.zeros(n,dtype=np.int32)
    for name,w in weights(ob,coords.reshape((-1,3))*1000.).items():
        total += w
        value = np.rint(total*512).astype(np.int32)
        bins = value-last
        last = value
        take = np.flatnonzero(bins>0)
        if not len(take):
            continue
        group = ob.vertex_groups.new(name=name)
        ids = take[np.argsort(bins[take])]
        for indices in np.split(ids,1+np.flatnonzero(np.diff(bins[ids]))):
            group.add(indices.tolist(),int(bins[indices[0]])/512.,'REPLACE')
    assert np.all(last==512),ob.name
    mod = ob.modifiers.new('Nell · volume preservation','ARMATURE')
    mod.object = rig
    mod.use_deform_preserve_volume = True
    ob.parent = rig

# Offsets are described in the figure's facing frame and converted to each
# bone's bind orientation. Tweak any channel in the Graph Editor afterwards.
basis = Euler((0,0,radians(34.6))).to_quaternion()
local = {b.name:b.matrix_local.to_quaternion().inverted()@basis for b in arm.bones}
def key(name,roll,pitch,yaw,shift=None):
    pb = rig.pose.bones[name]
    q = local[name]
    rot = Euler(tuple(map(radians,(roll,pitch,yaw)))).to_quaternion()
    pb.rotation_mode = 'XYZ'
    pb.rotation_euler = (q@rot@q.inverted()).to_euler()
    pb.keyframe_insert('rotation_euler',frame=frame,group=name)
    if shift is not None:
        pb.location = q@(Vector(shift)*.001)
        pb.keyframe_insert('location',frame=frame,group=name)

def ramp(t,a,b):
    x=min(1,max(0,(t-a)/(b-a)))
    return x*x*x*(10+x*(6*x-15))

def beat(t,a,b,c,d):
    return ramp(t,a,b)-ramp(t,c,d)

def glance(t):
    t %= 8
    return (-beat(t,.66,1.62,2.27,3.74)+.13*beat(t,1.65,2.13,2.53,3.18)
            +.61*beat(t,4.23,5.08,5.52,6.88)-.16*beat(t,5.51,6.,6.22,7.17))

def load(t):
    t %= 8
    return beat(t,.86,2.71,3.47,5.76)+.21*beat(t,5.93,6.56,6.72,7.73)

def inhale(t):
    t %= 8
    return beat(t,.12,1.54,1.67,3.92)+.78*beat(t,4.,5.13,5.41,7.92)

def play(t):
    g,drift = glance(t),glance(t-.28)
    w,b = load(t),inhale(t)
    # The supporting leg accepts weight as her ribs begin to turn. Both
    # boots are locked in world space by the two-bone leg solvers.
    key('pelvis',-.68*w,.43*w,1.27*glance(t-.55),
        (3.5*w,18*w,-6.3*w-2.6*beat(t%8,.86,1.42,1.55,2.55)))
    key('lumbar',1.2*load(t-.13),-.53*b,1.8*glance(t-.39))
    key('ribs',-.72*load(t-.24)-.53*g,-.83*b+.68*drift,4.7*drift,
        (2.1*b,0,3.7*b))
    key('neck',.64*drift,.75*b,3.2*glance(t-.09))
    key('head',2.4*g-1.83*drift,2.5*glance(t-.17)+.38*b,9.7*g-2.1*drift)
    for side,s in [('L',1),('R',-1)]:
        lag = .12 if s==1 else .23
        lift = inhale(t-lag)
        hang = load(t-lag)
        follow = glance(t-lag)-glance(t-lag-.25)
        key('clavicle.'+side,s*(1.24*lift+.38*hang),-.28*lift,.81*follow)
        if s>0:
            # The shield arm floats across the bodice, following the ribs.
            key('upper_arm.L',-.46*lift+.8*hang,.91*lift,-1.1*follow)
            key('forearm.L',.46*hang,-1.72*inhale(t-.27),.58*load(t-.32))
            key('hand.L',.82*load(t-.51),.88*inhale(t-.41),-.65*drift)
        else:
            key('upper_arm.R',-1.16*hang+.55*lift,2.62*hang-.87*lift,-1.88*follow)
            key('forearm.R',.84*hang,-3.3*load(t-.44),1.7*follow)
            key('hand.R',-.9*inhale(t-.51),1.4*load(t-.63),-1.93*glance(t-.72))
    # A wave runs from the upper folds to the hem. The loose lengths of hair
    # recover after the head turns, while the roots follow the skull exactly.
    for lane,j in [('L',1),('C',0),('R',-1)]:
        phase = tau*(t-.14*j)/8
        sweep = sin(phase*3-.4)+.35*sin(phase*5+.6*j)
        tip = sin(phase*3-1.3)+.39*sin(phase*5+.52*j-.9)
        turn = glance(t-.14)-glance(t-.55)
        tail = glance(t-.3)-glance(t-.78)
        key('locks.'+lane,2.6*sweep+4.7*turn,1.42*tip,1.7*turn)
        key('ends.'+lane,3.25*tip+4.1*tail,1.72*tip,1.6*tip)
        if j:
            key('temple.'+lane,.76*sweep-2.72*turn,-1.85*tip,.7*tail)
        shift = load(t)-load(t-.51)
        key('fold.'+lane,.73*sweep-2.1*shift,.63*tip,.4*tail)
        key('hem.'+lane,1.27*tip-1.5*(load(t-.21)-load(t-.72)),
            .71*sin(phase*3-.94*j),.6*sweep)

# Two guard keys outside playback keep endpoint tangent handles continuous.
for frame in range(-5,248,6):
    play((frame-1)/30)
action = rig.animation_data.action
action.name = 'Nell · Listening on Bell Street'
for label,frame in [('Intake',1),('Glance',24),('Weight settles',79),('Release',107),
                    ('Second breath',121),('Listen',153),('Return',196)]:
    scene.timeline_markers.new(label,frame=frame)

def poses():
    graph = bpy.context.evaluated_depsgraph_get()
    return rig.evaluated_get(graph).pose.bones

def check():
    worst = 0.
    for f in (1,43,79,115,157,189,224,241):
        scene.frame_set(f)
        pose = poses()
        for s in ('L','R'):
            target,boot = pose['foot_target.'+s],pose['boot.'+s]
            worst = max(worst,(boot.head-target.head).length)
        sword = pose['sword']
        assert (sword.head-pose['hand.R'].tail).length<.00001
        if f==1:
            first = {b.name:b.matrix.copy() for b in pose}
        elif f==241:
            assert max((b.tail-first[b.name]@Vector((0,b.length,0))).length for b in pose)<1.e-5
    print('Maximum sampled ankle error %.3f mm'%(worst*1000))
    assert worst<.002
    print('Verified',len(source),'meshes,',len(arm.bones),'bones, loop closure and sword grip.')
    scene.frame_set(1)

check()
# Facial controls are evaluated in the posed bind frame before the body
# armature moves the skull. This avoids two successive head rotations.
def integrate_expression():
    sys.path.insert(0,str(ART))
    from nell_performance import face_controls, rest_landmarks, PAINTS
    paint_by_name={name:i for i,name in PAINTS.items()}
    objects,sections,points={},{},{}
    for ob in source:
        if not ob.name.startswith('head · '):continue
        mesh=ob.data
        paint=paint_by_name[mesh.materials[0].name.split('.')[0]]
        k=paint,len(mesh.vertices),len(mesh.loops)
        corners=np.empty(k[2],dtype='i')
        mesh.loops.foreach_get('vertex_index',corners)
        xyz=np.empty((k[1],3),dtype='f')
        mesh.vertices.foreach_get('co',xyz.ravel())
        points[k]=xyz
        objects[k]=ob
        sections[k]=(None,corners)
    skin,=[k for k in objects if k[0]==14]
    landmarks=rest_landmarks(sections)
    face_controls(scene.collection,None,objects,landmarks,skin,points,fitted=True)
    face=bpy.data.objects['Nell | Face controls']
    from nell_tissue import bind_correctives
    bind_correctives(objects,landmarks,face)
    for k in landmarks:
        ob=objects[k]
        ob.modifiers.move(len(ob.modifiers)-1,0)
        assert ob.modifiers[0].object==face and ob.modifiers[1].object==rig
        assert not ob.vertex_groups.get('Rest') and ob.data.uv_layers.get('Rest')
    # The helper bones remain in the input space. The animator keys the
    # sliders, so keep the overlay clear while the head travels.
    face.show_in_front=False
    face.display_type='WIRE'
    face.data.display_type='WIRE'
    bpy.data.texts['Nell | How to animate'].clear()
    bpy.data.texts['Nell | How to animate'].write(
        'Nell · Performance contains the body action, leg IK and secondary chains.\n'
        'Select Nell | Face controls in the Outliner. The 33 facial channels are in\n'
        'Object Properties > Custom Properties. They act before the body modifier.\n'
        'Mute the facial action and zero its channels to see the original bind.\n'
        'Frame 241 is the repeat of 1. The eye and jaw follow separate curves.\n'
        'For a closed mouth set Lip contact to 1 before varying Lip pressure.\n'
        'At 21-32 the lips meet as the jaw lowers. Release.L and .R move the corners.\n')
    def keys(prop,pairs):
        for frame,value in [(1,0.)]+pairs+[(241,0.)]:
            face[prop]=float(value)
            face.keyframe_insert(data_path='["'+prop+'"]',frame=frame,group=prop)
    keys('Look across',[(15,0),(19,-.79),(31,-.7),(39,-.31),(59,-.22),(63,.22),
        (78,.15),(108,0),(118,0),(123,.76),(137,.63),(150,.19),(180,.27),(189,-.32),(212,0)])
    keys('Look up',[(14,0),(21,.35),(36,.28),(54,0),(87,-.29),(105,-.42),(123,.12),(183,.18),(207,-.21)])
    keys('Near focus',[(19,0),(42,.11),(70,0),(119,.08),(164,0)])
    keys('Jaw open',[(19,.012),(35,.14),(49,.18),(63,.195),(86,.05),(104,0),(129,.12),(158,.13),(174,.14),(210,0)])
    keys('Lip contact',[(10,0),(21,1),(32,1),(43,0),(81,0),(94,1),(130,1),(146,0),(210,0)])
    keys('Lip roll',[(30,0),(37,.27),(46,.74),(61,.86),(75,.57),(91,0),(125,0),(143,.13),(157,.59),(166,.67),(185,.30),(204,0)])
    for s,lag in [('.L',0),('.R',2)]:
        keys('Release'+s,[(33,0),(43+lag,.35),(54+lag,.76),(62+lag,.83),(78,.28),(87,0),
                          (145,0),(160+lag,.56),(172+lag,.65),(189,.19),(201,0)])
    keys('Lip pressure',[(25,.07),(45,-.21),(70,-.14),(94,.70),(105,.93),(129,.15),(157,-.13),(191,0)])
    keys('Nostrils',[(18,.12),(43,.37),(69,.21),(105,0),(150,.47),(185,.25),(221,0)])
    # The first inhale catches on the lower lip. The second is a rounded
    # release. Reuse the speech shapes at low strength on the silent take.
    keys('Labiodental',[(10,0),(17,.17),(24,0),(77,0),(85,.19),(94,0)])
    keys('Round',[(26,.04),(40,.29),(59,.08),(85,0),(122,.08),(149,.39),(160,.34),(178,.08),(207,0)])
    keys('Vowel',[(33,0),(49,.11),(65,.17),(80,.04),(92,0),(144,0),(168,.08),(201,0)])
    keys('Sibilant',[(76,0),(82,.09),(90,0)])
    for suffix,sign in [('.L',1.),('.R',-1.)]:
        d=.12*sign
        offset=0 if sign==1 else 3
        keys('Spread'+suffix,[(32,.03),(51+offset,.17-.07*sign),(74,.09),(95+offset,.36-.1*sign),
                              (118,.27),(146,0),(184+offset,.085),(210,0)])
        keys('Lift'+suffix,[(35,0),(52+offset,.19+.11*sign),(76,.07),(90,0),(155,.07-.035*sign),(181,0)])
        for prop,start,closed,hold,end in [('Blink',-3.55,-.28,1.35,7.6),
                                           ('Lower lid',-2.5,-.16,1.48,7.1),
                                           ('Blink support',-2.6,.48,1.8,8.8)]:
            pairs=[]
            for t,strength in [(32,1),(142,1),(157,.58)]:
                pairs.extend([(t+start+d,0),(t+closed+d,strength),(t+hold+d,strength),
                              (t+3.65+d,.43*strength),(t+end+d,0)])
                if t==32:pairs.extend([(76,0),(99,.105),(116,.06),(130,0)])
            keys(prop+suffix,pairs)
        keys('Brow'+suffix,[(n-.32*sign,w) for n,w in [(15,0),(29,.43+.13*sign),(43,.54+.08*sign),(79,.19),
                             (100,-.16),(127,.04),(152,.28-.1*sign),(176,.14),(216,0)]])
        keys('Knit'+suffix,[(21,0),(38,-.09),(64,.46-.06*sign),(88,.84),(118,.07),(156,.29),(210,0)])
        keys('Cheek'+suffix,[(25,.03),(56,.03),(93,.64),(108,.58),(140,.16),(163,.09),(219,0)])
        keys('Corner'+suffix,[(25,0),(54,-.19),(68,-.35+.12*sign),(94,.1),(127,.03),(174,-.22),(204,0)])
    face.animation_data.action.name='Nell · Eyes first'
    scene.frame_set(1)
    bpy.context.view_layer.update()
    assert not [d for d in face.animation_data.drivers if not d.driver.is_valid]
    print('Facial drivers',len(face.animation_data.drivers),'bones',len(face.data.bones))
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    bpy.context.view_layer.objects.active=rig
integrate_expression()

for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space = area.spaces.active
            space.region_3d.view_perspective='CAMERA'
            space.overlay.show_relationship_lines = False
if '--check' not in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Rig.blend'),compress=True)
