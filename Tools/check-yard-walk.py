#!/usr/bin/env python3
"""Regression check for Tools/nell-yard-context.sh --walk, a straight 60 Hz take.

Ankle markers are world coordinates before a shared vertical floor fit.
The individual heel and forefoot gaps include that fit in the analysis.
Neither height nor contact duration establishes whether a boot is sliding.
"""
import argparse
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FRAMES = range(720)
STEADY = range(95, 420)
LEGS = (2, 3)
SCHEMA = {"JOINT": 13, "HIPS": 2, "SOLE": 5, "TRUNK": 16, "VIEW": 7, "TREAD": 6, "FOOT": 21}


def read(path):
    records = {k: {} for k in SCHEMA}
    text = path.read_text(errors="replace")
    for line in text.splitlines():
        if any(s in line for s in ("NaNs found on Bounds", "Ensure condition failed:", "Fatal error:")):
            raise ValueError(line)
        m = re.search(r"\bYARD_(JOINT|HIPS|SOLE|TRUNK|VIEW|TREAD|FOOT) (\d+) (.*)", line)
        if not m:
            continue
        kind, frame = m[1], int(m[2])
        values = list(map(float, m[3].split()))
        if len(values) != SCHEMA[kind] or not all(map(math.isfinite, values)):
            raise ValueError(line)
        key = frame
        if kind == "JOINT":
            mode, limb, *values = values
            if mode != 0 or limb not in range(4):
                raise ValueError(line)
            key = frame, int(limb)
        if kind in ("TREAD", "FOOT"):
            limb, *values = values
            if limb not in LEGS:
                raise ValueError(line)
            key = frame, int(limb)
        if key in records[kind]:
            raise ValueError(f"Duplicate {kind} {key}")
        records[kind][key] = values
    for kind, rows in records.items():
        required = {(f, l) for f in FRAMES for l in range(4)} if kind == "JOINT" else set(FRAMES)
        if kind in ("TREAD", "FOOT"):
            required = {(f, l) for f in FRAMES for l in LEGS}
        if rows.keys() != required:
            raise ValueError(f"Expected {len(required)} {kind} records, got {len(rows)}")
    # PLANT is sparse because free heels and idle poses have no walk anchor.
    records["PLANT"] = {}
    for match in re.finditer(r"\bYARD_PLANT (\d+) ([23]) (.*)", text):
        key = int(match[1]), int(match[2])
        dx, dy = map(float, match[3].split())
        if key in records["PLANT"] or not math.isfinite(dx+dy) or key[0] not in FRAMES:
            raise ValueError(match[0])
        records["PLANT"][key] = (dx, dy)
    return records


