"""Inspect the same frozen Unreal pose through the belt and upper skirt."""
from pathlib import Path
from math import sin,cos,radians
import bpy,sys
from mathutils import Vector
ART=Path(__file__).resolve().parent
scene=bpy.context.scene
draft='--draft' in sys.argv
out=Path('/tmp') if draft else ART.parent/'Previews'
bpy.context.preferences.filepaths.save_version=0
scene.timeline_markers.clear()
scene.render.resolution_x=1920
scene.render.resolution_y=1760
scene.render.resolution_percentage=32 if draft else 100
scene.render.use_persistent_data=True
scene.cycles.samples=4 if draft else 18
scene.cycles.adaptive_threshold=.028
scene.cycles.use_denoising=True
scene.cycles.max_bounces=5
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='METAL'
    prefs.refresh_devices()
    if any(d.type=='METAL' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='METAL'
        scene.cycles.device='GPU'
except (RuntimeError,TypeError):
    scene.cycles.device='CPU'
cameras=[]
scene.frame_start=1
# Retain the original portrait cuts for direct comparisons. Pull back
# for two further views so the viewer sees the full release over the hips.
shots=[('Waist',5),('Waist-Front',43),('Waist-Turn',-20),
       ('Hip',5),('Hip-Front',43)]
scene.frame_end=len(shots)
for i,(name,yaw) in enumerate(shots):
    hip=name.startswith('Hip')
    focus=Vector((0,-.047,1.222 if hip else 1.306))
    a=radians(yaw)
    delta=Vector((cos(a),sin(a),.047)).normalized()*(2.69 if hip else 2.20)
    bpy.ops.object.camera_add(location=focus+delta)
    cam=bpy.context.object
    cam.name=name
    cam.data.lens=87
    cam.rotation_euler=(-delta).to_track_quat('-Z','Y').to_euler()
    scene.timeline_markers.new(name,frame=i+1).camera=cam
    cameras.append(cam)
scene.frame_set(1)
scene.camera=cameras[0]
scene.name='Nell | Crown to waist'
if not draft:
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Waist.blend'),compress=True)
scene.timeline_markers.clear()
def render(cam,tag):
    scene.camera=cam
    scene.render.filepath=str(out/('Nell-'+tag+'.png'))
    bpy.ops.render.render(write_still=True)
for cam in cameras:render(cam,cam.name)
plaster=bpy.data.materials.new('Unglazed clay')
plaster.use_nodes=True
clay=plaster.node_tree.nodes.get('Principled BSDF')
clay.inputs['Base Color'].default_value=(.31,.289,.268,1)
clay.inputs['Roughness'].default_value=.68
for obj in scene.objects:
    if obj.type!='MESH':continue
    if obj.name=='Slate sweep' or obj.name.startswith(('head · Chestnut','head · Patinated brass','head · Moonstone')):
        obj.hide_render=True
    else:obj.data.materials[0]=plaster
for light in bpy.data.lights:light.color=(1,.981,.97)
scene.world.color=(.048,.045,.044)
bpy.data.lights['Street lamp'].energy=28
bpy.data.lights['Softbox'].energy=42
bpy.data.lights['Sky'].energy=8
bpy.data.lights['Fanlight'].energy=0
render(cameras[0],'Waist-Clay')
render(cameras[4],'Hip-Front-Clay')
