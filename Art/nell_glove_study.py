"""Seven-second glove study. Open Nell-Night-Live in background and run this script.

Default renders four photographs, 168 frames and H.264 video. The optional
--test prints two small inspection frames. --encode reuses completed frames.
Use --save to create and verify a separate keyframed copy without rendering.
--stills renders only the four photographs. --frames skips the photographs.
--folds follows the same finger joints in extension and flexion.
"""
from pathlib import Path
import shutil
import subprocess
import sys

import bpy
from mathutils import Vector

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_rain as rain
from nell_controls import POSTURE
from nell_hand_pose import FINGERS
from nell_hand_response import INPUT

OUT=ART.parent/'AliceSlop'/'Saved'/'NellRain'
PRE=ART.parent/'Previews'
VIDEO=PRE/'Nell-Night-Glove.mp4'
FPS=24
COUNT=168
PEAK=72
WIDTH,HEIGHT,SAMPLES=1440,1036,24


def ease(a,b,t):
    x=min(1.,max(0.,(t-a)/(b-a)))
    return x*x*x*(10.+x*(6.*x-15.))


def channels(t):
    """The hand lifts free of the sash. The wrist continues through the hold."""
    def arc(a,b,c,d):
        return ease(a,b,t)*(1.-ease(c,d,t))
    lift=arc(2,38,126,166)
    spread=arc(5,27,29,43)
    recover=arc(87,107,109,127)
    reach=arc(111,128,137,157)
    # The individual joints already ease in and out. Leave a nearly uniform
    # central interval here so those curves do not compress into a few frames.
    def travel(a,b):
        u=min(1.,max(0.,(t-a)/(b-a)))
        return .88*u+.12*ease(a,b,t)
    close=travel(26,56)*(1.-travel(78,106))
    grip=arc(45,68,73,99)
    p={'Reach.L':.31+.31*lift+.053*grip,'Swing.L':.125+.085*arc(5,47,123,164),
       'Elbow give.L':.046*lift+.092*arc(47,75,82,105),
       'Curl.L':-.025+.057*arc(14,52,115,161),
       'Twist.L':-.19+.37*arc(7,35,38,76)-.48*arc(41,79,82,116)+.18*reach,
       'Hand settle.L':.065*lift-.19*arc(48,72,87,112)+.068*reach}
    opened=spread+.78*recover
    effort={'Wrist extension.L':.21*spread+.36*arc(25,60,64,96)-.21*recover+.18*reach,
            'Wrist deviation.L':-.18*spread+.29*arc(29,66,76,108)-.12*reach,
            'Passive follow.L':.55*(1.-arc(12,35,143,166)),
            'Fist.L':close,'Thumb clearance.L':.40*reach,
            'Thumb wrap.L':0.,'Oppose.L':-.22*opened,
            'Fan.L':.17*opened-.045*(1.-lift),
            'Cup.L':-.06*opened,'Uncurl.L':.147*opened,
            'Grip.L':.018*(1.-lift)}
    f={'Thumb Base.L':-.08*opened,'Thumb Tip.L':-.24*opened,
       'Thumb Spread.L':.34*opened-.31*reach}
    for i,digit in enumerate(('Index','Middle','Ring','Little')):
        lead=3.-i
        # Open successively, then leave the first two fingers free while
        # the outer two fold again. No joint is constrained to its neighbour.
        lift_digit=arc(5+i,24+i,29+lead,40+lead)
        release=arc(88+1.6*i,104+i,111+lead,123+lead)
        along=lift_digit+.76*release
        if i<2:along+=.88*arc(113+i*2,129+i,137-2*i,157-2*i)
        effort[digit+' curl.L']=(0.,0.,.945,.933)[i]*arc(107+2*lead,125+3*lead,133+3*lead,154+lead)
        effort[digit+' FDS.L']=.04*arc(138+lead,153,156,167)
        effort[digit+' FDP.L']=.04*arc(140+lead,155,157,168)
        effort[digit+' Intrinsic.L']=.039*lift_digit+.035*release
        effort[digit+' Extensor.L']=.104*along
        f[digit+' Spread.L']=(.48,.37,-.27,-.12)[i]*along
        f[digit+' Base.L']=-(.41,.53,.42,.35)[i]*along
        f[digit+' Middle.L']=-(.85,.68,.59,.61)[i]*along
        f[digit+' Tip.L']=-.51*along
    return {FINGERS:f,INPUT:effort,POSTURE:p}


