"""Evaluate one editable Blender library into indexed, centimetre-space metal meshes."""
from pathlib import Path
from math import cos, sin, sqrt, isfinite, tau
import importlib, json, struct, sys, uuid, zlib
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.modules["foundry"] = sys.modules[__name__]
MODELS = ("lamp", "standard", "bouquet", "brazier", "console", "masonbay", "well", "operculum")
RECORD = struct.Struct("<3f3hH4ef")
def material(name, mat_id, rgb, emission=0.0, roughness=.4):
    assert mat_id in (40, 42, 43, 44, 45, 46, 47)
    assert all(0 <= x <= 1 for x in (*rgb, roughness)) and 0 <= emission <= 16
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*rgb, 1)
    m.roughness = roughness
    m.metallic = .82 if mat_id == 44 else 0.
    m["orra.finish"] = mat_id
    m["orra.emission"] = emission
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (*rgb, 1)
    p.inputs["Roughness"].default_value = roughness
    p.inputs["Metallic"].default_value = m.metallic
    if emission:
        p.inputs["Emission Color"].default_value = (*rgb, 1)
        p.inputs["Emission Strength"].default_value = emission
    return m

def sample(objects):
    graph = bpy.context.evaluated_depsgraph_get()
    points, faces, corners = [], [], []
    for ob in objects:
        if ob.type == 'EMPTY':
            continue
        obj = ob.evaluated_get(graph)
        mesh = obj.to_mesh()
        try:
            world = obj.matrix_world
            normal = world.to_3x3().inverted().transposed()
            reverse = world.to_3x3().determinant() < 0.
            start = len(points)
            points.extend(world @ v.co for v in mesh.vertices)
            mesh.calc_loop_triangles()
            normals = mesh.corner_normals
            for tri in mesh.loop_triangles:
                indices = list(tri.loops)
                if reverse: indices.reverse()
                f = tuple(start + mesh.loops[j].vertex_index for j in indices)
                a,b,c = (points[i] for i in f)
                if (b-a).cross(c-a).length_squared < 1.e-12:
                    raise ValueError((obj.name,"degenerate triangle",f))
                faces.append(f)
                m = mesh.materials[tri.material_index]
                for i,j in zip(f,indices):
                    n = (normal @ normals[j].vector).normalized()
                    corners.append((i,n,m))
        finally:
            obj.to_mesh_clear()
    return points,faces,corners

def pack(objects, name, level):
    points, faces, corners = sample(objects)
    surface = BVHTree.FromPolygons(points, faces, all_triangles=True)
    # Cosine-weighted local visibility in a 12 cm neighbourhood. Preserve
    # halfway tones even deep in the recesses. Do not dim a light source.
    n_samples = 32
    rays = []
    for j in range(n_samples):
        d = sqrt((j+.5)/n_samples)
        angle = j * 2.399963229728653
        rays.append((d*cos(angle), d*sin(angle), sqrt(1-d*d)))
    def contact(p,n):
        u = n.orthogonal().normalized()
        v = n.cross(u)
        o = p + n * .025
        blocked = 0.
        for x,y,z in rays:
            dist = surface.ray_cast(o, u*x+v*y+n*z, 12.)[3]
            if dist is not None:
                blocked += (1.-dist/12.)**2
        return 1.-.59*blocked/n_samples
    verts, keys, indices, ao = bytearray(), {}, [], {}
    # Keep each optional part in one contiguous vertex and index range.
    # Independent addresses make removal stable across other part additions.
    corners.sort(key=lambda c:c[2].get("orra.part",0))
    for i,n,mat in corners:
        p = points[i]
        assert n.length > .999 and max(map(abs,p))<600.
        kind,emit = mat['orra.finish'],mat['orra.emission']
        part = mat.get("orra.part",0)
        assert 0 <= part <= 8 and (not part or (kind in (40,44) and emit == 0))
        kind |= part << 8
        nk = tuple(round(k*32767) for k in n)
        key = (tuple(p),nk,mat.name)
        idx = keys.get(key)
        if idx is None:
            idx = keys[key] = len(keys)
            k = (tuple(p),nk)
            if k not in ao: ao[k] = 1 if emit else contact(p,n)
            verts.extend(RECORD.pack(*p,*nk,kind,*(s*ao[k] for s in mat.diffuse_color[:3]),emit,mat.roughness))
        indices.append(idx)
    assert 0 < len(keys) < 65536 and max(indices)<len(keys) and len(indices)%3==0
    raw = bytes(verts) + struct.pack('<%dH'%len(indices),*indices)
    tag = name.capitalize()+('Near' if not level else 'Street')
    axes = [[round(fun(p[j] for p in points),2) for j in range(3)] for fun in (min,max)]
    print(tag, 'bounds', axes, 'vertices',len(keys),'triangles',len(faces),'visibility',min(ao.values()),flush=True)
    return raw, dict(id=tag,uuid=str(uuid.uuid5(uuid.UUID("b27d1cf4-edc0-4bd6-82b4-cf28c3fba419"),tag)),
                     values=dict(vertices=len(keys),indices=len(indices),crc=zlib.crc32(raw)))
def generate(names,dst):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = .01
    scene.unit_settings.length_unit = "CENTIMETERS"
    scene.render.engine = "BLENDER_EEVEE"
    rows = []
    payload = bytearray(b'ORN2'+struct.pack('<I',len(names)*2))
    for seq,name in enumerate(names):
        for lod in (0,1):
            channel = bpy.data.collections.new(name+('.street' if lod else '.near'))
            scene.collection.children.link(channel)
            old = set(bpy.data.objects)
            importlib.import_module(name).make(lod)
            bpy.context.view_layer.update()
            created = [o for o in bpy.context.scene.objects if o not in old]
            if not created: raise RuntimeError(f'No geometry from {name}')
            raw,row = pack(created,name,lod)
            payload.extend(uuid.UUID(row['uuid']).bytes)
            payload.extend(raw)
            rows.append(row)
            for o in created:
                for owner in list(o.users_collection): owner.objects.unlink(o)
                channel.objects.link(o)
                if o.parent is None:
                    o.location.x += (seq-2)*160.
                    if name=="lamp": o.location.z += 54
            channel.hide_render = channel.hide_viewport = bool(lod)
    dst.mkdir(parents=True,exist_ok=True)
    (dst/'Fittings.orra').write_bytes(payload)
    values=dict(version=1,name='Fittings',fields={'vertices':'uint','indices':'uint','crc':'uint'},resources=rows)
    (dst/'Fittings.json').write_text(json.dumps(values,indent=2)+'\n')
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Fittings.blend'),compress=True)
if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:]
    generate(args[1:] or MODELS,Path(args[0]))
