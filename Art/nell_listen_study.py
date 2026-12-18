"""Nell waits for the next stair to sound. Eight seconds, no return to first pose.

Open Nell-Night-Standing.blend with --build [--intensity 1] or --check.
Open Nell-Night-Listening.blend with --check, --render, --detail or --portraits.
Both --render and --detail accept --resume. Resolve the groom and encode
the two passes together with Tools/nell-night.sh --hair-resolve.
The source and its actions remain intact. All channels are native keys.
"""
from pathlib import Path
import argparse
import sys
import math
import bpy
import numpy as np
from mathutils import Quaternion
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_attention as attention
import nell_idle_camera
import nell_rain
from nell_support import _write
from nell_spine import BODY, POSTURE, FACE, BASIS, SIDES, pose_tracks
from nell_hand_response import INPUT
from nell_girdle import follow
from nell_controls import path

SOURCE=ART/'Nell-Night-Standing.blend'
DEST=ART/'Nell-Night-Listening.blend'
FIRST,LAST,CUE,FPS=97,288,151,24
FRAMES=range(FIRST,LAST+1)
T=np.arange(len(FRAMES))/FPS
RECORD='Nell · Recovery record'


def rise(a,b):
    u=np.clip((T-a)/(b-a),0.,1.)
    return u**3*(10.+u*(-15.+6.*u))


def arc(a,b,c,d):
    return rise(a,b)-rise(c,d)


def lag(x,seconds):
    return np.interp(T-seconds,T,x)


def damp(x,freq,delay,ratio=.84):
    return follow(x,FPS,freq,ratio,delay,None)


def key(obj,name,column,index=0):
    direct=name=='location' or name.startswith('pose.bones[')
    route=name if direct else path(name)
    channels=pose_tracks(obj)
    fc=channels.find(route,index=index)
    if fc is None:
        obj.keyframe_insert(data_path=route,frame=FIRST,group='Listening')
        fc=pose_tracks(obj).find(route,index=index)
    fc.keyframe_points.clear()
    fc.keyframe_points.add(len(FRAMES))
    data=np.broadcast_to(np.asarray(column,float),T.shape)
    assert np.isfinite(data).all()
    fc.keyframe_points.foreach_set('co',np.column_stack((list(FRAMES),data)).astype('f').ravel())
    _write([fc],data[:,None])


def shoulders(posture,air,brace,shift):
    # The new turn, lift and support drive a fresh, non-periodic response.
    # Retain different inertia for the arm at the waist and the free arm.
    facing=posture['Face turn']*.64
    turn=damp(np.gradient(facing)*FPS,1.8,.026)
    look=damp((facing-facing[0])*1.75,1.77,.031)
    flow=damp(np.gradient(air)*FPS,2.16,.016)
    lift=damp(air,2.46,.002)-.14
    effort=damp(brace,2.05,.04)
    posture['Sternum']=np.tanh(.43*lift+.04*flow-.16*brace)
    for j,z in SIDES:
        held=j>0
        elev=.56*lift+.031*flow+.29*effort
        orient=j*(-.19*turn+.135*look-.21*posture['Side bend']+.081*shift)
        roll=damp(elev+orient,2.41 if held else 2.08,.031 if held else .053)
        slide=damp(-.43*lift-.054*flow+j*(-.52*look-.19*turn+.18*shift)+.24*effort,
                   2.02 if held else 1.73,.063)
        swing=(.13*slide-.14*roll+.052*turn-.051*lift if held else
               -.49*slide+.081*roll-.181*turn+.19*posture['Side bend']-.137*shift+.186*lift)
        swing=damp(swing,1.75 if held else 1.24,.035 if held else .053,.74 if held else .62)
        hinge=(.24*slide+.33*roll-.31*swing if held else
               .21*lift+.29*effort+.22*posture['Side bend']+.09*turn-.21*swing)
        hinge=damp(hinge,1.81 if held else 1.46,.073,.78)
        wrist=-.40*hinge+.32*slide if held else -.67*swing-.31*hinge-.045*np.gradient(swing)*FPS
        wrist=damp(wrist,1.48 if held else 1.27,.08,.73)
        for label,values in [('Collar lift',roll),('Blade slide',slide),('Swing',swing),
                             ('Elbow give',hinge),('Hand settle',wrist)]:
            posture[label+z]=np.tanh(values)


