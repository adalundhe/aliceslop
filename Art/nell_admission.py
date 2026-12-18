"""Build the station performance from Nell-Live.blend. All authored time in seconds."""
import bpy,sys,csv
from pathlib import Path
from math import exp,sin,cos,tau,radians
from mathutils import Vector,Euler,Matrix
import numpy as np

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_controls import settle_motion
s=bpy.context.scene
assert Path(bpy.data.filepath).name=='Nell-Live.blend'
body=s.objects['Nell · Performance']
face=s.objects['Nell | Face controls']
aim=s.objects['Nell · Gaze target']
cam=s.camera
s.render.fps=24;s.frame_start=1;s.frame_end=192
def step(t,a,b):
    v=max(0.,min(1.,(t-a)/(b-a)))
    return v*v*(3-2*v)
def w(t,a,b,c,d):return step(t,a,b)-step(t,c,d)
def bell(t,c,s,r=None):return exp(-((t-c)/(s if t<c or r is None else r))**2)
def sat(a):return min(1.,max(0.,a))
def source(path):
    with (ART/'Anatomy/Timing'/path).open() as f:rows=list(csv.DictReader(f))
    values={k:np.array([float(row[k]) for row in rows]) for k in rows[0]}
    for k,a in values.items():
        if k!='time':
            a=np.convolve(np.pad(a,(2,2),mode='edge'),np.array([1,4,6,4,1])/16,mode='valid')
            values[k]=a-a[0]
    return lambda t,k:float(np.interp(t,values['time'],values[k]))
fear=source('fear.csv');sad=source('sad.csv')
def take(t,k):
    return w(t,.44,.85,2.42,3.47)*fear((t-.64)*.97,k)+w(t,3.30,3.99,6.87,7.97)*sad((t-3.70)*.98,k)
def key(ob,k,a):
    assert k in ob,k
    ob[k]=float(a)
    ob.keyframe_insert(data_path='["'+k+'"]',frame=frame,group=k)
def qkey(k,a):key(face,k,a)
def physical(t):
    # Torque targets for the supporting hip, rib cage, lower neck and head.
    # Inhale, catch and resist, then yield to the weight of her arms.
    breathe=.28-.19*step(t,-.27,.58)+.69*w(t,.77,1.38,1.52,2.72)+.82*w(t,3.37,3.94,4.05,6.63)+.34*step(t,7.03,8.27)
    brace=.14+.36*w(t,.66,1.13,1.73,2.86)+.54*w(t,2.59,3.28,3.46,4.87)+.29*w(t,4.32,4.73,5.51,6.75)
    shift=.24+.71*w(t,.70,1.76,2.55,4.66)+.47*step(t,5.38,6.83)
    turn=-3.9+15.7*step(t,.722,1.157)+2.03*step(t,1.24,1.93)-8.3*step(t,2.68,3.40)+4.9*step(t,3.82,4.44)+2.3*step(t,4.70,5.05)-4.9*step(t,6.71,7.82)
    pitch=2.66-7.64*step(t,.79,1.2)+1.47*bell(t,1.91,.23)+5.97*step(t,2.68,3.44)-3.59*step(t,3.6,4.)+1.19*bell(t,4.39,.12,.37)-1.64*w(t,4.75,5.06,5.48,6.1)+4.74*step(t,6.31,7.7)
    roll=-5.35+2.34*w(t,.90,1.78,2.51,3.45)-2.2*w(t,2.74,3.33,3.81,4.95)-1.97*step(t,5.13,7.29)
    return np.array([shift,brace,breathe,turn,turn,turn,turn,
        pitch+.51*take(t,'pitch'),roll+.51*take(t,'roll'),.54*take(t,'yaw'),breathe,breathe,shift,brace])
