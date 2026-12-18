"""Still studies of the rendered geometry, projection and contact in Night."""
from pathlib import Path
import bpy,sys
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_rain as rain
from nell_controls import FACE,BODY

s=bpy.context.scene
out=rain.OUT
preview=rain.HERE.parent/'Previews'
rain.metal(s)
s.render.use_sequencer=False
s.render.use_persistent_data=True
s.render.use_border=False
s.render.resolution_percentage=100
s.render.image_settings.file_format='PNG'
s.cycles.max_bounces=5
test='--test' in sys.argv

def shoot(path,w,h,samples=18):
    if test:
        w,h,samples=w//2,h//2,4
        path=out/('trial-'+path.name)
    s.render.resolution_x=w
    s.render.resolution_y=h
    s.cycles.samples=samples
    s.render.filepath=str(path)
    bpy.ops.render.render(write_still=True)

def camera(name,focus,v,lens):
    c=bpy.data.objects.new(name,bpy.data.cameras.new(name))
    s.collection.objects.link(c)
    c.location=focus+Vector(v)
    c.rotation_euler=(focus-c.location).to_track_quat('-Z','Y').to_euler()
    c.data.lens=lens
    c.data.clip_start=.025
    c.data.dof.use_dof=True
    c.data.dof.focus_distance=Vector(v).length-.009
    c.data.dof.aperture_fstop=13.
    s.camera=c
    return c

def face_study():
    f=s.objects[FACE]
    old={'Fine control':0.,'Brow effort':.55,'Speech effort':.72,'Upper lip folds':.78,'Lower lip folds':.78}
    for suf in ('.L','.R'):
        for k in ('Bridge gather','Forehead gather','Lid fold','Cheek roll'):old[k+suf]=.88
    revised={k:f[k] for k in old}
    s.timeline_markers.clear()
    # Same exact camera and shutter for either response on each pose.
    for fr in (73,111):
        s.frame_set(fr)
        b=s.objects[BODY]
        h=b.pose.bones['head']
        ref=b.matrix_world@h.matrix@h.bone.matrix_local.inverted()@f.matrix_world
        target=ref@Vector((.086,0.,-.008))
        cam=camera('Lip contact '+str(fr),target,(.674,.765,.072),157.)
        cam.data.dof.aperture_fstop=19
        for group,values in [('authored',old),('quieter',revised)]:
            for k,v in values.items():f[k]=v
            f.update_tag()
            bpy.context.view_layer.update()
            shoot(out/(group+str(fr)+'.png'),840,788,14)
    print('Surface and lid comparisons rendered')

def hero():
    s.frame_set(107)
    s.camera.data.dof.aperture_fstop=6.4
    s.camera.data.lens=96
    shoot(preview/'Nell-Night.png',1600,1496,28)

if "--hero" in sys.argv:hero()
else:face_study()