def author(s,k):
    assert Path(bpy.data.filepath).name==SOURCE.name
    s.frame_start,s.frame_end=FIRST,LAST
    s.frame_set(FIRST)
    s.timeline_markers.clear()
    attention.install(s)
    ctrl=s.objects[attention.DIRECTOR]
    ctrl['Seed']=10
    ctrl['Dwell']=2.3
    ctrl['Head follow']=.96*k
    ctrl['Reaction']=.68*k
    ctrl['Body intensity']=k
    ctrl.id_properties_ui('Body intensity').update(min=0.,max=1.3,description='Baked intensity. Rebuild from Standing to change.')
    graph=attention.create(s)
    # The first exhale catches at the sound. The next breath comes quietly
    # through the nose as her weight settles. Each rise has its own duration.
    air=(.083*(1.-rise(0.,.47))+.293*arc(.55,1.84,1.91,3.71)
         +.049*k*arc(2.34,2.91,2.93,3.67)+.223*arc(4.28,5.48,5.60,7.92))
    rows=[]
    for fr,t,v in zip(FRAMES,T,air):
        graph.advance(t,('Stair',1.) if fr==CUE else None)
        rows.append(attention.pose(graph,t,ctrl,v))
    for e in graph.events:
        s.timeline_markers.new(e.state+' · '+e.target,frame=FIRST+round(e.time*FPS))
    for label,t in [('Cue Stair',2.25),('Still the buckle',2.84),('Load the left foot',3.68),('Wait',6.1)]:
        s.timeline_markers.new(label,frame=FIRST+round(t*FPS))
    def values(name):
        return {q:np.array([r[name][q] for r in rows]) for q in rows[0][name]}
    p,f=values(POSTURE),values(FACE)
    # A slight draw towards the left ear, before committing shoulders and hip.
    listen=k*arc(2.34,2.88,3.55,4.93)
    hold=k*arc(2.39,2.85,4.1,5.62)
    transfer=k*(.864*rise(3.06,4.64)-.069*rise(4.59,5.72))
    shift=-.56+transfer+.045*arc(.02,.86,1.46,2.16)
    brace=.023+.077*hold
    p['Face turn']=.025+lag(p['Face turn']-.025,.135)+k*.041*rise(2.87,4.02)
    p['Side bend']=.60*p['Side bend']-.145*listen+.058*lag(transfer,.18)
    p['Head roll']+=.081-.046*listen
    p['Neck reach']=.028+.082*lag(hold,.12)
    p['Neck sway']+=.042*listen-.024*lag(transfer,.26)
    p.update({'Shift':shift,'Inhale':air,'Brace':brace,'Yield':.092+.079*k*arc(2.96,3.78,3.81,4.83),
              'Recovery':.192-.038*hold,'Incline':.028+.048*hold-.016*transfer,
              'Waist offset':np.tanh(.215-.39*lag(shift,.12)-.48*lag(p['Side bend'],.18)),
              'Rib balance':np.tanh(-.142+.35*lag(shift,.19)-.34*lag(p['Side bend'],.23)-.91*lag(transfer,.13)),
              'Back curve':np.tanh(.41+.42*lag(brace,.13)-.38*lag(air,.15))})
    float_arm=k*arc(3.18,4.49,4.57,6.16)
    quiet=k*arc(2.51,3.07,4.92,6.46)
    b={}
    for j,z in SIDES:
        left=j>0
        support=.48+j*.42*shift
        p.update({'Shoulder'+z:(-.39 if left else .053)-.032*j*shift-.032*listen*j,
                  'Reach'+z:.026+.018*quiet if left else -.021+.075*float_arm,
                  'Curl'+z:.208-.041*quiet if left else .043+.123*lag(float_arm,.13),
                  'Twist'+z:-.009-.033*quiet if left else .045+.095*lag(float_arm,.24),
                  'Erector'+z:.056+.026*j*shift+.023*hold,
                  'Flank'+z:.064-.036*j*shift+.029*hold,
                  'Multifidus'+z:.064+.019*air+.025*hold,
                  'Internal oblique'+z:.058+.037*j*hold,
                  'External oblique'+z:.062-.039*j*hold})
        b.update({'Thigh load'+z:.26*support+.016,'Calf load'+z:.32*lag(support,.072)+.008,
                  'Upper arm'+z:.105+.056*(quiet if left else float_arm),
                  'Forearm'+z:.083+.052*(quiet if left else lag(float_arm,.16)),
                  'Scapula'+z:.092+.043*hold})
    shoulders(p,air,brace,shift)
    # Settle the outer finger by the belt and soften the other two pads.
    h={'Grip.L':.049+.037*quiet,'Cup.L':.10+.044*quiet,'Fan.L':-.059+.031*quiet,
       'Oppose.L':.064+.042*lag(quiet,.051),'Wrist extension.L':.086-.048*lag(quiet,.12),
       'Ring FDS.L':.024+.077*lag(quiet,.035),'Little FDP.L':.021+.021*lag(quiet,.147),
       'Little curl.L':.098*lag(quiet,.18),
       'Index curl.L':.102+.122*lag(quiet,.043),'Middle curl.L':.082+.127*lag(quiet,.103),
       'Index FDP.L':.101*arc(2.52,2.92,4.46,5.86)*k,'Middle FDS.L':.083*lag(quiet,.072)}
    rig=s.objects[BODY]
    objs={name:s.objects[name] for name in (BODY,FACE,POSTURE,INPUT,RECORD,attention.AIM)}
    for name,ob in objs.items():
        ad=ob.animation_data
        ad.action.use_fake_user=True
        ad.action=ad.action.copy()
        ad.action.name='A stair sounds · '+name
    for name,channels in [(BODY,b),(FACE,f),(POSTURE,p),(INPUT,h),(RECORD,{'Expansion':air,'Tension':.065+.10*hold})]:
        for label,y in channels.items():
            key(objs[name],label,y)
    for i,y in enumerate(np.array([r[attention.AIM] for r in rows]).T):
        key(objs[attention.AIM],'location',y,i)
    upper=rig.pose.bones['upper_arm.R']
    local=upper.bone.matrix_local.to_quaternion().inverted()@BASIS
    roll=8.7-2.28*damp(float_arm,1.64,.045,.69)+.57*lag(transfer,.14)
    quats=np.array([tuple(local@Quaternion((1.,0.,0.),math.radians(v))@local.inverted()) for v in roll])
    for i,y in enumerate(quats.T):
        key(rig,upper.path_from_id('rotation_quaternion'),y,i)
    for ob in objs.values():ob.update_tag()
    s.frame_set(FIRST)
    print('Graph',graph.decisions,graph.blinks,flush=True)


