"""Render a single stationary studio camera on the editable body and face rig.
Run with Blender -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/nell_acting_take.py
Use -- --check for landmark poses, or -- --portrait for the large still.
"""
from pathlib import Path
import sys
import bpy
from math import radians,cos,sin
from mathutils import Vector

scene=bpy.context.scene
assert 'Nell | Face controls' in scene.objects
assert 'Nell · Performance' in scene.objects
scene.render.engine='CYCLES'
scene.render.use_persistent_data=True
scene.render.fps=30
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGB'
scene.render.resolution_percentage=100
scene.render.resolution_x=528
scene.render.resolution_y=616
scene.cycles.samples=4
scene.cycles.use_denoising=True
scene.cycles.max_bounces=4
scene.cycles.diffuse_bounces=2
scene.cycles.glossy_bounces=2
scene.cycles.sample_clamp_indirect=2.
prefs=bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type='METAL'
    prefs.refresh_devices()
    if any(d.type=='METAL' for d in prefs.devices):
        for d in prefs.devices: d.use=d.type=='METAL'
        scene.cycles.device='GPU'
except TypeError: pass
cam=bpy.data.objects.new('Acting',bpy.data.cameras.new('Acting'))
scene.collection.objects.link(cam)
scene.camera=cam
angle=radians(34.)
target=Vector((.082,.022,1.480))
cam.location=target+Vector((1.03*cos(angle),1.03*sin(angle),.049))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.lens=102
folder=Path(__file__).resolve().parents[1]/'AliceSlop/Saved/NellActing'
folder.mkdir(exist_ok=True,parents=True)
if __name__=='__main__':
    frames=range(1,241)
    if '--check' in sys.argv:
        frames=[1,32,60,99,144,178]
    if '--portrait' in sys.argv:
        scene.render.resolution_x=1440
        scene.render.resolution_y=1680
        scene.cycles.samples=24
        frames=[int(sys.argv[sys.argv.index('--portrait')+1])]
    for n in frames:
        scene.frame_set(n)
        scene.render.filepath=str(folder/f'take{n:04d}.png')
        if '--portrait' in sys.argv:
            scene.render.filepath=str(Path(__file__).resolve().parents[1]/'Previews/Nell-Acting.png')
        bpy.ops.render.render(write_still=True)
