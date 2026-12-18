"""Export Nell's evaluated Listening or Glove skirt in actor space, including the bow.

Blender -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/export_yard_skirt.py
Blender -b Art/Nell-Night-Glove.blend --threads 2 --python-exit-code 1 -P Art/export_yard_skirt.py

Add -- --check to compare every frame against an existing export. Never save
the scene. NS01 uses the yoke clip layout, one shared position at each seam.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_glove_stage import STAGE
from export_yard_groom import ROOT, SCENE, values

MATERIALS = {2: "Jacquard", 3: "Wine silk", 4: "Cotton lawn", 7: "Patinated brass", 8: "Moonstone"}
LAYERS = {2: 57340, 3: 36694, 4: 7752, 5: 2814, 6: 3950, 7: 3235}


def mesh():
    raw = (ROOT / "cast.orra").read_bytes()
    if raw[:4] == b"ORZ1":
        raw = zlib.decompress(raw[8:])
    assert raw[:4] == b"ORR2"
    offset = 8
    for _ in range(struct.unpack_from("<I", raw, 4)[0]):
        name, part, n, flags = struct.unpack_from("<32s16sII", raw, offset)
        offset += 56
        if (name.rstrip(b"\0"), part.rstrip(b"\0")) == (b"nell", b"skirt"):
            assert flags & 1 and n % 3 == 0
            pts = np.frombuffer(raw, "<f4", n*10, offset).reshape(n, 10)
            tags = np.frombuffer(raw, "<u2", n//3, offset+40*n).repeat(3)
            return pts[:, :3], tags
        offset += 40*n + (2*(n//3) if flags & 1 else 0) + (8*n if flags & 2 else 0)
    raise ValueError("Missing Nell skirt")


def sections():
    points, tags = mesh()
    assert set(tags & 255) == MATERIALS.keys()
    parts, poses, layers = [], [], []
    for k, material in MATERIALS.items():
        ob = SCENE.objects["skirt · "+material]
        assert any(m.type == "ARMATURE" and m.show_viewport for m in ob.modifiers)
        loops = values(ob.data.loops, "vertex_index", dtype="i")
        mask = (tags & 255) == k
        assert len(loops) == mask.sum() and len(np.unique(loops)) == len(ob.data.vertices)
        rest = np.empty((len(ob.data.vertices), 3), dtype="<f4")
        motion = np.empty(len(rest), dtype="u1")
        rest[loops] = points[mask]
        motion[loops] = tags[mask] >> 8
        assert np.array_equal(rest[loops], points[mask]), material
        assert np.array_equal(motion[loops], tags[mask] >> 8), material
        parts.append(ob)
        poses.append(rest)
        layers.append(motion)
    bind, first, index = np.unique(np.concatenate(poses), axis=0, return_index=True, return_inverse=True)
    index = index.ravel()
    layer = np.concatenate(layers)
    assert np.array_equal(layer[first][index], layer)
    ids, counts = np.unique(layer[first], return_counts=True)
    assert dict(zip(ids, counts)) == LAYERS
    print("SKIRT", len(bind), "sites", len(index), "Blender vertices", LAYERS, flush=True)
    return parts, bind, first, index, layer[first]


def export():
    frames, suffix = {
        "Nell-Night-Listening": (range(97, 289), ""),
        "Nell-Night-Glove": (range(1, 169), "_glove"),
    }[Path(bpy.data.filepath).stem]
    assert SCENE.render.fps / SCENE.render.fps_base == 24.
    if suffix == "_glove":
        assert (SCENE.frame_start, SCENE.frame_end) == (frames.start, frames.stop-1)
        # Preserve all drivers and the armature. Skip unrelated geometry.
        for ob in SCENE.objects:
            if ob.type in ("MESH", "CURVE", "CURVES") and not ob.name.startswith("skirt · "):
                ob.hide_viewport = True
    parts, bind, first, index, layers = sections()
    # Glove holds the skirt in a single armature pose. Evaluate the full
    # range to prove this before storing that pose once.
    held = suffix == "_glove"
    output = bytearray(struct.pack("<4siii", b"NS01", len(bind), frames.start, 1 if held else len(frames)))
    output += bind.astype("<f4").tobytes()
    worst = 0.
    for frame in frames:
        SCENE.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        posed = []
        for ob in parts:
            sample = ob.evaluated_get(graph)
            assert len(sample.data.vertices) == len(ob.data.vertices)
            m = 100.*STAGE @ np.asarray(sample.matrix_world)[:3]
            vertices = values(sample.data.vertices, "co", 3)
            posed.append(vertices @ m[:, :3].T + m[:, 3])
        xyz = np.concatenate(posed)
        delta = np.rint((xyz[first]-bind)*1000)
        assert np.isfinite(xyz).all() and abs(delta).max() <= 32767, (frame, abs(delta).max())
        err = np.linalg.norm(xyz-(bind+.001*delta)[index], axis=1).max()
        assert err < .005, (frame, err)
        worst = max(worst, err)
        if frame == frames.start:
            start = delta
            travel = np.zeros(len(bind))
        if held:
            assert np.array_equal(start, delta), f"Glove skirt moved at f{frame}, export the full clip"
        np.maximum(travel, np.linalg.norm(delta-start, axis=1), out=travel)
        if frame == frames.start or frame % 24 == 0:
            print("SKIRT", frame, "max weld + quantization error mm", worst*10, flush=True)
        if not held or frame == frames.start:
            output += delta.astype("<i2").tobytes()
    for layer in LAYERS:
        moved = np.count_nonzero(travel[layers == layer])
        print("SKIRT motion", layer, "moving sites", moved, "max excursion mm",
              .01*travel[layers == layer].max(), flush=True)
        if not held:
            assert moved > 0, f"No evaluated motion in layer {layer}"
    path = ROOT / f"nell_skirt{suffix}.orra"
    if "--check" in sys.argv:
        raw = path.read_bytes()
        assert struct.unpack_from("<I", raw)[0] == len(output) and zlib.decompress(raw[4:]) == output
    else:
        path.write_bytes(struct.pack("<I", len(output))+zlib.compress(output, 4))
    print("SKIRT verified", path, len(output), "raw bytes", flush=True)


if __name__ == "__main__":
    export()
