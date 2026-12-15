"""Author or re-export a Maya foundry component into the shared ORN2 store.

mayapy assay.py author NAME INPUT.orra Fittings.json OUTPUT
mayapy assay.py read NAME INPUT.orra Fittings.json OUTPUT SOURCE.ma
The second command reads the edited Maya scene. It never runs the author.
A layer is replaced by its stable identifier or appended once, without
rebaking unrelated objects. Coordinates are centimetres in a Z up scene.
"""
from pathlib import Path
import importlib
import json
import math
import struct
import sys
import uuid
import zlib

V = struct.Struct("<3f3hH4ef")
namespace = uuid.UUID("b27d1cf4-edc0-4bd6-82b4-cf28c3fba419")
required = ("Near", "Street")
with_skyline = (*required, "Skyline")


def distances(name):
    # Preserve the authored contract on the root when opened without
    # its generator. A missing declared skyline must fail on readback.
    attr = name+"Near.orraDistances"
    if not cmds.objExists(attr):
        return required
    levels = tuple(cmds.getAttr(attr).split())
    require(levels in (required, with_skyline), "Unexpected foundry levels")
    return levels


def require(ok, why):
    if not ok:
        raise ValueError(why)


def ident(tag):
    return str(uuid.uuid5(namespace, tag))


def projected(points, face):
    # Same dominant-plane rule and 1 m scale as foundry::Library::chart.
    a, b, c = (points[k] for k in face)
    n = (b-a) ^ (c-a)
    require(n.length() > 1.e-6, "Zero-area casting")
    u, v = ((0, 1) if abs(n.z) >= max(abs(n.x), abs(n.y)) else
            (0, 2) if abs(n.y) >= abs(n.x) else (1, 2))
    return [(.01*points[k][u], .01*points[k][v]) for k in face]


def mesh(path):
    selection = om.MSelectionList()
    selection.add(path)
    return om.MFnMesh(selection.getDagPath(0))


def author(name, model):
    cmds.file(new=True, force=True)
    cmds.currentUnit(linear="cm")
    cmds.upAxis(axis="z", rotateView=True)
    slots = {}
    for label, (material, color, rough, emission, part) in model.FINISH.items():
        sh = cmds.shadingNode("standardSurface", asShader=True, name=name+"_"+label)
        cmds.setAttr(sh+".baseColor", *color, type="double3")
        cmds.setAttr(sh+".base", 1.)
        cmds.setAttr(sh+".specularRoughness", rough)
        cmds.setAttr(sh+".metalness", float(material == 44))
        cmds.setAttr(sh+".emission", emission)
        cmds.setAttr(sh+".emissionColor", *color, type="double3")
        for field, value in (("orraFinish",material),("orraPart",part)):
            cmds.addAttr(sh, longName=field, attributeType="long")
            cmds.setAttr(sh+"."+field, value)
        sg = cmds.sets(renderable=True, noSurfaceShader=True, empty=True, name=sh+"SG")
        cmds.connectAttr(sh+".outColor",sg+".surfaceShader",force=True)
        slots[label] = sg
    levels = getattr(model,"DISTANCES",required)
    require(levels in (required,with_skyline),"Unsupported level list")
    for lod, level in enumerate(levels):
        root = cmds.group(empty=True, name=name+level)
        if not lod and levels != required:
            cmds.addAttr(root,longName="orraDistances",dataType="string")
            cmds.setAttr(root+".orraDistances"," ".join(levels),type="string")
        # Maya's upAxis is an interactive preference. Export convention
        # travels with each authored root even in a new Maya process.
        cmds.addAttr(root,longName="orraUpAxis",dataType="string")
        cmds.setAttr(root+".orraUpAxis",cmds.upAxis(query=True,axis=True),type="string")
        cmds.addAttr(root,longName="orraUuid",dataType="string")
        cmds.setAttr(root+".orraUuid",ident(root),type="string")
        for key, (verts, polys) in model.casting(lod).items():
            item = cmds.createNode("transform",name=root+"_"+key,parent=root)
            selection = om.MSelectionList()
            selection.add(item)
            parent = selection.getDependNode(0)
            fn = om.MFnMesh()
            points = [om.MPoint(*p) for p in verts]
            # All author profiles use convex facets. Set the diagonal explicitly.
            triangles = [(p[0],p[k],p[k+1]) for p in polys for k in range(1,len(p)-1)]
            fn.create(points,[3]*len(triangles),[i for tri in triangles for i in tri],parent=parent)
            fn.setName(item+"Shape")
            # Project exactly the points stored in the evaluated mesh, after
            # host conversion to single precision and any winding correction.
            actual=fn.getPoints(om.MSpace.kObject)
            uv=[pair for k in range(fn.numPolygons) for pair in projected(actual,fn.getPolygonVertices(k))]
            fn.setUVs([a for a,b in uv],[b for a,b in uv])
            fn.assignUVs([3]*len(triangles),list(range(len(uv))))
            cmds.sets(item,edit=True,forceElement=slots[key])
            cmds.polySoftEdge(item+".e[*]",angle=60,constructionHistory=False)
        cmds.setAttr(root+".visibility",not lod)
    cmds.select(clear=True)


