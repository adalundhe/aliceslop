"""Create and resample the Maya 2027 ground roll on the fitted locomotion rig.

A separate carrier is inert at bind. Keeping it above the pelvis lets
the animator change travel independently of the folded spine. All
motion is keyed locally. No world, film or previous pose is loaded.
"""

import argparse
import hashlib
import itertools
import json
import math
import struct
from pathlib import Path

from roll_channels import CONTROL, CURL, draw
from roll_keys import ANGLES, FRAMES, LOAD, NAME, TRAVEL


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fitted(path):
    doc = json.loads(path.read_text())
    (record,) = doc["resources"]
    assert record["id"] == "Nell" and doc["name"] == "SkeletonBind"
    data = record["values"]
    links = [
        ("travel", None, (0.0, 0.0, 0.0)),
        ("collect", "travel", (0.0, 0.0, 0.0)),
        ("wheel", "collect", (0.0, 0.0, 0.0)),
        ("hipCentre", "wheel", tuple(data["hipCentreCm"])),
    ]

    def link(j, p):
        offset = tuple(float(x - y) for x, y in zip(data[j + "Cm"], data[p + "Cm"]))
        links.append((j, p, offset))

    for child, parent in [
        ("waist", "hipCentre"),
        ("lumbar", "waist"),
        ("ribs", "lumbar"),
        ("neck", "ribs"),
        ("head", "neck"),
        ("headTail", "head"),
    ]:
        link(child, parent)
    for side in ("left", "right"):
        for suffix, parent in [
            ("Clavicle", "ribs"),
            ("Shoulder", side + "Clavicle"),
            ("Elbow", side + "Shoulder"),
            ("Wrist", side + "Elbow"),
            ("HandTail", side + "Wrist"),
            ("Hip", "hipCentre"),
            ("Knee", side + "Hip"),
            ("Ankle", side + "Knee"),
            ("BootTail", side + "Ankle"),
        ]:
            link(side + suffix, parent)
    assert {k + "Cm" for k, p, j in links[3:]} == set(data)
    return links


def tracks():
    data = dict(ANGLES)
    data.update({"travel.translateX": TRAVEL, "collect.translateZ": LOAD})
    for name, curve in CONTROL.items():
        data[NAME + "." + name] = curve
    for i, (a, b, gain) in enumerate(CURL):
        data[NAME + ".spine" + str(i)] = [(u, v * gain) for u, v in draw(a, b)]
    return data


def make(cmds, path, links):
    if path.exists():
        raise FileExistsError(path)
    cmds.file(new=True, force=True)
    cmds.currentUnit(time="ntscf", linear="cm", angle="deg")
    cmds.upAxis(axis="z", rotateView=True)
    cmds.playbackOptions(minTime=1, maxTime=1 + FRAMES, animationStartTime=1, animationEndTime=1 + FRAMES)
    for name, parent, local in links:
        joint = name not in ("travel", "collect", "wheel")
        j = cmds.createNode(
            "joint" if joint else "transform", name=name, **({"parent": parent} if parent else {})
        )
        assert j == name
        cmds.setAttr(j + ".translate", *local, type="double3")
        if not joint:
            if name == "wheel":
                cmds.setAttr(j + ".rotatePivot", *links[3][2], type="double3")
            continue
        cmds.setAttr(j + ".radius", 1.15 if "Tail" not in name else 0.66)
        cmds.setAttr(j + ".segmentScaleCompensate", False)
    controls = cmds.createNode("transform", name=NAME)
    for plug, points in tracks().items():
        if plug.startswith(controls + "."):
            cmds.addAttr(controls, longName=plug.split(".")[1], attributeType="double", keyable=True)
        assert points[0][0] == 0 and points[-1][0] == FRAMES
        assert all(x[0] < y[0] for x, y in itertools.pairwise(points))
        for f, value in points:
            tangent = "flat" if f in (0, FRAMES) or plug.startswith(controls + ".") else "auto"
            if 0 < f < FRAMES:
                index = next(j for j, (t, v) in enumerate(points) if t == f)
                if value in (points[index - 1][1], points[index + 1][1]):
                    tangent = "flat"
            cmds.setKeyframe(plug, time=f + 1, value=value, inTangentType=tangent, outTangentType=tangent)
    n = cmds.createNode("plusMinusAverage", name="spinalCompression")
    for i in range(len(CURL)):
        cmds.connectAttr(NAME + ".spine" + str(i), n + ".input1D[" + str(i) + "]")
    cmds.addAttr(controls, longName="fold", attributeType="double", keyable=True)
    cmds.connectAttr(n + ".output1D", controls + ".fold")
    cmds.currentTime(1)
    # Export only the hierarchy and authoring channels. Full UI saves embed
    # two MEL script nodes that cannot be part of an Orra motion asset.
    cmds.addAttr(controls, longName="clipEndFrame", attributeType="long", defaultValue=FRAMES + 1)
    cmds.setAttr(controls + ".clipEndFrame", FRAMES + 1, lock=True)
    cmds.select("travel", controls, hierarchy=True)
    cmds.file(
        str(path),
        type="mayaAscii",
        exportSelected=True,
        force=True,
        channels=True,
        constructionHistory=True,
        constraints=True,
        expressions=False,
    )
    # A scene may omit the up axis when it agrees with the local user
    # preference. Make it explicit for import into a Y-up Maya session.
    raw = path.read_bytes()
    if b"upAxis -ax" not in raw and b"upAxis -axis" not in raw:
        pos = raw.index(b"currentUnit ")
        end = raw.index(b";", pos) + 1
        path.write_bytes(raw[:end] + b'\nupAxis -ax "z";' + raw[end:])


