"""Nell under the train shed after the coroner leaves.
Start Blender on Nell-Rig.blend. The voice is a replaceable guide performance.
"""
from pathlib import Path
import bpy,sys,csv
import numpy as np
from mathutils import Vector,Euler
from math import radians,exp
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_platform import stage,scene,cam
from nell_oral import fit_mouth
fps=24
scene.render.fps=fps
scene.frame_start=1
scene.frame_end=8*fps
scene.frame_set(1)
face=scene.objects['Nell | Face controls']
body=scene.objects['Nell · Performance']
for ob in (face,body):
    ob.animation_data.action.use_fake_user=True
    ob.animation_data.action=None
fit_mouth(face,scene)
scene.timeline_markers.clear()
for t,event in [(.62,'Catch'),(1.65,'Forgive'),(2.21,'M'),(2.47,'me'),(3.3,'She nearly stops'),
                 (4.05,'I'),(4.56,'knew'),(4.89,'he'),(5.04,'was'),(5.29,'B'),(5.6,'breathing'),
                 (5.76,'TH'),(6.42,'No answer')]:
    scene.timeline_markers.new(event,frame=1+round(fps*t))
def step(t,a,b):
    v=min(1.,max(0.,(t-a)/(b-a)))
    return v*v*v*(10+v*(-15+6*v))
def wave(t,a,b,c,d):
    return step(t,a,b)-step(t,c,d)
def pulse(t,c,a,b=None):
    return exp(-((t-c)/(a if b is None or t<c else b))**2)
def sat(x):return max(0.,min(1.,x))

# Retain timing and changes only. Never transfer neutral face geometry.
def track(name):
    with (ART/'Anatomy/Timing'/(name+'.csv')).open() as file:
        rows=list(csv.DictReader(file))
    cols={k:np.array([float(r[k]) for r in rows]) for k in rows[0]}
    weight=np.array([1,4,6,4,1])/16
    for k in cols:
        if k!='time':
            a=np.convolve(np.pad(cols[k],(2,2),mode='edge'),weight,mode='valid')
            cols[k]=a-a[0]
    return lambda k,t:float(np.interp(t,cols['time'],cols[k]))
sad,fear=track('sad'),track('fear')
def take(t,k):
    a=wave(t,.37,.78,2.33,3.45)
    b=wave(t,3.09,3.9,6.9,7.9)
    return a*fear(k,(t-.52)*.94)+b*sad(k,(t-3.63)*.96)

def look(t):
    return -4.8+23.4*wave(t,.71,1.55,2.35,3.61)+7.8*wave(t,3.54,4.76,5.55,7.62)
def bated(t):
    return .92*wave(t,.64,1.32,1.52,2.89)+.78*wave(t,2.85,3.92,4.02,6.44)+.36*step(t,6.92,8.15)
def load(t):return wave(t,.81,2.22,3.19,5.15)+.69*step(t,5.09,7.73)
def turn(t):return look(t)-look(t-.38)
def down(t):return 4.2-4.85*step(t,.7,1.47)+5.45*wave(t,2.12,3.52,3.6,4.61)+5.31*step(t,5.51,7.94)
basis=Euler((0,0,radians(34.6))).to_quaternion()
transforms={b.name:b.matrix_local.to_quaternion().inverted()@basis for b in body.data.bones}
def joint(name,x,y,z,shift=None):
    pb=body.pose.bones[name]
    q=transforms[name]
    r=Euler(tuple(map(radians,(x,y,z)))).to_quaternion()
    pb.rotation_mode='XYZ'
    pb.rotation_euler=(q@r@q.inverted()).to_euler()
    pb.keyframe_insert('rotation_euler',frame=f,group=name)
    if shift is not None:
        pb.location=q@(Vector(shift)*.001)
        pb.keyframe_insert('location',frame=f,group=name)
