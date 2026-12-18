"""Compare two saved Blender pose studies at one orthographic scale.

Run blender -b --factory-startup -P Art/compare_tailoring.py -- old.blend new.blend
Both studies must share a character, animation frame, units and world axes.
"""
from math import radians, cos, sin
from pathlib import Path
import bpy
import sys
from mathutils import Vector

args = sys.argv[sys.argv.index('--') + 1:]
before, after = [Path(path).resolve() for path in args[:2]]
draft = '--draft' in args
prefix = 'Arms' if '--arms' in args else 'Pose' if '--pose' in args else 'Fit'
out = Path('/tmp') if draft else Path(__file__).resolve().parent.parent / 'Previews'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 4 if draft else 16
scene.cycles.max_bounces = 4
scene.cycles.use_denoising = True
scene.render.resolution_x = 2560
scene.render.resolution_y = 1536
scene.render.resolution_percentage = 39 if draft else 100
scene.render.use_persistent_data = True
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.world = bpy.data.worlds.new('Charcoal')
scene.world.color = (.032, .030, .029)
clay = bpy.data.materials.new('Stoneware')
clay.diffuse_color = (.31,.283,.249,1.)
figures = []
for name, path in [('Earlier', before), ('Revised', after)]:
    group = bpy.data.collections.new(name)
    scene.collection.children.link(group)
    with bpy.data.libraries.load(str(path), link=False) as (source, target):
        target.objects = [n for n in source.objects if ' · ' in n and
            not n.startswith(('head · Chestnut', 'head · Moonstone', 'head · Patinated brass'))]
    for ob in target.objects:
        assert ob.type == 'MESH' and not ob.parent and not ob.animation_data
        ob.data.materials.clear()
        ob.data.materials.append(clay)
        group.objects.link(ob)
    figures.append(group)
    print(name, len(group.objects), 'sections')
    assert any(ob.name.startswith('body · ') for ob in group.objects)
# The same directional illumination reaches both figures. Their rotations
# and mesh coordinates never change. Separate the two along camera right.
def sun(name, xyz, power, radius):
    light = bpy.data.lights.new(name, 'SUN')
    light.energy = power
    light.angle = radians(radius)
    ob = bpy.data.objects.new(name, light)
    scene.collection.objects.link(ob)
    ob.rotation_euler = (-Vector(xyz)).to_track_quat('-Z', 'Y').to_euler()
sun('Window', (1.65,-1.4,2.1), 3.0, 26)
sun('Bounce', (.4,1.5,.5), .49, 49)
sun('Edge', (-1.5,.6,1.3), 2.2, 23)
bpy.ops.object.camera_add()
cam = scene.camera = bpy.context.object
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 1.97 if prefix=='Arms' else 1.82
views = [(prefix, 5), (prefix+'-Front', 42)] if prefix=='Arms' else [(prefix, 24), (prefix+'-Turn', -17)]
for name, yaw in views:
    a = radians(yaw)
    axis = Vector((cos(a),sin(a),0))
    right = Vector((-sin(a),cos(a),0))
    target = Vector((0,0,1.20)) - right * (.081 if yaw>0 else .033)
    if prefix=='Arms':
        target = Vector((0,0,1.131)) - right * (.08 if yaw==5 else .039)
    cam.location = target + axis*3
    cam.rotation_euler = (-axis).to_track_quat('-Z', 'Y').to_euler()
    for group, sign in zip(figures, (-1, 1)):
        for ob in group.objects:
            ob.location = right * (cam.data.ortho_scale * .25 * sign)
    scene.render.filepath = str(out / ('Nell-' + name + '.png'))
    bpy.ops.render.render(write_still=True)
