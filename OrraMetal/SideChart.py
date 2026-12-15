"""Dry side skin study. From the repository root, with the engine idle, run

    /Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell-Night-Listening.blend --disable-autoexec -t 2 --python-exit-code 1 -P OrraMetal/SideChart.py -- --cycles-device METAL

Only Saved/OrraMetal/SideStudy receives files. Both PNGs are linear, straight
RGBA8 data, top row first, 1536 x 1024, .25 mm/texel. Use on material 11.
Evaluate four samples per texel before quantization. After reviewing the
study copy the two NellSide*.png outputs together to Art/Surfaces/.
Interpolate mm = 10 * Vertex.p.xyz + float3(0,0,32) BEFORE pose and offsets.
Choose the bank in the fragment, uv = ((mm.x+96)/384 + (mm.y>0 ? .5 : 0),
                                     (1680-mm.z)/256). UV edges are 0 and 1.
NellSideDermis = Fine colour transitions, Patchy moisture, Break up reflected
light, Sebum. NellSideZones = perfusion, relief, dryness, abs(mm.y)/100.
Depth zero is invalid. Fade out at the bank edges, near the sagittal plane
and across 1 to 3 mm depth error. Each bank stores only the outermost skin.
Retain the original Rest chart for facial paint, orbital masks and freckles.
"""
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import zlib

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "Art"
OUT = ROOT / "Saved/OrraMetal/SideStudy"
sys.path.insert(0, str(ART))
from export_yard_groom import head, values
from nell_complexion import BIND, GROUP, REGIONS
from nell_metal import metal

W, H = 3072, 2048
NOISE = ("Fine colour transitions", "Patchy moisture", "Break up reflected light")


def require(condition, message):
    if not condition:
        raise ValueError("Side chart: " + message)


def prefix(name, size):
    # Only the first section of each compressed asset is needed.
    with (ROOT / "AliceSlop/Content/Orra" / name).open("rb") as f:
        require(struct.unpack("<I", f.read(4))[0] >= size, name)
        decoder = zlib.decompressobj()
        data = bytearray()
        while len(data) < size:
            chunk = f.read(65536)
            require(chunk and not decoder.eof, "truncated " + name)
            data.extend(decoder.decompress(chunk, size - len(data)))
        return data


def registration(mesh):
    # NP01 Section.write emits ID, fitted bind and fixed deltas as three arrays.
    # Match Nell.cpp readFace / Nell::load, including first insertion at a seam.
    n, active, fixed = 95735, 67187, 28548
    raw = prefix("nell_performance.orra", 28 + 16*n + 6*fixed)
    require(struct.unpack_from("<4s6i", raw) == (b"NP01", 97, 192, 5, n, active, fixed),
            "expected the Listening Complexion section")
    ids = np.frombuffer(raw, "<u4", n, 28)
    require(len(mesh.vertices) == n and np.array_equal(np.sort(ids), np.arange(n)), "row IDs")
    bind = np.frombuffer(raw, "<f4", 3*n, 28 + 4*n).reshape(n, 3).copy()
    neck = prefix("nell_neck.orra", 16 + 12*n)
    require(struct.unpack_from("<4s3i", neck) == (b"NC01", n, 8, 512), "NC01 layout")
    require(np.array_equal(np.frombuffer(neck, "<f4", 3*n, 16).reshape(n, 3)[ids], bind),
            "NP01 / NC01 bind mismatch")
    delta = np.frombuffer(raw, "<i2", 3*fixed, 28 + 16*n).reshape(fixed, 3)
    bind[active:] += delta.astype("f") * np.float32(.0005)

    points, tags, _ = head()
    corners = points[(tags & 255) == 11, :3]
    idx = values(mesh.loops, "vertex_index", dtype="i")
    require(len(idx) == len(corners) == 3*len(mesh.polygons) and np.unique(idx).size == n,
            "triangle or referenced site count")
    rows = np.empty_like(bind)
    rows[idx] = corners
    require(np.array_equal(rows[idx], corners), "ORR2 / Night corner order")
    groom = prefix("nell_groom.orra", 16 + 12*n)
    require(struct.unpack_from("<4s3i", groom) == (b"NG03", 6, n, len(idx)) and
            np.array_equal(np.frombuffer(groom, "<f4", 3*n, 16).reshape(n, 3), rows),
            "NG03 / ORR2 row correspondence")
    _, first, inverse = np.unique(rows[ids], axis=0, return_index=True, return_inverse=True)
    rows[ids] = bind[first[inverse.ravel()]]
    mm = rows*10
    mm[:, 2] += 32
    require(np.isfinite(mm).all() and np.abs(mm[:, 1]).max() < 100, "side depth range")
    print("Night/ORR2/NG03/NP01/NC01 matched", n, "sites,", len(idx), "corners,",
          n-len(first), "coincident sites,", active, "active,", fixed, "fixed", flush=True)
    return mm, idx.reshape(-1, 3)