def sample(cmds, om, an, links):
    assert cmds.currentUnit(q=True, time=True) == "ntscf" and cmds.currentUnit(q=True, linear=True) == "cm"
    assert cmds.upAxis(q=True, axis=True) == "z"
    assert not cmds.ls(type="script")
    end = cmds.getAttr(NAME + ".clipEndFrame")
    assert end == FRAMES + 1 and max(cmds.keyframe("travel.translateX", q=True, timeChange=True)) == end
    cmds.playbackOptions(minTime=1, maxTime=end, animationStartTime=1, animationEndTime=end)
    assert set(cmds.ls(type="joint")) == {k for k, _, _ in links[3:]}
    for joint, parent, base in links:
        assert (cmds.listRelatives(joint, parent=True) or [None]) == [parent]
        if joint not in ("travel", "collect"):
            raw = cmds.getAttr(joint + ".translate")[0]
            assert max(abs(x - y) for x, y in zip(raw, base)) < 0.00001, (joint, raw, base)
    curves = {}
    for plug in tracks():
        src = cmds.listConnections(plug, s=True, d=False) or []
        if len(src) != 1 or cmds.nodeType(src[0]) not in ("animCurveTA", "animCurveTU", "animCurveTL"):
            raise ValueError("Missing single authored curve on " + plug)
        selected = om.MSelectionList()
        selected.add(src[0])
        c = an.MFnAnimCurve(selected.getDependNode(0))
        if (
            c.numKeys < 2
            or abs(c.input(0).asUnits(om.MTime.uiUnit()) - 1) > 1.0e-6
            or abs(c.input(c.numKeys - 1).asUnits(om.MTime.uiUnit()) - 1 - FRAMES) > 1.0e-6
        ):
            raise ValueError("Timing interval " + plug)
        curves[plug] = c
    scalar = list(CONTROL) + ["fold"]
    frames = []
    prior = {}
    for i in range(1 + 2 * FRAMES):
        f = 1 + 0.5 * i
        t = om.MTime(f, om.MTime.uiUnit())
        cmds.currentTime(f)
        for plug, curve in curves.items():
            v = cmds.getAttr(plug)
            y = curve.evaluate(t)
            if ".rotate" in plug:
                y = math.degrees(y)
            if not math.isfinite(v + y) or abs(v - y) > 0.00002:
                raise ValueError((plug, f, v, y))
        local = []
        for j, parent, base in links[3:]:
            # Controllers are artist handles. Fold the complete travel,
            # lift and pivot into the pelvis root at each subframe.
            plug = j + (".worldMatrix[0]" if j == "hipCentre" else ".matrix")
            m = om.MTransformationMatrix(om.MMatrix(cmds.getAttr(plug)))
            q = m.rotation(asQuaternion=True)
            v = m.translation(om.MSpace.kTransform)
            r = (q.x, q.y, q.z, q.w)
            if j in prior and sum(x * y for x, y in zip(prior[j], r)) < 0:
                r = tuple(-x for x in r)
            prior[j] = r
            assert 1 - 1.0e-6 < sum(x * x for x in r) < 1 + 1.0e-6
            local.append([v.x, v.y, v.z, *r])
        phase = {n: cmds.getAttr(NAME + "." + n) for n in scalar}
        assert all(math.isfinite(v) and -1.0e-5 <= v <= 1.00001 for v in phase.values())
        # Keep the unwrapped turn. Travel comes directly from the engine's
        # extracted root translation, including on the receiving interval.
        phase["rotate"] = cmds.getAttr("wheel.rotateY") / 360.0
        frames.append((local, phase))
    return frames


