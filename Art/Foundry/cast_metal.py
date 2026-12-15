"""Emit identical component keys and centimetre meshes in both DCC hosts."""
from math import radians

def build(lod, prefix, FINISH, PART, casting, soften=0.):
    import bpy
    from foundry import material
    for key, (verts, polys) in casting(lod).items():
        kind, color, rough, emit = FINISH[key]
        name = prefix + "_" + key
        data = bpy.data.meshes.new(name)
        data.from_pydata(verts, [], polys)
        if data.validate():
            raise ValueError("Blender altered " + name)
        data.update()
        if soften and key not in ("Apron", "Ink"):
            for polygon in data.polygons:
                polygon.use_smooth = True
            data.set_sharp_from_angle(angle=radians(soften))
        surface = material(name, kind, color, emission=emit, roughness=rough)
        if key in PART:
            surface["orra.part"] = PART[key]
        data.materials.append(surface)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, data))


def save(directory, prefix, label, FINISH, PART, casting, limits, soften=0.):
    import maya.standalone
    maya.standalone.initialize(name="python")
    try:
        import maya.api.OpenMaya as om
        import maya.cmds as cmds
        directory.mkdir(parents=True, exist_ok=True)
        cmds.file(new=True, force=True)
        cmds.currentUnit(linear="cm")
        cmds.upAxis(axis="z", rotateView=True)
        groups = {}
        for key, (kind, color, rough, emit) in FINISH.items():
            shader = cmds.shadingNode("blinn", asShader=True, name=prefix+"_"+key)
            cmds.setAttr(shader+".color", *color, type="double3")
            cmds.setAttr(shader+".eccentricity", rough)
            cmds.setAttr(shader+".incandescence", *(v*emit for v in color), type="double3")
            for field, value in (("orraFinish", kind), ("orraRoughness", rough), ("orraEmission", emit)):
                cmds.addAttr(shader, longName=field, attributeType="double")
                cmds.setAttr(shader+"."+field, value)
            if key in PART:
                # Use a real compound plug for the same orra.part path that
                # the Blender packer reads as an integer material property.
                cmds.addAttr(shader, longName="orra", attributeType="compound", numberOfChildren=1)
                cmds.addAttr(shader, longName="part", parent="orra", attributeType="long",
                             minValue=1, maxValue=8, defaultValue=PART[key])
                cmds.setAttr(shader+".orra.part", PART[key])
                if cmds.getAttr(shader+".orra.part") != PART[key]:
                    raise RuntimeError("Maya lost optional component on " + shader)
            sg = cmds.sets(renderable=True, noSurfaceShader=True, empty=True, name=shader+"SG")
            cmds.connectAttr(shader+".outColor", sg+".surfaceShader", force=True)
            groups[key] = sg
        for lod, level in enumerate((label+"Near", label+"Street")):
            group = cmds.group(empty=True, name=level)
            ntri = 0
            for key, (verts, polys) in casting(lod).items():
                obj = cmds.createNode("transform", name=level+"_"+key, parent=group)
                selection = om.MSelectionList()
                selection.add(obj)
                fn = om.MFnMesh()
                fn.create([om.MPoint(*p) for p in verts], [len(p) for p in polys],
                          [i for p in polys for i in p], parent=selection.getDependNode(0))
                fn.setName(level+"_"+key+"Shape")
                cmds.sets(obj, edit=True, forceElement=groups[key])
                shaders, assignments = fn.getConnectedShaders(0)
                if (fn.numPolygons != len(polys) or len(shaders) != 1 or
                        om.MFnDependencyNode(shaders[0]).name() != groups[key] or
                        len(assignments) != len(polys) or any(i != 0 for i in assignments)):
                    raise RuntimeError("Maya face binding failed for " + obj)
                ntri += sum(fn.getTriangles()[0])
                if soften and key not in ("Apron", "Ink"):
                    cmds.polySoftEdge(obj+".e[*]", angle=soften, constructionHistory=False)
            if ntri > limits[lod]:
                raise RuntimeError((level, ntri))
            print(level, ntri, "triangles")
            cmds.setAttr(group+".visibility", not lod)
        cmds.select(clear=True)
        cmds.file(rename=str(directory / (label+".ma")))
        cmds.file(save=True, type="mayaAscii", force=True)
    finally:
        maya.standalone.uninitialize()