def project(mesh):
    mm, triangles = registration(mesh)
    require(all(mesh.attributes[k].domain == "POINT" for k in (BIND, REGIONS, "Sebum")),
            "expected Night point attributes")
    fields = np.column_stack((values(mesh.attributes[BIND].data, "vector", 3),
                              values(mesh.attributes["Sebum"].data, "value"),
                              values(mesh.attributes[REGIONS].data, "vector", 3)))
    require(np.isfinite(fields).all() and fields[:, 3:].min() >= 0 and fields[:, 3:].max() <= 1,
            "invalid Night skin fields")

    # Rasterize at pixel centres. Resolve overlapping auricle folds in fitted
    # space, then interpolate the original (different) 3D dermal coordinates.
    pos = mm[:, [0, 2]].astype("d")
    pos[:, 0] = (pos[:, 0]+96)*8 - .5
    pos[:, 1] = (1680-pos[:, 1])*8 - .5
    p = pos[triangles]
    low = np.maximum(np.ceil(p.min(1)).astype("i"), 0)
    high = np.minimum(np.floor(p.max(1)).astype("i")+1, (W//2, H))
    width, height = (high-low).clip(0).T
    count = width*height
    order = np.argsort(count, kind="stable")
    atlas = np.zeros((H*W, 8), "f")
    depth = atlas[:, 7]
    near = np.full(H*W, np.inf, "f")
    error = 0.
    end = len(order)
    while end and count[order[end-1]]:
        # Bound temporary arrays independently of the number of triangles.
        span = int(count[order[end-1]])
        begin = max(0, end-max(1, 262144//span))
        batch = order[begin:end]
        end = begin
        batch = batch[count[batch] > 0]
        a, b, c = p[batch].transpose(1, 0, 2)
        b, c = b-a, c-a
        det = b[:, 0]*c[:, 1]-b[:, 1]*c[:, 0]
        i, j = np.nonzero((np.arange(span) < count[batch, None]) & (abs(det[:, None]) > 1.e-9))
        face = batch[i]
        y, x = np.divmod(j, width[face])
        x += low[face, 0]
        y += low[face, 1]
        dx, dy = x-a[i, 0], y-a[i, 1]
        u = (dx*c[i, 1]-dy*c[i, 0])/det[i]
        v = (dy*b[i, 0]-dx*b[i, 1])/det[i]
        inside = (u >= -1.e-8) & (v >= -1.e-8) & (u+v <= 1.00000001)
        if not inside.any():
            continue
        tri = triangles[face[inside]]
        weights = np.column_stack((1-u-v, u, v))[inside]
        hit = np.einsum("ij,ijk->ik", weights, mm[tri])
        error = max(error, abs((hit[:, 0]+96)*8-.5-x[inside]).max(),
                    abs((1680-hit[:, 2])*8-.5-y[inside]).max())
        pix = y[inside]*W+x[inside]+(hit[:, 1] > 0)*(W//2)
        d = abs(hit[:, 1]).astype("f")
        np.minimum.at(near, pix, d)
        np.maximum.at(depth, pix, d)
        win = d == depth[pix]
        atlas[pix[win], :7] = np.einsum("ij,ijk->ik", weights[win], fields[tri[win]])
    require(error < .002, "pixel-centre registration")
    valid = depth > .2
    for bank in (0, 1):
        sl = np.s_[:, bank*W//2:(bank+1)*W//2]
        mask = valid.reshape(H, W)[sl]
        d = depth.reshape(H, W)[sl]
        # Anterior to the ear, x 8..36 mm, z 1520..1580 mm.
        patch = np.s_[800:1280, 832:1056]
        region = mask[patch]
        require(region.mean() > .95, "preauricular skin coverage")
        print("bank", bank, "pixels", mask.sum(), "area mm²", mask.sum()/64,
              "depth mm", np.percentile(d[mask], (0, 50, 100)), "patch pixels", region.sum(),
              "patch median depth mm", np.median(d[patch][region]), flush=True)
    print("Overlapping depth >1 mm", np.count_nonzero(depth-near > 1.),
          "max reprojection error px", error, flush=True)
    atlas[~valid] = 0
    depth *= .01
    return atlas.reshape(H, W, 8)


def sample(scene, atlas, response):
    # One disposable UV plane. A nearest, float, non-colour lookup reconstructs
    # the skin coordinate at each texel. Sample the native Night nodes on Metal.
    metal(scene)
    scene.cycles.samples = 1
    mesh = bpy.data.meshes.new("Side sampling plane")
    quad = [(0., 0.), (1., 0.), (1., 1.), (0., 1.)]
    mesh.from_pydata([(x, y, 0.) for x, y in quad], [], [(0, 1, 2, 3)])
    mesh.uv_layers.new(name="Side").data.foreach_set("uv", np.asarray(quad, "f").ravel())
    obj = bpy.data.objects.new("Side sample", mesh)
    scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    mat = bpy.data.materials.new("Sample Night dermis")
    mat.use_nodes = True
    mesh.materials.append(mat)
    tree = mat.node_tree
    tree.nodes.clear()
    node = tree.nodes.new
    link = tree.links.new
    read, write = node("ShaderNodeTexImage"), node("ShaderNodeTexImage")
    for tex, label in ((read, "Side mm"), (write, "Side noise")):
        tex.image = bpy.data.images.new(label, W, H, alpha=True, float_buffer=True, is_data=True)
        tex.image.colorspace_settings.name = "Non-Color"
    read.interpolation = "Closest"
    link(node("ShaderNodeTexCoord").outputs["UV"], read.inputs["Vector"])
    rgba = np.ones((H, W, 4), "f")
    rgba[:, :, :3] = atlas[::-1, :, :3]
    read.image.pixels.foreach_set(rgba.ravel())
    read.image.update()
    combine = node("ShaderNodeCombineXYZ")
    for i, name in enumerate(NOISE):
        ref, = (n for n in response.nodes if n.label == name)
        require(ref.bl_idname == "ShaderNodeTexNoise" and
                ref.inputs["Vector"].links[0].from_node.attribute_name == BIND,
                "unexpected noise source " + name)
        noise = node("ShaderNodeTexNoise")
        for key in ("noise_dimensions", "noise_type", "normalize"):
            if hasattr(ref, key):
                setattr(noise, key, getattr(ref, key))
        for pin in ref.inputs:
            if pin.name != "Vector" and pin.enabled:
                require(not pin.is_linked, "linked noise setting " + pin.name)
                noise.inputs[pin.name].default_value = pin.default_value
        link(read.outputs["Color"], noise.inputs["Vector"])
        link(noise.outputs["Fac"], combine.inputs[i])
    emit = node("ShaderNodeEmission")
    link(combine.outputs[0], emit.inputs["Color"])
    link(emit.outputs[0], node("ShaderNodeOutputMaterial").inputs["Surface"])
    tree.nodes.active = write
    bpy.context.view_layer.update()
    result = bpy.ops.object.bake(type="EMIT", use_clear=True, margin=0, uv_layer="Side")
    require("FINISHED" in result, "Cycles emission bake")
    write.image.pixels.foreach_get(rgba.ravel())
    rgba = rgba[::-1]
    valid = atlas[:, :, 7] > 0
    require(np.isfinite(rgba).all() and np.all(rgba[valid, 3] > .5), "missing Metal samples")
    atlas[:, :, :3] = rgba[:, :, :3]
    atlas[~valid, :3] = .5
    for x in (0, W//2):
        patch = atlas[800:1280, x+832:x+1056]
        sigma = patch[patch[:, :, 7] > 0, :3].std(0, dtype="d")
        print("Preauricular noise sigma", x, sigma, flush=True)
        require(np.all(sigma > .01), "flat side fields")


def integrate(atlas):
    # Average four area samples on one surface. A deeper fold does not
    # share colour, thickness or roughness with the overlying ear.
    result = np.zeros((H//2, W//2, 8), "f")
    samples = [atlas[y::2, x::2] for y in range(2) for x in range(2)]
    front = np.maximum.reduce([a[:, :, 7] for a in samples])
    count = np.zeros_like(front)
    for values in samples:
        depth = values[:, :, 7]
        use = (depth > 0) & (front-depth <= .01)
        count += use
        np.add(result, values, out=result, where=use[:, :, None])
    result /= np.maximum(count[:, :, None], 1)
    result[count == 0, :3] = .5
    require(np.all((result[:, :, 7] > 0) == (front > 0)), "lost coverage")
    require(np.abs(front-result[:, :, 7]).max() <= .01, "mixed two depths")
    print("Valid quarter-millimetre cells", np.count_nonzero(count), flush=True)
    return result


def png(path, data):
    def chunk(kind, payload):
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind+payload))
    raw = np.rint(data.clip(0., 1.)*255.).astype("u1")
    if path.name == "NellSideZones.png":
        error = np.abs(raw[:, :, 3]/255.-data[:, :, 3]).max()*100.
        print("Max depth quantization error mm", error, flush=True)
        require(error < .197, "depth encoding")
    h, w, _ = raw.shape
    rows = np.pad(raw.reshape(h, w*4), ((0, 0), (1, 0)))
    header = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                     chunk(b"IDAT", zlib.compress(rows.tobytes(), 4)) + chunk(b"IEND", b""))


def main():
    require(Path(bpy.data.filepath).resolve() == ART/"Nell-Night-Listening.blend", "Listening file")
    origin = bpy.context.scene
    mesh = origin.objects["head · Complexion"].data
    nodes = mesh.materials[0].node_tree.nodes
    require(nodes["Principled BSDF"].inputs["Normal"].links[0].from_node == nodes[GROUP],
            "unbound Night skin response")
    atlas = project(mesh)
    scene = bpy.data.scenes.new("Dry side study")
    try:
        bpy.context.window.scene = scene
        sample(scene, atlas, nodes[GROUP].node_tree)
    finally:
        bpy.context.window.scene = origin
        bpy.data.scenes.remove(scene)
    atlas = integrate(atlas)
    OUT.mkdir(exist_ok=True, parents=True)
    with TemporaryDirectory(dir=OUT) as staging:
        paths = [Path(staging)/name for name in ("NellSideDermis.png", "NellSideZones.png")]
        png(paths[0], atlas[:, :, :4])
        png(paths[1], atlas[:, :, 4:])
        for path in paths:
            path.replace(OUT/path.name)
    print("Dry side charts", OUT, flush=True)


if __name__ == "__main__":
    main()
