"""Run with Blender -b --factory-startup --python-exit-code 1 -P Tools/check-nell-metal.py.

Render the saved optics on Metal as emission patches, reading scene-linear
floating-point values back from Cycles. No display transform or denoiser.
"""
from pathlib import Path
import math
import sys
import tempfile
import bpy

art = Path(__file__).resolve().parents[1]/'Art'
sys.path.insert(0, str(art))
import nell_eye_optics as eye
import nell_skin_optics as skin
import nell_loom as loom
import nell_weave as yarn
import nell_fibre_optics as fibre
from nell_metal import require_native_shaders, metal

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
weave, energy, seam = programs = loom.graphs()
if loom.SHADER.read_text() != loom.source(programs):
    raise RuntimeError('Rebuild the stale weave optics before checking Metal')
strand = fibre.graph()
if fibre.SHADER.read_text() != fibre.source(strand):
    raise RuntimeError('Rebuild the stale fibre response before checking Metal')
groups = list(eye.graphs())+list(skin.library_graphs())+[*programs, strand]
for name in ('Nell-Eye-Optics', 'Nell-Skin-Optics', loom.LIBRARY.stem, fibre.LIBRARY.stem):
    with bpy.data.libraries.load(str(art/(name+'.blend'))) as (src, dest):
        dest.node_groups = [g.name for g in groups if g.name in src.node_groups]
if eye.out.read_text() != eye.source(eye.graphs()) or skin.SHADER.read_text() != skin.source():
    raise RuntimeError('Rebuild the stale optics before checking Metal')

# Prove the same preflight as Night catches even a muted nested script.
nested = bpy.data.node_groups.new('Unsafe nested group', 'ShaderNodeTree')
script = nested.nodes.new('ShaderNodeScript')
script.mute = True
test = bpy.data.materials.new('OSL rejection control')
test.use_nodes = True
test.node_tree.nodes.new('ShaderNodeGroup').node_tree = nested
try:
    require_native_shaders()
except ValueError as e:
    if 'ShaderNodeScript' not in str(e):
        raise
else:
    raise RuntimeError('Preflight accepted a nested OSL script')
bpy.data.materials.remove(test)
bpy.data.node_groups.remove(nested)
camera = bpy.data.cameras.new('Normal incidence')
scene.camera = bpy.data.objects.new('Meter', camera)
scene.collection.objects.link(scene.camera)
scene.camera.location = (0.,0.,8.)
profiles = tuple(yarn.cuts())
# A graph can expose more channels than one emission patch can carry.
# Keep every output and compare signed seam relief in its original units.
swatches = [(g, offset) for g in groups for offset in range(0, len(g.outputs), 3)]
columns = len(swatches) + len(profiles)
camera.type, camera.ortho_scale = 'ORTHO', columns
patches = []
for col, (graph, offset) in enumerate(swatches):
    tree = bpy.data.node_groups[graph.name]
    for row, value in enumerate((.21,.72)):
        inputs = [value]*len(graph.names)
        if graph.name in ('NellEyeCentre','NellEyeSclera'):
            inputs = [312.+row*612.]
        if graph.name == 'NellEyeRay':
            inputs = [2.+row*5.,6.,-.12,-.16,.9797959,.85+row*.35]
        if graph.name == 'NellLidFold':
            inputs = [.9,7.2,3.1,8.4 if row else 0.]
        if graph.name == weave.name:
            inputs = [.64 + row * .213, .062 + row * .008, .25 + row * .5, float(row)]
        if graph.name == energy.name:
            inputs = [.08 + row * .78, .216, .177 + row * .04]
        if graph.name == seam.name:
            inputs = ([.88, .09, .7, .28, 1., .25, .7] if row else
                      [.06, .87, 1., .12, 0., -.25, 0.])
        if graph.name == strand.name:
            inputs = [.84 + 1.91 * row, .11 + .75 * row, float(row)]
        expected = graph.evaluate(*inputs)[offset:offset+3]
        if graph.name == seam.name and offset == 0 and (expected[0] < 0.) != bool(row):
            raise ValueError('Seam controls must exercise both signs of the relief')
        m = bpy.data.materials.new(graph.name)
        m.use_nodes = True
        t = m.node_tree
        t.nodes.clear()
        emit = t.nodes.new('ShaderNodeEmission')
        rgb = t.nodes.new('ShaderNodeCombineXYZ')
        n = t.nodes.new('ShaderNodeGroup')
        n.node_tree = tree
        for key, val in zip(graph.names, inputs, strict=True):
            n.inputs[key].default_value = val
        bias = [0.] * len(expected)
        for j, key in enumerate(tuple(graph.outputs)[offset:offset+3]):
            socket = n.outputs[key]
            if graph.name == seam.name and key == 'offsetCm':
                # Cycles emission represents radiance. Keep both signs in range.
                shift = t.nodes.new('ShaderNodeMath')
                shift.operation = 'ADD'
                shift.inputs[1].default_value = bias[j] = .125
                t.links.new(socket, shift.inputs[0])
                socket = shift.outputs[0]
            t.links.new(socket,rgb.inputs[j])
        t.links.new(rgb.outputs[0],emit.inputs[0])
        t.links.new(emit.outputs[0],t.nodes.new('ShaderNodeOutputMaterial').inputs['Surface'])
        bpy.ops.mesh.primitive_plane_add(size=1., location=(col+.5-columns/2.,row-.5,0))
        bpy.context.object.data.materials.append(m)
        patches.append((col, row, graph.name, expected, bias, offset))

