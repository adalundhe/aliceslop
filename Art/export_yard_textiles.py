"""Export the saved Listening fabric response and the standing lace.

Blender -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/export_yard_textiles.py

Append -- --check to validate both outputs without rewriting either one.
"""
import json
from pathlib import Path
import sys
import zlib

import bpy
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from export_yard_groom import values
from export_yard_yoke import mesh as body
from nell_textiles import FABRICS, LACE


def source(node, socket):
    link, = node.inputs[socket].links
    assert not link.is_muted and not link.from_node.mute
    return link.from_node, link.from_socket.name


def setting(node, name):
    sock = node.inputs[name]
    assert not sock.is_linked, (node.name, name)
    # Shortest decimal that round-trips the stored Blender float.
    return float(str(np.float32(sock.default_value)))


def sample(mat, cloth):
    nodes = mat.node_tree.nodes
    bs = nodes["Principled BSDF"]
    thread, out = source(bs, "Normal")
    assert thread.type == "BUMP" and out == "Normal"
    main, out = source(thread, "Normal")
    assert main.type == "BUMP" and out == "Normal"
    channel, component = source(main, "Height")
    assert channel.type == "SEPARATE_COLOR" and component == "Green"
    bitmap, out = source(channel, 0)
    assert bitmap.image.name == "Cloth_arm.jpg" and out == "Color"
    yarn, output = source(thread, "Height")
    assert yarn.type == "TEX_NOISE" and output == "Factor"
    scale, _ = source(yarn, "Vector")
    assert scale.operation == "MULTIPLY"
    np.testing.assert_allclose(scale.inputs[1].default_value[:], cloth.thread_scale)
    for node in (bitmap, scale):
        uv, out = source(node, 0)
        assert uv.type == "UVMAP" and uv.uv_map == "Rest" and out == "UV"
    # The saved graph can diverge from the initial recipe. Verify its
    # endpoints before assigning the NamedTuple values to this material.
    for label, pair in (("Roughness", cloth.roughness), ("Anisotropic", cloth.anisotropy),
                        ("Sheen Weight", cloth.sheen)):
        mapping, = (n for n in nodes if n.type == "MAP_RANGE" and n.label == label)
        np.testing.assert_allclose([setting(mapping, "To Min"), setting(mapping, "To Max")], pair)
    np.testing.assert_allclose(bs.inputs["Sheen Tint"].default_value[:3], cloth.tint)
    for name, value in (("Specular IOR Level", cloth.specular), ("Sheen Roughness", cloth.sheen_roughness),
                        ("Diffuse Roughness", cloth.diffuse_roughness)):
        np.testing.assert_allclose(setting(bs, name), value)
    np.testing.assert_allclose(setting(main, "Strength"), cloth.brocade_strength)
    np.testing.assert_allclose(setting(thread, "Distance"), cloth.thread_depth)

    def bump(node, height):
        return dict(distance=setting(node, "Distance"), strength=setting(node, "Strength"),
                    filter_width=setting(node, "Filter Width"), height=height, invert=bool(node.invert))

    return dict(brocade=bump(main, bitmap.image.name+"."+component), thread=bump(thread, yarn.label+"."+output))


def chart(mesh):
    assert len(mesh.loops) == 3*len(mesh.polygons)
    assert np.all(values(mesh.polygons, "loop_total", dtype="i") == 3)
    uv = values(mesh.uv_layers["Rest"].data, "uv", 2).astype("d")
    assert np.isfinite(uv).all()
    a, b, c = uv[::3], uv[1::3], uv[2::3]
    x, y = b-a, c-a
    uncharted = x[:, 0]*y[:, 1] == x[:, 1]*y[:, 0]
    return dict(triangles=len(a), zero_uv_area=int(uncharted.sum()))


def check_body_chart(rest, cast, span_cm, name):
    """Compare saved Rest corners to the Yard body chart after GPU packing."""
    pos, normal = cast[:, :3].astype('d'), cast[:, 3:6].astype('d')
    n = normal.reshape(-1, 3, 3).mean(axis=1)
    n /= np.maximum(np.linalg.norm(n, axis=1)[:, None], 1.e-8)
    floor = np.repeat(abs(n[:, 2]) > .59, 3)
    side = np.repeat(abs(n[:, 1]) > abs(n[:, 0]), 3)
    chart = np.column_stack([np.where(floor | side, pos[:, 0], pos[:, 1]),
                             np.where(floor, pos[:, 1], -pos[:, 2])]) / span_cm
    chart = chart.astype('f')
    reference = rest.copy()
    reference[:, 1] = 1. - reference[:, 1]
    np.testing.assert_allclose(chart, reference, atol=1.e-6, rtol=0., err_msg=name)

    # Reproduce OrraSurface and the ProcMesh two half-precision channels.
    def half(x):
        return x.astype('f2').astype('f')

    def collapsed(x):
        a, b, c = x.astype('d').reshape(-1, 3, 2).transpose(1, 0, 2)
        u, v = b-a, c-a
        return int(np.sum(u[:, 0]*v[:, 1] == u[:, 1]*v[:, 0]))

    hi = half(chart)
    reconstructed = hi + half(1024.*(chart-hi))/1024.
    np.testing.assert_allclose(reconstructed, chart, atol=2.e-6, rtol=0., err_msg=name)
    assert collapsed(reconstructed) == 0, name
    print("REST", name, len(chart)//3, "triangles, collapsed at half", collapsed(hi),
          "with residual", collapsed(reconstructed), flush=True)