# Unit inertias. Normalised joint stiffness and damping. Faster cervical response,
# slower thorax, asymmetric movement of the weighted arms. Integrate at 240 Hz.
rates=tau*np.array([1.07,1.91,1.98,4.37,2.49,1.62,1.1,3.57,2.03,3.6,1.22,.96,.89,1.37])
damp=np.array([.91,.78,.82,.76,.89,.88,.93,.79,.78,.71,.83,.85,.9,.83])
def integrate():
    q=physical(-1.);v=q*0.
    dt=1/240
    for n in range(-240,s.frame_end*10):
        goal=physical(n*dt)
        torque=rates**2*(goal-q)-2*damp*rates*v
        v+=dt*torque;q+=dt*v
        if n>=0 and not n%10:yield q.copy(),v.copy()
base=Euler((0,0,radians(34.6))).to_quaternion()
def pose(name,roll,pitch,yaw,loc=(0,0,0)):
    pb=body.pose.bones[name]
    r=pb.bone.matrix_local.to_quaternion()
    a=r.inverted()@base
    change=Euler(tuple(map(radians,(roll,pitch,yaw)))).to_quaternion()
    pb.rotation_mode='QUATERNION'
    pb.rotation_quaternion=a@change@a.inverted()
    pb.keyframe_insert('rotation_quaternion',frame=frame,group=name)
    movement=Vector(loc)*.001
    if name=='head':
        # Pitch around the atlanto-occipital joint, above the old neck pivot.
        lever=base.inverted()@(face.matrix_world@Vector((.002,0,0))-pb.bone.head_local)
        movement+=lever-change@lever
    pb.location=a@movement
    pb.keyframe_insert('location',frame=frame,group=name)
def whole(t,q,v):
    u,b,r,h,n,c,p,y,z,dr,liftL,liftR,slow,weight=q
    bend=1.18*bell(t,3.19,.36,.66)+.75*step(t,5.93,7.27)
    pose('pelvis',-.91*u,.17*u,.068*p,(3.38*u,17.85*u,-5.5*u-1.83*b))
    pose('lumbar',1.33*slow,-.78*r+.47*bend,.088*p)
    pose('ribs',-.93*slow+.63*b,-1.13*r+.73*bend,.19*c,(2.3*r,-3.1*b,3.9*r+.85*b-2.64*bend))
    pose('neck',.21*z,.32*y,.276*n)
    pose('head',.79*z+.29*slow,.68*y+1.24*r-.22*bend,.72*h-.19*n-.107*c+.48*dr)
    for side,j,air in [('L',1,liftL),('R',-1,liftR)]:
        load=sat((.36+.17*j)+(.61 if j==1 else -.26)*u+.13*b)
        lag=v[5]*.025
        pose('clavicle.'+side,j*(2.49*air+.79*b-.56*bend),-.51*air,.51*lag+.52*b)
        pose('upper_arm.'+side,-1.12*air+.93*j*weight,.67*air+.36*slow,-.68*lag)
        pose('forearm.'+side,.63*weight,-1.39*air,.65*slow)
        pose('hand.'+side,.59*slow,.82*air,-.41*lag)
        for k,value in [('Thigh load',load),('Calf load',.5*load+.13*abs(v[0])),
            ('Upper arm',.13+.39*weight+.16*j*air),('Forearm',.19+.33*b+.21*weight),('Scapula',.38*air+.44*b+.13*j*slow)]:
            key(body,k+'.'+side,sat(value))
    qkey('Rib expansion',r)
    return b,r

def fixation(t):
    # Follow a point outside the frame until the latch. Find one eye, search
    # the other, break contact toward her hands, look back for a response.
    p=Vector((1.42,.69,1.19))
    for a,b,q in [(.692,.793,(1.102,1.397,1.542)),(1.352,1.407,(1.13,1.37,1.55)),
                  (2.321,2.392,(1.091,1.417,1.543)),(2.702,2.810,(1.19,1.02,1.247)),
                  (3.116,3.20,(1.13,.78,1.063)),(3.84,3.922,(1.164,1.34,1.474)),
                  (4.372,4.452,(1.106,1.412,1.541)),(5.068,5.127,(1.13,1.38,1.546)),
                  (6.219,6.287,(1.085,1.414,1.538)),(6.788,6.879,(1.33,1.142,1.295)),(7.447,7.503,(1.328,1.16,1.27))]:
        p=p.lerp(Vector(q),step(t,a,b))
    # Listener stands just left of the optical axis.
    p.x+=.166*step(p.z,1.30,1.47)
    p.y-=.086*step(p.z,1.30,1.47)
    aim.location=p
    aim.keyframe_insert('location',frame=frame)

