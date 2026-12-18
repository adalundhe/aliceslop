"""Raking light on both Blender hand meshes for surface inspection only."""
import sys
from pathlib import Path
import bpy
from mathutils import Vector
import math

root = Path(__file__).resolve().parent
args = sys.argv[sys.argv.index("--")+1:]
if len(args) < 1 or args[0].startswith("-"):
    raise ValueError("Supply an output path for the palm study")
model = Path(args[1]) if len(args)>1 and args[1]!="--cycles-device" else root/"Orra-Applause-Hands.blend"
bpy.ops.wm.open_mainfile(filepath=str(model))
scene = bpy.context.scene
scene.render.engine="CYCLES"
gpu=bpy.context.preferences.addons["cycles"].preferences
gpu.compute_device_type="METAL"
gpu.refresh_devices()
for d in gpu.devices:
    d.use = d.type == "METAL"
if not any(d.use for d in gpu.devices):
    raise RuntimeError("Metal device required")
scene.cycles.device="GPU"
scene.cycles.samples=24
scene.cycles.use_denoising=False
scene.cycles.use_adaptive_sampling=False
scene.cycles.max_bounces=3
scene.render.resolution_percentage=100
scene.render.resolution_x=1920
scene.render.resolution_y=1080
scene.world=bpy.data.worlds.new("Cool vault")
scene.world.color=(.15,.17,.21)
material=bpy.data.materials.new("Limestone")
material.use_nodes=True
diffuse=material.node_tree.nodes.get("Principled BSDF")
diffuse.inputs["Base Color"].default_value=(.56,.48,.39,1.)
diffuse.inputs["Roughness"].default_value=.61
for o in tuple(scene.objects):
    if o.type!="MESH":
        continue
    n = o.data["Applause hand"]
    o.scale.y = 1 if n==0 else -1
    o.location=(0, -112 if n==0 else 112, 0)
    o.data.materials.clear()
    o.data.materials.append(material)

def place(item, point, location):
    o=bpy.data.objects.new(item.name,item)
    scene.collection.objects.link(o)
    o.location=location
    o.rotation_euler=(Vector(point)-Vector(location)).to_track_quat('-Z','Y').to_euler()
    return o

target=(12,0,77)
camera=bpy.data.cameras.new("Palmar surface")
camera.type='ORTHO'
camera.ortho_scale=211
camera.clip_end=1200
scene.camera=place(camera,target,(428,0,77))
for xyz,ev,angle,col in [((148,-391,343),5.3,.18,(1.,.93,.86)), ((194,231,75),1.05,.41,(.73,.84,1.))]:
    light=bpy.data.lights.new("Soft window","SUN")
    light.energy=ev
    light.angle=angle
    light.color=col
    place(light,target,xyz)
scene.render.filepath=str(Path(args[0]).resolve())
scene.render.image_settings.file_format='PNG'
bpy.ops.render.render(write_still=True)
print("Clay study",model,scene.render.filepath)
