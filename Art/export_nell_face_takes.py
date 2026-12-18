"""Build four standalone Nell face actions and export their evaluated controls.

blender -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/export_nell_face_takes.py

The original action, scene and armature are never written. The library can
be appended to the face object. Timings and values are authored for Nell.
"""
import math
from pathlib import Path
import sys

ART = Path(__file__).resolve().parent
FPS = 24
PROPS = ("Jaw open", "Lip contact", "Lip pressure", "Lip roll", "Vowel", "Nostrils",
         "Lid aperture.L", "Lid aperture.R", "Lid tension.L", "Lid tension.R",
         "Brow.L", "Brow.R", "Knit.L", "Knit.R", "Cheek.L", "Cheek.R")
LABELS = ("Jaw", "Seal", "Press", "Roll", "Vowel", "Nasal", "RaiseL", "RaiseR",
          "NarrowL", "NarrowR", "ArchL", "ArchR", "KnitL", "KnitR", "CheekL", "CheekR")

# Each breath is one complete cycle. The opening precedes the widest
# flare, then the mouth narrows on exhalation. Matched end holds avoid
# a hitch as the live respiratory oscillator crosses zero.
# Frame, jaw, seal, press, roll, vowel, flare, aperture pair, tension
# pair, brow pair, medial draw pair, cheek pair.
EXHALE = (.33,.07,.09,.19,.20,.36, -.08,-.09,.24,.21, -.04,-.02,.19,.16,.16,.14)
EASE = (.13,.31,.04,.09,.06,.12, -.11,-.09,.10,.08, .01,.03,.05,.04,.06,.04)
SET = (.07,.46,.05,.03,.01,.07, 0,0,.03,.03, 0,0,.02,.02,.02,.02)
TAKES = {
    "Exertion": [
        (0,*EXHALE), (2,*EXHALE),
        (7,.53,.01,.02,.24,.34,.58, -.06,-.07,.23,.20, -.02,.01,.21,.18,.22,.20),
        (12,.69,0,0,.36,.43,.70, -.04,-.06,.19,.17, .02,.04,.17,.15,.18,.17),
        (16,.62,0,.01,.32,.39,.81, -.07,-.08,.21,.20, 0,.02,.20,.17,.20,.19),
        (23,.46,.02,.07,.24,.26,.64, -.13,-.14,.32,.29, -.08,-.06,.27,.22,.29,.25),
        (35,.39,.04,.11,.18,.21,.44, -.11,-.12,.27,.24, -.06,-.04,.23,.20,.21,.19),
        (46,*EXHALE), (48,*EXHALE)],
    "Recovery": [
        (0,*EASE), (2,*EASE),
        (8,.27,.07,.03,.16,.16,.22, -.10,-.08,.09,.07, .03,.06,.04,.04,.06,.05),
        (17,.46,.01,.01,.26,.32,.42, -.04,-.03,.07,.06, .06,.09,.03,.03,.09,.07),
        (22,.41,.01,.02,.25,.27,.48, -.05,-.04,.08,.07, .05,.07,.04,.04,.11,.09),
        (36,.31,.05,.06,.18,.16,.27, -.13,-.11,.14,.12, -.02,.01,.08,.06,.13,.11),
        (50,.19,.19,.08,.12,.09,.15, -.14,-.12,.12,.10, -.01,.02,.06,.05,.08,.06),
        (58,*EASE), (60,*EASE)],
    # Register, refine and hold. A sustained alert never repeats the start.
    "Alert": [
        (0,*SET),
        (3,.11,.23,.03,.06,.04,.12, .26,.22,.03,.02, .11,.08,.04,.04,.03,.02),
        (6,.14,.15,.03,.07,.06,.18, .35,.32,.02,.03, .22,.18,.09,.06,.04,.03),
        (12,.09,.39,.11,.04,.03,.20, .13,.10,.11,.09, .10,.07,.15,.11,.09,.07),
        (21,.06,.55,.15,.02,.01,.14, .04,.02,.15,.13, .04,.03,.19,.14,.11,.09),
        (34,.08,.43,.11,.05,.03,.13, .08,.06,.12,.11, .06,.05,.15,.11,.09,.07)],
    # One short compression. Keep a view of the receiving surface.
    "Landing": [
        (0,*SET),
        (2,.12,.35,.23,.04,.03,.27, -.10,-.09,.29,.25, -.09,-.07,.22,.18,.27,.24),
        (4,.09,.57,.33,.03,.02,.37, -.18,-.16,.42,.37, -.14,-.11,.30,.26,.38,.33),
        (7,.21,.15,.09,.14,.12,.35, -.06,-.05,.21,.17, -.06,-.03,.18,.13,.20,.17),
        (11,.16,.21,.04,.11,.09,.18, .03,.04,.09,.07, .02,.04,.08,.06,.08,.07),
        (16,*SET)]}


def export():
    import bpy
    sys.path.insert(0, str(ART))
    from nell_controls import FACE, path
    from nell_spine import pose_tracks
    if Path(bpy.data.filepath).name != "Nell-Night-Listening.blend":
        raise ValueError("Open the authored Nell-Night-Listening.blend rig")
    rig = bpy.context.scene.objects[FACE].copy()
    rig.animation_data_clear()
    out = ["// Blender face actions from Art/export_nell_face_takes.py", "#pragma once",
           "namespace OrraExpressionData", "{", f"inline constexpr int Fps={FPS};",
           "enum EChannel { "+", ".join(LABELS)+", Count };"]
    library = set()
    for name, keys in TAKES.items():
        rig.animation_data_clear()
        for frame, *row in keys:
            for prop, value in zip(PROPS, row, strict=True):
                limits = rig.id_properties_ui(prop).as_dict()
                if not limits["min"] <= value <= limits["max"]:
                    raise ValueError((name, prop, value))
                rig[prop] = float(value)
                if not rig.keyframe_insert(data_path=path(prop), frame=frame+1, group="Expression"):
                    raise ValueError((name, prop, frame))
        act = rig.animation_data.action
        act.name = "Nell · Face · "+name
        act.use_fake_user = True
        library.add(act)
        curves = {fc.data_path: fc for fc in pose_tracks(rig)}
        ordered = [curves[path(p)] for p in PROPS]
        for fc in ordered:
            for key in fc.keyframe_points:
                key.interpolation = "BEZIER"
                key.handle_left_type = key.handle_right_type = "AUTO_CLAMPED"
            fc.update()
        out.append("inline constexpr float "+name+"[][Count]={")
        for frame in range(keys[-1][0]+1):
            values = [fc.evaluate(frame+1) for fc in ordered]
            if not all(math.isfinite(v) and -1 <= v <= 1 for v in values):
                raise ValueError((name, frame, values))
            out.append("    {"+",".join(f"{v:.6f}f" for v in values)+"},")
        out.append("};")
        print(f"FACE ACTION {act.name} · {len(ordered)} controls × {keys[-1][0]+1} frames")
    bpy.data.libraries.write(str(ART / "Nell-Face-Takes.blend"), library, fake_user=True, compress=True)
    destination = ART.parent / "AliceSlop/Source/AliceSlop/OrraExpressionData.h"
    destination.write_text("\n".join(out+["}", ""]), encoding="utf-8")


if __name__ == "__main__":
    export()
