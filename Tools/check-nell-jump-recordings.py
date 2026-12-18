#!/usr/bin/env python3
"""Check that independent non-rendering and filmed jump runs produced the same poses."""
import argparse
import math
from pathlib import Path
import re
import runpy


saved = Path(__file__).resolve().parents[1]/"AliceSlop"/"Saved"
sample = re.compile(r"\bYARD_(TRUNK|HEAD_ROT|REST|AXIS|COURSE|VIEW|MUSCLE|SEGMENT|HAND|SOLE|INPUT|DASH_JUMP|EFFORT|ENDURANCE|FATIGUE|ROLL_HAND|BREATH) (\d+) (.+)")


def endurance(payload, frame):
    # OrraYardFilm records heart rate in bpm, four fractions and E.CanDash().
    fields = payload.split()
    try:
        values = list(map(float, fields))
    except ValueError as error:
        raise ValueError(f"Invalid YARD_ENDURANCE at frame {frame}") from error
    if (len(values) != 6 or fields[-1] not in ("0", "1") or not all(map(math.isfinite, values))
            or not 60 <= values[0] <= 190 or not all(0 <= v <= 1 for v in values[1:5])):
        raise ValueError(f"Invalid YARD_ENDURANCE at frame {frame}")
    return values


def records(path, route):
    data = {}
    with path.open() as log:
        for line in log:
            m = sample.search(line)
            if not m:
                continue
            stream, frame, payload = m.groups()
            key = (stream, int(frame), payload.split()[0] if stream in ("HAND", "FATIGUE") else "")
            if key in data:
                raise ValueError(f"{path.name} repeated {key}")
            data[key] = payload
    grounded = 0
    for i in range(480):
        for name in ("TRUNK", "HEAD_ROT", "REST", "AXIS", "COURSE", "VIEW", "MUSCLE", "SEGMENT"):
            if (name, i, "") not in data:
                raise ValueError(f"{path.name} missing {name} at frame {i}")
        state = data["COURSE", i, ""].split()
        if state[0] != str(route):
            raise ValueError(f"{path.name} wrong route at frame {i}")
        grounded += int(state[2])
        for side in ("0", "1"):
            if ("HAND", i, side) not in data:
                raise ValueError(f"{path.name} missing hand {side} at frame {i}")
        if (("SOLE", i, "") in data) != (state[2] == "1"):
            raise ValueError(f"{path.name} inconsistent contact at frame {i}")
        if route in (10, 11) and ("INPUT", i, "") not in data:
            raise ValueError(f"{path.name} missing start input at frame {i}")
        if (("DASH_JUMP", i, "") in data) != (route == 11):
            raise ValueError(f"{path.name} inconsistent dash jump input at frame {i}")
        if route == 11:
            if ("ENDURANCE", i, "") not in data:
                raise ValueError(f"{path.name} missing YARD_ENDURANCE at frame {i}. Record a new dash take.")
            endurance(data["ENDURANCE", i, ""], i)
    if any(i >= 480 for _, i, _ in data):
        raise ValueError(f"{path.name} contains more than one shot")
    return data, grounded


def flight_wrists(data):
    # SEGMENT uses WXYZ and +Y left. REST and the bind table are +Y right.
    wiring = runpy.run_path(str(Path(__file__).with_name("check-nell-wiring.py")))
    fold = runpy.run_path(str(Path(__file__).with_name("check-nell-jump.py")))["fold"]
    positions = wiring["array"]((wiring["SRC"]/"OrraHandData.h").read_text(), "Positions")
    angles = []
    for i in range(480):
        if data["COURSE", i, ""].split()[2] != "0":
            continue
        joints = list(map(float, data["REST", i, ""].split()))
        segments = list(map(float, data["SEGMENT", i, ""].split()))
        for s in range(2):
            j = 4+9*s
            forearm = wiring["sub"](joints[j+3:j+6], joints[j:j+3])
            forearm[1] *= -1
            palm = wiring["sub"](positions[s][2][0], [8.015,26.673*(2*s-1),88.668])
            palm[1] *= -1
            w,x,y,z = segments[8+12*s:12+12*s]
            wiring["unit"]([x,y,z,w], 4, f"wrist at {i}")
            angle = fold(forearm, wiring["rotate"]([x,y,z,w], palm))
            # Review band for these free jumps only. Preserve a soft bend.
            if not 2 < angle < 15:
                raise ValueError(f"frame {i} hand {s} airborne wrist bend {angle:.2f}°")
            angles.append(angle)
    return min(angles), max(angles)


def compare(film, check, route):
    a, contacts = records(saved/(film+".log"), route)
    b, _ = records(saved/(check+".log"), route)
    for key in sorted(a.keys() | b.keys(), key=lambda k: k[1]):
        if a.get(key) != b.get(key):
            raise ValueError(f"{film} differs from {check} at {key}")
    low, high = flight_wrists(a)
    print(f"{film} matches {check} across 480 frames, {contacts} ground samples and 960 hands, "
          f"airborne wrist bend {low:.1f}–{high:.1f}°")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dash", action="store_true", help="Compare the running burst with its simulation")
    if parser.parse_args().dash:
        compare("NellDashJump", "NellDashJumpCheck", 11)
    else:
        compare("NellSpringReview", "NellReviewStation9", 5)
        compare("NellJumpStarts", "NellJumpStartsCheck", 10)
