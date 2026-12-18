import bpy, bmesh, mathutils, json, os, math
from pathlib import Path
import sys, hashlib, zipfile, tempfile
# Run from the project root with the official Studio .zip after --.
archive=Path(sys.argv[sys.argv.index('--')+1])
if hashlib.sha256(archive.read_bytes()).hexdigest() != '811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515':
    raise RuntimeError('Use Blender Studio Human Base Meshes bundle v1.4.1')
work=tempfile.TemporaryDirectory()
meshfile=str(Path(work.name)/'study.blend')
with zipfile.ZipFile(archive) as bundle:
    scene=bundle.read('human-base-meshes-bundle-v1.4.1/human_base_meshes_bundle.blend')
Path(meshfile).write_bytes(scene)

bpy.ops.wm.open_mainfile(filepath=meshfile, load_ui=False, use_scripts=False)

out=Path(__file__).resolve().parent/'Anatomy'/'Applause'
out.mkdir(exist_ok=True)
def put(o, anchor, key):
 m=o.data
 T=anchor.matrix_world.inverted()@o.matrix_world
 def coord(co):
    x,y,z=T@co
    return [round(f*100.,6) for f in (-y,x,z)]
 vs=[coord(v.co) for v in m.vertices]
 fs=[list(f.vertices) for f in m.polygons]
 ce,cv={},{}
 ca=m.attributes.get('crease_edge')
 if ca:ce={str(list(e.vertices)):ca.data[e.index].value for e in m.edges if ca.data[e.index].value}
 ca=m.attributes.get('crease_vert')
 if ca:cv={v.index:ca.data[v.index].value for v in m.vertices if ca.data[v.index].value}
 groups={g.name:{v.index:w.weight for v in m.vertices for w in v.groups if w.group==g.index} for g in o.vertex_groups}
 uv=[[(round(a.uv.x,7),round(a.uv.y,7)) for a in lay.data] for lay in m.uv_layers]
 path=out/(key+'.json')
 doc={'vertices':vs,'faces':fs,'groups':groups,'crease_edge':ce,'crease_vert':cv,'uv':uv,'object':o.name,'units':'cm +X anterior, +Y anatomical left, +Z up','source':'Blender Studio Human Base Meshes 1.4.1 CC0'}
 path.write_text(json.dumps(doc,separators=(',',':')))
 print(key,len(vs),len(fs),[tuple(round(y,2) for y in (min(c),max(c))) for c in zip(*vs)],len(ce),len(cv),len(groups),len(uv),[(m.type,m.levels,getattr(m,'total_levels',0)) for m in o.modifiers if m.type=='MULTIRES'])
for base,key in [('GEO-head_animation_realistic','anim'),('Hand  - Realistic','hand')]:
 for o in bpy.data.objects:
    if o.name.startswith(base) and o.type=='MESH':
        put(o,bpy.data.objects[base],key+o.name[len(base):])

