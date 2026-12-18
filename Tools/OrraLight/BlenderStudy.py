"""Independent Cycles reference of the *static* district, never a game frame."""
import argparse
import json
import math
from pathlib import Path
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

ROOT = Path.cwd()
sys.path[:0] = [str(Path(__file__).resolve().parent), str(ROOT / "Art")]
from ReadSurvey import Survey, require, transform
from nell_metal import metal


def direction(point):
    return Vector(transform(point, "blender"))


def metres(p):
    return .01 * direction(p)


def attach(scene, name, data):
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    return obj


def configure(scene, survey, args):
    width, height = survey.width, survey.height
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    cam = bpy.data.cameras.new("Submitted aperture")
    obj = attach(scene, "Survey camera", cam)
    scene.camera = obj
    r, u, f = map(direction, survey.axes)
    obj.matrix_world = Matrix((r, u, -f)).transposed().to_4x4()
    obj.location = metres(survey.eye)
    cam.type = "PERSP"
    cam.clip_start, cam.clip_end = .02, 1000.
    cam.sensor_fit = "HORIZONTAL"
    cam.sensor_width = 36
    cam.lens = survey.lens_mm
    cam.shift_x, cam.shift_y = survey.shift
    coc = survey.data["viewport"][3]
    cam.dof.use_dof = coc > 0 and not args.pinhole
    cam.dof.focus_distance = survey.data["focus"][0] * .01
    if coc:
        cam.dof.aperture_fstop = survey.data["eye"][3] * survey.lens_mm * .1 / (2*coc)
    bpy.context.view_layer.update()
    res = survey.check_camera(lambda p: world_to_camera_view(scene, obj, metres(p))[:2])
    scene.cycles.samples = args.samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_min_samples = min(16,args.samples)
    scene.cycles.adaptive_threshold = .0125
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 8
    scene.cycles.diffuse_bounces = 4
    scene.cycles.glossy_bounces = 4
    scene.cycles.transmission_bounces = 6
    scene.cycles.transparent_max_bounces = 16
    scene.cycles.seed = 7301
    scene.cycles.sample_clamp_direct = 0
    scene.cycles.sample_clamp_indirect = 0
    scene.render.film_transparent = False
    return res


