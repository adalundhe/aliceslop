#!/usr/bin/env python3
"""Check a standalone -YardPlayCheck log, independently of the film."""
import argparse
import math
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(text):
    phases = ("idle", "move", "close")
    rows = [line.split("YARD_PLAY_", 1)[1].split()
            for line in text.splitlines() if "YARD_PLAY_" in line]
    require([row[1] for row in rows if row[0] == "PHASE"] == list(phases)
            and rows[-1] == ["DONE"], "Missing, out-of-order or incomplete play session")
    previous = (0, 0, 0)
    expected = set("M_Cotton M_Eye M_Glove M_HandSkin M_Lace M_Lip M_Nail M_NellBrass "
                   "M_NellFace M_NellLeather M_NellMouth M_NellStone M_Silk M_Tongue M_Wool M_YardHair".split())
    summaries = []
    for phase in phases:
        def group(kind):
            return [r[2:] for r in rows if r[:2] == [kind, phase]]

        def one(kind):
            found = group(kind)
            require(len(found) == 1, f"{phase} needs one {kind} sample")
            return found[0]

        def fields(row):
            return dict(token.split("=", 1) for token in row)

        timing, scene = fields(one("PHASE")), fields(one("SCENE"))
        ticks = group("TICK")
        require([int(t[0]) for t in ticks] == list(range(int(timing["frames"]))) and len(ticks) > 1,
                f"{phase} missing gameplay ticks")
        fps = float(timing["fps"])
        require(math.isfinite(fps) and fps > 0, f"{phase} invalid FPS")
        if phase == "move":
            require(any(fields(t[1:])["w"] == "1" and float(fields(t[1:])["speed_cm_s"]) > 0
                        for t in ticks), "No movement in response to forward input")
        if phase == "idle":
            wide = float(scene["eyes_cm"])
        if phase == "close":
            require(0 < float(scene["eyes_cm"]) < wide, "View never moved closer to Nell")

        materials = {name: int(fields(rest)["triangles"]) for name, *rest in group("MATERIAL")}
        require(materials.keys() == expected and min(materials.values()) > 0,
                f"{phase} unexpected or missing materials {materials.keys() ^ expected}")
        require(sum(materials.values()) == int(scene["triangles"]), f"{phase} unaccounted triangles")
        head = [fields(row) for row in group("HEAD")]
        hair = [part for part in head if part["material"] == "M_YardHair"]
        require(sum(int(part["triangles"]) for part in head) == int(scene["head_triangles"]),
                f"{phase} incomplete head sections")
        for key, total, detail in (("ng03", 94570, "ng03"), ("nl01", 5192, "nl01_caps"),
                                   ("hair_material_triangles", materials["M_YardHair"], "triangles")):
            # Each closed NL01 tube contributes two end caps. The two
            # ends may be in different sections after partitioning.
            count = sum(int(part[detail]) for part in hair)
            require(int(scene[key]) == total and count == total * (2 if key == "nl01" else 1),
                    f"{phase} hair mismatch for {key}")
        stream, history = one("STREAM"), one("HISTORY")
        stats = tuple(map(int, stream+history))
        require(len(stream) == 2 and len(history) == 1 and all(now > old for now, old in zip(stats, previous)),
                f"{phase} frozen strand uploads, submissions or deformation history")
        previous = stats
        summaries.append(f"{phase} {fps:.2f} fps, {len(ticks)} ticks, {len(hair)} hair sections")
    return summaries


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    try:
        print(*check(parser.parse_args().log.read_text()), sep="\n")
        print("Live submission checks passed. Inspect motion and frame times separately.")
    except (ValueError, KeyError, IndexError, OSError) as exc:
        parser.error(str(exc))
