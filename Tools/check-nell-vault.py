#!/usr/bin/env python3
"""Require hand-specific support and actual wrist contact in the 60 Hz Yard rail take."""

from collections import defaultdict
import math
from pathlib import Path
import sys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(lines):
    views, plans, supports = [], {}, {}
    joints, clearances = {}, defaultdict(list)
    for line in lines:
        if "YARD_VIEW " in line:
            views.append(int(line.split("YARD_VIEW ")[1].split()[0]))
        elif "YARD_PLAN " in line:
            f, move, left, *_ = line.split("YARD_PLAN ")[1].split()
            require(int(f) not in plans, f"repeated plan frame {f}")
            plans[int(f)] = (int(move), int(left))
        elif "YARD_SUPPORT " in line:
            f, *data = line.split("YARD_SUPPORT ")[1].split()
            values = tuple(map(float, data))
            require(int(f) not in supports and len(values) == 5 and all(map(math.isfinite, values)),
                    f"invalid contact at frame {f}")
            supports[int(f)] = values
        elif "YARD_JOINT " in line:
            f, mode, limb, *data = line.split("YARD_JOINT ")[1].split()
            values = tuple(map(float, data))
            key = int(f), int(limb)
            require(key not in joints and len(values) == 11 and all(map(math.isfinite, values)),
                    f"invalid joint at frame {f}")
            joints[key] = (int(mode), values)
        elif "YARD_OVER " in line:
            f, piece, _, gap = line.split("YARD_OVER ")[1].split()
            gap = float(gap)
            require(math.isfinite(gap) and gap >= 0, f"{piece} crossed rail at frame {f} by {-gap} cm")
            clearances[int(f)//210, piece].append(gap)

    require(views == list(range(840)), "incomplete or unordered 60 Hz rail take")
    require(plans == {72: (3, 1), 282: (3, 0), 492: (4, 0), 702: (2, 1)},
            f"wrong hand or route {plans}")
    require(set(joints) == {(f, side) for f in views for side in range(4)}, "missing joint samples")
    require(set(supports) == {f for f in views if joints[f, 0][0] == 5}, "incomplete support track")
    for index, hands in enumerate(((0,), (1,), (0, 1), (0,))):
        frames = sorted(f for f in supports if f//210 == index)
        require(frames and frames == list(range(frames[0], frames[-1]+1)), f"interrupted take {index}")
        locked = []
        for f in frames:
            phase, left, right, left_error, right_error = supports[f]
            loads = left, right
            require(0 <= phase <= 1 and 0 <= left <= 1 and 0 <= right <= 1, f"bad support at {f}")
            for hand, load in enumerate(loads):
                require(hand in hands or load == 0, f"free hand braced at frame {f}")
                require(phase < .76 or load == 0, f"hand held through landing at frame {f}")
                bend, wrist = joints[f, hand][1][:2]
                require(bend <= 133.1 and wrist <= 52.1, f"arm limit exceeded at frame {f}")
            if all(loads[h] >= .9999 for h in hands):
                locked.append((f, max((left_error, right_error)[h] for h in hands)))
        require(len(locked) >= 7 and len(locked) == locked[-1][0]-locked[0][0]+1,
                f"no sustained support on take {index}")
        worst, gap = max(locked, key=lambda pair: pair[1])
        print(f"Take {index+1}   {len(locked)} planted frames   worst wrist error {gap:.3f} cm at {worst}")
        require(gap <= 1., f"detached wrist at {worst}")
        if index < 3:
            for piece in ("legL", "legR", "skirt"):
                samples = clearances[index, piece]
                require(len(samples) == len(frames) and min(samples) < 999., f"missing {piece} clearance")


if __name__ == "__main__":
    log = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]/"AliceSlop/Saved/NellYardContext.log"
    with log.open(errors="replace") as lines:
        check(lines)