def pose(t):
    breath=bated(t)
    u=load(t)
    joint('pelvis',-.68*u,.35*u,.078*look(t-.46),(2.3*u,15.4*u,-4.7*u))
    joint('lumbar',.77*load(t-.08),-.43*breath,.098*look(t-.31))
    joint('ribs',-.57*u+.51*breath,-1.56*breath+.23*down(t-.31),.19*look(t-.22),
          (2.51*breath,0,5.24*breath-1.53*step(t,4.1,6.73)))
    joint('neck',.62*u,.26*down(t-.06),.18*look(t-.06))
    joint('head',-.63+1.27*wave(t,1.2,2.28,3.34,4.55)+take(t,'roll')*.85-2.55*step(t,5.41,7.11),
          .71*down(t)+take(t,'pitch')*.72+.87*pulse(t,4.27,.31),
          .58*look(t)+take(t,'yaw')*.76+.081*turn(t))
    for s,i in [('L',1),('R',-1)]:
        lag=.09 if i==1 else .23
        b=bated(t-lag)
        lead=turn(t-lag)
        joint('clavicle.'+s,i*(1.63*b+.42*u)+lead*.043,-.58*b,.085*lead)
        joint('upper_arm.'+s,-.81*b+i*.84*u,.9*b+.4*u,-.1*lead)
        joint('forearm.'+s,.68*u,-1.33*b,.55*load(t-.37))
        joint('hand.'+s,.81*load(t-.36),.7*b,-.093*turn(t-.32))
        joint('temple.'+s,-.21*turn(t-.07)+.1*turn(t-.41),.6*b-.21*down(t-.11),-.076*lead)
    for s,i in [('L',1),('C',0),('R',-1)]:
        tail=t-.09*i
        joint('locks.'+s,.205*turn(tail-.06)-.15*turn(tail-.5),.41*breath,.13*turn(tail-.07))
        joint('ends.'+s,.31*turn(tail-.21)-.17*turn(tail-.63),.69*u,.21*turn(tail-.31))
        joint('fold.'+s,.34*u,.46*breath,.093*turn(tail-.39))
        joint('hem.'+s,-.51*u,.3*breath,.118*turn(tail-.55))
def setc(name,val):
    assert name in face,name
    face[name]=float(val)
    face.keyframe_insert(data_path='["'+name+'"]',frame=f,group=name)