def mask(mesh):
    # Nell's portrait writer retained the corner order of each material
    # section. Confirm both the first-use order and every welded corner.
    records, tags = body()
    cast = records[(tags & 255) == 4]
    idx = values(mesh.loops, "vertex_index", dtype="i")
    unique, first = np.unique(idx, return_index=True)
    assert len(idx) == len(cast) and len(unique) == len(mesh.vertices)
    assert np.all(np.diff(first) > 0) and np.array_equal(cast[first][idx], cast)
    attr = mesh.attributes[LACE]
    assert attr.domain == "POINT" and attr.data_type == "FLOAT"
    corners = values(attr.data, "value")[idx].reshape(-1, 3)
    assert np.isin(corners, [0., 1.]).all(), "Non-binary lace label"
    assert (corners == corners[:, :1]).all(), "Mixed lace triangle"
    labels = corners[:, 0].astype("u1")
    assert 0 < labels.sum() < len(labels) == 35082
    return labels


def header(labels, crc):
    # Run lengths cover the section in ascending Cotton triangle order.
    offsets = np.r_[0, 1+np.flatnonzero(labels[1:] != labels[:-1]), len(labels)]
    assert np.array_equal(np.repeat(labels[offsets[:-1]], np.diff(offsets)), labels)
    ends = ", ".join(str(i) for i in offsets[1:])
    return f"""// Generated by Art/export_yard_textiles.py from the Standing lace point attribute.
#pragma once
#include "CoreMinimal.h"

namespace OrraNightLace
{{
    inline constexpr int32 Count={len(labels)};
    inline constexpr int32 LaceCount={int(labels.sum())};
    inline constexpr uint32 MaskCRC=0x{crc:08X}u;
    inline constexpr int32 RunEnd[]={{ {ends} }};
    inline constexpr float At(int32 CottonTriangleIndex)
    {{
        if(CottonTriangleIndex<0 || CottonTriangleIndex>=Count)return 0.f;
        bool Lace={"true" if labels[0] else "false"};
        for(int32 End:RunEnd)
        {{
            if(CottonTriangleIndex<End)return Lace?1.f:0.f;
            Lace=!Lace;
        }}
        return 0.f;
    }}
}}
"""


def export():
    path = Path(bpy.data.filepath)
    assert path.name == "Nell-Night-Listening.blend"
    scene = bpy.context.scene
    fabrics, bumps, charts = {}, {}, {}
    records, tags = body()
    spans = {"Jacquard": (2, 28.), "Wine silk": (3, 31.), "Cotton lawn": (4, 15.)}
    for name, cloth in FABRICS.items():
        bodice = scene.objects["body · "+name]
        mat = bodice.active_material
        section, span = spans[name]
        check_body_chart(values(bodice.data.uv_layers["Rest"].data, "uv", 2),
                         records[(tags & 255) == section], span, name)
        fabrics[name] = cloth._asdict()
        bumps[name] = sample(mat, cloth)
        for ob in scene.objects:
            if ob.type == "MESH" and ob.active_material == mat:
                charts[ob.name] = chart(ob.data)
                if name == "Cotton lawn":
                    assert (LACE in ob.data.attributes) == (ob.name == "body · Cotton lawn")
        print("FABRIC", name, bumps[name], flush=True)
    cotton = scene.objects["body · Cotton lawn"]
    nodes = cotton.active_material.node_tree.nodes
    lace = nodes["Light through the flounce"]
    attr, channel = source(lace, "Value")
    assert attr.attribute_name == LACE and channel == "Factor"
    labels = mask(cotton.data)
    crc = zlib.crc32(labels.tobytes())
    stats = dict(triangles=len(labels), lace=int(labels.sum()), placket=int(len(labels)-labels.sum()),
                 crc32=f"{crc:08X}", transmission=setting(lace, "To Max"))
    print("COTTON", stats, "charts", charts, flush=True)
    data = dict(source=path.name, fabrics=fabrics, bumps=bumps, distance_unit="m", lace=stats, charts=charts)
    outputs = [(ART/"Surfaces/NellTextiles.json", json.dumps(data, indent=2, ensure_ascii=False)+"\n"),
               (ART.parent/"AliceSlop/Source/AliceSlop/OrraNightLace.h", header(labels, crc))]
    for output, contents in outputs:
        if "--check" in sys.argv:
            assert output.read_text() == contents, f"Stale {output}"
        elif not output.exists() or output.read_text() != contents:
            output.write_text(contents)
        print("VERIFIED", output)


if __name__ == "__main__":
    export()
