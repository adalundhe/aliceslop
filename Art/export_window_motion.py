"""Rebuild the 24 Hz yard animation library, without changing the .blend file.

Blender -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 -P Art/export_window_motion.py

Tools/nell-night.sh shoots Window from Listening 140..199. Nell-Night.blend
is the separate dialogue performance. Nell-Night-Live.blend is unkeyed.
"""
import math
from pathlib import Path
import sys

import bpy

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_controls import FACE, POSTURE, BODY, path
from nell_fixation import Fixation
from nell_spine import BASIS, pose_tracks

DEST = ART.parent / "AliceSlop/Source/AliceSlop/OrraWindowData.h"
SOURCE = "Nell-Night-Listening.blend"
HAND = "Nell · Hand effort"
BREATH = "Nell · Recovery record"
TARGET = "Nell · Gaze target"
FIRST, LAST, FPS = 97, 288, 24
CUES = {"Watch · Arch": "Watch", "Locate · Stair": "Locate",
        "Still the buckle": "Buckle", "Load the left foot": "LoadLeft",
        "Listen · Stair": "Listen", "Wait": "Wait"}


def name(label):
    """Preserve animator labels, including tendon abbreviations like FDS."""
    words = label.split()
    result = "".join(w[0].upper()+w[1:] for w in words)
    if not result.isidentifier():
        raise ValueError(label)
    return result


def fields(scene):
    """Source all controls, even animator trims that are constant in this take."""
    result = {}
    for source in (FACE, POSTURE, HAND, BODY, BREATH):
        obj = scene.objects[source]
        # Listening mutes the older Wisp/Tip tracks after the groom bake.
        curves = {fc.data_path: fc for fc in pose_tracks(obj) if not fc.mute}
        for label, value in obj.items():
            if not isinstance(value, float) or label.startswith("_"):
                continue
            paired = label.endswith((".L", ".R"))
            key = label[-1]+"."+name(label[:-2]) if paired else name(label)
            if key in result:
                raise ValueError(f"Overlapping control name {key}")
            result[key] = obj, label, curves.get(path(label))
    return result


def rotation(out, prefix, matrix):
    # World +Y is left on the Blender rig, right in Unreal. Blender XYZ
    # Euler order maps to FRotator(pitch=-Y, yaw=-Z, roll=X).
    x, y, z = matrix.to_quaternion().to_euler("XYZ")
    for key, angle in zip(("PitchDeg", "YawDeg", "RollDeg"), (-y, -z, x)):
        out[prefix+key] = math.degrees(angle)


def record(scene):
    controls = fields(scene)
    body, face, target = (scene.objects[n] for n in (BODY, FACE, TARGET))
    solver = Fixation(face, body)
    basis = BASIS.to_matrix().to_4x4()
    data = []
    worst = 0.
    for frame in range(FIRST, LAST+1):
        scene.frame_set(frame)
        # Read the actual keyed tracks. Drivers such as Look across and
        # gaze convergence require the dependency graph after frame_set.
        values = {}
        for key, (obj, label, fc) in controls.items():
            values[key] = fc.evaluate(frame) if fc else float(obj[label])
            if fc and abs(values[key] - obj[label]) > .0001:
                raise ValueError(f"{frame} {key} differs from evaluated action")
        head = body.pose.bones["head"]
        world = body.matrix_world
        cranial = (world @ head.matrix @ head.bone.matrix_local.inverted()
                   @ world.inverted() @ face.matrix_world)
        rotation(values, "Head", basis.inverted() @ cranial)
        for label, bone in (("Pelvis", "pelvis"), ("Rib", "thoracic.01")):
            pb = body.pose.bones[bone]
            rotation(values, label, basis.inverted() @ world @ pb.matrix
                     @ pb.bone.matrix_local.inverted() @ world.inverted() @ basis)
        aim = target.matrix_world.translation
        for axis, distance in zip("XYZ", basis.inverted() @ aim):
            values["Target"+axis+"Cm"] = distance * (-100 if axis == "Y" else 100)
        check = solver.aim(aim)
        for key, value in check.items():
            worst = max(worst, abs(value-values[name(key)]))
        for suffix, (pivot, pole, _, _) in solver.eyes.items():
            side = suffix[1]+"."
            globe = face.pose.bones["Globe"+suffix]
            posed = globe.matrix @ globe.bone.matrix_local.inverted()
            rotation(values, side+"Eye", posed)
            # Measure the target from each orbit in cranial space, using
            # the same bind pivot as the native fixation constraints.
            direction = (cranial.inverted() @ aim - pivot).normalized()
            values[side+"AimYawDeg"] = -math.degrees(math.atan2(direction.y, direction.x))
            values[side+"AimPitchDeg"] = math.degrees(math.asin(direction.z))
            # The pupil's UV centroid is slightly off the globe pole. Rotate
            # it to check that the articulated mesh follows the solved ray.
            pupil = posed.to_quaternion() @ pole
            if values[side+"Blink"] < .01 and (pupil-direction).length > .0001:
                raise ValueError(f"Pupil aim mismatch at {frame} {side}: {pupil} {direction}")
        if not all(map(math.isfinite, values.values())):
            raise ValueError(f"Invalid value in frame {frame}")
        data.append(values)
        if (frame-FIRST) % FPS == 0:
            print(f"Window sample {frame} / {LAST}", flush=True)
    if worst > .0001:
        raise ValueError(f"Fixation controls disagree with evaluated head by {worst}")
    print(f"Validated both globe aims; largest native control difference {worst:.8f}")
    return data