def encode(rows):
    payload = bytearray()
    for pose, shape in rows:
        for v in pose:
            payload.extend(struct.pack("<7f", *v))
        payload.extend(struct.pack(f"<{len(shape)}f", *shape.values()))
    return bytes(payload)


def main(root, bind, mode, source):
    if not __debug__:
        raise RuntimeError("Validation requires Python assertions")
    root.mkdir(parents=True, exist_ok=True)
    scene = root / (NAME + ".ma") if mode == "create" else source
    if mode != "create" and not scene.is_file():
        raise FileNotFoundError(scene)
    if mode != "verify":
        for asset in ("Authored.bin", "Clip.json"):
            if (root / asset).exists():
                raise FileExistsError(root / asset)

    import maya.standalone

    maya.standalone.initialize(name="python")
    import maya.api.OpenMaya as om
    import maya.api.OpenMayaAnim as anim
    from maya import cmds

    try:
        links = fitted(bind)
        cmds.evaluationManager(mode="off")
        if mode == "create":
            make(cmds, scene, links)
        else:
            cmds.file(str(scene), open=True, force=True, executeScriptNodes=False)
        first = sample(cmds, om, anim, links)
        cmds.file(new=True, force=True)
        cmds.file(str(scene), open=True, force=True, executeScriptNodes=False)
        second = sample(cmds, om, anim, links)
        blob = encode(second)
        if encode(first) != blob:
            a, b = [[x[0] for x in struct.iter_unpack("<f", raw)] for raw in (encode(first), blob)]
            dev = max(abs(x - y) for x, y in zip(a, b))
            print("Peak reopen delta", dev)
            if dev > 1.0e-5:
                raise RuntimeError("Changed after reopen")
        model = {
            "name": NAME,
            "source": digest(scene),
            "bind": digest(bind),
            "hz": 120,
            "frames": len(second),
            "channels": list(second[0][1]),
            "joints": [
                {"name": x, "parent": None if x == "hipCentre" else p, "local": z} for x, p, z in links[3:]
            ],
            "payload": hashlib.sha256(blob).hexdigest(),
        }
        # Prove a dropped control cannot be replaced by a constant or rest sample.
        c = NAME + ".yieldArm"
        (src,) = cmds.listConnections(c, s=True, d=False, plugs=True)
        cmds.disconnectAttr(src, c)
        try:
            sample(cmds, om, anim, links)
        except ValueError as e:
            if not str(e).endswith(c):
                raise
        else:
            raise RuntimeError("Lost control accepted")
        if mode == "verify":
            assert (
                json.loads((root / "Clip.json").read_text()) == json.loads(json.dumps(model))
                and blob == (root / "Authored.bin").read_bytes()
            )
        else:
            with (root / "Clip.json").open("x") as out:
                json.dump(model, out, indent=2)
            with (root / "Authored.bin").open("xb") as out:
                out.write(blob)
        print(
            NAME,
            model["source"],
            len(links[3:]),
            "joints",
            len(tracks()),
            "curves",
            len(model["channels"]),
            "controls",
            len(second),
            "times",
            model["payload"],
            "missing connection refused",
        )
    finally:
        maya.standalone.uninitialize()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Working directory for Clip.json and Authored.bin")
    parser.add_argument("bind", type=Path, help="The registered SkeletonBind.json")
    parser.add_argument(
        "mode",
        choices=["create", "sample", "verify"],
        help="Key a new scene, read an existing scene into a fresh directory, or verify a previous export",
    )
    parser.add_argument("--scene", type=Path, help="Read from a specific Maya scene")
    args = parser.parse_args()
    if args.mode == "create" and args.scene:
        parser.error("create authors a fresh scene in the output directory")
    source = (args.scene or Path(__file__).with_name(NAME + ".ma")).resolve()
    main(args.output.resolve(), args.bind.resolve(), args.mode, source)