def settings(s):
    nell_idle_camera.lightpath(s)
    s.camera=s.objects['Standing · planted feet']
    s.render.resolution_x,s.render.resolution_y=1008,1288
    s.cycles.samples=24
    s.render.filepath='//../AliceSlop/Saved/NellRain/listening'


def follow_through(s):
    """Only run on a new take. Simulate once at full density for all lenses."""
    import nell_controls,nell_drape,nell_groom_lod
    nell_controls.settle_motion(s,s.objects[BODY],wind=.075,drag=1.05,response=1.,load=.17,bake_hair=False)
    nell_drape.bake(s)
    nell_groom_lod.install(s)
    import nell_fibre_volume,nell_window_light
    nell_window_light.apply(s)
    nell_fibre_volume.install(s)
    s.frame_set(FIRST)


def check(s):
    from check_nell_load import pupil_miss
    assert (s.frame_start,s.frame_end,s.render.fps)==(FIRST,LAST,FPS)
    body=s.objects[BODY]
    feet=[]
    landmarks=[]
    gaze=[]
    for fr in sorted(set(range(FIRST,LAST,11))|{LAST,CUE,CUE+4,173,195,208}):
        s.frame_set(fr)
        graph=bpy.context.evaluated_depsgraph_get()
        row=[]
        for side in 'LR':
            ob=s.objects['leg'+side+' · Kid leather'].evaluated_get(graph)
            v=np.empty((len(ob.data.vertices),3),'f')
            ob.data.vertices.foreach_get('co',v.ravel())
            m=np.array(ob.matrix_world)
            row.append((v@m[:3,:3].T+m[:3,3])*1000.)
        feet.append(np.concatenate(row))
        landmarks.append([tuple(body.pose.bones[n].tail) for n in ['pelvis','thoracic.01','head','forearm.R','hand.R']])
        if max(s.objects[FACE]['Blink'+z] for _,z in SIDES)<.02:gaze.append(pupil_miss())
    v=np.stack(feet)
    mask=v[0,:,2]<1.
    slip=np.linalg.norm(v[:,mask]-v[:1,mask],axis=-1).max()
    print('Sole travel mm',slip,'pupil miss mm',max(gaze),'span mm',np.ptp(np.array(landmarks),axis=0)*1000.,flush=True)
    assert slip<.5 and max(gaze)<1.
    s.frame_set(FIRST)


def main():
    parser=argparse.ArgumentParser()
    mode=parser.add_mutually_exclusive_group(required=True)
    for name in ('build','check','render','portraits','detail'):mode.add_argument('--'+name,action='store_true')
    parser.add_argument('--intensity',type=float,default=1.)
    parser.add_argument('--resume',action='store_true')
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    s=bpy.context.scene
    if args.render or args.portraits or args.detail:
        assert Path(bpy.data.filepath).name==DEST.name
        settings(s)
        nell_rain.metal(s)
        nell_rain.OUT.mkdir(parents=True,exist_ok=True)
        if args.portraits:
            nell_idle_camera.lightpath(s,True)
            s.camera=s.objects['A breath at the station']
            s.cycles.samples=52
            for f in (145,155,205):
                s.frame_set(f)
                s.render.filepath=str(nell_rain.OUT/('attend'+str(f)+'.png'))
                bpy.ops.render.render(write_still=True)
            return
        if args.detail:
            # Oversample the whole head including loose ends in this locked shot.
            r=s.render
            r.use_border=r.use_crop_to_border=True
            r.resolution_percentage=200
            r.border_min_x,r.border_max_x=368/1008,720/1008
            r.border_min_y,r.border_max_y=1.-432/1288,1.-48/1288
            s.cycles.samples=72
        s.render.filepath=str(nell_rain.OUT/('fibre' if args.detail else 'platform'))
        s.render.use_overwrite=not args.resume
        print('Listening render device',s.cycles.device,flush=True)
        bpy.ops.render.render(animation=True)
        return
    if args.build or Path(bpy.data.filepath).name==SOURCE.name:
        if not 0<=args.intensity<=1.3:parser.error('Use intensity in [0, 1.3]')
        author(s,args.intensity)
        settings(s)
        follow_through(s)
    else:assert Path(bpy.data.filepath).name==DEST.name
    check(s)
    if args.build:nell_rain.save_scene(DEST)

if __name__=='__main__':main()