def camera(s,t):
    """World-space camera move with an independent subject and locked lens."""
    from math import sin,cos
    import numpy as np
    from mathutils import Matrix
    turn=ease(23.,83.,t)*(1.-ease(85.,139.,t))
    approach=ease(18.,60.,t)*(1.-ease(84.,119.,t))
    angle=.32+1.40*turn
    a=.23+.11*turn
    B=np.array([[.46,.74,.49],[-.03,-.53,.85],[.89,-.40,-.22]])
    n=Vector(B@np.array((a,sin(angle),cos(angle)))).normalized()
    y=Vector(B[:,0])
    x=y.cross(n).normalized()
    y=n.cross(x)
    cam=s.camera
    q=Matrix([x,y,n]).transposed().to_quaternion()
    if q.w<0:q.negate()
    cam.rotation_mode='QUATERNION'
    cam.rotation_quaternion=q
    length=.604-.123*approach
    rise=ease(3,39,t)*(1.-ease(127,164,t))
    focus=Vector((.136+.029*rise,.125+.003*rise,1.067+.017*rise))
    cam.location=focus+length*n
    cam.data.dof.focus_distance=length-.011


def flex(s,t):
    for label,values in channels(t).items():
        ob=s.objects[label]
        for k,value in values.items():
            ob[k]=value
        ob.update_tag()
    camera(s,t)
    bpy.context.view_layer.update()


def setup(s):
    assert s.objects.get('armL · Leather fingers') and s.objects.get(FINGERS)
    assert not (s.objects[FINGERS].animation_data and s.objects[FINGERS].animation_data.action)
    import nell_closure
    nell_closure.apply(s)
    rain.metal(s)
    s.timeline_markers.clear()
    s.frame_set(52)
    s.render.use_sequencer=False
    s.render.use_persistent_data=True
    s.render.use_motion_blur=False
    s.render.use_border=False
    s.render.resolution_percentage=100
    s.render.image_settings.file_format='PNG'
    s.render.image_settings.color_mode='RGB'
    s.cycles.use_denoising=True
    s.cycles.use_animated_seed=False
    s.cycles.max_bounces=4
    s.view_settings.exposure+=1.
    # Keep the station sources fixed for the whole gesture. Widen the
    # existing cool window reflection and allow the pavement to bounce
    # a little more light onto the curled pads.
    window=s.objects['Window · unlit platform'].data
    window.size*=1.62
    window.size_y*=1.14
    s.objects['Wet flagstones'].data.energy*=2.1
    lamp=bpy.data.lights.new('High window · glove detail','AREA')
    lamp.energy=1.2
    lamp.shape='RECTANGLE'
    lamp.size=.42
    lamp.size_y=.54
    lamp.color=(.92,.88,.85)
    ob=bpy.data.objects.new(lamp.name,lamp)
    s.collection.objects.link(ob)
    ob.location=(.47,-.195,1.28)
    ob.rotation_euler=(Vector((.19,.12,1.08))-ob.location).to_track_quat('-Z','Y').to_euler()
    cam=bpy.data.objects.new('The worn hem',bpy.data.cameras.new('Glove study'))
    s.collection.objects.link(cam)
    cam.data.lens=106
    cam.data.clip_start=.025
    cam.data.dof.use_dof=True
    cam.data.dof.aperture_fstop=26.
    cam.data.dof.focus_distance=.59
    s.camera=cam


