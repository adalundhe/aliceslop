#!/usr/bin/env python3
"""Compare final Yard garment markers with the evaluated Blender clips.

    python3 Tools/check-nell-yoke.py --self-test hands
    python3 Tools/check-nell-yoke.py listening walk performance strands
    python3 Tools/check-nell-yoke.py --partial AliceSlop/Saved/NellYardListening.log

The camera moves around a +X facing actor in these captures. YARD_HIPS
reports a common vertical correction in cm. Positions are checked only when
the recorded pose is fully weighted. During transitions we check the clock,
gesture, probe coverage and seam agreement. Turn has no NS01 clip. On Hands,
the hand, bodice and belt share the 24 fps Glove clock while the skirt holds
one pose and the gaze and spine continue on their own Listening clock.
"""
import argparse
from collections import defaultdict
from functools import lru_cache
from itertools import combinations
import math
from pathlib import Path
import re
import struct
import sys
import zlib

GAME = Path(__file__).resolve().parents[1] / "AliceSlop"
TAKES = {"Hands": 420, "Walk": 720, "Listening": 720, "Strands": 300, "Performance": 1200}
SITES = {"YOKE": {9957, 9952, 11457, 11387, 35271},
         "SKIRT": {76557, 96467, 56794, 75283, 21154, 14128, 1183, 12993, 78118, 35335, 35429}}
LOWER_BODICE = {51464, 51103, 51450, 48760, 45819}
WIDTH = {"AXIS": 79, "HIPS": 2, "ATTACH": 16, "LOOK": 13, "YOKE": 5, "SKIRT": 5}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def sites(part, glove):
    return SITES[part] | LOWER_BODICE if glove and part == "YOKE" else SITES[part]


@lru_cache(None)
def probes(part, turn, glove=False):
    """Keep only the monitored rows after decoding the frame-major table."""
    magic, count = (b"NY01", 51557 if glove else 40653) if part == "YOKE" else (b"NS01", 111785)
    if glove:
        first, size, suffix = 1, 168 if part == "YOKE" else 1, "_glove"
    else:
        first, size, suffix = (129, 108, "_turn") if turn else (97, 192, "")
    path = GAME / "Content/Orra" / ("nell_"+part.lower()+suffix+".orra")
    packed = path.read_bytes()
    expected = 16+count*(12+6*size)
    require(struct.unpack_from("<I", packed)[0] == expected, f"{path} unexpected size")
    data = zlib.decompress(memoryview(packed)[4:])
    require(len(data) == expected and struct.unpack_from("<4sIII", data) == (magic, count, first, size),
            f"{path} unexpected clip layout")
    tracks = {}
    for site in sites(part, glove):
        rest = struct.unpack_from("<3f", data, 16+site*12)
        require(all(map(math.isfinite, rest)), f"{path} nonfinite bind at {site}")
        if part == "YOKE":
            require(rest[2] < 117 if site in LOWER_BODICE else rest[2] >= 129, f"Misplaced yoke marker {site}")
        track = []
        for i in range(size):
            offset = struct.unpack_from("<3h", data, 16+12*count+6*(i*count+site))
            track.append(tuple(x+.001*d for x, d in zip(rest, offset)))
        # Only the left armhole and adjacent collar move in this study.
        moving = not glove or part == "YOKE" and site in (9957, 11457)
        require((len(set(track)) > 1) == moving, f"Unexpected motion in {path.name} at {site}")
        tracks[site] = track
    return tracks


def target(track, offset, gesture):
    offset = min(offset, len(track)-1)
    a = int(offset)
    b = min(a+1, len(track)-1)
    return tuple((1-gesture)*rest+gesture*(p+(q-p)*(offset-a))
                 for rest, p, q in zip(track[0], track[a], track[b]))