def act(t,brace,air):
    def P(*v):return bell(t,*v)
    def W(*v):return w(t,*v)
    # Narrow contact intervals over continuous jaw arcs. No reset at word boundaries.
    m=W(2.114,2.157,2.224,2.306)
    b=W(5.194,5.248,5.338,5.405)
    catch=W(.694,.844,1.137,1.453)
    swallow=W(2.73,2.977,3.319,3.696)
    last=W(6.47,6.93,7.48,8.39)
    contact=sat(.94*catch+swallow+m+b+.92*last)
    release=1-contact
    tension=brace+.31*swallow+.12*last
    chin=P(3.195,.17,.32)+.54*P(6.706,.49,.66)
    smile=W(1.047,1.55,1.83,2.55)
    ache=W(2.227,2.69,3.35,3.84)+W(4.17,4.91,5.68,7.65)
    confess=W(3.56,4.17,5.82,6.52)
    jaw=.047+.045*air+.119*W(1.42,1.745,2.434,2.71)+.16*confess
    jaw+=.115*P(1.788,.064,.058)+.217*P(1.975,.091,.124)-.112*P(2.19,.074)+.121*P(2.342,.078,.158)
    jaw+=.268*P(4.058,.129,.168)-.098*P(4.316,.109)+.078*P(4.567,.11)+.054*P(4.87,.098)
    jaw+=.168*P(5.084,.049,.063)-.13*P(5.302,.068)+.128*P(5.575,.145,.107)-.071*P(5.74,.062)+.066*P(5.873,.096)
    jaw+=.18*take(t,'jawOpen')+.031*P(7.83,.29)
    qkey('Jaw open',sat(jaw-.042*swallow-.03*last))
    qkey('Jaw tension',.44*tension+.27*catch)
    qkey('Throat',.88*P(3.17,.121,.208)+.18*air+.14*P(5.27,.24))
    qkey('Chin pad',.39*chin+.17*ache+.25*m+.25*b)
    qkey('Lip contact',contact);qkey('Bilabial support',sat(m+b+swallow))
    qkey('Lip pressure',.11*catch+.25*m+.38*b+.49*swallow+.24*last-.12*confess)
    qkey('Jaw slide',.14-.27*smile+.22*swallow-.28*confess+.146*P(4.52,.21))
    qkey('Lip bias',.24*smile-.25*swallow-.29*ache+.12*P(4.23,.31))
    qkey('Upper tuck',.26*chin+.18*catch+.17*last)
    qkey('Lower tuck',.31*swallow+.23*catch+.17*P(1.58,.16)+.1*last)
    qkey('Labiodental',.83*P(1.656,.116,.073)+.75*P(2.088,.051,.054))
    rounding=.26*P(1.76,.073)+.72*P(4.57,.14,.144)+.61*P(4.986,.064)+.39*P(5.423,.088)
    qkey('Round',rounding+.08*air)
    qkey('Lip funnel',.36*rounding*release)
    qkey('Lip roll',.15*air+.264*P(1.983,.17)+.207*P(2.41,.13)+.29*P(4.09,.158)+.18*confess+.21*P(5.61,.17))
    qkey('Vowel',.238*P(1.77,.074)+.421*P(1.971,.097)+.217*P(2.34,.087)+.633*P(4.055,.098,.126)+.205*P(4.577,.127)
         +.24*P(4.885,.087)+.331*P(5.076,.067)+.248*P(5.584,.118)+.229*P(5.856,.081))
    qkey('Sibilant',.55*P(5.174,.069)+.16*P(5.746,.066))
    qkey('Tongue tip',.48*P(4.348,.083)+.99*P(5.741,.052)+.19*P(5.968,.09))
    qkey('Nostrils',.12+.26*air+.36*P(3.634,.19,.35)+.21*P(6.369,.32))
    for side,i,src in [('.L',1,'Left'),('.R',-1,'Right')]:
        # The brows fight the effort to keep the mouth composed.
        u=t-.033*i
        gather=w(u,.74,1.095,1.28,1.92)
        apology=w(u,1.35,1.93,2.28,2.83)
        resist=w(u,2.393,2.98,3.49,4.02)
        concern=w(u,3.66,4.366,4.61,5.38)+.77*w(u,5.38,5.97,6.62,7.648)
        shade=w(u,5.86,6.42,6.71,7.44)
        alarm=w(u,.79,.987,1.15,1.55)
        def blink(delay):
            v=t-delay-.0034*i
            return sat(.84*w(v,.758,.845,.879,1.03)+w(v,2.812,2.913,2.986,3.199)
                       +.43*w(v,3.306,3.38,3.394,3.526)+w(v,6.795,6.896,6.943,7.156))
        qkey('Blink'+side,blink(0))
        qkey('Lower lid'+side,blink(.013))
        qkey('Blink support'+side,blink(.035))
        qkey('Inner brow'+side,.11+(.44-.1*i)*apology-.097*resist+(.66-.052*i)*concern+.35*take(u,'browInnerUp'))
        qkey('Brow tail'+side,-.105+.25*gather-.19*resist-.22*concern-.094*i*apology)
        qkey('Brow'+side,.05+(.28+.092*i)*gather+.105*apology-.077*resist+.06*concern)
        qkey('Knit'+side,.106+.21*apology+.52*resist+.39*concern+.19*shade+.25*take(u,'browDown'+src))
        low=bell(u,3.205,.348)+.68*w(u,6.77,7.1,7.88,8.35)
        qkey('Lid aperture'+side,-.04+.33*alarm+.19*concern-.087*resist-.054*low-.135*shade)
        qkey('Lid tension'+side,.12+.15*apology+.19*resist+(.35-.072*i)*shade+.105*concern)
        qkey('Nose wrinkle'+side,.23*resist+.067*ache+.13*P(5.563,.19))
        attempt=(.27+.151*i)*smile
        spread=(.168*P(1.98,.116)+(.50+.098*i)*P(2.356+.013*i,.116,.245)+.27*P(4.224,.124)+.422*P(4.87,.089)
              +.23*P(5.16,.072)+(.561-.086*i)*P(5.595,.104)+.22*P(5.87,.142))
        lift=.43*P(1.679,.111)+.29*P(2.082,.082)+.179*P(2.346,.13)+.23*P(4.057,.132)+.25*P(4.879,.113)+.26*P(5.6,.14)
        qkey('Cheek'+side,.09+.46*attempt+.22*resist+.26*shade+.15*spread+.14*take(u,'cheekSquint'+src))
        qkey('Muzzle'+side,.26*spread+.32*lift+.39*attempt+.11*concern)
        qkey('Smile crease'+side,.74*attempt+.15*spread)
        qkey('Corner'+side,-.058+.035*i+attempt-.19*resist-.23*ache+.162*spread+.09*take(u,'mouthSmile'+src))
        qkey('Release'+side,.132*air+.117*ache+.052*i*smile+.077*spread)
        qkey('Spread'+side,spread+.23*attempt+.09*resist)
        qkey('Lift'+side,lift+.12*attempt+.19*take(u,'mouthUpperUp'+src))
        qkey('Upper curl'+side,release*(.181*lift+.14*attempt+.087*shade))
        qkey('Depressor'+side,release*(.119*ache+.146*shade+.091*resist))
        qkey('Cheek air'+side,-.115*air+.121*b+.098*m+.084*P(6.264,.33))

