"""Blender -b Art/Nell-Eye-Optics.blend -t 1 --python-exit-code 1 -P Tools/check-nell-eye-optics.py"""
from itertools import product
from pathlib import Path
import sys

import bpy

art=Path(__file__).resolve().parents[1]/'Art'
sys.path.insert(0,str(art))
from nell_eye_optics import graphs, out, source
from nell_shader_math import reject_osl, verify_graphs

scene=bpy.context.scene
globe=scene.objects['Nell · projected Rest globe']
assert len(globe.data.vertices)==23647 and 'Rest' in globe.data.uv_layers
material=globe.data.materials[0]
reject_osl(material)
surface=material.node_tree.get_output_node('CYCLES').inputs['Surface'].links[0].from_node
assert surface.type=='BSDF_PRINCIPLED'
seen=set()
linked=set()


def walk(node):
    if node in seen:
        return
    seen.add(node)
    assert not node.mute
    if node.type=='GROUP':
        linked.add(node.node_tree.name)
    if node.type=='TEX_IMAGE':
        assert node.image.packed_file and tuple(node.image.size)==(1024,256)
    for pin in node.inputs:
        for link in pin.links:
            assert not link.is_muted
            walk(link.from_node)


walk(surface)
groups=graphs()
assert linked=={g.name for g in groups}
assert out.read_text()==source(groups)
for channel,group_name in [('Coat Weight','NellEyeFilm'),('Coat Roughness','NellEyeWidth')]:
    group=surface.inputs[channel].links[0].from_node
    assert group.node_tree.name==group_name and group.inputs['Iris'].links[0].from_socket.name=='Alpha'
cases=[
    [(373.,),(625.,),(901.,)],
    list(product([0.,5.,14.,32.,46.,51.,54.],[-7.,0.,27.],[-.24,0.,.24],[.12],[.86,.96],[.72,1.,1.28])),
    list(product([0.,9.,15.,24.,41.,46.],[.5,3.,6.],[1.],[-.2,.31,.94],[.1,.9])),
    list(product([-.2,.15,.55,1.5,3.9],[0.,.24,1.,3.8])),
    list(product([-.1,0.,.12,.22,.272,.5],[0.,.54,1.],[.01,.08,.32,.68])),
    list(product([0.,.55,1.],[.626],[.71],[.38],[.54,1.],[0.,.35,.9],[0.,.5,1.])),
    list(product([0.,.55,1.],[.127],[.055],[0.,.5,1.])),
    list(product([0.,.15,.56,.8,1.],[.7,.92])),
    list(product([0.,.55,1.],[0.,.35,1.],[.54,1.],[0.,.4,1.])),
    [(x,) for x in (250.,299.,370.,433.,494.,785.,834.,905.,968.,1029.)],
]
# An independent colour check catches a second application of lid shade.
for x in (370.,905.):
    expected=tuple(((k/255.+.055)/1.055)**2.4 for k in bytes.fromhex('A79B92'))
    assert max(abs(a-b) for a,b in zip(groups[9].evaluate(x),expected))<1.e-6
    assert groups[9].evaluate(x-110.)[1]<expected[1]*.5
verify_graphs(list(zip(groups,cases,strict=True)),out)
assert groups[6].evaluate(0.,.127,.055,0.)==(.127,)
assert abs(groups[6].evaluate(1.,.127,.055,0.)[0]-.055)<1.e-6
assert abs(groups[1].evaluate(9.24,0.,0.,0.,1.,1.)[2]-3.333)<.002
# In-memory negative checks. Nothing is saved back to the project.
bad=bpy.data.node_groups.new('Deliberately unsupported','ShaderNodeTree')
nested=bpy.data.node_groups['NellEyeRay'].nodes.new('ShaderNodeGroup')
nested.node_tree=bad
script=bad.nodes.new('ShaderNodeScript')
script.mute=True
for probe in (lambda: reject_osl(material), lambda: groups[1].blender()):
    try:
        probe()
    except ValueError as error:
        assert 'ShaderNodeScript' in str(error)
    else:
        raise AssertionError('accepted nested OSL')
bpy.data.node_groups['NellEyeRay'].nodes.remove(nested)
bpy.data.node_groups.remove(bad)
width=bpy.data.node_groups['NellEyeWidth']
next(n for n in width.nodes if n.type=='MATH' and n.operation=='ADD').operation='SUBTRACT'
try:
    verify_graphs([(groups[6],cases[6])],out)
except ValueError as error:
    assert 'NellEyeWidth.Roughness' in str(error)
else:
    raise AssertionError('modified coating escaped comparison')
print(sum(map(len,cases)),'optical rows matched. Nested OSL and altered film rejected.')
