"""Editable glass and iron source for the Yard's rectangular lights, baked on Metal."""
from pathlib import Path
import sys
import bpy
art = Path(__file__).resolve().parent
sys.path.insert(0, str(art))
from nell_metal import metal

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
camera = bpy.data.cameras.new('Fanlight | orthographic plate')
camera.type = 'ORTHO'
camera.ortho_scale = 3
scene.camera = bpy.data.objects.new('Plate camera', camera)
scene.collection.objects.link(scene.camera)
scene.camera.location.z = 4
bpy.ops.mesh.primitive_plane_add(size=2)
plane = bpy.context.active_object
plane.name = 'Saint Orra • leaded glass'
plane.scale.y = 1.5
mat = bpy.data.materials.new('Cast glass | emission')
mat.use_nodes = True
plane.data.materials.append(mat)
tree = mat.node_tree
tree.nodes.clear()

def socket(node, key, value):
    if isinstance(value, bpy.types.NodeSocket):
        tree.links.new(value, node.inputs[key])
    else:
        node.inputs[key].default_value = value

def node(kind, x, y):
    obj = tree.nodes.new('ShaderNode'+kind)
    obj.location = (x, y)
    return obj

uv = node('TexCoord', -1200, 0).outputs['UV']
split = node('SeparateXYZ', -960, 300)
socket(split, 0, uv)
u, v = split.outputs[0:2]
def math_node(op, a, b, x, y):
    n = node('Math', x, y)
    n.operation = op
    socket(n, 0, a)
    socket(n, 1, b)
    return n.outputs[0]

def came(t, period, gauge, y):
    x = math_node('PINGPONG', t, period/2., -735, y)
    return math_node('GREATER_THAN', x, gauge, -535, y)

x = came(u, 1/3, .012, 570)
z = came(v, 1/4, .008, 350)
light = math_node('MULTIPLY', x, z, -330, 460)
cloud = node('TexNoise', -935, -20)
socket(cloud, 'Vector', uv)
socket(cloud, 'Scale', 5.5)
socket(cloud, 'Detail', 4.)
etch = math_node('MULTIPLY', cloud.outputs[0], .22, -690, 0)
glow = math_node('MULTIPLY', v, .42, -690, 175)
gain = math_node('ADD', math_node('ADD', glow, etch, -430, 60), .44, -185, 60)
radiance = math_node('MULTIPLY', gain, light, 20, 250)
emit = node('Emission', 250, 240)
socket(emit, 'Color', radiance)
socket(node('OutputMaterial', 485, 240), 0, emit.outputs[0])
scene.render.resolution_x, scene.render.resolution_y = 512, 768
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGB'
scene.render.image_settings.color_depth = '16'
scene.render.dither_intensity = 0.
scene.view_settings.view_transform = 'Standard'
scene.render.filepath = str(art/'Surfaces'/'NellFanlight.png')
metal(scene)
scene.cycles.samples = 8
scene.cycles.use_denoising = False
bpy.ops.wm.save_as_mainfile(filepath=str(art/'Nell-Fanlight.blend'))
bpy.ops.render.render(write_still=True)