def stage():
    # Retain the exact original lens, framing, light animation and rain cycle.
    with bpy.data.libraries.load(str(ART/'Nell-Inquest.blend'),link=False) as (src,dst):
        dst.objects=[n for n in src.objects if n.startswith('Rain') or n in ('Last carriage','Acting')]
    for source in dst.objects:
        name=source.name.rsplit('.',1)[0]
        if name.startswith('Rain'):name='Rain'
        for original,copy in [(source,s.objects[name]),(source.data,s.objects[name].data)]:
            if original.animation_data and original.animation_data.action:
                copy.animation_data_create().action=original.animation_data.action
    # Distinguish rain planes by their tube radii.
    for source in dst.objects:
        if source.name.startswith('Rain'):
            match=next(ob for ob in s.objects if ob.name.startswith('Rain') and ob.data.bevel_depth==source.data.bevel_depth)
            match.animation_data_create().action=source.animation_data.action
    for mat in bpy.data.materials:
        if not mat.use_nodes or mat.name not in ('Complexion','Vermilion','Cornea','Chestnut'):continue
        tree=mat.node_tree
        bs=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
        if mat.name=='Cornea':
            bs.inputs['Specular IOR Level'].default_value=.55
            bs.inputs['Roughness'].default_value=.089
            bs.inputs['Coat Weight'].default_value=.27
        if mat.name=='Chestnut':bs.inputs['Roughness'].default_value=.43
        if mat.name in ('Complexion','Vermilion'):
            bs.inputs['Subsurface Scale'].default_value=.00172
            for n in tree.nodes:
                if n.label=='Freckles':n.inputs[1].default_value=.73
                if n.label=='Skin relief':n.inputs[1].default_value=.73
            if mat.name=='Vermilion':
                bs.inputs['Coat Weight'].default_value=.16
                bs.inputs['Coat Roughness'].default_value=.26
    cam.data.shift_y=.028
    eye=s.objects['Eyes · long reflection']
    eye.data.energy=2.3;eye.data.size=.30;eye.data.size_y=.22
    eye.location=Vector((.405,.83,1.75))
    eye.rotation_euler=(Vector((.10,.023,1.53))-eye.location).to_track_quat('-Z','Y').to_euler()
    s.objects['Window · unlit platform'].data.energy=16.
    s.render.use_persistent_data=True
    s.render.resolution_percentage=100
    s.render.resolution_x=960;s.render.resolution_y=600
    s.cycles.samples=6
    s.cycles.max_bounces=3
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='METAL';prefs.refresh_devices()
    for device in prefs.devices:device.use=device.type=='METAL'
    s.cycles.device='GPU'
    s.render.use_sequencer=False
    s.sync_mode='AUDIO_SYNC'
    audio=s.sequence_editor_create().strips.new_sound('Admission · guide',str(ART/'Foley/Nell-Admission.wav'),1,1)
    audio.sound.pack()