def chip(engine):
    src = cmds.listConnections(engine+".surfaceShader",source=True,destination=False) or []
    require(len(src)==1 and cmds.nodeType(src[0])=="standardSurface",engine)
    shader = src[0]
    read = lambda field: cmds.getAttr(shader+"."+field)
    label, part = read("orraFinish"), read("orraPart")
    rgb = read("baseColor")[0]
    rough, emit = read("specularRoughness"), read("emission")
    require(0 <= part <= 8 and label in (40,42,43,44,45,46,47),shader)
    require(not part or (label in (40,44) and not emit),shader)
    require(read("base")==1 and read("metalness")==float(label==44),shader)
    require(all(0 <= x <= 1 for x in (*rgb,rough)) and 0 <= emit <= 16, shader)
    require(not emit or rgb==read("emissionColor")[0],shader)
    for field in ("baseColor","specularRoughness","metalness","emission","base","orraFinish","orraPart"):
        require(not cmds.connectionInfo(shader+"."+field,isDestination=True),shader+"."+field)
    return part,label,*rgb,emit,rough


def extract(root):
    require(cmds.getAttr(root+".orraUpAxis")=="z" and cmds.currentUnit(query=True,linear=True)=="cm","Asset units")
    require(cmds.getAttr(root+".orraUuid")==ident(root),"Identity mismatch at "+root)
    shapes = sorted(cmds.listRelatives(root,allDescendents=True,fullPath=True,type="mesh") or [])
    require(shapes,root)
    rows = []
    for path in shapes:
        require(not cmds.getAttr(path+".intermediateObject") and cmds.getAttr(path+".visibility"),path)
        fn = mesh(path)
        points = fn.getPoints(om.MSpace.kWorld)
        require(fn.numVertices and fn.numPolygons and fn.numUVSets==1,path)
        engines, index = fn.getConnectedShaders(0)
        require(len(index)==fn.numPolygons and all(0<=i<len(engines) for i in index),path)
        chips = [chip(om.MFnDependencyNode(node).name()) for node in engines]
        referenced = set()
        for f, slot in enumerate(index):
            mat = chips[slot]
            face = fn.getPolygonVertices(f)
            require(len(face)==3,"Triangulate edited faces before publishing "+path)
            uv = projected(points,face)
            tri = []
            for corner, k in enumerate(face):
                referenced.add(k)
                u, v = fn.getPolygonUV(f,corner)
                require(max(abs(u-uv[corner][0]),abs(v-uv[corner][1]))<.00004,"Lost UV registration "+str((path,f,corner,(u,v),uv[corner])))
                p = points[k]
                n = fn.getFaceVertexNormal(f,k,om.MSpace.kWorld)
                require(abs(n.length()-1)<.0001 and max(abs(p[i]) for i in range(3))<600,path)
                q = tuple(round(n[i]*32767) for i in range(3))
                tri.append(V.pack(p.x,p.y,p.z,*q,mat[1]|(mat[0]<<8),*mat[2:]))
            rows.append((mat[0],tri))
        require(len(referenced)==fn.numVertices,"Unreferenced vertices in "+path)
    verts = bytearray()
    keys, indices = {}, []
    for _, triangle in sorted(rows,key=lambda row:row[0]):
        for v in triangle:
            if v not in keys:
                keys[v] = len(keys)
                verts.extend(v)
            indices.append(keys[v])
    require(0 < len(keys)<65536 and 0 < len(indices)<1000000,root)
    raw = bytes(verts)+struct.pack("<%dH"%len(indices),*indices)
    return raw, dict(id=root,uuid=ident(root),values=dict(vertices=len(keys),indices=len(indices),crc=zlib.crc32(raw)))