def check(data):
    joints = data["JOINT"]
    hips, sole, trunk, view = (data[k] for k in ("HIPS", "SOLE", "TRUNK", "VIEW"))
    errors = []

    def require(test, message):
        if not test:
            errors.append(message)

    def peak(label, metric, interval, limit):
        high, frame, leg = max((abs(metric(f, leg)), f, leg) for f in interval for leg in LEGS)
        out = f"{label} {high:.3f} at f{frame} {'L' if leg == 2 else 'R'}"
        print(out)
        require(high <= limit, f"{out} exceeds {limit}")

    # This take travels on world +X. Reorient the comparisons if the route changes.
    require(all(abs(view[f][1]-view[0][1]) < .01 and abs(view[f][2]) < .01 for f in FRAMES),
            "The route changed direction or elevation")
    require(all(abs(hips[f][0]-17.6) < .001 for f in FRAMES), "Hip separation changed")
    require(all(-.05 <= sole[f][0] <= .25 and sole[f][1] >= 0 for f in FRAMES),
            "Lost sole contact or hem penetrated the deck")
    require(all(abs(sole[f][2]-118) <= .1 for f in STEADY), "Expected steady 118 cm/s")
    require(sole[0][2] == sole[479][2] == 0, "Missing start or stop")
    for axis, name, lo, hi in [(1, "pelvis yaw", 9, 15), (2, "pelvis roll", 6, 10)]:
        angles = [trunk[f][axis] for f in STEADY]
        print(f"{name} range {min(angles):.3f} to {max(angles):.3f} deg")
        require(-hi <= min(angles) <= -lo and lo <= max(angles) <= hi,
                f"{name} lost its bilateral excursion")
    require(max(abs(trunk[f][11]) for f in STEADY) < 2, "Sternum rolls with the belt")

    # Lowest point on either side of the boot's instep, after the same
    # vertical correction that was applied to the displayed model.
    tread = data["TREAD"]
    gap = {(f, leg): [z+hips[f][1] for z in tread[f, leg][:2]] for f in FRAMES for leg in LEGS}
    for name, axis in [("lateral", 3), ("vertical", 4)]:
        middle = [sum(tread[f, leg][axis] for leg in LEGS)/2 +
                  (hips[f][1] if axis == 4 else 0) for f in STEADY]
        print(f"hip midpoint {name} excursion {max(middle)-min(middle):.3f} cm")
        if axis == 3:
            require(min(middle) < -4 and max(middle) > 4, "Missing weight shift over each leg")
        else:
            require(1.5 <= max(middle)-min(middle) <= 3.6, "Excessive dip or rigid seat")
    # Allow 1.6 mm above the ordinary 0.9 mm clearance target.
    support = {(f, leg): min(gap[f, leg]) <= .25 for f in FRAMES for leg in LEGS}
    # Contact proxies, recruitment, fascia, arch, tilt, five MTPs, two
    # representative IPs and actual toe-box vertex travel in ankle space.
    for leg in LEGS:
        rows = [data["FOOT"][f, leg] for f in STEADY]
        require(all(0 <= x <= 1 for row in rows for x in row[:10]), "Invalid foot control range")
        require(all(max(row[i] for row in rows) > .25 for i in (0, 6, 7, 8, 9)),
                f"Inactive heel, muscle or fascia on leg {leg}")
        require(any(max(row[1:6]) > .5 and row[0] < .1 for row in rows),
                f"No loaded toe after heel lift on leg {leg}")
        arch = [row[10] for row in rows]
        mtp = [max(row[i] for row in rows) for i in range(12, 17)]
        travel = max(row[19] for row in rows)
        print(f"leg {leg} arch {min(arch):.2f} to {max(arch):.2f} cm, "
              f"MTP peaks {mtp} deg, toe-box travel {travel:.2f} cm")
        require(min(arch) < -.01 and max(arch) > .04, f"Missing arch compression or recoil on leg {leg}")
        require(min(mtp) > 3 and mtp[0]-mtp[4] > 1 and max(mtp) <= 22,
                f"Missing metatarsal articulation on leg {leg}")
        require(max(row[17] for row in rows) > .25 and max(row[18] for row in rows) > .25,
                f"Missing IP flexion on leg {leg}")
        require(.3 < travel < 4, f"Toe motion absent or excessive on leg {leg}")
        # Side-specific extrema of the 192 evaluated Listening samples.
        # Allow 2 deg for the fitted tread and leg solve. The measured
        # heel/forefoot gaps catch an elevated foot even with good angles.
        (x, y), (amin, amax) = (((4.7, -5.3), (22.64, 27.70)) if leg == 2 else
                               ((-2.2, 13.7), (13.00, 17.28)))
        for interval in (range(0, 30), range(473, 720)):
            bends = [joints[f, leg][0] for f in interval]
            depth = max(max(gap[f, leg]) for f in interval)
            stance = max(math.hypot(joints[f, leg][5]-view[f][0]-x, joints[f, leg][6]-view[f][1]-y)
                         for f in interval)
            print(f"leg {leg} idle f{interval.start} max heel/forefoot gap {depth:.2f} cm, "
                  f"knee {min(bends):.1f} to {max(bends):.1f} deg, max ankle XY error {stance:.2f} cm")
            require(depth < .35, f"Unseated idle boot on leg {leg} at f{interval.start}")
            require(stance < 2, f"Idle ankle outside Listening stance on leg {leg} at f{interval.start}")
            require(min(bends) >= amin-2 and max(bends) <= amax+2,
                    f"Resting knee differs from Listening on leg {leg} at f{interval.start}")
    contacts = []
    for leg in LEGS:
        for f in STEADY:
            heel, toe = gap[f, leg]
            if support[f, leg] and not support[f-1, leg]:
                contacts.append((f, leg))
                require(heel < toe, f"Leading heel did not arrive first at f{f} leg {leg}")
            if support[f, leg] and not support[f+1, leg]:
                require(heel > toe, f"Trailing heel remained down at f{f} leg {leg}")
    print("heel arrivals", sorted(contacts))
    require(len(contacts) >= 8, "Missing swing or support phase")
    arrivals = sorted(contacts)
    require(all(left != right and 33 <= b-a <= 38
                for (a, left), (b, right) in zip(arrivals, arrivals[1:])),
            "Heel cadence or alternation changed")
    if contacts:
        # The boot has a curved toe. Use 6.5 mm as a repeatable proxy for
        # rolling down from the 30 mm heel-strike gap. A held toe-up pose
        # makes the knee fold deeply even if the heel marker stays fixed.
        roll = [next((i for i in range(16) if gap[f+i, leg][1] <= .65), 16)
                for f, leg in contacts]
        bend = max((joints[f+i, leg][0], f+i, leg)
                   for f, leg in contacts for i in range(11))
        print(f"forefoot lowering {min(roll)}–{max(roll)} frames, peak receiving knee "
              f"{bend[0]:.2f} deg at f{bend[1]} leg {bend[2]}")
        require(min(roll) >= 2 and max(roll) <= 10, "Walking boot lost its heel-to-sole timing")
        require(bend[0] <= 31, "Excessive knee fold while rolling onto the sole")
    overlap = sum(support[f, 2] and support[f, 3] for f in STEADY)
    print(f"both boots within 2.5 mm of deck {overlap}/{len(STEADY)} frames")
    require(overlap > 0 and all(support[f, 2] or support[f, 3] for f in STEADY),
            "Walk lost continuous support")
    # Evaluate the residual after removing the ankle's own toe and heel
    # rocker. An ankle can advance in world space over a fixed footprint.
    pins = [(math.hypot(*d), f, leg) for (f, leg), d in data["PLANT"].items()
            if support[f, leg]]
    held = {(f, leg) for _, f, leg in pins}
    if pins:
        error, frame, leg = max(pins)
        print(f"peak footprint error {error:.3f} cm at f{frame} leg {leg}, {len(pins)} planted samples")
        require(all(any((f, leg) in held for leg in LEGS) for f in STEADY),
                "Neither boot holds an anchor during a walking step")
        shared = sum(all((f, leg) in held for leg in LEGS) for f in STEADY)
        print(f"both footprints anchored {shared}/{len(STEADY)} frames")
        # Crossing the clearance threshold can precede the actual transfer
        # by a frame or two. Check the old anchor remains until the new one
        # engages and that both boots roll through each transfer together.
        for f, leg in contacts:
            require(any((k, 2) in held and (k, 3) in held for k in range(f, f+3)),
                    f"Missing anchor overlap on heel arrival at f{f} leg {leg}")
        require(all(sum(l == side and f in STEADY for _, f, l in pins) > 100 for side in LEGS),
                "Missing ankle anchor samples under load")
        steady = sorted(d for d, f, l in pins if f in STEADY)
        if steady:
            p95 = steady[math.ceil(.95*len(steady))-1]
            print(f"steady footprint 95th percentile {p95:.3f} cm")
            # The lower-body review budgets 1 mm at steady contact. Allow
            # up to 1 cm on entry and braking while the stance changes.
            require(max(steady) < .1 and error < 1., "Loaded footprint moved too far from its anchor")
    else:
        require(False, "Missing YARD_PLANT telemetry")

    # Count the onset of each wide split. Rolling two boots over stationary
    # soles can give two local maxima a few millimetres apart. Only combine
    # these when BOTH anchors hold throughout and the split stays level.
    split = [joints[f, 2][5]-joints[f, 3][5] for f in FRAMES]
    maxima = [f for f in STEADY if abs(split[f]) > 40 and
              abs(split[f-1]) < abs(split[f]) >= abs(split[f+1])]
    peaks = []
    for f in maxima:
        if peaks and f-peaks[-1] <= 4:
            span = range(peaks[-1], f+1)
            if all((k, leg) in held for k in span for leg in LEGS):
                positions = [split[k] for k in span]
                require(max(positions)-min(positions) < .5, f"Unstable ankle split at f{f}")
                continue
        peaks.append(f)
    print("alternating ankle splits", peaks)
    require(len(peaks) == len(arrivals) and all(
        0 <= k-f <= 2 and (split[k] > 0) == (leg == 2)
        for k, (f, leg) in zip(peaks, arrivals)), "Ankle splits disagree with heel contacts")
    require(len(peaks) >= 8 and all(split[a]*split[b] < 0 and 33 <= b-a <= 38
                                    for a, b in zip(peaks, peaks[1:])), "Stride cadence changed")
    # These thresholds bound regressions in this walk only. They are not
    # anatomical speed limits. Include entry and braking in ankle checks.
    for axis, label, limit in [(5, "ankle forward cm/frame", 8), (6, "ankle sideways cm/frame", 2)]:
        peak(label, lambda f, leg: joints[f, leg][axis]-joints[f-1, leg][axis], FRAMES[1:], limit)
    peak("steady knee deg/frame", lambda f, leg: joints[f, leg][3], STEADY, 7.5)
    peak("braking waist cm/frame", lambda f, leg: joints[f, leg][8]-joints[f-1, leg][8], FRAMES[425:], .95)
    return errors


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", nargs="?", type=Path, default=ROOT / "AliceSlop/Saved/NellYardWalk.log")
    args = parser.parse_args()
    try:
        failures = check(read(args.log))
    except (OSError, ValueError) as exc:
        raise SystemExit(str(exc))
    if failures:
        raise SystemExit("\n".join(failures))
    print("Walk checks passed across 720 frames")