for frame,(q,v) in enumerate(integrate(),1):
    t=(frame-1)/24
    brace,air=whole(t,q,v)
    fixation(t)
    act(t,brace,air)
print('Body and face keyed',flush=True)
settle_motion(s,body,wind=.54,drag=.94,response=1.08,load=.35)
print('Secondary solve complete',flush=True)
stage()
for ob,name in [(face,'The effort of speaking'),(body,'Weight over the planted boot'),(aim,'Across the platform')]:
    ob.animation_data.action.name='Nell · '+name
for t,event in [(.62,'Latch'),(.70,'Find the listener'),(1.65,'Forgive'),(2.18,'M'),(2.34,'me'),(2.73,'Break eye contact'),
             (3.17,'Swallow'),(4.05,'I'),(4.56,'knew'),(4.89,'he'),(5.04,'was'),(5.29,'B'),(5.6,'breathing'),(5.74,'TH'),(6.22,'Wait')]:
    s.timeline_markers.new(event,frame=1+round(t*24))
body['Cycle']='Eight seconds, 24 fps. Re-bake the passive channels after posing.'
s.frame_set(1)
out=ART.parent/'AliceSlop/Saved/NellAdmission'
out.mkdir(exist_ok=True,parents=True)
s.render.filepath='//../AliceSlop/Saved/NellAdmission/shot'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Admission.blend'),compress=True)
if '--draft' in sys.argv:
    s.render.resolution_percentage=62;s.cycles.samples=4
    frames=[1,19,26,37,47,58,65,76,84,97,108,121,128,137,148,161,176,192]
    prefix='draft'
else:
    frames=range(1,193)
    prefix='shot'
if '--build' in sys.argv:frames=[]
for fr in frames:
    s.frame_set(fr)
    s.render.filepath=str(out/f'{prefix}{fr:04d}.png')
    bpy.ops.render.render(write_still=True)