def literal(x):
    if x == 0:
        return "0.f"
    text = format(x, ".9g")
    return text+("f" if "." in text or "e" in text else ".f")


def emit(data, markers, target=DEST):
    columns = {key: [row[key] for row in data] for key in data[0]}
    common = [k for k in columns if "." not in k]
    paired = [k[2:] for k in columns if k.startswith("L.")]
    assert sorted(paired) == sorted(k[2:] for k in columns if k.startswith("R."))
    lines = [
        "// Generated by Art/export_window_motion.py from Art/"+SOURCE+".",
        "// Recorded controls from the Listening take. The separate Night dialogue",
        "// and unkeyed Live rig are intentionally excluded. No implicit looping.",
        "// Native control values are dimensionless. Deg = Unreal FRotator degrees,",
        "// Cm = actor-space cm. Head is absolute relative to the body bind facing.",
        "// Eye rotates the bound globe and includes offset from its UV pupil centre",
        "// and blink. Aim measures the target direction in the posed head frame.",
        "#pragma once", '#include "OrraNightCurve.h"', "", "namespace OrraWindow", "{",
        f"inline constexpr int FirstFrame={FIRST}, LastFrame={LAST}, Fps={FPS};",
        "inline constexpr int WindowFirst=140, WindowLast=199;",
        "enum class ECue : int", "{",
    ]
    for frame, cue in sorted(markers):
        lines.append(f"    {cue}={frame},")
    lines += ["};", "constexpr float CueSeconds(ECue Cue) { return (int(Cue)-FirstFrame)/float(Fps); }", ""]
    for struct, members in (("FSide", paired), ("FSample", common)):
        lines += ["struct "+struct, "{"]
        for i in range(0, len(members), 5):
            lines.append("    float "+", ".join(members[i:i+5])+";")
        if struct == "FSample":
            lines.append("    FSide L, R;")
        lines += ["};", ""]
    lines += ["// Each moving channel has its own range. Constant trims require no table entries.",
              "namespace Detail", "{", "inline constexpr unsigned short Keys[][LastFrame-FirstFrame+1]={"]
    expressions = []
    varying = 0
    largest_error = 0.
    for key, values in columns.items():
        low, high = min(values), max(values)
        if high-low < 1e-7:
            expr = literal(values[0])
        else:
            step = (high-low)/65535
            packed = [round((x-low)/step) for x in values]
            largest_error = max(largest_error, max(abs(low + q*step-x) for x,q in zip(values,packed)))
            lines.append("    { // "+key)
            for j in range(0, len(values), 24):
                lines.append("        "+",".join(map(str, packed[j:j+24]))+",")
            lines.append("    },")
            expr = f"{literal(low)} + {literal(step)}*Read({varying})"
            varying += 1
        expressions.append(f"    Out.{key} = {expr};")
    lines += ["};", "}", "", "// Absolute Blender frame. Preserve the original keys and bounded subframe motion.",
              "inline FSample AtFrame(float Frame)", "{",
              "    const FOrraNightCurve Curve(double(Frame)-FirstFrame,LastFrame-FirstFrame+1);",
              "    auto Read=[&](int I)", "    {",
              "        const auto& K=Detail::Keys[I];",
              "        return Curve.Read([&](int J){return float(K[J]);});", "    };",
              "    FSample Out{};", *expressions, "    return Out;", "}", "",
              "inline FSample Sample(float Seconds) { return AtFrame(FirstFrame+Seconds*Fps); }",
              "inline FSample Window(float Seconds)", "{",
              "    const float F=WindowFirst+Seconds*Fps;",
              "    return AtFrame(F>WindowFirst ? (F<WindowLast ? F : WindowLast) : WindowFirst);",
              "}", "} // namespace OrraWindow", ""]
    print(f"{len(columns)} channels, {varying} moving, max quantization error {largest_error:.7f}")
    target.write_text("\n".join(lines))
    print(target, target.stat().st_size, "bytes")


if __name__ == "__main__":
    s = bpy.context.scene
    assert Path(bpy.data.filepath).name == SOURCE
    assert (s.frame_start, s.frame_end, s.render.fps/s.render.fps_base) == (FIRST, LAST, FPS)
    assert s.objects["Nell · Attention"]["Mode"] == "Take"
    markers = [(m.frame, CUES[m.name]) for m in s.timeline_markers if m.name in CUES]
    assert len(markers) == len(CUES)
    samples = record(s)
    emit(samples, markers)