def material(tag, optical):
    m = bpy.data.materials.new(f"Original linear substrate {tag}")
    m.use_nodes = True
    tree = m.node_tree
    tree.nodes.clear()
    def node(kind, x, y):
        n = tree.nodes.new("ShaderNode"+kind)
        n.location = (x,y)
        return n
    wire = tree.links.new
    def attribute(name, x, y):
        n = node("Attribute", x, y)
        n.attribute_name = name
        return n
    albedo = attribute("SourceTint", -740, 180).outputs["Color"]
    rough = attribute("Roughness", -740, -130).outputs["Fac"]
    luminous = attribute("Emissive", -740, -420)
    surface = node("BsdfPrincipled", 200, 200)
    if tag in (41,42,43,46,47):
        stem = "Brick" if tag == 42 else "Wood" if tag == 47 else "Street"
        def texture(suffix, y):
            tex = node("TexImage", -1380, y)
            tex.image = bpy.data.images.load(str(ROOT / "Art/Surfaces" / (stem+suffix+".jpg")), check_existing=True)
            tex.extension = "REPEAT"
            return tex
        rgb = texture("_diff", 500)
        gain = node("VectorMath",-1000,510)
        gain.operation = "MULTIPLY_ADD"
        wire(rgb.outputs["Color"], gain.inputs[0])
        gain.inputs[1].default_value = (1.6,)*3
        gain.inputs[2].default_value = (.46,)*3
        multiply = node("VectorMath",-400,375)
        multiply.operation = "MULTIPLY"
        wire(gain.outputs[0], multiply.inputs[0])
        wire(albedo, multiply.inputs[1])
        albedo = multiply.outputs[0]
        if stem != "Wood":
            normal = texture("_nor_dx", 0)
            normal.image.colorspace_settings.name = "Non-Color"
            green = node("VectorMath",-1010,-80)
            green.operation = "MULTIPLY_ADD"
            green.inputs[1].default_value = (1,-1,1)
            green.inputs[2].default_value = (0,1,0)
            wire(normal.outputs["Color"], green.inputs[0])
            n = node("NormalMap",-310,-100)
            n.inputs["Strength"].default_value = .56
            wire(green.outputs[0], n.inputs["Color"])
            wire(n.outputs[0], surface.inputs["Normal"])
    wire(albedo, surface.inputs["Base Color"])
    wire(rough, surface.inputs["Roughness"])
    if tag == 44:
        surface.inputs["Metallic"].default_value = .82
    if tag == 48:
        surface.inputs["IOR"].default_value = optical["waterIor"]
        surface.inputs["Transmission Weight"].default_value = 1.
    result = surface.outputs[0]
    if tag == 45:
        # Windows are authored as zero-thickness sheets. Bend neither
        # transmitted axis and retain the dielectric angular reflection.
        ior = optical["glassIor"]
        surface.inputs["IOR"].default_value = ior
        fresnel = node("Fresnel", -225, 640)
        fresnel.inputs["IOR"].default_value = ior
        clear = node("BsdfTransparent", 195, 680)
        glass = node("MixShader", 550, 440)
        surface.inputs["Metallic"].default_value = 1.
        tree.links.remove(surface.inputs["Base Color"].links[0])
        surface.inputs["Base Color"].default_value = (1,1,1,1)
        wire(fresnel.outputs[0], glass.inputs[0])
        wire(clear.outputs[0], glass.inputs[1])
        wire(surface.outputs[0], glass.inputs[2])
        result = glass.outputs[0]
    # The power of a registered burner is represented by a matching
    # finite source. Only the visible image of its housing is emissive.
    path = node("LightPath", 450,-310)
    scaled = node("Math", 680, -120)
    scaled.operation = "MULTIPLY"
    wire(path.outputs["Is Camera Ray"], scaled.inputs[0])
    wire(attribute("Housing", 390, -850).outputs["Fac"], scaled.inputs[1])
    strength = node("Math", 880, -160)
    strength.operation = "ADD"
    wire(scaled.outputs[0], strength.inputs[0])
    wire(attribute("SelfLight", 620, -820).outputs["Fac"], strength.inputs[1])
    glow = node("Emission", 1090, -100)
    wire(luminous.outputs["Color"], glow.inputs["Color"])
    wire(strength.outputs[0], glow.inputs["Strength"])
    add = node("AddShader", 1340, 160)
    wire(result, add.inputs[0])
    wire(glow.outputs[0], add.inputs[1])
    wire(add.outputs[0], node("OutputMaterial",1600,120).inputs["Surface"])
    return m


