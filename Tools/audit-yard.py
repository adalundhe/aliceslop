#!/usr/bin/env python3
"""Audit YARD telemetry, including transitions across movement labels.

python3 Tools/audit-yard.py AliceSlop/Saved/NellYard{Run,Joints,Course}.log
--partial accepts an unfinished capture through its last complete YARD_VIEW.
--csv prints all channel samples instead of ranked text. Redirect to a file if needed.

Derivatives use frame time, never the wall clock of an offline render. A speed
change at f compares f-1 -> f against f -> f+1. A reversal changes sign.
Local quaternion travel is unsigned in the log. Only bend, end-angle and
position channels support signed analysis on the limbs. Trunk speeds use the
rotation vector of the relative orientations, avoiding Euler flips near a tuck.
Movement names use recorded traversal/action states, speed and scripted inputs
from OrraYardFilm.inl. They group samples but never gate the derivatives.
"""
import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
from itertools import groupby
import math
from pathlib import Path
import re
import sys

MODES = "free catch hang climb descend vault mount ladder dismount".split()
PLANS = "refuse mantle step sweep tuck".split()
TAKES = "over-wall descend ladder dry contact gallery wet sequence lane run rig walk-over".split()
JOINTS = ("shoulder elbow wrist", "hip knee ankle")
SIZES = dict(COURSE=8, TRUNK=16, JOINT=13, HIPS=2, VIEW=7, SOLE=5, OVER=3, BRACE=4, PLAN=7, HANG=4)
RECORD = re.compile(r"\bYARD_(\w+) (\d+) (.*)")


def load(path, partial):
    raw = defaultdict(dict)
    flags = set()
    live = False
    with path.open(errors="replace") as log:
        for line in log:
            if "YARD_MOTION live-course-v2 60 " in line:
                live = True
            if "Command Line:" in line:
                flags.update(line.split())
            if "NaNs found on Bounds" in line or "Ensure condition failed:" in line:
                raise ValueError(line.strip())
            m = RECORD.search(line)
            if not m or m[1] not in SIZES:
                continue
            kind, f, fields = m[1], int(m[2]), m[3].split()
            if partial and not line.endswith("\n"):
                break
            if len(fields) != SIZES[kind]:
                raise ValueError(f"f{f} unexpected {kind} record {fields}")
            key = kind
            if kind == "JOINT":
                key += fields.pop(1)
            elif kind in ("BRACE", "OVER"):
                key += fields.pop(0)
            values = tuple(map(float, fields))
            if key in raw[f] or not all(map(math.isfinite, values)):
                raise ValueError(f"f{f} duplicate or nonfinite {key}")
            raw[f][key] = values
    # Mirrors OrraYardFilm.inl. Cuts are explicit YardReset boundaries only.
    if live:
        takes, length = "arcade low-run evasion rail balcony ladder crossing".split(), 480
    else:
        # An explicitly supplied historical log can be inspected as a baseline.
        takes, length = TAKES, 240
    if "-YardContext" in flags:
        takes, length = ["left-plant", "right-plant", "both-plant", "wet"], 210
    else:
        for flag, name in (("-YardClose", "close"), ("-YardRun", "run"), ("-YardRig", "rig")):
            if flag in flags:
                takes = [name]
                break
    expected = length * len(takes)
    count = max((f+1 for f, r in raw.items() if "VIEW" in r), default=0)
    if not count or count > expected or (not partial and (count != expected or len(raw) != count)):
        raise ValueError(f"{count}/{expected} frames with view endpoint. Use --partial for active captures.")
    required = {"VIEW", "TRUNK", "HIPS", "JOINT0", "JOINT1", "JOINT2", "JOINT3"}
    for f in range(count):
        missing = required - raw[f].keys()
        if missing:
            raise ValueError(f"f{f} missing {sorted(missing)}")
        if len({raw[f][f'JOINT{i}'][0] for i in range(4)}) != 1:
            raise ValueError(f"f{f} inconsistent traversal mode")
    return [raw[f] for f in range(count)], takes, length


