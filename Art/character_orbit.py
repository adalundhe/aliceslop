"""A camera-only turn around a static character. See Character-Studies.md.
The Face camera defines forward and the centre of the skull in the source.
"""
from math import atan2, cos, sin, radians
from pathlib import Path
import bpy, sys, subprocess
from mathutils import Vector
from argparse import ArgumentParser
from tempfile import TemporaryDirectory

args=ArgumentParser()
args.add_argument('--name',default='Nell')
args.add_argument('--face',default='Face')
args.add_argument('--radius',type=float,default=1.04)
args.add_argument('--lens',type=float,default=90.)
args.add_argument('--face-distance',type=float,default=1.04)
args.add_argument('--drop',type=float,default=.049)
args.add_argument('--film',action='store_true')
args.add_argument('--draft',action='store_true')
opt=args.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
art=Path(__file__).resolve().parent
out=art.parent/'Previews'
bpy.context.preferences.filepaths.save_version=0
sc=bpy.context.scene
sc.timeline_markers.clear()
front=bpy.data.objects[opt.face]
direction=front.matrix_world.to_3x3() @ Vector((0,0,1))
start=atan2(direction.y,direction.x)
centre=front.location-direction*opt.face_distance-Vector((0,0,opt.drop))
# Keep light transport from the stage, with a continuous backdrop at
# grazing angles. The finite edge of the cyclorama crosses the profile.
sweep=bpy.data.objects.get('Slate sweep')
if sweep:sweep.visible_camera=False
fixed=[o for o in sc.objects if o.type in {'MESH','LIGHT'}]
assert all(o.animation_data is None and not o.constraints and not o.parent for o in fixed)
rest=[o.matrix_world.copy() for o in fixed]
bpy.ops.object.empty_add(type='PLAIN_AXES',location=centre)
rail=bpy.context.object
rail.name='Orbit around fixed subject'
rail.empty_display_size=.016
bpy.ops.object.camera_add()
cam=bpy.context.object
cam.name='Orbit camera'
cam.parent=rail
cam.data.lens=opt.lens
cam.data.dof.focus_distance=opt.radius
sc.camera=cam
sc.render.fps=24
sc.frame_start=1
sc.frame_end=145
sc.render.resolution_x=sc.render.resolution_y=1152
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
sc.render.image_settings.color_mode='RGB'
sc.render.use_persistent_data=True
sc.cycles.samples=13
sc.cycles.use_denoising=True
sc.cycles.adaptive_threshold=.032
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='METAL'
    prefs.refresh_devices()
    if any(d.type=='METAL' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='METAL'
        sc.cycles.device='GPU'
except (RuntimeError,TypeError):
    sc.cycles.device='CPU'
print("Orbit compute",sc.cycles.device,flush=True)
def elevation(pitch):
    a=radians(pitch)
    cam.location=(opt.radius*cos(a),0,opt.radius*sin(a))
    cam.rotation_euler=(-cam.location).to_track_quat('-Z','Y').to_euler()
elevation(3.5)
# One axis, one radius. The only animated object is the camera parent.
for f in range(1,146):
    rail.rotation_euler.z=start+radians((f-73)*1.25)
    rail.keyframe_insert('rotation_euler',index=2,frame=f)
for frame in range(1,146):
    sc.frame_set(frame)
    assert abs((cam.matrix_world.translation-centre).length-opt.radius)<1.e-5
    assert all(o.matrix_world==mat for o,mat in zip(fixed,rest))
    assert cam.data.lens==opt.lens
print('Verified fixed meshes and lights, 145 angles',len(fixed),flush=True)
def render(path,frame):
    sc.frame_set(frame)
    sc.render.filepath=str(path)
    bpy.ops.render.render(write_still=True)
if opt.draft:
    sc.render.resolution_percentage=43
    sc.cycles.samples=4
    out=Path('/tmp')
if opt.film:
    sc.render.resolution_percentage=69
    sc.cycles.samples=7
    sc.cycles.max_bounces=4
    with TemporaryDirectory() as d:
        for frame in range(1,146):
            render(Path(d)/('%04d.png'%frame),frame)
        subprocess.run(['ffmpeg','-loglevel','error','-y','-framerate','24','-start_number','1',
            '-i',d+'/%04d.png','-vf','pad=ceil(iw/2)*2:ceil(ih/2)*2','-c:v','libx264','-pix_fmt','yuv420p',
            '-crf','15','-movflags','+faststart',str(out/(opt.name+'-Orbit.mp4'))],check=True)
else:
    sc.frame_set(73)
    if not opt.draft:
        bpy.ops.wm.save_as_mainfile(filepath=str(art/(opt.name+'-Orbit.blend')),compress=True)
    for label,f,pitch in [('Low',73,-16),('Front',73,3.5),('Quarter',37,3.5),
                          ('Side',1,3.5),('Far',121,3.5),('Opposite',145,3.5),('High',73,19)]:
        elevation(pitch)
        render(out/(opt.name+'-Orbit-'+label+'.png'),f)