def pages(scene, survey, optical):
    materials = {}
    counters = {}
    peak_m = 0.
    for index, (p, v, ib) in enumerate(survey.pages()):
        vertex = np.frombuffer(v, "<f4").reshape((-1,16))
        indices = np.frombuffer(ib, "<u4").reshape((-1,3))
        require(np.isfinite(vertex).all() and indices.max() < len(vertex), "Invalid mesh")
        tags = vertex[:,3]
        triangles = indices[:,[0,2,1]].copy().astype("i")
        face_tags = tags[triangles]
        require((face_tags == face_tags[:, :1]).all(), "Mixed triangle")
        ids, slots = np.unique(face_tags[:,0].astype("i"), return_inverse=True)
        for tag in ids:
            if int(tag) not in materials:
                materials[int(tag)] = material(int(tag), optical)
        mesh = bpy.data.meshes.new(f"Static{index:04d}_L{p['lod']}")
        for tag in ids:
            mesh.materials.append(materials[int(tag)])
        pos_m = ((vertex[:,:3] + np.array(p["relativeCm"])) * (.01,-.01,.01)).astype("f")
        mesh.vertices.add(len(vertex))
        mesh.vertices.foreach_set("co", pos_m.ravel())
        mesh.loops.add(triangles.size)
        mesh.loops.foreach_set("vertex_index", triangles.ravel())
        mesh.polygons.add(len(triangles))
        mesh.polygons.foreach_set("loop_start", np.arange(0,triangles.size,3, dtype="i"))
        mesh.polygons.foreach_set("material_index", slots.astype("i").ravel())
        mesh.polygons.foreach_set("use_smooth",np.ones(len(triangles),dtype=bool))
        mesh.update(calc_edges=True)
        coords = np.empty_like(pos_m)
        mesh.vertices.foreach_get("co",coords.ravel())
        peak_m = max(peak_m,float(np.max(np.abs(coords-pos_m))))
        require(len(mesh.polygons)==len(triangles), "Triangle loss")
        for value, n in zip(ids,np.bincount(slots.ravel())):
            counters[int(value)] = counters.get(int(value),0)+int(n)
        normal = (vertex[:,4:7]*(1,-1,1)).astype("f")
        mesh.normals_split_custom_set_from_vertices(normal.tolist())
        uv = vertex[:,12:14].copy()
        uv *= np.where(tags == 42,.4,.34)[:,None]
        flags = (tags == 41) & (vertex[:,15] == -3)
        uv[flags] = vertex[flags,12:14]*(1.61,1.73)
        mesh.uv_layers.new(name="SurfaceUV").data.foreach_set("uv",uv[triangles].ravel())
        def scalar(name, x):
            attr = mesh.attributes.new(name,"FLOAT","POINT")
            attr.data.foreach_set("value",np.asarray(x, dtype="f").ravel())
        def rgba(name, rgb):
            attr = mesh.color_attributes.new(name,"FLOAT_COLOR","POINT")
            attr.data.foreach_set("color",np.column_stack([rgb, np.ones(len(vertex),"f")]).astype("f").ravel())
        rgba("SourceTint",vertex[:,8:11])
        rgba("Emissive",vertex[:,8:11])
        scalar("Roughness",vertex[:,7])
        glow = np.maximum(vertex[:,11],0)
        burner = (tags==45) & (glow>=2)
        scalar("Housing",np.where(burner,glow,0))
        scalar("SelfLight",np.where(burner,0,glow))
        attach(scene,mesh.name,mesh)
    require(sum(counters.values()) == survey.triangles and peak_m < 1e-5, "Incomplete static scene")
    print("ORIGINAL_MATERIALS", counters, flush=True)
    return counters



def illuminate(scene, survey, optical, only):
    d = survey.data
    world = bpy.data.worlds.new("Outdoor boundary")
    scene.world = world
    world.use_nodes = True
    sky = world.node_tree.nodes.get("Background")
    day = d["climate"][0]
    high = np.array([.18,.25,.39])*(1-day)+np.array([1.08,1.43,1.91])*day
    sky.inputs["Color"].default_value = (*high,1)
    sky.inputs["Strength"].default_value = float(only in ("all","sky"))

    def source(kind, name, xyz, rgb, watts, target=None, size=None):
        lamp = bpy.data.lights.new(name,kind)
        obj = attach(scene,name,lamp)
        obj.location = metres(xyz)
        peak = max(rgb)
        lamp.color = [c/max(1e-9,peak) for c in rgb]
        lamp.energy = watts*peak
        if target is not None:
            obj.rotation_euler = direction(target).to_track_quat("-Z","Y").to_euler()
        if size is not None:
            lamp.shadow_soft_size = size
        return lamp

    if only in ("all","sky"):
        sun = source("SUN", "Incident disc", (0,0,0), d["direct"][:3], math.pi,
                     tuple(-x for x in d["moon"][:3]))
        sun.angle = math.radians(.53)
    if only in ("all","fixtures"):
        # A diffuse plane facing an isotropic emitter receives P/(4pi d²).
        # The renderer expresses incident irradiance divided by pi. Match
        # the far field. Do not emulate the game's near-field attenuation.
        scale = 4 * math.pi**2 * d["gasPower"] / 10000.
        for i, lamp in enumerate(d["lamps"]):
            source("POINT", f"Gas {i:03d}", lamp, d["gasRGB"], lamp[3]*scale,
                   size=.14)  # ORRA survey v1 uses one 14 cm source radius.
        if d["window"][3] > 0:
            # Equivalent Lambertian aperture, oriented into the chamber.
            # Its width and colour come from the submitted window.
            size = d["windowTint"][3]*.02
            area = source("AREA", "Clerestory", d["window"], d["windowTint"][:3],
                          math.pi**2*310*d["window"][3], (0,-1,0))
            area.shape = "SQUARE"
            area.size = size