def movement(r, take, k, plan, previous):
    mode, speed = int(r["JOINT0"][0]), r["JOINT0"][-1]
    if mode == 5 and plan:
        return plan
    if mode:
        return MODES[mode]
    if "SOLE" not in r:
        return "air-up" if previous and r["VIEW"][2] > previous["VIEW"][2] else "air-down"
    if "COURSE" in r:
        _, _, _, low, evade, *_ = r["COURSE"]
        if evade:
            return ("", "step", "roll", "dash")[int(evade)]
        if low:
            return "creep" if speed > 1 else "crouch"
        if take=="crossing" and 335 <= k <= 380:
            return "jump-load"
    if r["SOLE"][3]:
        if take in ("dry", "wet") and k >= 151:
            return "roll" if k < 195 else "burst"
        return "evade"
    if r["SOLE"][4]:
        return "attack"
    if previous and "SOLE" not in previous:
        return "touchdown"
    if (take == "run" and 188 <= k <= 210) or (take == "gallery" and 166 <= k <= 188):
        return "jump-load"
    if speed < 1:
        return "guard/rest" if take in ("contact", "sequence") else "rest"
    if not previous:
        return "accelerate"
    if previous:
        change = speed - previous["JOINT0"][-1]
        if change < -1:
            return "brake"
        if change > 1:
            return "accelerate"
    return "walk" if speed <= 200 else "run"


def orientation(angles):
    # Unreal FRotator intrinsic yaw, pitch, roll. X and Y use the opposite
    # sign to Z in the quaternion convention. Return scalar first.
    p, y, r = (math.radians(a)/2 for a in angles)
    cp, cy, cr = map(math.cos, (p, y, r))
    sp, sy, sr = map(math.sin, (p, y, r))
    return (cr*cp*cy + sr*sp*sy, cr*sp*sy - sr*cp*cy,
            -cr*sp*cy - sr*cp*sy, cr*cp*sy - sr*sp*cy)


def rotation_step(old, new):
    # new * inverse(old), shortest rotation vector in a shared rig frame.
    a, b, c, d = orientation(old)
    w, x, y, z = orientation(new)
    scalar = w*a + x*b + y*c + z*d
    rx = x*a - w*b - y*d + z*c
    ry = y*a - w*c - z*b + x*d
    rz = z*a - w*d - x*c + y*b
    length = math.hypot(rx, ry, rz)
    if length < 1e-12:
        return (0., 0., 0.)
    scale = math.copysign(math.degrees(2*math.atan2(length, abs(scalar)))/length, scalar)
    return (-ry*scale, rz*scale, -rx*scale)


