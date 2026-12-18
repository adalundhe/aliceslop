"""Export left-hand controls from the saved Night glove action without posing a new take.

Blender -b Art/Nell-Night-Glove.blend --disable-autoexec --python-exit-code 1 -P Art/export_glove_motion.py

Append -- --verify-rig to evaluate the full scene at every frame and compare
the 19 driven joints with the portable hand response in humanoid_hand.py.
"""
from pathlib import Path
import math
import sys

import bpy

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from humanoid_hand import load, solve
from nell_glove_study import channels, INPUT, FINGERS, POSTURE, FPS, COUNT
from nell_hand_response import OUTPUT
from nell_spine import pose_tracks
from nell_controls import path

DEST = ART.parent / "AliceSlop/Source/AliceSlop/OrraGloveMotion.h"
SOURCE = "Nell-Night-Glove.blend"
DIGITS = ("Thumb", "Index", "Middle", "Ring", "Little")
EFFORT = ("Fist", "Thumb clearance", "Thumb wrap", "Wrist extension", "Wrist deviation",
          "Passive follow", "Cup", "Fan", "Oppose", "Grip", "Uncurl")
ARM = ("Reach", "Swing", "Elbow give", "Curl", "Twist", "Hand settle")
PULLS = ("curl", "FDS", "FDP", "Intrinsic", "Extensor")
TRIMS = ("Spread", "Base", "Middle", "Tip")


def name(key):
    return "".join(word[:1].upper()+word[1:] for word in key.split())


def properties():
    for key in EFFORT:
        yield name(key), INPUT, key
    for key in ARM:
        yield ("ArmCurl" if key == "Curl" else name(key)), POSTURE, key
    for j in PULLS:
        for i, digit in enumerate(DIGITS[1:]):
            yield f"{name(j)}[{i}]", INPUT, digit+" "+j
    for j in TRIMS:
        for i, digit in enumerate(DIGITS):
            if i or j != "Middle":
                yield f"{j}[{i}]", FINGERS, digit+" "+j


def sample(scene):
    if Path(bpy.data.filepath).name != SOURCE or (
            scene.frame_start, scene.frame_end, scene.render.fps/scene.render.fps_base) != (1, COUNT, FPS):
        raise ValueError(f"Expected {SOURCE}, frames 1–{COUNT} at {FPS} Hz")
    tracks = {}
    for obj in (INPUT, FINGERS, POSTURE):
        for fc in pose_tracks(scene.objects[obj]):
            if not fc.mute:
                tracks[obj, fc.data_path] = fc
    mapping = list(properties())
    if {(o, k+".L") for _, o, k in mapping} != {(o, k) for o, a in channels(1).items() for k in a}:
        raise ValueError("Update the export mapping for the changed glove controls")
    output = {}
    key_error = subframe_error = 0.
    authored = [channels(i+1) for i in range(COUNT)]
    for field, obj, label in mapping:
        prop = label+".L"
        fc = tracks[obj, path(prop)]
        data = []
        # The studio action uses horizontal handle offsets of 1/3 frame,
        # so evaluating the cubic at fractional frame time needs no inversion.
        if len(fc.keyframe_points) != COUNT:
            raise ValueError(f"Missing keys on {prop}")
        for i, key in enumerate(fc.keyframe_points):
            if key.interpolation != 'BEZIER' or abs(key.co.x-i-1) > .0001 or max(
                    abs(key.handle_right.x-key.co.x-1/3), abs(key.co.x-key.handle_left.x-1/3)) > .0001:
                raise ValueError(f"Unexpected control timing on {prop} at {i+1}")
            value = fc.evaluate(i+1)
            key_error = max(key_error, abs(value-authored[i][obj][prop]))
            data.append((value, key.handle_left.y, key.handle_right.y))
            if not all(map(math.isfinite, data[-1])) or key_error > 1.e-6:
                raise ValueError(f"Control mismatch at {i+1} on {prop}")
        for i, (a, b) in enumerate(zip(data, data[1:])):
            for u in (.25, .5, .75):
                v = 1-u
                cubic = v*v*v*a[0]+3*v*v*u*a[2]+3*v*u*u*b[1]+u*u*u*b[0]
                subframe_error = max(subframe_error, abs(cubic-fc.evaluate(i+1+u)))
                if subframe_error > .00001:
                    raise ValueError(f"Subframe mismatch on {prop} at {i+1+u}")
        output[field] = data
    print(f"{len(output)} channels x {COUNT} frames, max authored error {key_error:.9g}, "
          f"max subframe error {subframe_error:.9g}", flush=True)
    return output


