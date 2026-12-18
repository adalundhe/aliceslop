"""Inspect a receipted static light survey in Maya standalone, without touching an open scene."""
from collections import defaultdict
import json
import math
import os
import pathlib
import sys

from ReadSurvey import Survey, VERTEX, require, transform
import maya.standalone


def maya_xyz(point):
    return transform(point, "maya")


def prepare(survey, destination):
    from maya import cmds
    from maya.api import OpenMaya as om

    cmds.file(new=True, force=True)
    cmds.currentUnit(linear="cm")
    cmds.upAxis(axis="y")
    cmds.undoInfo(state=False)
    cmds.loadPlugin("mtoa", quiet=True)
    cmds.colorManagementPrefs(edit=True, cmEnabled=True)
    for attr, value in (("width", survey.width), ("height", survey.height),
                        ("pixelAspect", 1.), ("deviceAspectRatio", survey.width / survey.height)):
        cmds.setAttr("defaultResolution." + attr, value)
    camera, shape = cmds.camera(name="StreetSurvey", focalLength=survey.lens_mm,
                                horizontalFilmAperture=36 / 25.4,
                                verticalFilmAperture=(36 / 25.4) * survey.height / survey.width,
                                horizontalFilmOffset=survey.shift[0] * 36 / 25.4,
                                verticalFilmOffset=survey.shift[1] * 36 / 25.4,
                                nearClipPlane=2, farClipPlane=100000)
    r, u, f = map(maya_xyz, survey.axes)
    e = maya_xyz(survey.eye)
    cmds.xform(camera, worldSpace=True, matrix=[*r, 0, *u, 0, *(-x for x in f), 0, *e, 1])
    cmds.setAttr(shape + ".renderable", 1)
    selection = om.MSelectionList()
    selection.add(shape)
    path = selection.getDagPath(0)
    cam = om.MFnCamera(path)
    left, right, bottom, top = cam.getRenderingFrustum(survey.width / survey.height)
    inv = path.inclusiveMatrixInverse()

    def project(p):
        q = om.MPoint(*maya_xyz(p)) * inv
        t = -cam.nearClippingPlane / q.z
        return (q.x*t-left)/(right-left), (q.y*t-bottom)/(top-bottom)

    count, peak = survey.check_camera(project)
    outputs = {}
    for name in ("OrraAlbedo", "OrraRoughness", "OrraEmission"):
        reader = cmds.shadingNode("aiUserDataColor", asUtility=True, name=name + "Reader")
        cmds.setAttr(reader + ".colorAttrName", name, type="string")
        outputs[name] = reader + ".outColor"

    groups = {}
    def assign(mat, faces):
        if mat not in groups:
            m = cmds.shadingNode("standardSurface", name=f"StreetMaterial{mat}", asShader=True)
            group = cmds.sets(name=m+"Assignment", renderable=True, noSurfaceShader=True, empty=True)
            cmds.connectAttr(m+".outColor", group+".surfaceShader", force=True)
            cmds.setAttr(m+".base", 1.)
            cmds.connectAttr(outputs["OrraAlbedo"], m+".baseColor")
            cmds.connectAttr(outputs["OrraRoughness"]+"R", m+".specularRoughness")
            cmds.connectAttr(outputs["OrraEmission"], m+".emissionColor")
            cmds.setAttr(m+".emission", 1.)
            if mat == 44:
                cmds.setAttr(m+".metalness", .82)
            if mat in (45, 48):
                cmds.setAttr(m+".transmission", 1.)
                cmds.setAttr(m+".thinWalled", 1)
                cmds.setAttr(m+".specularIOR", 1.333 if mat == 48 else 1.52)
            groups[mat] = group
        cmds.sets(faces, forceElement=groups[mat])

    # Retain exact vertex values as Arnold colour sets. Materials remain
    # editable native shading graphs. Do not collapse coincident panels.
    polygons = vertices = labels = 0
    worst_cm = 0.
    for ordinal, (p, v, ib) in enumerate(survey.pages()):
        rows = list(VERTEX.iter_unpack(v))
        local = p["relativeCm"]
        positions = [maya_xyz([a+b for a, b in zip(row, local)]) for row in rows]
        indices = ib.cast("I")
        require(max(indices) < len(rows), "Bad mesh index")
        triangles = len(indices) // 3
        wind = [i for a,b,c in zip(indices[::3], indices[1::3], indices[2::3]) for i in (a,c,b)]
        mesh = om.MFnMesh()
        parent = mesh.create([om.MPoint(*pt) for pt in positions], [3] * triangles, wind)
        dag = om.MFnDagNode(parent)
        dag.setName(f"Block{ordinal:04d}_L{p['lod']}")
        obj = dag.child(0)
        mesh = om.MFnMesh(obj)
        name = mesh.fullPathName()
        require(mesh.numPolygons == triangles and mesh.numVertices == len(rows), "Maya retessellated a page")
        have = mesh.getPoints()
        for i, src in enumerate(positions):
            actual = have[i]
            worst_cm = max(worst_cm, abs(actual.x-src[0]), abs(actual.y-src[1]), abs(actual.z-src[2]))
        ids = list(range(len(rows)))
        live = set(indices)
        counts, order = mesh.getVertices()
        require(len(order) == len(wind) and all(n == 3 for n in counts), "Face topology changed")
        require(all(sorted(order[i:i+3]) == sorted(wind[i:i+3]) for i in range(0,len(wind),3)),
                "Face membership changed")
        mesh.setVertexNormals([om.MVector(*maya_xyz(row[4:7])) for row in rows], ids)
        mesh.setUVs([r[12] for r in rows], [r[13] for r in rows])
        mesh.assignUVs(counts, order)
        cmds.setAttr(name + ".aiExportColors", 1)
        channels = {"OrraAlbedo": lambda r: r[8:11], "OrraRoughness": lambda r: (r[7],)*3,
                    "OrraEmission": lambda r: tuple(c*max(0.,r[11]) for c in r[8:11])}
        for key, values in channels.items():
            cmds.polyColorSet(name, create=True, colorSet=key, representation="RGB", clamped=False)
            cmds.polyColorSet(name, currentColorSet=True, colorSet=key)
            mesh = om.MFnMesh(obj)
            colors = [om.MColor((*values(r), 1.)) for r in rows]
            mesh.setColors(colors, key, om.MFnMesh.kRGB)
            mesh.assignColors(order, key)
            flat = mesh.getColors(key)
            values_seen = mesh.getVertexColors(key)
            for i in range(0, len(rows), max(1, len(rows)//64)):
                want = values(rows[i])
                seen = values_seen[i] if i in live else flat[i]
                require(max(abs(want[j]-seen[j]) for j in range(3)) < 1e-4,
                        f"Lost {key} on page {ordinal} vertex {i} want {want} read {seen} flat {flat[i]}")
        materials = defaultdict(list)
        start = 0
        for i in range(triangles):
            face = [int(rows[x][3]) for x in wind[3*i:3*i+3]]
            require(face[0] == face[1] == face[2], "Mixed face labels")
            if i+1 == triangles or int(rows[wind[3*i+3]][3]) != face[0]:
                materials[face[0]].append(f"{name}.f[{start}:{i}]")
                start = i+1
        for label, faces in materials.items():
            assign(label, faces)
        mesh = om.MFnMesh(obj)
        shaders, membership = mesh.getConnectedShaders(0)
        group_names = [om.MFnDependencyNode(o).name() for o in shaders]
        for i, slot in enumerate(membership):
            require(slot >= 0 and group_names[slot] == groups[int(rows[wind[i*3]][3])], "Material slot drift")
        polygons += mesh.numPolygons
        vertices += mesh.numVertices
        labels += len(membership)
    require(polygons == labels == survey.triangles and vertices == survey.vertices, "Lost geometry")
    require(worst_cm <= .005, "Vertex displacement")
    # Per-light metadata remains in the submitted units. This model is
    # for inspection of surfaces, aperture, colour and relative placement.
    for i, entry in enumerate(survey.data["lamps"]):
        lamp = cmds.createNode("transform", name=f"GasSource{i:04d}")
        s = cmds.createNode("pointLight", name=f"GasSource{i:04d}Shape", parent=lamp)
        cmds.setAttr(s + ".color", *map(float, survey.data["gasRGB"]), type="float3")
        cmds.setAttr(s + ".decayRate", 2)
        cmds.setAttr(s + ".intensity", float(entry[3]*survey.data["gasPower"]))
        cmds.connectAttr(lamp + ".instObjGroups[0]", "defaultLightSet.dagSetMembers", nextAvailable=True)
        actual = cmds.getAttr(s + ".color")[0]
        require(math.dist(actual, survey.data["gasRGB"]) < 1.e-5 and
                math.isclose(cmds.getAttr(s + ".intensity"), entry[3]*survey.data["gasPower"], rel_tol=1.e-6),
                "Emitter colour or gain changed")
        cmds.xform(lamp, worldSpace=True, translation=maya_xyz(entry))
        require(math.dist(cmds.xform(lamp, query=True, ws=True, translation=True), maya_xyz(entry)) < .001,
                "Emitter position changed")
    summary = dict(survey=survey.digest, receipt=survey.data["receipt"], maya=cmds.about(version=True),
                   metresPerUnit=.01, triangles=polygons, vertices=vertices, labelled=labels,
                   groups=sorted(groups), lamps=len(survey.data["lamps"]), peakCm=worst_cm,
                   cameraProbes=count, peakPixels=peak)
    cmds.file(rename=str(destination))
    cmds.file(save=True, type="mayaBinary")
    destination.with_suffix(".json").write_text(json.dumps(summary, indent=2) + "\n")
    print("MAYA_SURVEY", summary, flush=True)


if __name__ == "__main__":
    survey = Survey(sys.argv[1])
    destination = pathlib.Path(sys.argv[2]).resolve()
    require(destination.suffix == ".mb" and not destination.exists() and
            not destination.with_suffix(".json").exists(), "Expected a new Maya study")
    maya.standalone.initialize(name="python")
    try:
        prepare(survey, destination)
    finally:
        maya.standalone.uninitialize()