# Independent source bytes against native shader sampling. Two rows per
# cut exercise RGB and the independent variance field in A. One nearest
# texel per patch makes an incorrect flip or alpha multiply conspicuous.
expected_bytes = yarn.read_channels()
field = bpy.data.images.load(str(yarn.PATH), check_existing=False)
field.colorspace_settings.name = 'Non-Color'
field.alpha_mode = 'CHANNEL_PACKED'
for i, profile in enumerate(profiles):
    col = len(swatches) + i
    x, y = (i % 2)*1024 + 231 + 47*i, (i // 2)*1024 + 629 - 53*i
    source = [float(val)/255. for val in expected_bytes[y,x]]
    for row, values in enumerate((source[:3], [source[3]] * 3)):
        m = bpy.data.materials.new('Woven ' + profile.name)
        m.use_nodes = True
        t = m.node_tree
        t.nodes.clear()
        uv = t.nodes.new('ShaderNodeCombineXYZ')
        uv.inputs[0].default_value = (x+.5)/2048.
        uv.inputs[1].default_value = 1.-(y+.5)/2048.
        tex = t.nodes.new('ShaderNodeTexImage')
        tex.image = field
        tex.interpolation = 'Closest'
        t.links.new(uv.outputs[0],tex.inputs['Vector'])
        emit = t.nodes.new('ShaderNodeEmission')
        t.links.new(tex.outputs['Alpha' if row else 'Color'],emit.inputs[0])
        t.links.new(emit.outputs[0],t.nodes.new('ShaderNodeOutputMaterial').inputs['Surface'])
        bpy.ops.mesh.primitive_plane_add(size=1., location=(col+.5-columns/2.,row-.5,0))
        bpy.context.object.data.materials.append(m)
        patches.append((col, row, profile.name, values, [0.] * len(values), 0))
del expected_bytes

metal(scene)
r = scene.render
r.resolution_x, r.resolution_y, r.resolution_percentage = 16*columns,32,100
r.image_settings.file_format = 'OPEN_EXR'
r.image_settings.color_depth = '32'
r.image_settings.color_mode = 'RGBA'
scene.cycles.samples = 4
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 0
with tempfile.TemporaryDirectory() as tmp:
    r.filepath = str(Path(tmp)/'patches.exr')
    if bpy.ops.render.render(write_still=True) != {'FINISHED'}:
        raise RuntimeError('Metal swatch render did not complete')
    result = bpy.data.images.load(r.filepath)
    pixels = result.pixels[:]
    maximum = 0.
    errors = {}
    for col, row, name, expected, bias, offset in patches:
        i = 4*((16*row+8)*r.resolution_x+16*col+8)
        for j, ref in enumerate(expected):
            sample = pixels[i+j] - bias[j]
            error = abs(ref-sample)/max(1.,abs(ref))
            if not math.isfinite(sample) or error > .0001:
                raise ValueError(f'{name} patch {row} channel {offset+j}: expected {ref}, Metal {sample}')
            maximum = max(maximum,error)
            errors[name] = max(errors.get(name, 0.), error)
    for graph in programs:
        print('NELL_METAL_LOOM', graph.name, 2 * len(graph.outputs), 'samples, peak error', errors[graph.name])
    print('NELL_METAL_PASS', len(patches),'patches, maximum relative or unit-scale error',maximum)
