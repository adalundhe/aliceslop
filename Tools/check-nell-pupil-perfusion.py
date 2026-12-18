#!/usr/bin/env python3
"""Check the published eye UV1 and skin UV2 from a continuous -YardFilm log."""
import argparse
from itertools import groupby
import math
from pathlib import Path


def require(ok, issue):
    if not ok:
        raise ValueError(issue)


def samples(lines, require_recording=False):
    eyes, skin = [], []
    frames = []
    for i, line in enumerate(lines, 1):
        if "YARD_FIXATION " in line:
            # This marker follows the two mesh writes and precedes REST.
            # The unrecorded warm-up uses a different light and camera.
            idx = len(eyes)-1
            require(idx >= 0 and len(eyes) == len(skin), f"missing face write before line {i}")
            require(not frames or idx == frames[-1]+1, f"skipped or duplicate face write at line {i}")
            frames.append(idx)
        for kind, rows, count in (("PUPIL", eyes, 4), ("PERFUSION", skin, 3)):
            _, marker, data = line.partition("YARD_" + kind + " ")
            if marker:
                row = tuple(map(float, data.split()))
                require(len(row) == count and all(map(math.isfinite, row)), f"invalid {kind} at line {i}")
                rows.append(row)
    if frames:
        return eyes[frames[0]:frames[-1]+1], skin[frames[0]:frames[-1]+1]
    require(not require_recording, "no recorded YARD_FIXATION frames to distinguish from warm-up")
    return eyes, skin


def check(eyes, skin, dynamic=False):
    require(len(eyes) == len(skin) and len(eyes) >= 3,
            f"need paired face writes, got {len(eyes)} pupil and {len(skin)} perfusion")
    for i, (light, radius, left, right) in enumerate(eyes):
        require(0 <= light <= 1 and .72 <= radius <= 1.28, f"invalid aperture drive at sample {i}")
        require(max(abs(left-radius), abs(right-radius)) <= .000011,
                f"pupil UV1 differs from drive at sample {i}")
    for i, (low, high, drift) in enumerate(skin):
        # OrraLocalStrain combines -1 compression, +.53 pressure memory
        # and +.14 stretch. Allow a neutral frame, but never a reversed range.
        require(-1 <= low <= high <= .67 and 0 <= drift <= 1.e-6,
                f"invalid perfusion or UV2 drift at sample {i}")
    light, radius, _, _ = zip(*eyes)
    low, high, drift = zip(*skin)

    def span(values):
        return max(values)-min(values)

    require(min(span(low), span(high)) > .00001, "one or both perfusion extrema stayed frozen")
    # A constant source cannot demonstrate adaptation. Require a deliberate
    # source change for a relighting test and report static takes as such.
    changing = span(light) >= .01799
    require(not dynamic or changing, "no light change in relighting test")
    if changing:
        require(span(radius) > .00001, "pupil stayed frozen under changing retinal light")
    if dynamic:
        settled = 0
        for level, group in groupby(eyes, key=lambda row: row[0]):
            held = [row[1] for row in group]
            target = 1.28 - .56*level
            error = abs(held[0]-target)
            if len(held) >= 10 and error > .0001:
                require(abs(held[-1]-target) < error-.00001, "pupil moved away from the light response")
                settled += 1
        require(settled, "no sustained response after the light change")
    return (f"{len(eyes)} paired writes, light {min(light):.5f}–{max(light):.5f}, "
            f"pupil radius multiplier {min(radius):.5f}–{max(radius):.5f}, "
            f"perfusion minima {min(low):.6f}–{max(low):.6f}, maxima {min(high):.6f}–{max(high):.6f}, "
            f"max UV2 drift {max(drift):.8f}" + ("" if changing else " (constant light, adaptation untested)"))


def self_test():
    eyes = [(0, 1.28, 1.28, 1.28)] + [(1, 1.26, 1.26, 1.26)]*9 + [(1, .73, .73, .73)]*2
    skin = [(-.15, .07, 0), (-.2, .12, 0), (-.18, .17, 0)]*4
    constant = eyes[:1]*len(skin)
    check(eyes, skin, True)
    check(constant, skin)
    probe = ["YARD_PERFUSION -.1 .1 0", "YARD_PUPIL .3 1 1 1"]
    captured = probe + probe + ["YARD_FIXATION 0"]
    require(len(samples(captured, True)[0]) == 1, "pre-roll counted as a light change")
    for lines in (probe, captured + ["YARD_FIXATION 1"], captured + probe[:1] + ["YARD_FIXATION 1"]):
        try:
            samples(lines, True)
        except ValueError:
            continue
        raise RuntimeError("accepted missing or duplicate optical marker")
    for bad_eyes, bad_skin in (
            (eyes[1:], skin), (constant, skin), (eyes, skin[:1]*len(eyes)),
            ([(x, 1, 1, 1) for x, *_ in eyes], skin),
            ([(1-x, a, a, a) for x, a, *_ in eyes], skin),
            ([(a, b, c, .87) for a, b, c, _ in eyes], skin),
            (eyes, [(a, b, .004) for a, b, _ in skin]),
            (eyes, [(-.3, b, c) for _, b, c in skin])):
        try:
            check(bad_eyes, bad_skin, True)
        except ValueError:
            continue
        raise RuntimeError("accepted invalid published face data")
    print("Pupil and perfusion control checks passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, nargs="?")
    parser.add_argument("--relight", action="store_true", help="require change in retinal illumination")
    parser.add_argument("--self-test", action="store_true")
    options = parser.parse_args()
    if options.self_test:
        self_test()
    if options.log:
        with options.log.open(errors="replace") as stream:
            print(check(*samples(stream, options.relight), dynamic=options.relight))
    elif not options.self_test:
        parser.error("supply a log or use --self-test")
