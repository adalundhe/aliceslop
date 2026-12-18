"""A second take for judging acceleration, contact and release, in still air."""
import sys
from pathlib import Path
import math
import bpy
from mathutils import Vector, Quaternion
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_drape as drape
import nell_rain
from nell_spine import BASIS
import nell_idle_camera
FIRST,LAST=129,236

def shift(t,start,end):
    a=max(0.,min(1.,(t-start)/(end-start)))
    return a**3*(10.+a*(-15.+6.*a))

def turn(s):
    body=s.objects[drape.RIG]
    s.frame_start=FIRST
    s.frame_end=LAST
    # The feet stay planted. First the upper neck, then the base of the
    # neck and upper back. Her existing breath and balance act underneath.
    for bone,amount,delay in [('skull cradle',.16,0),('cervical.01',.24,.012),
        ('cervical.02',.18,.023),('cervical.03',.13,.033),('cervical.04',.09,.046),
        ('cervical.05',.08,.052),('cervical.06',.07,.063),('neck',.05,.074),
        *[('thoracic.%02d'%i,.055,.09+.012*i) for i in range(1,9)]]:
        p=body.pose.bones[bone]
        basis=p.bone.matrix_local.to_quaternion().inverted()@BASIS
        for f in range(FIRST,LAST+1):
            t=(f-FIRST)/24.-delay
            a=shift(t,.53,1.20)-.085*shift(t,1.20,1.61)
            a-=1.22*shift(t,2.06,2.81)-.094*shift(t,2.82,3.28)
            pitch=shift(t,.49,1.06)-shift(t,1.32,2.56)
            q=Quaternion(Vector((0,0,1)),math.radians(-26*amount*a))
            q=q@Quaternion(Vector((1,0,0)),math.radians(3.8*amount*pitch))
            q=q@Quaternion(Vector((0,1,0)),math.radians(2.4*amount*math.sin(a*math.pi)))
            p.rotation_quaternion=basis@q@basis.inverted()
            p.keyframe_insert('rotation_quaternion',frame=f,group='Turn · '+bone)
    for f in [FIRST,144,155,161,173,194,207,219,236]:
        s.frame_set(f)
        m=s.objects[drape.HAIR].matrix_world
        print('Heading',f, round(math.degrees(m.to_euler().z),1),flush=True)
    s.frame_set(FIRST)

def camera(s):
    cam=s.camera
    cam.name='The landing · behind Nell'
    target=Vector((.005,-.036,1.323))
    cam.location=target+BASIS@Vector((-1.46,-.58,.13))
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=68.
    nell_idle_camera.lightpath(s)
    s.render.resolution_x=768
    s.render.resolution_y=912
    s.cycles.samples=44
    s.render.filepath=str(nell_rain.OUT/'drape')
    import nell_window_light
    nell_window_light.apply(s)
    s.frame_set(FIRST)

def close(s,still=False):
    s.frame_set(FIRST)
    cam=s.camera
    cam.location=cam.matrix_world@Vector((.028,.074,0.))
    cam.data.lens=109.
    s.frame_end=180
    s.render.resolution_x,s.render.resolution_y=(1420,1600) if still else (992,1120)
    s.cycles.samples=54 if still else 48

def main():
    args=sys.argv[sys.argv.index('--')+1:]
    s=bpy.context.scene
    if '--build' in args:
        assert Path(bpy.data.filepath).name=='Nell-Night-Listening.blend'
        turn(s)
        drape.bake(s)
        camera(s)
        nell_rain.save_scene(ART/'Nell-Night-Turn.blend')
    if '--render' in args:
        assert Path(bpy.data.filepath).name=='Nell-Night-Turn.blend'
        nell_rain.metal(s)
        s.render.filepath=str(nell_rain.OUT/'drape')
        bpy.ops.render.render(animation=True)
    if '--strands' in args or '--macro' in args:
        assert Path(bpy.data.filepath).name=='Nell-Night-Turn.blend'
        nell_rain.metal(s)
        still='--strands' in args
        close(s,still)
        s.render.filepath=str(ART.parent/'Previews/Nell-Night-Strands.png' if still else nell_rain.OUT/'macro')
        bpy.ops.render.render(animation=not still,write_still=still)

if __name__=='__main__':main()