def expression(t):
    # One continuous posture through each phrase. Partial shapes overlap.
    a,b=t-1.65,t-4.05
    def A(*args):return pulse(a,*args)
    def B(*args):return pulse(b,*args)
    listen=wave(t,.62,1.27,1.72,3.33)
    stop=wave(t,2.37,3.2,3.53,4.65)
    w=step(t,4.25,6.15)
    end=step(t,6.1,7.87)
    catch=wave(t,.44,.63,1.22,1.64)
    m=wave(a,.381,.514,.638,.756)
    lab=wave(b,1.097,1.202,1.317,1.435)
    contact=sat(catch+.86*wave(t,2.69,3.12,3.49,3.99)+m+lab+.97*step(t,6.12,6.64))
    j=wave(a,-.27,.28,.68,1.38)
    k=wave(b,-.3,.09,1.75,2.44)
    jaw=.041+.045*listen+.138*j+.101*A(.327,.19)-.093*A(.576,.145)+.042*A(.80,.19)
    jaw+=.161*k+.178*B(.118,.191)+.065*B(1.04,.214)-.119*B(1.252,.179)+.083*B(1.55,.214)
    setc('Jaw open',sat(jaw+.262*take(t,'jawOpen')-.024*stop-.02*end))
    setc('Lip contact',contact)
    setc('Bilabial support',m+lab)
    setc('Lip pressure',.17*catch+.34*m+.38*lab-.134*j-.095*k+.46*stop+.31*end)
    setc('Labiodental',.61*A(.035,.142,.082)+.54*A(.455,.092))
    setc('Round',.088*listen+.23*A(.134,.161)+.11*stop+.52*B(.55,.24,.21)+.39*B(.971,.112)+.27*B(1.35,.136)+.06*w)
    setc('Lip roll',.125*listen+.16*A(.21,.18)+.09*A(.89,.21)+.26*B(.13,.21)+.18*B(.58,.204)+.2*B(1.046,.15)+.14*B(1.51,.25)+.09*end)
    setc('Vowel',.28*A(.18,.11)+.29*A(.337,.13)+.14*A(.81,.19)+.51*B(.12,.118,.161)+.114*B(.548,.149)
                +.228*B(.832,.132)+.235*B(1.066,.098)+.199*B(1.52,.155)+.16*B(1.84,.159))
    setc('Sibilant',.39*B(1.14,.076)+.26*B(1.70,.068))
    setc('Tongue tip',.42*B(.277,.109)+.93*B(1.693,.081,.068)+.19*B(1.897,.18))
    setc('Nostrils',.045+.34*bated(t-.07)+.19*stop)
    setc('Look across',-.39+.94*step(t,.652,.76)-.56*step(t,1.1,1.6)+.13*step(t,2.03,2.14)
                -.38*step(t,2.78,2.92)+.145*step(t,3.5,3.63)+.26*step(t,4.26,4.36)-.15*step(t,5.64,5.77)-.32*step(t,6.43,6.54))
    setc('Look up',-.32+.52*step(t,.65,.78)-.17*step(t,1.3,1.87)-.41*step(t,2.83,3.11)+.54*step(t,3.811,3.94)-.22*step(t,5.63,5.77)-.33*step(t,6.44,6.64))
    setc('Near focus',.025+.09*listen+.05*k)
    for s,i,src in [('.L',1,'Left'),('.R',-1,'Right')]:
        dt=t-.016*i
        cheek=take(dt,'mouthSmile'+src)
        def blink(offset):
            u=dt-offset
            return sat(wave(u,.74,.854,.948,1.157)+wave(u,2.79,2.933,3.042,3.332)
                      +.29*wave(u,3.342,3.44,3.47,3.71)+wave(u,5.85,5.986,6.09,6.35)+.096*w)
        setc('Blink'+s,blink(0))
        setc('Lower lid'+s,blink(.024))
        setc('Blink support'+s,blink(.053))
        inner=take(dt,'browInnerUp')
        worried=wave(dt,1.33,1.77,2.29,3.23)+.74*wave(dt,3.55,4.05,4.26,5.52)
        setc('Brow'+s,.018+(.44-.13*i)*wave(dt,.62,.895,1.035,1.63)+.188*worried-.11*stop
                    +.11*w+.54*inner+.09*i*k)
        setc('Knit'+s,.097+.254*worried+.173*stop+.29*w+.62*take(dt,'browDown'+src)+.032*i)
        setc('Cheek'+s,sat(.047+.124*stop+.244*w+.18*cheek+.152*wave(dt,.67,.99,1.32,1.87)))
        setc('Corner'+s,-.116+.091*i-.18*stop-.152*w+.037*j+.124*cheek)
        setc('Release'+s,.125*j+.181*k+.096*stop+.054*i*listen+.057*listen)
        setc('Spread'+s,sat(.107*listen+.145*stop+.12*end+.096*A(.31,.107)
                    +(.46+.077*i)*A(.815+.018*i,.184,.33)+.22*B(.205,.139)
                    +.356*B(.829,.128)+.136*B(1.111,.09)+(.405-.074*i)*B(1.55,.148)
                    +.18*B(1.94,.24)+.16*cheek))
        setc('Lift'+s,sat(.34*A(.06,.154)+.204*A(.451,.113)+(.134+.065*i)*A(.79,.23)
                    +.16*B(.14,.222)+.121*B(.86,.139)+.156*B(1.5,.24)+.21*take(dt,'mouthUpperUp'+src)))
for f in range(1,scene.frame_end+1):
    t=(f-1)/fps
    pose(t)
    expression(t)
face.animation_data.action.name='Nell · The unsaid part'
body.animation_data.action.name='Nell · Last train'
stage()
scene.render.use_sequencer=False
scene.sync_mode='AUDIO_SYNC'
audio=scene.sequence_editor_create().strips.new_sound('Inquest · temporary mix',str(ART/'Foley/Nell-Inquest.wav'),1,1)
audio.sound.pack()
bpy.ops.object.select_all(action='DESELECT')
face.select_set(True)
bpy.context.view_layer.objects.active=face
scene.cycles.samples=5
scene.render.resolution_x=832
scene.render.resolution_y=520
scene.frame_set(1)
dest=ART.parent/'AliceSlop/Saved/NellInquest'
dest.mkdir(exist_ok=True,parents=True)
scene.render.filepath='//../AliceSlop/Saved/NellInquest/take'
if '--draft' in sys.argv:
    frames=[1,31,49,58,77,103,132,146,179]
    scene.render.resolution_percentage=65
    scene.cycles.samples=4
else:
    frames=range(1,scene.frame_end+1)
    if '--contact-only' in sys.argv:
        # Refresh the two contact windows in an otherwise complete take.
        frames=[f for f in frames if 2.<(f-1)/fps<2.45 or 5.13<(f-1)/fps<5.52]
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Inquest.blend'),compress=True)
for n in frames:
    scene.frame_set(n)
    scene.render.filepath=str(dest/f'take{n:04d}.png')
    bpy.ops.render.render(write_still=True)
