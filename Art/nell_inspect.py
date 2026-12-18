"""Controlled stills from the rig. No pose, camera or lighting changes within each comparison."""
from pathlib import Path
import bpy,sys
from mathutils import Vector
art=Path(__file__).resolve().parent
out=art.parent/'AliceSlop/Saved/NellInspect'
out.mkdir(exist_ok=True,parents=True)
sys.path.insert(0,str(art))
from nell_acting_take import scene,cam
scene.frame_set(1)
body=bpy.data.objects['Nell · Performance']
body.animation_data_clear()
head=body.pose.bones['head']
rot=(head.matrix@head.bone.matrix_local.inverted()).to_3x3()
side=(rot@Vector((-.553305,.824861,.116012))).normalized()
front=(rot@Vector((.818111,.564329,-.110575))).normalized()
def view(aim,ray,ortho=False):
    cam.data.type='ORTHO' if ortho else 'PERSP'
    cam.location=Vector(aim)+ray
    cam.rotation_euler=(-ray).to_track_quat('-Z','Y').to_euler()
def shot(name,n):
    scene.frame_set(n)
    scene.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
scene.cycles.samples=5 if '--draft' in sys.argv else 18
scene.render.resolution_x=820
scene.render.resolution_y=880
if '--draft' in sys.argv:scene.render.resolution_percentage=65
view((.055,-.002,1.501),side,True)
cam.data.ortho_scale=.285
shot('Profile',1)
shot('Parted',60)
old=[o for o in scene.objects if o.name.startswith('head · ') and any(s in o.name for s in ('Chestnut','Moonstone','Patinated brass'))]
for o in old:o.hide_render=True
layer=scene.view_layers[0]
clay=bpy.data.materials.new('Unglazed')
clay.use_nodes=True
bs=clay.node_tree.nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.52,.482,.446,1.)
bs.inputs['Roughness'].default_value=.64
layer.material_override=clay
lamp=bpy.data.lights.new('Soft raking light','AREA')
lamp.energy=8
lamp.shape='DISK'
lamp.size=.42
obj=bpy.data.objects.new(lamp.name,lamp)
scene.collection.objects.link(obj)
obj.location=Vector((.055,-.002,1.489))+.45*side+.25*front+Vector((0,0,.48))
obj.rotation_euler=(Vector((.055,-.002,1.489))-obj.location).to_track_quat('-Z','Y').to_euler()
for light in scene.objects:
    if light.type=='LIGHT' and light!=obj:light.data.energy*=.16
def contour(value):
    for ob in scene.objects:
        if ob.type=='MESH' and ob.data.shape_keys:
            key=ob.data.shape_keys.key_blocks.get('Mandible contour')
            if key:key.value=value
contour(0)
shot('Before',1)
contour(1)
shot('After',1)
view((.068,.005,1.502),(front+.92*side).normalized(),True)
shot('ThreeQuarter',1)
view((.075,.009,1.503),front,True)
shot('Frontal',1)
for light in scene.objects:
    if light.type=='LIGHT' and light!=obj:light.data.energy/=.16
obj.hide_render=True
layer.material_override=None
for ob in old:ob.hide_render=False
view((.105,.032,1.491),front)
cam.data.lens=183
for n in (1,60,99):shot('Face'+str(n),n)