def parse(text, partial=False):
    rows = defaultdict(dict)
    for line in text.splitlines(keepends=True):
        if partial and not line.endswith("\n"):
            break
        match = re.search(r"\bYARD_(LOOK|ATTACH|HIPS|AXIS|YOKE|SKIRT) (\d+) (.*)", line)
        if not match:
            continue
        kind, f = match[1], int(match[2])
        vals = tuple(map(float, match[3].split()))
        require(len(vals) == WIDTH[kind] and all(map(math.isfinite, vals)), f"Malformed {kind} at f{f}")
        row = rows[f]
        if kind in SITES:
            site = int(vals[0])
            require(site == vals[0] and site in sites(kind, True), f"Unexpected {kind} site at f{f}")
            markers = row.setdefault(kind, {})
            # Split vertices at a seam have different projections, but their
            # final positions and pose weights must still agree.
            if site in markers:
                require(math.dist(markers[site], vals[1:]) <= .000005, f"Split {kind} seam {site} at f{f}")
            markers[site] = vals[1:]
        else:
            require(kind not in row, f"Duplicate {kind} at f{f}")
            row[kind] = vals
    if partial and rows and "HIPS" not in rows[max(rows)]:
        rows.pop(max(rows))
    require(rows and set(rows) == set(range(len(rows))), "Missing or discontinuous capture frames")
    return [rows[i] for i in range(len(rows))]


def verify(rows, take, yoke_only, partial):
    turn = take == "Strands"
    glove = take == "Hands"
    first, last = (129, 236) if turn else (97, 288)
    parts = ["YOKE"] if yoke_only or turn else ["YOKE", "SKIRT"]
    require(len(rows) == TAKES[take] or partial and len(rows) < TAKES[take],
            f"Incomplete {take} take ({len(rows)}/{TAKES[take]})")
    errors = {k: [] for k in parts}
    full = 0
    for f, row in enumerate(rows):
        require({"LOOK", "ATTACH", "HIPS", "AXIS"} <= row.keys(), f"Missing pose data at f{f}")
        t, gesture = row["LOOK"][:2]
        alpha, lift = row["AXIS"][0], row["HIPS"][1]
        require(first <= t <= last and 0 <= gesture <= 1 and 0 <= alpha <= 1, f"Invalid pose clock f{f}")
        require(abs(t-row["ATTACH"][0]) <= .0001, f"Attachment clock mismatch f{f}")
        opening = 30 if take == "Walk" else 480
        if f < opening:
            require(abs(t-min(last, first+.4*f)) <= .01 and alpha == 1., f"Lost initial take at f{f}")
        if turn:
            require(not row.get("SKIRT"), f"Unexpected Listening skirt on Turn f{f}")
        sample, mix = (min(168., 1.+f*24./60.), 1.) if glove else (t, gesture)
        offset = sample - (1 if glove else first)
        full += alpha == 1.
        for part in parts:
            markers = row.get(part, {})
            # Only the skirt skips telemetry when its blend is zero.
            if part == "SKIRT" and alpha == 0 and not markers:
                continue
            expected = sites(part, glove)
            require(not expected-markers.keys(), f"Missing {part} markers f{f}: {expected-markers.keys()}")
            require(not markers.keys()-expected, f"Unexpected {part} markers f{f}: {markers.keys()-expected}")
            shape = []
            for site, (x, y, z, w) in markers.items():
                require(abs(w-mix) <= .000001, f"{part} gesture mismatch f{f} site {site}")
                if alpha < 1.:
                    continue
                at = target(probes(part, turn, glove)[site], offset, mix)
                # HIPS prints only three decimals. UE's InternalSetWorldLocationAndRotation
                # may retain the previous component rotation below .0001 degrees
                # per axis, a few microns at the hem. Check the garment shape
                # independently of that common rigid motion.
                mm = 10*math.dist((x, y, z-lift), at)
                require(mm <= .0055,
                        f"{part} f{f} site {site}, Blender {sample:.5f} differs by {mm:.6f} mm")
                errors[part].append((mm, f, site))
                shape.append((site, (x, y, z), at))
            for (ia, a, p), (ib, b, q) in combinations(shape, 2):
                diff = 10*abs(math.dist(a, b)-math.dist(p, q))
                require(diff <= .00005, f"{part} f{f} sites {ia}/{ib} shape error {diff:.6f} mm")
    if not partial:
        if take in ("Performance", "Walk"):
            require(full >= 60 and any(r["AXIS"][0] == 0 for r in rows) and rows[-1]["AXIS"][0] == 1.,
                    "Missing live movement and recovery")
        else:
            require(full == len(rows), "Missing recorded pose")
    return full, errors