def macro(s):
    """Frame the same two proximal hinges at the same scale as the hand turns."""
    import numpy as np
    from mathutils import Matrix
    from nell_hand_pose import ROWS, SIDES, STRIDE, SPAN
    obj=s.objects['armL · Skin'].evaluated_get(bpy.context.evaluated_depsgraph_get())
    points=rain.verts(obj.data).reshape(5,STRIDE,3)[1:3,:SPAN].reshape(2,ROWS,SIDES,3)
    centre=points.mean(2)
    direction=(points[:,34:39,0]-centre[:,34:39]).mean((0,1))
    n=(obj.matrix_world.to_3x3()@Vector(direction)).normalized()
    y=(obj.matrix_world.to_3x3()@Vector(centre[0,36]-centre[1,36])).normalized()
    n=(n+.14*y).normalized()
    x=y.cross(n).normalized()
    mat=Matrix([x,n.cross(x),n]).transposed()
    focus=obj.matrix_world@Vector(points[:,36,0].mean(0))-.007*x
    cam=s.camera
    cam.rotation_quaternion=mat.to_quaternion()
    cam.location=focus+.245*n
    cam.data.lens=102
    cam.data.dof.aperture_fstop=34.
    cam.data.dof.focus_distance=.245


def shoot(s,frame,path,w,h,samples,detail=False):
    # Keep the stage at its reference time for this isolated hand test.
    # Explicit property samples drive the same native bones and correctives
    # available to the animator. Nothing is warped in image space.
    flex(s,frame)
    if detail:macro(s)
    s.render.resolution_x=w
    s.render.resolution_y=h
    s.cycles.samples=samples
    s.render.filepath=str(path)
    bpy.ops.render.render(write_still=True)


def save(s):
    """Bake named control curves and compare the reopened rig with the direct pose."""
    import numpy as np
    from nell_spine import pose_tracks
    from nell_support import _write, _read
    path=ART/'Nell-Night-Glove.blend'
    assert Path(bpy.data.filepath).name=='Nell-Night-Live.blend'
    samples={}
    def geometry(scene):
        graph=bpy.context.evaluated_depsgraph_get()
        return np.concatenate([rain.verts(scene.objects[label].evaluated_get(graph).data)
                               for label in ('armL · Skin','armL · Leather fingers','armL · Kid leather','armL · Fitted palm')])
    for fr in (1,26,43,55,PEAK,87,109,131,COUNT):
        flex(s,fr)
        samples[fr]=geometry(s)
    s.frame_start,s.frame_end=1,COUNT
    s.render.fps,s.render.fps_base=FPS,1.
    s.render.resolution_x,s.render.resolution_y=WIDTH,HEIGHT
    s.cycles.samples=SAMPLES
    s.render.filepath='//../AliceSlop/Saved/NellRain/close'
    for name in channels(1):
        ob=s.objects[name]
        assert not (ob.animation_data and ob.animation_data.action)
        for fr in range(1,COUNT+1):
            for k,value in channels(fr)[name].items():
                ob[k]=value
                group=k.split()[0] if name!=POSTURE else 'Wrist support'
                ob.keyframe_insert(data_path='["'+k+'"]',frame=fr,group=group)
        ob.animation_data.action.name='At the sash · '+name.split(' · ')[-1]
        curves=list(pose_tracks(ob))
        _write(curves,_read(curves))
    for fr in range(1,COUNT+1):
        camera(s,fr)
        for k in ('location','rotation_quaternion'):
            s.camera.keyframe_insert(data_path=k,frame=fr)
        s.camera.data.keyframe_insert(data_path='dof.focus_distance',frame=fr)
    for fr,name in ((1,'At rest'),(26,'Extend'),(43,'Gather'),(55,'Closed'),
                    (PEAK,'Turn'),(87,'Thumb release'),(109,'Fan'),(131,'Two free'),(166,'Settle')):
        s.timeline_markers.new(name,frame=fr)
    s.frame_set(1)
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.camera=s.camera
                area.spaces.active.region_3d.view_perspective='CAMERA'
    matrix=np.array(s.camera.matrix_world)
    exposure=s.view_settings.exposure
    bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
    r=bpy.context.scene
    assert (r.frame_start,r.frame_end,r.render.fps/r.render.fps_base)==(1,COUNT,FPS)
    np.testing.assert_allclose(matrix,np.array(r.camera.matrix_world),atol=1.e-6)
    assert r.view_settings.exposure==exposure and r.camera.data.lens==106
    drift=0.
    for fr in range(1,COUNT+1):
        r.frame_set(fr)
        for name,values in channels(fr).items():
            assert max(abs(r.objects[name][key]-v) for key,v in values.items())<1.e-6
        if fr in samples:
            drift=max(drift,np.linalg.norm(geometry(r)-samples[fr],axis=1).max()*1000.)
    print(COUNT,'frames,',sum(map(len,channels(1).values())),'channels,',len(samples),
          'full surface checks. Maximum error in mm',drift)
    assert drift<.002


