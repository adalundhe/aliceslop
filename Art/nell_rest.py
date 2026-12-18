"""Build a distinct recovery and standing idle from the unkeyed Tilt rig."""
from pathlib import Path
import sys
import bpy
import numpy as np
from math import radians, sin, cos, tau, exp, atan2
from mathutils import Matrix, Vector, Quaternion

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_spine import BASIS, ROT, SIDES, pose_tracks
from nell_support import _write, _read
from nell_controls import FACE,BODY,POSTURE,settle_motion
from humanoid_effort import Motion, Effort, ease, resist
FPS=24
ENTRY=4
REST=8
N=(ENTRY+REST)*FPS
LOOP=1+ENTRY*FPS


def sole(s,side,tx,ty,yaw):
    # Work in the shoe's own frame. Find the physical support plane through
    # the broad, flat heel, then rock about the front of the heel just enough
    # to seat the forefoot. Preserve the length of the rigid shoe.
    b=s.objects[BODY]
    pb=b.pose.bones['foot_target.'+side]
    m=pb.bone.matrix_local
    mesh=s.objects['leg'+side+' · Kid leather'].data
    p=np.empty((len(mesh.vertices),3),dtype='f')
    mesh.vertices.foreach_get('co',p.ravel())
    f=np.array(pb.bone.tail_local-pb.bone.head_local)
    f=f/np.linalg.norm(f)
    l=np.cross([0,0,1],f)
    l=l/np.linalg.norm(l)
    up=np.cross(f,l)
    # Remove the original pitch while preserving the ankle-to-ball angle.
    left=b.data.bones['foot_target.L']
    offset=(left.tail_local-left.head_local).normalized()
    c=np.hypot(offset.x,offset.y)
    sn=-offset.z
    align=np.stack((c*f+sn*up,l,-sn*f+c*up))
    flat=(p-np.array(m.translation))@align.T

    heel=flat[:,0]<0.
    toe=flat[:,0]>.094
    def lowest(angle):
        z=cos(angle)*flat[:,2]-sin(angle)*flat[:,0]
        return z[heel].min(),z[toe].min()
    lo,hi=-.06,.06
    for _ in range(26):
        k=.5*(lo+hi)
        h,t=lowest(k)
        if t>h:lo=k
        else:hi=k
    assert abs(t-h)<.00001
    attitude=Matrix.Rotation(radians(34.6+yaw),3,'Z')@Matrix.Rotation(k,3,'Y')@Matrix(align.tolist())
    q=attitude.to_4x4()@m
    q.translation=BASIS@Vector((tx,ty,-min(h,t)))
    pb.matrix=q
    bpy.context.view_layer.update()
    print('Sole',side,tuple(q.translation),h,t,flush=True)


def evaluate(t):
    # The character starts at the end of a held load. The hand can relax
    # earlier than the low back. Distinguish a static hold from braking.
    weight=1.-ease((t-.25)/1.65)
    sweep=ease((t-.18)/1.38)
    lean,edge=resist((.62*weight,.55*weight,-.22*weight),(.90,.78,.84),weight)
    return Motion(tension=.065+.76*weight,resistance=edge,
                  shortening=-sin(sweep*3.14159),hold=.42*(1.-ease(t/.46))),lean


def breathe():
    state=Effort(fast=.78,demand=.72,ventilation=.74,phase=.38,volume=.598)
    for frame in range(1,N+2):
        t=(frame-1)/FPS
        for j in range(5):
            load,lean=evaluate(t+j/(5*FPS))
            v,dv=state.advance(1./(5*FPS),load)
        # Settle into an asymmetric, periodic quiet breathing pair. The seam
        # lies in the pause after exhaling. Both derivatives vanish there.
        u=(t-ENTRY)%REST
        def cycle(a,b,c,d):
            return ease((u-a)/(b-a))-ease((u-c)/(d-c))
        quiet=.319*cycle(.09,1.43,1.49,3.75)+.261*cycle(3.93,5.26,5.31,7.86)
        w=ease((t-2.38)/1.62)
        yield (1.-w)*v+w*quiet,(1.-w)*state.ventilation,load,lean