def self_test():
    lines = []
    for f in range(8):
        t, w = 97+.4*f, 1.-f*.03
        for kind, values in [("LOOK", [t, w]), ("ATTACH", [t]), ("AXIS", [1.]), ("HIPS", [17.6, .023])]:
            lines.append(f"YARD_{kind} {f} "+" ".join(map(str, values+[0.]*(WIDTH[kind]-len(values)))))
        for part in SITES:
            for site, track in probes(part, False).items():
                x, y, z = target(track, t-97, w)
                lines.append(f"YARD_{part} {f} {site} {x} {y} {z+.0227} {w}")
    text = "\n".join(lines)
    verify(parse(text), "Listening", False, True)
    for part, site, i, reason in [("SKIRT", 35335, 2, "differs"), ("YOKE", 9957, 0, "differs"),
                                  ("SKIRT", 12993, 3, "gesture"), ("SKIRT", 21154, None, "Missing")]:
        rows = parse(text)
        values = list(rows[4][part].pop(site))
        if i is not None:
            values[i] += .012
            rows[4][part][site] = values
        reject(reason, verify, rows, "Listening", False, True)
    reject("Split", parse, text+"\nYARD_YOKE 1 9957 0 0 0 1")
    reject("Incomplete", verify, parse(text), "Listening", False, False)
    rows = parse(text)
    x, y, z, w = rows[2]["SKIRT"][76557]
    rows[2]["SKIRT"][76557] = (x+.0001, y, z, w)
    reject("shape error", verify, rows, "Listening", False, True)

    # Use an independent rational clock including the last two held frames.
    rows = []
    for f in range(TAKES["Hands"]):
        eye = 97+f*.4
        row = {"LOOK": (eye, .4), "ATTACH": (eye,), "AXIS": (1.,), "HIPS": (17.6, 0.)}
        for part in SITES:
            row[part] = {}
            for site, track in probes(part, False, True).items():
                a, fraction = divmod(f*2, 5)
                p, q = (track[min(i, len(track)-1)] for i in (a, a+1))
                row[part][site] = tuple((x*(5-fraction)+y*fraction)/5 for x,y in zip(p,q))+(1.,)
        rows.append(row)
    verify(rows, "Hands", False, False)
    del rows[0]["YOKE"][51464]
    reject("Missing", verify, rows, "Hands", False, False)
    rows[0]["YOKE"][51464] = rows[1]["YOKE"][51464]
    for part, site in (("SKIRT", 76557), ("YOKE", 9957)):
        saved = rows[0][part][site]
        rows[0][part][site] = probes(part, False)[site][0]+(1.,)
        reject("differs", verify, rows, "Hands", False, False)
        rows[0][part][site] = saved
    track = probes("YOKE", False, True)[11457]
    rows[0]["YOKE"][11457] = max(track, key=lambda p: math.dist(p, track[0]))+(1.,)
    reject("differs", verify, rows, "Hands", False, False)
    print("Synthetic Listening and Glove transfers plus eleven negative controls passed")


def reject(reason, fn, *args):
    try:
        fn(*args)
    except ValueError as exc:
        if reason not in str(exc):
            raise
    else:
        raise ValueError(f"Negative control passed unexpectedly — {reason}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("takes", nargs="*")
    parser.add_argument("--partial", action="store_true", help="Check only a contiguous log prefix")
    parser.add_argument("--yoke-only", action="store_true", help="Read older captures without skirt probes")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        if not args.takes:
            return
    for name in args.takes or ["Listening"]:
        take = next((k for k in TAKES if k.lower() in Path(name).stem.lower()), None)
        if take is None:
            parser.error(f"Expected a named take or log from {', '.join(TAKES)}")
        path = GAME/"Saved"/f"NellYard{take}.log" if name.lower() == take.lower() else Path(name)
        full, errors = verify(parse(path.read_text(errors="replace"), args.partial), take, args.yoke_only, args.partial)
        prefix = "Partial " if args.partial else ""
        print(f"{prefix}{take} checked {len(errors)} clip(s), {full}/{TAKES[take]} frames at full weight")
        for part, records in errors.items():
            mm, f, site = max(records)
            print(f"{part} {len(records)} markers, peak {mm:.6f} mm at f{f} site {site}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, zlib.error, struct.error) as error:
        sys.exit(f"Garment check failed — {error}")