def display(scene, survey, path):
    # Apply the same fixed exposure, vignetting and DisplayResponse graph
    # to the diagnostic linear image. No auto exposure or denoising.
    src = bpy.data.images.load(str(path.with_suffix(".exr")), check_existing=False)
    w,h = src.size
    require(w == survey.width and h == survey.height and src.channels == 4, "Missing RGBA reference")
    data = np.empty(w*h*4, np.float32)
    src.pixels.foreach_get(data)
    data = data.reshape((h,w,4))
    require(np.isfinite(data).all(), "Invalid reference radiance")
    print("UNMAPPED", np.percentile(data[:,:,:3],[0,1,50,95,99,100]), flush=True)
    rx = (np.arange(w,dtype="f")+.5)/w-.5
    ry = (np.arange(h,dtype="f")+.5)/h-.5
    gain = survey.data["focus"][2]
    for y in range(0,h,64):
        rgb = data[y:y+64,:,:3]
        vignette = 1.-.58*(rx[None,:]**2+ry[y:y+64,None]**2)
        lit = np.maximum(rgb*gain*vignette[:,:,None],0.)
        lum = (lit[:,:,0]*.2126+lit[:,:,1]*.7152+lit[:,:,2]*.0722)[:,:,None]
        curve = (lum+.1115841492)/(lum*(lum+.266333861)+.1162334888)
        neutral = lum*curve
        chroma = (lit-lum)*curve
        extent = chroma.max(axis=2,keepdims=True)
        room = 1.-neutral
        loss = np.maximum(0., extent-.72*room)
        frac = loss**2/np.maximum(1e-12,extent*(.28*room+loss))
        rgb[:] = np.clip(neutral+chroma*(1-frac),0,1)
    output = bpy.data.images.new("Diagnostic display",width=w,height=h,float_buffer=True,alpha=True)
    output.pixels.foreach_set(data.ravel())
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.exposure = 0.
    scene.view_settings.gamma = 1.
    scene.render.dither_intensity = 0.
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_depth = "8"
    scene.render.image_settings.color_mode = "RGB"
    output.save_render(str(path.with_suffix(".png")), scene=scene)


def run():
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--samples", type=int, default=32)
    parser.add_argument("--save",action="store_true")
    parser.add_argument("--pinhole",action="store_true")
    parser.add_argument("--only",choices=("all","fixtures","sky"),default="all")
    parser.add_argument("--validate", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    path = args.output.resolve()
    require(path.suffix=="" and not any(path.with_suffix(e).exists() for e in (".json",".exr",".png",".blend")),
            "A fresh study prefix is required")
    require(1<=args.samples<=1024, "Invalid sample count")
    source = Survey(args.input)
    optical = json.loads((ROOT / "OrraMetal/Resources/OpticalMedia.json").read_text())["resources"][0]["values"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    metal(scene)
    count, error = configure(scene, source, args)
    stats = pages(scene, source, optical)
    illuminate(scene, source, optical, args.only)
    metal(scene)
    bpy.context.view_layer.update()
    if args.save:
        bpy.ops.wm.save_as_mainfile(filepath=str(path.with_suffix(".blend")),compress=True)
    if not args.validate:
        scene.render.image_settings.file_format = "OPEN_EXR"
        scene.render.image_settings.color_mode = "RGBA"
        scene.render.image_settings.color_depth = "32"
        scene.render.image_settings.exr_codec = "ZIP"
        scene.render.filepath = str(path.with_suffix(".exr"))
        bpy.ops.render.render(write_still=True)
        require(scene.cycles.device=="GPU","Metal required")
        display(scene,source,path)
    status = dict(receipt=source.data["receipt"], survey=source.digest, engine=bpy.app.version_string,
                  device="Cycles Metal", geometry="static pages only", mode=args.only,
                  samples=0 if args.validate else args.samples, cameraProbes=count, peakPixels=error,
                  materials=stats, lights=len(bpy.data.lights), aperture=not args.pinhole)
    path.with_suffix(".json").write_text(json.dumps(status, indent=2)+"\n")
    print("CYCLES_STUDY",status,flush=True)


if __name__=="__main__":
    run()