def gesture(t,air,drive,load,req,dair):
    u=t-ENTRY
    theta=tau*u/REST
    def arc(mid,width):
        return exp((cos(theta-tau*mid/REST)-1.)/(width*tau/REST)**2)
    def pulse(a,b,c,d):
        return ease((u-a)/(b-a))-ease((u-c)/(d-c))
    # Quiet standing. The pelvis drifts slowly over the supporting leg.
    # Rib cage counters the weight, the head tends to keep its bearing.
    sway=.61*sin(theta-.72)+.3*sin(2*theta+.46)+.09*sin(3*theta+.22)
    tired,flex,turn=req
    effort=load.tension
    drop=1.-ease((t-.35)/2.87)
    follow=1.-ease((t-.16)/1.91)
    glance=pulse(1.24,2.39,3.85,5.57)
    bearing=pulse(1.002,1.151,4.121,4.293)
    pitch=arc(4.59,.99)
    p={'Shift':-.32+.32*sway+.2*drop,'Yield':.084+.36*flex+.013*arc(2.,.74),
       'Incline':.031+.31*flex+.011*cos(theta+.67),'Recovery':.19+.23*drop,
       'Brace':.26*effort,'Inhale':air,'Head roll':-.41,
       'Face turn':.025+.127*glance+.30*turn+.012*sin(theta+.84),
       'Side bend':-.017-.128*arc(2.87,.80)+.043*sin(theta+.45)-.11*drop,
       'Nod':-.32+.090*pitch+.128*drop-.047*air,
       'Neck reach':.014*sin(theta+.74)+.13*follow,'Neck sway':.045*sway,
       'Chin dip':-.067*arc(1.64,.72)+.041*arc(5.62,.69)+.028*sin(2*theta)}
    # One hand rests at the waist. The other arm is heavy at the side.
    for j,z in SIDES:
        p.update({'Erector'+z:.047+.138*effort+.019*j*sway,
                  'Flank'+z:.052-.033*j*sway+.09*effort,
                  'Internal oblique'+z:.039+.085*effort-.027*j*follow,
                  'External oblique'+z:.036+.106*effort+.033*j*follow,
                  'Multifidus'+z:.05+.19*effort+.016*air,
                  'Shoulder'+z:(-.39 if j>0 else .047)+(.10 if j>0 else .23)*follow-.034*j*sway,
                  'Curl'+z:(.021 if j>0 else .038)+(.03 if j>0 else .238)*follow,
                  'Twist'+z:(-.009 if j>0 else .038)+.07*follow,
                  'Reach'+z:(.028 if j>0 else -.011)+(.02 if j>0 else .11)*follow})
    f={'Nostrils':.075+.16*drive+.13*max(dair,0.),
       'Throat':.046+.094*drive+.054*air,'Jaw open':.017+.098*drive+.023*max(-dair,0.),
       'Lip contact':.37-.32*drive-.093*air,'Lip pressure':.046+.045*arc(3.78,.32)}
    for j,z in SIDES:
        def lid(lag):
            v=u-lag-.003*j
            def wink(at,amount=1.):
                q=v-at
                return amount*(ease(q/.094)-ease((q-.139)/.188))
            return wink(1.026)+wink(5.823)+wink(-3.26)
        f.update({'Blink'+z:lid(0.),'Lower lid'+z:lid(.014),'Blink support'+z:lid(.03),
                  'Brow'+z:.07+.042*glance+.022*j*arc(2.78,.48),
                  'Knit'+z:.039+.10*effort,'Lid tension'+z:.08+.063*effort,
                  'Inner brow'+z:.075+.073*arc(2.9,.74),'Cheek'+z:.039+.03*effort,
                  'Lid aperture'+z:-.087-.035*pitch+.025*glance})
    aim=(2.24-.18*bearing,1.40+.48*bearing+.046*pulse(2.42,2.54,3.05,3.16),
         1.36+.23*bearing-.135*pulse(5.32,5.48,6.62,6.80)-.24*drop)
    return p,f,aim