def pack(old, table, replacements):
    spec = json.loads(table.read_text())
    raw = old.read_bytes()
    items = {}
    require(raw[:8]==b"ORN2"+struct.pack("<I",len(spec["resources"])),old)
    off = 8
    for item in spec["resources"]:
        tag = item["id"]
        key = item["uuid"]
        record = item["values"]
        require(key==ident(tag) and tag not in items and uuid.UUID(key).bytes==raw[off:off+16],tag)
        count = V.size*record["vertices"]+2*record["indices"]
        chunk = raw[off+16:off+16+count]
        require(len(chunk)==count and zlib.crc32(chunk)==record["crc"],tag)
        items[tag]=(chunk,item)
        off+=16+count
    require(off==len(raw),"Extra data in "+str(old))
    for chunk, item in replacements:
        items[item['id']] = chunk,item
    spec["resources"]=[meta for _,meta in items.values()]
    binary = b"ORN2"+struct.pack("<I",len(items))
    for data, item in items.values():
        binary+=uuid.UUID(item['uuid']).bytes+data
    return binary, json.dumps(spec,indent=2)+"\n"


def run(mode, name, old, table, dst, *source):
    dest = Path(dst)
    dest.mkdir(parents=True,exist_ok=True)
    require(name.isalnum() and name[0].isupper(),name)
    path = dest/(name+".ma")
    if mode=="author" and not source:
        author(name, importlib.import_module(name.lower()))
        before = [extract(name+level) for level in distances(name)]
        cmds.file(rename=str(path.resolve()))
        cmds.file(save=True,type="mayaAscii",options="v=0;p=17",force=True)
    elif mode=="read" and len(source)==1:
        path = Path(source[0])
        before = None
    else:
        raise ValueError("Use author or read")
    cmds.file(new=True,force=True)
    cmds.file(str(path.resolve()),open=True,force=True,prompt=False,executeScriptNodes=False)
    after = [extract(name+level) for level in distances(name)]
    if before:
        for (a,_),(b,record) in zip(before,after):
            print(record,'reload unequal bytes',sum(i!=j for i,j in zip(a,b)))
            require(a==b,"Scene changed across reload")
    # Refuse partial replacements that leave an older layer in the pack.
    known={row["id"] for row in json.loads(Path(table).read_text())["resources"]}
    for level in with_skyline:
        if name+level in known or cmds.objExists(name+level):
            require(level in distances(name),"Undeclared asset group "+name+level)
    binary,spec = pack(Path(old),Path(table),after)
    (dest/"Fittings.orra").write_bytes(binary)
    (dest/"Fittings.json").write_text(spec)
    print("Verified",mode,path.name,len(binary),"bytes")


if __name__=="__main__":
    import maya.standalone
    maya.standalone.initialize(name="python")
    try:
        import maya.api.OpenMaya as om
        import maya.cmds as cmds
        run(*sys.argv[1:])
    except Exception:
        import traceback
        traceback.print_exc()
        sys.exit(1)
    finally:
        maya.standalone.uninitialize()
