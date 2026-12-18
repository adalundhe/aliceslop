"""Blender -b Art/Nell-Night-Listening.blend -P Art/export_yard_neck.py

NC01 stores the seven cervical weights and the rigid head share in original
Complexion vertex order. The NP01 bind position authenticates each row after
Unreal reverses the animation's moving/static permutation.
"""
from pathlib import Path
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_performance import ROOT, SCENE, Section, groom_fits, head
from nell_cervical import SEGMENTS


def export(target=None):
    points, tags, _ = head()
    mask = (tags & 255) == 11
    skin = Section("Complexion", points, tags, mask, groom_fits(), neutral=True)
    assert skin.size == 95735 and np.array_equal(skin.index, np.arange(skin.size))
    names = SEGMENTS[:-1] + ["head"]
    assert names == ["neck"] + ["cervical.%02d" % i for i in range(6, 0, -1)] + ["head"]
    groups = {skin.obj.vertex_groups[k].index: i for i, k in enumerate(names)}
    weights = np.zeros((skin.size, len(names)))
    for v in skin.obj.data.vertices:
        for g in v.groups:
            if g.group in groups:
                weights[v.index, groups[g.group]] = g.weight
    units = np.rint(weights * 512.).astype("<u2")
    assert np.array_equal(units / 512., weights) and np.all(units.sum(1) == 512)
    assert np.all(units.max(0) > 0)
    for part in ("Vermilion", "Cornea", "Skin"):
        obj = SCENE.objects["head · " + part]
        group = obj.vertex_groups["head"].index
        assert all(any(g.group == group and g.weight == 1. for g in v.groups)
                   for v in obj.data.vertices), part
    bind = skin.bind.astype("<f4")
    # Measure against the legacy height rule after applying the same
    # bind registration and the Free motion gate used by OrraFlex.
    loops = np.empty(len(skin.obj.data.loops), dtype="i")
    skin.obj.data.loops.foreach_get("vertex_index", loops)
    motion = np.empty(skin.size, dtype="i")
    motion[loops] = tags[mask] >> 8
    jaw = np.clip(152. - .5 * bind[:, 0], 148., 154.) - 3.2
    t = np.clip((bind[:, 2] - 142.2) / (jaw - 142.2), 0., 1.)
    old = (1. - t*t*(3. - 2.*t)) * (motion == 0)
    new = 1. - weights[:, -1]
    print("NC01", len(bind), "rows", (new > 0).sum(), "flexible", (new == 0).sum(),
          "head-only", ((old > 0) & (new == 0)).sum(), "analytic-only",
          ((old == 0) & (new > 0)).sum(), "newly recruited")
    print("Weight delta > 0.1", (abs(new-old) > .1).sum(), "max", abs(new-old).max(),
          "support count", (units > 0).sum(0))
    raw = (struct.pack("<4siii", b"NC01", len(bind), 8, 512) +
           bind.tobytes() + units.tobytes())
    encoded = struct.pack("<i", len(raw)) + zlib.compress(raw, 6)
    assert zlib.decompress(encoded[4:]) == raw
    (target or ROOT / "nell_neck.orra").write_bytes(encoded)


if __name__ == "__main__":
    export()
