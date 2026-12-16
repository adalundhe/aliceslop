"""Graph Editor controls for an original Orra performance. Run with Maya mayapy.

Read the actual evaluated Maya plugs and compare with MFnAnimCurve, including
half frames. Endpoints which join another motion must be at rest. A normalized
span lets the engine use the same curves on a changing physical trajectory.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import uuid


class Phrase:
    def __init__(self, name, node, namespace, channels, *, returns=True, frames=60):
        self.name = name
        self.node = node
        self.namespace = uuid.UUID(namespace)
        self.channels = channels
        if not isinstance(frames, int) or frames < 1:
            raise ValueError("A Maya phrase needs a positive whole number of frames")
        self.frames = frames
        self.count = 2 * frames
        self.ends = {0, self.count} if returns else {0}

    def create(self, cmds, path):
        if path.exists():
            raise FileExistsError(path)
        cmds.file(new=True, force=True)
        cmds.currentUnit(linear="cm", angle="deg", time="ntscf")
        cmds.playbackOptions(animationStartTime=1, animationEndTime=(1 + self.frames), minTime=1, maxTime=(1 + self.frames))
        node = cmds.createNode("transform", name=self.node)
        for attribute in ("translate", "rotate", "scale"):
            for axis in "XYZ":
                cmds.setAttr(node + "." + attribute + axis, keyable=False, lock=True)
        cmds.setAttr(node + ".visibility", keyable=False, lock=True)
        for channel, keys in self.channels.items():
            cmds.addAttr(node, longName=channel, attributeType="double", keyable=True)
            plug = node + "." + channel
            for frame, value in keys:
                cmds.setKeyframe(plug, time=frame + 1, value=value, inTangentType="auto", outTangentType="auto")
            for f in (1, (1 + self.frames)):
                cmds.keyTangent(plug, time=(f, f), inTangentType="flat", outTangentType="flat")
        cmds.select(node)
        cmds.currentTime(1)
        cmds.file(rename=str(path))
        cmds.file(save=True, type="mayaAscii", force=True)

    def channels_in_scene(self, cmds, om, anim):
        if cmds.currentUnit(q=True, time=True) != "ntscf" or cmds.currentUnit(q=True, linear=True) != "cm":
            raise ValueError("Expected Maya scene in centimetres at 60 fps")
        if set(cmds.listAttr(self.node, userDefined=True) or []) != set(self.channels):
            raise ValueError("Check the authored channels on " + self.node)
        curves = {}
        for channel in self.channels:
            sources = cmds.listConnections(self.node + "." + channel, s=True, d=False) or []
            if len(sources) != 1 or cmds.nodeType(sources[0]) != "animCurveTU":
                raise ValueError("Missing timing curve " + channel)
            selected = om.MSelectionList()
            selected.add(sources[0])
            curve = anim.MFnAnimCurve(selected.getDependNode(0))
            if curve.numKeys < 3 or abs(curve.input(0).asUnits(om.MTime.uiUnit()) - 1) > 1.e-6 or abs(
                    curve.input(curve.numKeys - 1).asUnits(om.MTime.uiUnit()) - (1 + self.frames)) > 1.e-6:
                raise ValueError("Incomplete timing interval " + channel)
            curves[channel] = curve
        return curves

    def sample(self, om, curve, phase):
        y = curve.evaluate(om.MTime(1 + self.frames * phase, om.MTime.uiUnit()))
        if not math.isfinite(y):
            raise ValueError("Non-finite Maya key")
        return struct.unpack("<f", struct.pack("<f", y))[0]

    def bake(self, cmds, om, curves):
        result = []
        for i in range(self.count + 1):
            frame = 1 + i * .5
            values = {}
            for channel, curve in curves.items():
                y = self.sample(om, curve, i / self.count)
                z = cmds.getAttr(self.node + "." + channel, time=frame)
                if not math.isfinite(z) or abs(z-y) > 5.e-6 or (i in self.ends and abs(z) > 1.e-6):
                    raise ValueError("Curve, connected value or endpoint disagreement in " + channel)
                values[channel] = 0. if i in self.ends else y
            key = "Sample%03d" % i
            result.append({"id": key, "uuid": str(uuid.uuid5(self.namespace, key)), "values": values})
        for name, curve in curves.items():
            rows = [row["values"][name] for row in result]
            err = max(abs(.5 * (a + b) - self.sample(om, curve, (i + .5) / self.count))
                      for i, (a, b) in enumerate(zip(rows, rows[1:])))
            print(name, min(rows), max(rows), "midpoint error", err)
        return {"version": 1, "name": self.name, "fields": {k: "float" for k in self.channels},
                "resources": result}

    def run(self):
        ap = argparse.ArgumentParser(description=__doc__)
        ap.add_argument("--scene", required=True, type=Path)
        ap.add_argument("--resource", required=True, type=Path)
        mode = ap.add_mutually_exclusive_group()
        mode.add_argument("--create", action="store_true", help="Initialize a new scene, reopen and export")
        mode.add_argument("--check", action="store_true", help="Compare opened scene with the recorded export")
        args = ap.parse_args()
        import maya.standalone
        maya.standalone.initialize(name="python")
        try:
            from maya import cmds
            from maya.api import OpenMaya as om, OpenMayaAnim as anim
            if args.create:
                self.create(cmds, args.scene.resolve())
            cmds.file(str(args.scene.resolve()), open=True, force=True, executeScriptNodes=False, loadReferenceDepth="none")
            curves = self.channels_in_scene(cmds, om, anim)
            data = self.bake(cmds, om, curves)
            body = (json.dumps(data, indent=2, allow_nan=False) + "\n").encode()
            if args.check:
                if body != args.resource.read_bytes():
                    raise ValueError("Stale " + self.name + " resource")
            else:
                args.resource.write_bytes(body)
            # This deletion lives only in the just-reopened, unsaved scene.
            probe = next(iter(self.channels))
            cmds.delete(cmds.listConnections(self.node + "." + probe, s=True, d=False)[0])
            try:
                self.channels_in_scene(cmds, om, anim)
            except ValueError as exc:
                if str(exc) != "Missing timing curve " + probe:
                    raise
                print("Rejected deliberately missing", probe)
            else:
                raise RuntimeError("Accepted a missing curve")
            finally:
                cmds.file(new=True, force=True)
            print(self.name, len(self.channels), "curves", len(data["resources"]), "samples",
                  hashlib.sha256(body).hexdigest())
        finally:
            maya.standalone.uninitialize()