def complete(path):
    """Ignore the old 848-pixel take and partially written frames on resume."""
    if not path.is_file() or path.stat().st_size<36:
        return False
    with path.open('rb') as f:
        header=f.read(24)
        f.seek(-12,2)
        return (header[:8]==b'\x89PNG\r\n\x1a\n'
                and int.from_bytes(header[16:20],'big')==WIDTH
                and int.from_bytes(header[20:24],'big')==HEIGHT
                and f.read(8)==b'\0\0\0\0IEND')


def encode():
    ffmpeg=shutil.which('ffmpeg') or '/opt/homebrew/bin/ffmpeg'
    assert all(complete(OUT/f'close{i:04}.png') for i in range(1,COUNT+1))
    subprocess.run([ffmpeg,'-v','error','-xerror','-y','-framerate',str(FPS),'-start_number','1',
                    '-i',str(OUT/'close%04d.png'),'-frames:v',str(COUNT),'-an','-pix_fmt','yuv420p',
                    '-c:v','libx264','-crf','10','-preset','fast','-movflags','+faststart',str(VIDEO)],
                   check=True)
    subprocess.run([ffmpeg,'-v','error','-xerror','-i',str(VIDEO),'-f','null','-'],check=True)


def main():
    if '--encode' in sys.argv:
        encode()
        return
    s=bpy.context.scene
    setup(s)
    if '--save' in sys.argv:
        save(s)
        return
    if '--test' in sys.argv:
        for frame in (1,PEAK):
            shoot(s,frame,Path('/tmp/nellArc')/f'study{frame}.png',636,458,5)
        return
    OUT.mkdir(parents=True,exist_ok=True)
    PRE.mkdir(exist_ok=True)
    if '--folds' in sys.argv:
        for frame in (26,46):
            shoot(s,frame,OUT/f'articulation{frame}.png',1152,648,48,True)
        subprocess.run([shutil.which('ffmpeg') or '/opt/homebrew/bin/ffmpeg','-v','error','-y',
                        '-i',str(OUT/'articulation26.png'),'-i',str(OUT/'articulation46.png'),
                        '-filter_complex','[0:v]pad=iw:ih+8:0:0:color=0x101015[a];[a][1:v]vstack',
                        '-frames:v','1','-update','1',str(PRE/'Nell-Night-Joints.png')],check=True)
        return
    if '--frames' not in sys.argv:
        for frame,label in [(1,'Hand'),(26,'Spread'),(PEAK,'Bent'),(131,'Independent')]:
            shoot(s,frame,PRE/f'Nell-Night-{label}.png',WIDTH,HEIGHT,56)
    if '--stills' in sys.argv:
        return
    for frame in range(1,COUNT+1):
        path=OUT/f'close{frame:04}.png'
        if '--resume' in sys.argv and complete(path):continue
        shoot(s,frame,path,WIDTH,HEIGHT,SAMPLES)
    encode()


if __name__=='__main__':
    main()