def verify(scene, output):
    profile = load()
    key_error = driver_error = 0.
    for fr in range(1, COUNT+1):
        scene.frame_set(fr)
        read = {o: {} for o in (INPUT, FINGERS, POSTURE)}
        for field, obj, label in properties():
            prop = label+".L"
            value = output[field][fr-1][0]
            key_error = max(key_error, abs(value-scene.objects[obj][prop]))
            if not math.isfinite(value) or key_error > 1.e-6:
                raise ValueError(f"Control mismatch at {fr} on {prop}")
            read[obj][label] = value
        expected = solve(profile, read[INPUT], read[FINGERS], side="L")
        for joint, target in expected.items():
            actual = scene.objects[OUTPUT][joint+".L"]
            driver_error = max(driver_error, abs(actual-target))
            if not math.isfinite(actual) or driver_error > 1.e-5:
                raise ValueError(f"Finger response mismatch at {fr} on {joint}")
    print(f"{len(output)} channels x {COUNT} frames, max authored/property error {key_error:.9g}, "
          f"max Blender driver error {driver_error:.9g}")


def literal(value):
    if value == 0.:
        return "0.f"
    token = format(value, ".9g")  # Round-trip the native float without curve quantization.
    return token+("f" if "." in token or "e" in token else ".f")


def generate(scene, values):
    out = [
        f"// Generated by Art/export_glove_motion.py from Art/{SOURCE}.",
        "// Left-hand artist controls before closure, tendon response and joint limits.",
        "// Normalized inputs. Negative values on signed controls are intentional.",
        "#pragma once", "", "namespace OrraGloveMotion", "{",
        f"inline constexpr int FirstFrame=1, LastFrame={COUNT}, Fps={FPS};",
        "enum class ECue : int", "{",
    ]
    for mark in sorted(scene.timeline_markers, key=lambda m: m.frame):
        out.append(f"    {name(mark.name)}={mark.frame},")
    out += [
        "};", "struct FSample", "{",
        "    float Fist, ThumbClearance, ThumbWrap, WristExtension, WristDeviation;",
        "    float PassiveFollow, Cup, Fan, Oppose, Grip, Uncurl;",
        "    float Reach, Swing, ElbowGive, ArmCurl, Twist, HandSettle;",
        "    // Index, middle, ring, little.",
        "    float Curl[4], FDS[4], FDP[4], Intrinsic[4], Extensor[4];",
        "    // Thumb first, then the other four. The thumb has no middle joint.",
        "    float Spread[5], Base[5], Middle[5], Tip[5];", "};",
        "", "namespace Detail", "{",
        "struct FKey { float Value, Incoming, Outgoing; };",
        "inline constexpr FKey Keys[][LastFrame-FirstFrame+1] =", "{",
    ]
    curves, assignments = {}, []
    for label, data in values.items():
        track = tuple(data)
        if all(v == track[0][0] for key in track for v in key):
            expr = literal(track[0][0])
        else:
            if track not in curves:
                curves[track] = len(curves)
                out.append("    { // "+label)
                for i in range(0, COUNT, 4):
                    out.append("        "+",".join("{"+",".join(map(literal, key))+"}" for key in track[i:i+4])+",")
                out.append("    },")
            expr = f"Read({curves[track]})"
        assignments.append(f"    Out.{label}={expr};")
    out += [
        "};", "}", "",
        "// Absolute Blender frames. Clamp at both ends and interpolate the controls",
        "// before applying the nonlinear hand response at the playback rate.",
        "inline constexpr FSample AtFrame(double F)", "{",
        "    const double T=F>FirstFrame ? (F<LastFrame ? F-FirstFrame : LastFrame-FirstFrame) : 0.;",
        "    const int A=int(T), B=A<LastFrame-FirstFrame ? A+1 : A;",
        "    const double U=T-A, V=1.-U;",
        "    auto Read=[&](int I)", "    {",
        "        const auto& K=Detail::Keys[I];",
        "        return float(V*V*V*K[A].Value+3.*V*V*U*K[A].Outgoing",
        "                   + 3.*V*U*U*K[B].Incoming+U*U*U*K[B].Value);",
        "    };", "    FSample Out{};", *assignments,
        "    return Out;", "}", "}", "",
    ]
    return "\n".join(out)


if __name__ == "__main__":
    scene = bpy.context.scene
    values = sample(scene)
    if "--verify-rig" in sys.argv:
        verify(scene, values)
    content = generate(scene, values)
    if not DEST.exists() or DEST.read_text() != content:
        DEST.write_text(content)
    print("Verified", DEST)