def animate(s):
    b,p,f=[s.objects[x] for x in (BODY,POSTURE,FACE)]
    aim=s.objects['Nell · Gaze target']
    s.frame_start=1
    s.frame_end=N+1
    s.render.fps=FPS
    s.render.fps_base=1.
    s.timeline_markers.clear()
    for label,t in [('Weight held',1),('Let go',32),('Quiet standing',LOOP),('Loop seam',N+1)]:
        s.timeline_markers.new(label,frame=t)
    sole(s,'R',-.022,-.137,-7.)
    sole(s,'L',.047,.053,10.)
    right=b.pose.bones['upper_arm.R']
    right.rotation_mode='QUATERNION'
    local=right.bone.matrix_local.to_quaternion().inverted()@BASIS
    rig=bpy.data.objects.new('Nell · Recovery record',None)
    s.collection.objects.link(rig)
    rig.empty_display_size=.015
    rig.hide_render=True
    rig.hide_set(True)
    def keys(ob,data,group):
        for k,v in data.items():
            assert k in ob or ob==rig,k
            ob[k]=float(v)
            ob.keyframe_insert(data_path='["'+k+'"]',frame=fr,group=group)
    air=list(breathe())
    for fr,(vol,drive,load,lean) in enumerate(air,1):
        t=(fr-1)/FPS
        rate=FPS*(vol-air[max(0,fr-2)][0])
        post,face,target=gesture(t,vol,drive,load,lean,rate)
        keys(p,post,'From effort to rest')
        keys(f,face,'Resting expression')
        keys(rig,{'Tension':load.tension,'End resistance':load.resistance,
                  'Recovery drive':drive,'Expansion':vol},'Effort and breath')
        # Follow the load with one arm, keeping clearance from the skirts.
        roll=13.9-7.8*(1.-ease((t-.21)/1.93))+.36*sin(tau*(t-ENTRY)/REST-.5)
        right.rotation_quaternion=local@Quaternion((1.,0.,0.),radians(roll))@local.inverted()
        right.keyframe_insert('rotation_quaternion',frame=fr,group=right.name)
        for sign,side in SIDES:
            loadside=.48+sign*.42*post['Shift']
            keys(b,{'Thigh load'+side:.26*loadside+.21*load.tension,
                    'Calf load'+side:.32*loadside+.12*load.tension,
                    'Upper arm'+side:.09+(.16 if sign>0 else .23)*load.tension,
                    'Forearm'+side:.07+.18*load.tension,'Scapula'+side:.08+.16*load.tension},
                 'Muscle tone')
        aim.location=target
        aim.keyframe_insert('location',frame=fr,group='Attention')
    for obj in [b,p,f,aim,rig]:
        tracks=list(pose_tracks(obj))
        assert all(len(c.keyframe_points)==N+1 for c in tracks)
        _write(tracks,_read(tracks))
        obj.animation_data.action.name='Rest · '+obj.name
        obj.update_tag()
    s.frame_set(1)


def loop_secondary(s,b):
    # Fade the final 0.75 s into the same (already solved) approach to the
    # first quiet frame. Use a quintic envelope. Preserve strand arc lengths.
    for c in pose_tracks(b):
        if len(c.keyframe_points)!=N+1:continue
        if any(n in c.data_path for n in ['locks.','ends.','temple.','drop.','fold.','hem.','Neck pull','Wisp ','Tip ','Air ']):
            data=_read([c])
            for j in range(19):
                a=ease(1.-j/18.)
                data[N-j]=data[N-j]*(1.-a)+data[LOOP-1-j]*a
            _write([c],data)
    ks=s.objects['Nell · Free fibres'].data.shape_keys.key_blocks
    def data(key):
        v=np.empty((len(key.data),3),'f')
        key.data.foreach_get('co',v.ravel())
        return v.reshape((-1,28,3)).astype(float)
    base=data(ks['Basis'])
    rest=np.linalg.norm(np.diff(base,axis=1),axis=2,keepdims=True)
    for j in range(19):
        end=ks['Wind %05d'%(N+1-j)]
        start=ks['Wind %05d'%(LOOP-j)]
        a=ease(1.-j/18.)
        v=(1.-a)*data(end)+a*data(start)
        dv=np.diff(v,axis=1)
        dv*=rest/np.maximum(np.linalg.norm(dv,axis=2,keepdims=True),1.e-9)
        v[:,1:]=base[:,:1]+np.cumsum(dv,axis=1)
        end.data.foreach_set('co',v.astype('f').ravel())


def camera(s):
    camera=bpy.data.objects.new('Standing · planted feet',bpy.data.cameras.new('Rest'))
    s.collection.objects.link(camera)
    s.camera=camera
    focus=Vector((.02,-.047,.834))
    camera.location=focus+Vector((2.93,2.97,.34))
    camera.rotation_euler=(focus-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.lens=78
    camera.data.clip_start=.08
    s.render.resolution_percentage=100
    s.render.resolution_x=660
    s.render.resolution_y=1000
    s.cycles.samples=4
    s.render.use_sequencer=False
    s.render.use_border=False
    s.render.use_persistent_data=True
    s.render.filepath='//../AliceSlop/Saved/NellRest/idle'


def main():
    assert Path(bpy.data.filepath).stem=='Nell-Tilt-Live'
    s=bpy.context.scene
    animate(s)
    camera(s)
    if '--pose' in sys.argv:
        s.frame_set(158)
        return
    b=s.objects[BODY]
    settle_motion(s,b,wind=.075,drag=1.05,response=1.,load=.17)
    loop_secondary(s,b)
    import nell_rest_stage
    nell_rest_stage.install(s)
    s.frame_set(1)
    bpy.data.texts['Nell | How to pose'].write('\nRest. Frames 1–96 release effort. Frames 97–288 are quiet standing. Frame 289 repeats frame 97. The breathing and effort channels on Nell · Recovery record are readouts. See Art/Nell-Rest.md.\n')
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Rest.blend'),compress=True)

if __name__=='__main__':main()
