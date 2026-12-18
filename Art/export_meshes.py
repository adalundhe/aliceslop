"""Bake evaluated meshes into per-part triangle streams in Unreal coordinates.

Blender X-forward, Y-left, meters -> Unreal X-forward Y-right centimeters.
Each vertex carries position, split normal, linear base color and lamp strength.
"""
from collections import defaultdict
from pathlib import Path
import struct
import bpy
from mathutils import Vector

def export_meshes(group):
    target=Path(__file__).resolve().parents[1]/'AliceSlop/Content/Orra'/f'{group}.orra'
    target.parent.mkdir(parents=True, exist_ok=True)
    bpy.context.view_layer.update()
    graph=bpy.context.evaluated_depsgraph_get()
    batches=defaultdict(bytearray)
    # ORR2 appends optional triangle tags and vertex UVs to the per-part
    # vertex stream. ORR1 remains the default for city and prop libraries.
    tagged=group=='cast'
    tags=defaultdict(bytearray)
    uv=defaultdict(bytearray)
    pack=struct.Struct('<10f').pack
    for ob in bpy.context.scene.objects:
        if not ob.get("asset") or ob.type not in {'MESH','CURVE','FONT','SURFACE'}:
            continue
        key=ob['asset'],ob.get("part","body")
        batch=batches[key]
        obj=ob.evaluated_get(graph)
        mesh=obj.to_mesh()
        if not mesh:
            continue
        mesh.calc_loop_triangles()
        world=obj.matrix_world.copy()
        origin=Vector(ob.get("origin",(0,0,0)))
        mat=world.to_3x3()
        reverse=mat.determinant()<0
        norm=mat.inverted_safe().transposed()
        points=[(world@v.co-origin)*100 for v in mesh.vertices]
        colors=[(*m.diffuse_color[:3],float(m.name.lower().startswith('lit'))) if m else (.12,.1,.1,0.) for m in mesh.materials] or [(.14,.12,.11,0.)]
        normals=mesh.corner_normals
        table=mesh.attributes.get("orra_tag") if tagged else None
        layer=mesh.uv_layers.get("Complexion") if table else None
        mask=mesh.attributes.get("complexion_mix") if layer else None
        for tri in mesh.loop_triangles:
            if table:
                tag=table.data[tri.polygon_index].value
                tags[key].extend(struct.pack('<H',tag))
            tint=colors[min(tri.material_index,len(colors)-1)]
            for k in ((2,1,0) if reverse else (0,1,2)):
                v=points[tri.vertices[k]]
                n=(norm@normals[tri.loops[k]].vector).normalized()
                if layer:
                    u,w=layer.data[tri.loops[k]].uv
                    uv[key].extend(struct.pack('<ff',u,1-w))
                    if tag&255 in (11,12,13):
                        tint=(*tint[:3],mask.data[tri.vertices[k]].value)
                batch.extend(pack(v.x,-v.y,v.z,n.x,-n.y,n.z,*tint))
        obj.to_mesh_clear()
    with target.open('wb') as f:
        f.write(struct.pack('<4sI',b'ORR2' if tagged else b'ORR1',len(batches)))
        for (asset,part), data in sorted(batches.items()):
            assert len(asset)<32 and len(part)<16 and len(data)%120==0
            f.write(struct.pack('<32s16sI',asset.encode(),part.encode(),len(data)//40))
            a,b=tags[asset,part],uv[asset,part]
            if tagged:
                assert len(a) in (0,len(data)//60) and len(b) in (0,len(data)//5)
                f.write(struct.pack('<I',int(bool(a))+2*int(bool(b))))
            f.write(data)
            f.write(a)
            f.write(b)
            print(asset, part, len(data)//120, 'triangles')
    if target.stat().st_size>100_000_000:
        import zlib
        raw=target.read_bytes()
        target.write_bytes(struct.pack('<4sI',b'ORZ1',len(raw))+zlib.compress(raw,5))
    print('Exported',target,target.stat().st_size)