def channels(r):
    """Yield group, channel, value. Position units are cm. Rotation units are degrees."""
    span, floor = r["HIPS"]
    shift = r["JOINT2"][9]
    root = r["VIEW"][:3]
    yield "pelvis", "shift+floor", shift + floor
    yield "pelvis", "world.z", root[2] + shift + floor
    yield "correction", "floor", floor
    yield "correction", "shift", shift
    yield "span", "sockets", span
    for axis, base, eye in zip("xyz", root, r["VIEW"][3:6]):
        yield "root", axis, base
        yield "camera", axis, eye
        yield "relative-camera", axis, eye-base
    yield "view-clearance", "camera-fraction", r["VIEW"][6]
    for i in range(4):
        row = r[f"JOINT{i}"]
        side = "LR"[i % 2]
        names = JOINTS[i//2].split()
        for name, distance in zip(names, row[3:6]):
            yield "travel", side+"."+name, distance
        yield "angle", side+"."+names[1], row[1]
        yield "angle", side+"."+names[2], row[2]
        for axis, pos in zip("xyz", row[6:9]):
            yield "endpoint", side+"."+names[2]+"."+axis, pos + (floor if axis == "z" else 0)
        for axis, value in zip(("pitch", "yaw", "roll"), r["TRUNK"][3*i:3*i+3]):
            yield "trunk", ("hip", "lumbar", "rib", "torso")[i]+"."+axis, value
    for name, value in zip(("L.x", "L.z", "R.x", "R.z"), r["TRUNK"][12:]):
        yield "socket", name, value
    if "SOLE" in r:
        yield "support", "sole", r["SOLE"][0]
        yield "support", "hem", r["SOLE"][1]
    for key, data in r.items():
        if key.startswith("OVER") and data[-1] < 1000:  # 1000 means no vertices over the rail
            yield "clearance", key[4:]+".rail", data[-1]
        if key.startswith("BRACE"):
            yield "clearance", "LR"[int(key[-1])-2]+".wall-gap", data[-1]


@dataclass
class Sample:
    frame: int
    group: str
    name: str
    value: float
    before: float = None
    after: float = None

    @property
    def jump(self):
        return abs(self.after - self.before) if self.before is not None and self.after is not None else None

    @property
    def reversal(self):
        return self.jump is not None and self.group != "travel" and self.before*self.after < 0


def audit(rows, takes, length):
    labels, samples = [], []
    for start in range(0, len(rows), length):
        take, chunk = takes[start//length], rows[start:start+length]
        plans = [r["PLAN"] for r in chunk if "PLAN" in r]
        plan = PLANS[int(plans[0][0])] if plans and plans[0][0] else ""
        if plan == "sweep":
            plan += "-L" if plans[0][1] else "-R"
        prior = {}
        for k, row in enumerate(chunk):
            f = start + k
            labels.append((take, movement(row, take, k, plan, chunk[k-1] if k else None)))
            current = {}
            if k:
                old, new = chunk[k-1]["TRUNK"], row["TRUNK"]
                rotations = iter(v for j in range(0, 12, 3)
                                 for v in rotation_step(old[j:j+3], new[j:j+3]))
            for group, name, value in channels(row):
                x = Sample(f, group, name, value)
                current[group, name] = x
                prev = prior.get((group, name))
                if prev:
                    if group == "travel":
                        # Travel already measures the preceding interval.
                        prev.after = value
                    else:
                        step = next(rotations) if group == "trunk" else value - prev.value
                        x.before = prev.after = step
                if group == "travel" and k:
                    x.before = value
                samples.append(x)
            prior = current  # no derivatives across gaps in conditional support records
    return labels, samples


def peak(records, field="jump"):
    candidates = (x for x in records if getattr(x, field) is not None)
    best = max(candidates, key=lambda x: abs(getattr(x, field)), default=None)
    return "-" if best is None else f"{best.name} {getattr(best, field):.2f}@{best.frame}"


def report(path, labels, samples, expected, length, top, matrix, fps):
    n = len(labels)
    cuts = list(range(length, n, length))
    print(f"\n{path.name}  {n}/{expected} frames at {fps} fps, {4*n} limb records, "
          f"{n-1-len(cuts)} measured intervals, reset frames {cuts}")
    print("Peak changes in velocity at frame f, in degrees/frame or cm/frame. "
          "Travel is unsigned. Reversals use the signed change in measured angles.")
    groups = defaultdict(list)
    names = defaultdict(list)
    summary = defaultdict(lambda: defaultdict(list))
    for x in samples:
        groups[x.group].append(x)
        names[x.group, x.name].append(x)
        summary[labels[x.frame][1]][x.group].append(x)
    print("Take and movement ranges, inclusive")
    for take, frames in groupby(range(n), lambda f: f//length):
        parts = []
        for label, indices in groupby(frames, lambda f: labels[f][1]):
            span = list(indices)
            parts.append(f"{span[0]}-{span[-1]} {label}")
        print(f"  {labels[take*length][0]}  " + " | ".join(parts))
    print("Movement       frames | angle                  | trunk                     | pelvis                 | actual camera     | signed reversals")
    for label, data in summary.items():
        angles = data["angle"]
        print(f"{label:<14} {len(angles)//8:5} | {peak(angles):22} | {peak(data['trunk']):25} | "
              f"{peak(data['pelvis']):22} | {peak(data['camera']):17} | {sum(x.reversal for x in angles)}")
    if matrix:
        print("Each movement, each joint. Peak change of angular travel in deg/frame at frame f")
        joints = [name for group, name in names if group == "travel"]
        print(" "*15 + "".join(f"{name:>12}" for name in joints))
        for label, data in summary.items():
            cells = []
            for joint in joints:
                best = max((x for x in data["travel"] if x.name == joint and x.jump is not None),
                           key=lambda x: x.jump, default=None)
                cells.append(f"{best.jump:.2f}@{best.frame}" if best else "-")
            print(f"{label:15}" + "".join(f"{cell:>12}" for cell in cells))
    print("Per-joint travel, absolute speed p95 and peak, peak change of speed, peak signed reversal (deg/frame)")
    for (group, name), rec in names.items():
        if group != "travel":
            continue
        speeds = sorted(x.before for x in rec if x.before is not None)
        p95 = speeds[math.ceil(.95*len(speeds))-1] if speeds else 0
        signed = names.get(("angle", name), ())
        print(f"  {name:11} {p95:6.2f}  {peak(rec, 'before'):22} {peak(rec):22} "
              f"{peak(x for x in signed if x.reversal) if signed else 'unsigned only'}")
    print("Ranges, cm except camera fraction. Free running can include both boots above the surface.")
    for (group, name), rec in names.items():
        if group not in ("support", "clearance", "view-clearance", "span", "correction"):
            continue
        low, high = min(rec, key=lambda x: x.value), max(rec, key=lambda x: x.value)
        print(f"  {name:17} {len(rec):4} samples  {low.value:8.3f}@{low.frame} .. "
              f"{high.value:8.3f}@{high.frame}  below zero {sum(x.value < 0 for x in rec)}")
    for group in ("reversal", "angle", "travel", "pelvis", "correction", "trunk", "socket",
                  "endpoint", "camera", "relative-camera", "root", "support", "clearance", "view-clearance"):
        rec = groups["angle" if group == "reversal" else group]
        ranked = sorted((x for x in rec if x.jump is not None and x.jump > 1e-6
                         and (group != "reversal" or x.reversal)), key=lambda x: -x.jump)
        if not ranked:
            continue
        print(f"{group}  {len(ranked)} nonzero changes, top {min(top,len(ranked))}")
        for x in ranked[:top]:
            f = x.frame
            phase = "→".join(key for key, _ in groupby(labels[i][1] for i in range(f-1, f+2)))
            print(f"  f{f:<4} {f/fps:6.3f}s {labels[f][0]:11} {phase:28} "
                  f"{x.name:16} {x.before:+7.2f} → {x.after:+7.2f}  Δ {x.jump:6.2f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("logs", nargs="*", type=Path,
                        default=[Path(__file__).resolve().parents[1]/"AliceSlop/Saved/NellYardCourse.log"])
    parser.add_argument("--top", type=int, default=5)
    parser.add_argument("--partial", action="store_true")
    parser.add_argument("--matrix", action="store_true", help="include movement by joint peak table")
    parser.add_argument("--csv", action="store_true")
    args = parser.parse_args()
    if args.top < 1:
        parser.error("--top must be positive")
    if args.csv:
        writer = csv.writer(sys.stdout)
        writer.writerow("file frame seconds take movement group channel value incoming outgoing delta reversal".split())
    for path in args.logs:
        try:
            rows, takes, length = load(path, args.partial)
            fps=60 if length in (210,480) else 30
            labels, samples = audit(rows, takes, length)
        except (ValueError, OSError, IndexError) as error:
            parser.error(f"{path} {error}")
        if args.csv:
            for x in samples:
                writer.writerow((path.name, x.frame, x.frame/fps, *labels[x.frame], x.group, x.name, x.value,
                                 x.before, x.after, x.jump, int(x.reversal)))
        else:
            report(path, labels, samples, len(takes)*length, length, args.top, args.matrix, fps)


if __name__ == "__main__":
    main()
