#!/usr/bin/env python3
"""Review FOrraKnuckle telemetry in a full --hands Yard take.

    python3 Tools/check-nell-fold.py
    python3 Tools/check-nell-fold.py /path/to/NellYardHands.log --self-test
    python3 Tools/check-nell-fold.py --self-test   # synthetic traces and shader math

Frame indices refer to the 60 Hz Yard capture. "sample" is the 24 Hz Blender
frame, held at 168 at the end. Checks measure the fine core relative to
Blender's transported surface, excluding the broad joint and camera motion.
They cannot establish final color or rendered temporal stability.
"""
import argparse
import ast
from collections import namedtuple
import math
from pathlib import Path
import re
import statistics
import struct
import sys
import zlib

DEFAULT = Path(__file__).resolve().parents[1] / "AliceSlop/Saved/NellYardHands.log"
COUNT = 420
PROBES = {name: [4043*d+40*(row+k)+col for d in range(1, 5)
                 for row in (36, 64) for k in range(-3, 4)]
          for name, col in (("dorsal", 0), ("palmar", 20))}
Row = namedtuple("Row", "faces peak spans press pull sample time active rms delta rms_delta "
                 "shift slope rms_slope slope_change depth_error mesh_error uv_error "
                 "dorsal palmar dorsal_mm palmar_mm dorsal_core palmar_core "
                 "dorsal_width palmar_width travel local_change")
FORMAT = ("ORRA FOLD {} triangles, peak {} mm, {} spans press {} pull {} sample {} t {} active {} "
          "rms_mm {} delta_mm {} rms_delta_mm {} shift_mm {} slope {} rms_slope {} slope_change {} "
          "depth_error_mm {} mesh_error_mm {} uv_error {} dorsal {} palmar {} dorsal_mm {} palmar_mm {} "
          "dorsal_core {} palmar_core {} dorsal_width {} palmar_width {} travel_mm {} local_change {}")
PATTERN = re.compile(FORMAT.format(*([r"(\S+)"] * len(Row._fields))))


def require(condition, label):
    if not condition:
        raise ValueError(label)


def check_shader():
    """Evaluate the material builder's actual arithmetic without an editor.

    This checks authoring units independently of the rendered graph inspection
    in check-nell-materials.py. Evaluate one colour channel at a time.
    """
    path = Path(__file__).with_name("materials.py")
    tree = ast.parse(path.read_text())
    fn, = [n for n in ast.walk(tree) if isinstance(n, ast.FunctionDef) and n.name == "knuckle_response"]
    code = compile(ast.Module(body=[fn], type_ignores=[]), str(path), "exec")
    env = {"__builtins__": {}, "scaled": lambda x, a, *_: x*a, "scalar": lambda x, *_: x,
           "op": lambda op, x, y, *_: {"Add": x+y, "Multiply": x*y}[op],
           "modulate": lambda x, v, a, *_: x*(1+v*a)}
    exec(code, env)
    # Compare to the Blender MixRGB multiply in nell_digit_folds.shader.
    for channel, tint in enumerate((.89, .44, .49)):
        env["vec3"] = lambda *rgb: rgb[channel]
        for load in (-.9, 0., .9):
            for glow in (0., .7):
                for pattern in (0., .4, 1.):
                    active = pattern*(1.+.48*load)
                    uv = active*.138*.73/.18
                    weight = .26*active+glow*(.083+.029*load)
                    actual = env["knuckle_response"](.61, glow, load, uv)
                    require(abs(actual-.61*(1.+(tint-1.)*weight)) < 1.e-7,
                            f"Hand perfusion mismatch in channel {channel} at load {load}, depth {uv*.18:.5f} mm")


def authored_depths():
    """Original inward core in mm at the same 112 NF01 material probes."""
    data = (DEFAULT.parents[1] / "Content/Orra/nell_digit_folds.orra").read_bytes()
    require(data[:4] == b"NF01" and len(data) == 4+2*20215*48, "Invalid NF01")
    widths = (.20, .226, .184, .13, .155, .147)

    def depth(i):
        p = struct.unpack_from("<12f", data, 4+48*i)
        return .138*.73*sum(w/(1+(d/r)**2) for w, d, r in zip(p[6:], p, widths))

    return {name: [depth(i) for i in ids] for name, ids in PROBES.items()}


def compare_source(rows):
    # Reconstruct both recorded probe signals directly from the source files.
    # The area driver is asymmetric at rest and is not a zero-centred sine.
    data = (DEFAULT.parents[1] / "Content/Orra/nell_glove_compression.orra").read_bytes()
    require(struct.unpack_from("<4siii", data) == (b"NK01", 2, 169, 20215), "Wrong compression layout")
    require(len(data) == 16 + 2*169*20215*2, "Missing compression rows")
    source = memoryview(data)[16:].cast("h")
    for name, depths in authored_depths().items():
        worst = 0.
        for f, row in enumerate(rows):
            sample = min(168., 1.+.4*f)
            a = int(sample)
            b = min(168, a+1)
            load = [(source[a*20215+i]*(1-(sample-a)) + source[b*20215+i]*(sample-a))/32767.
                    for i in PROBES[name]]
            mm = statistics.mean(h*(1+.48*s) for h, s in zip(depths, load))
            # Check the unfiltered source separately from the final surface.
            diff = abs(getattr(row, name+"_core") - mm)
            worst = max(worst, diff)
            require(abs(getattr(row, name)-statistics.mean(load)) <= .00001, f"{name} NK01 driver at {f}")
            require(diff < .000002, f"{name} NF01 depth at {f}")
        print(f"{name} NK01 mean load and NF01 depth agree on {len(rows)} frames, max error {worst:.8f} mm")


def read(text):
    require("rms_delta_mm " in text, "Missing per-frame fold diagnostics. Capture --hands with the updated build.")
    rows, curls = [], []
    pending = None
    for line in text.splitlines():
        if any(t in line for t in ("Fatal error:", "Ensure condition failed:", "LogTemp: Error:")):
            raise ValueError(line)
        if "ORRA FOLD " in line:
            match = PATTERN.search(line)
            require(match, "Missing per-frame fold diagnostics. Capture --hands with the updated build.")
            current = Row(*map(float, match.groups()))
            # During camera warmup the draw repeats sample one without a
            # numbered capture. Only these repeated initial rows may be skipped.
            require(pending is None or (not rows and pending.sample == current.sample == 1),
                    f"Multiple fold evaluations at capture {len(rows)}")
            pending = current
        match = re.search(r"\bYARD_DIGITS (\d+) 0 (.+)", line)
        if not match:
            continue
        frame = int(match[1])
        require(frame == len(rows), f"Unexpected capture {frame} after {len(rows)} samples")
        require(pending is not None, f"Missing fold evaluation before left digits at {frame}")
        turns = list(map(float, match[2].split()))
        require(len(turns) == 12 and all(map(math.isfinite, turns)), f"Invalid finger controls at {frame}")
        rows.append(pending)
        curls.append(sum(turns) / len(turns))
        pending = None
    require(len(rows) == COUNT, f"Expected {COUNT} captures, found {len(rows)}")
    return rows, curls


def verify(rows, curls):
    # At a branch intersection, all six nonnegative profile contributions
    # can overlap. Their sum bounds even interpolated points. The 0.18 mm
    # live simulation cap is not a limit on Blender's recorded surface.
    data = (DEFAULT.parents[1] / "Content/Orra/nell_digit_folds.orra").read_bytes()
    bound = .138*.73*1.48*max(sum(v[6:]) for v in struct.iter_unpack("<12f", data[4:]))
    require(rows[0].active > 0 and rows[0].faces > 0 and rows[0].spans > 0, "Empty fold surface")
    for f, r in enumerate(rows):
        def at(condition, label):
            require(condition, f"Capture {f}, Blender {r.sample:.2f} — {label}")
        at(all(map(math.isfinite, r)), "Non-finite telemetry")
        at(abs(r.sample-min(168., 1.+.4*f)) < .00002, "Unexpected Blender sample")
        at(all(getattr(r, n) == getattr(rows[0], n) for n in ("faces", "active", "spans")),
           "Changing fold topology")
        at(0 <= min(r.press, r.pull) and max(r.press, r.pull) <= 1, "Invalid tissue load")
        at(0 < r.peak <= bound and 0 < r.rms <= r.peak, "Invalid fold depth")
        at(0 <= r.shift <= .16 and 0 < r.slope <= .85 and r.rms_slope > 0, "Invalid flank or slope")
        at(0 <= r.depth_error <= .00005, "Wrong signed displacement along normal")
        at(0 <= r.mesh_error <= .00005, "Published vertex mismatch")
        at(0 <= r.uv_error <= .00001, "Intensity differs from resolved inward depth")
        at(max(abs(r.dorsal), abs(r.palmar)) <= 1 and 0 <= min(r.dorsal_mm, r.palmar_mm)
           and max(r.dorsal_mm, r.palmar_mm) <= .18, "Invalid dorsal or palmar tissue probe")
        at(0 <= r.rms_delta <= r.delta <= .060, "Local depth jump")
        at(r.rms_delta <= .006, "Spatially widespread depth jump")
        at(0 <= r.slope_change <= .055, "Spatially widespread normal jump")
        at(0 <= r.local_change < .52, "Local slope reversal")
        at(0 <= r.travel <= .05101 and r.shift <= .08501, "Excessive material motion")
        at(all(.9049 <= w <= 1.0951 for w in (r.dorsal_width, r.palmar_width)), "Invalid width")
        at(r.dorsal_mm > .18*rows[0].dorsal_mm > 0, "Disappearing dorsal fold")
        if f:
            prev = rows[f-1]
            # A change of peak cannot exceed the maximum change at any
            # material point. Reverse triangle inequality gives the RMS form.
            at(abs(r.peak-prev.peak) <= r.delta+.000002, "Inconsistent peak delta")
            at(abs(r.rms-prev.rms) <= r.rms_delta+.0000003, "Inconsistent RMS delta")
            at(abs(r.rms_slope-prev.rms_slope) <= r.slope_change+.0000003, "Inconsistent slope delta")
    # The Glove take contains an open pose, a sustained fist and recovery.
    # Locate them with the independently logged controls instead of tying
    # response checks to one hand-picked frame.
    closed = [i for i, curl in enumerate(curls) if curl > .9]
    extended = [i for i, curl in enumerate(curls) if curl < -.2]
    require(len(closed) >= 30 and len(extended) >= 30 and abs(curls[-1]-curls[0]) < .04,
            "Expected full Glove control excursion and return")
    for key, minimum in (("pull", .12), ("peak", .005),
                         ("rms", .0003), ("rms_slope", .001)):
        vals = [getattr(r, key) for r in rows]
        span = max(vals)-min(vals)
        require(span > minimum, f"Missing variation in {key}")
        require(abs(vals[-1]-vals[0]) <= .25*span, f"No release in {key}")
    strong = [rows[i] for i in closed]
    require(max(min(r.press, r.pull) for r in strong) > .15,
            "Fist missing simultaneous shortening and lengthening")
    require(max(abs(r.rms-rows[0].rms) for r in strong) > .0003, "No geometric response during fist")
    require(statistics.median(r.palmar for r in strong) > .25 and
            statistics.median(r.dorsal for r in strong) < -.25, "Incorrect strain sign during fist")
    require(min(rows[0].dorsal_mm, rows[0].palmar_mm) > 0., "Missing neutral crease")
    ratios = {}
    for phase, ids in (("fist", closed), ("extended", extended)):
        ratios[phase] = tuple(statistics.median(getattr(rows[i], key) for i in ids)/getattr(rows[0], key)
                              for key in ("dorsal_mm", "palmar_mm"))
    d, p = ratios["fist"]
    require(.18 < d < .70 and p > 1.30, f"Folds must open dorsally and gather on the palm, got {d:.3f} and {p:.3f}")
    require(statistics.median(r.dorsal_width for r in strong) > rows[0].dorsal_width+.025 and
            statistics.median(r.palmar_width for r in strong) < rows[0].palmar_width-.025, "Missing width change")
    require(max(r.travel for r in strong)>.004 and max(r.shift for r in strong)>.003,
            "Skin banks did not move")
    d, p = ratios["extended"]
    require(d > 1.08 and p < .85, f"Extension must reverse the response, got {d:.3f} and {p:.3f}")
    return ratios


def reference():
    """Extract only the first NP01 channel from the true Blender hand export.

    These probes measure broad length change across four authored rings.
    Compare strain direction under a clear bend, never force identical gain.
    """
    path = DEFAULT.parents[1] / "Content/Orra/nell_glove_surface.orra"
    with path.open("rb") as src:
        src.read(4)  # File count precedes the zlib stream.
        stream = zlib.decompressobj()
        data = bytearray()
        # Upper bound on decompressed bytes through the left XYZ channel.
        limit = 28 + 89465*(16+169*6)
        while len(data) < limit:
            block = src.read(1 << 20)
            require(block, "Incomplete NP01 data")
            data.extend(stream.decompress(block, limit-len(data)))
    magic, first, frames, parts, n, moving, fixed = struct.unpack_from("<4s6I", data)
    require((magic, first, frames, parts, n, moving+fixed) == (b"NP01", 0, 169, 4, 89465, 89465),
            "Unexpected left hand channel layout")
    lookup = {v: i for i, v in enumerate(struct.unpack_from(f"<{n}I", data, 28))}
    require(len(lookup) == n and max(lookup) < n, "Invalid NP01 vertex permutation")
    base, packed = 28 + 4*n, 28 + 16*n

    def point(idx, frame):
        i = lookup[idx]
        rest = struct.unpack_from("<3f", data, base+12*i)
        offset = i-moving if i >= moving else fixed+frame*moving+i
        delta = struct.unpack_from("<3h", data, packed+6*offset)
        return tuple(a+.0005*b for a, b in zip(rest, delta))

    def length(idx, frame):
        return math.dist(point(idx-80, frame), point(idx+80, frame))

    probes = {}
    for name, ids in PROBES.items():
        spans = [(i, length(i, 0)) for i in ids]
        require(min(r for i, r in spans) > 0, "Degenerate reference strip")
        probes[name] = [statistics.mean(1.-length(i, f)/r for i, r in spans) for f in range(frames)]
    return probes


def compare(rows, probes):
    for name, ref in probes.items():
        comparisons = 0
        for f, r in enumerate(rows):
            a = int(r.sample)
            strain = ref[a] + (r.sample-a)*(ref[min(168, a+1)]-ref[a])
            # Compare linear strain to area strain away from neutral.
            if abs(strain) < .14:
                continue
            comparisons += 1
            require(getattr(r, name)*strain > 0, f"{name} response opposes Blender at capture {f}")
        require(comparisons > 20, f"Too little {name} reference variation")
        print(f"{name} strain sign agrees with NP01 across {comparisons} loaded samples")


def self_test():
    fixture = []
    for i in range(COUNT):
        x = math.sin(math.pi*i/(COUNT-1))**2
        curl = x+.42*math.sin(4*math.pi*i/(COUNT-1))
        row = Row(52000, .06+.055*x, 12000, .57*x, .45*x, min(168., 1.+.4*i), i/60., 31000,
                  .011+.006*x, .001, .0001, .05*x, .37+.18*x, .09+.04*x, .001, 0., 0., 0.,
                  -.6*curl, .6*curl, .020-.011*curl, .018+.011*curl,
                  .020-.009*curl,.018+.008*curl,1.+.05*curl,1.-.05*curl,.02*x,.013*x)
        fixture.extend([FORMAT.format(*row), f"YARD_DIGITS {i} 0 "+" ".join([str(curl)]*12)])
    rows, curls = read("\n".join(fixture))
    verify(rows, curls)
    for label, changes in (("Blender sample", {"sample": 5}), ("topology", {"active": 1}),
                           ("depth jump", {"delta": .09}), ("normal jump", {"slope_change": .09}),
                           ("slope reversal", {"local_change": .95}), ("Disappearing", {"dorsal_mm": 0}),
                           ("displacement", {"depth_error": .1}), ("Published", {"mesh_error": .01}),
                           ("Intensity", {"uv_error": .3}), ("Non-finite", {"press": float("nan")})):
        changed = rows.copy()
        changed[230] = rows[230]._replace(**changes)
        reject(label, verify, changed, curls)
    reject("Invalid fold depth", verify, [r._replace(peak=.9) for r in rows], curls)
    reject("No release", verify, [r._replace(pull=.5) if i > 300 else r for i, r in enumerate(rows)], curls)
    reject("Missing fold", read, "\n".join(fixture[:160]+fixture[161:]))
    reject("Incorrect strain", verify, [r._replace(dorsal=r.palmar) for r in rows], curls)
    reject("Folds must open", verify, [r._replace(palmar_mm=.008) for r in rows], curls)
    reject("Missing width", verify, [r._replace(dorsal_width=1.) for r in rows], curls)
    reject("banks did not move", verify, [r._replace(travel=0.) for r in rows], curls)
    reject("Extension must reverse", verify,
           [r._replace(dorsal_mm=.020) if c < -.2 else r for r, c in zip(rows, curls)], curls)
    reject("Invalid tissue load", verify, [r._replace(press=1.1) for r in rows], curls)
    reject("opposes Blender", compare, rows, {"dorsal": [.3]*169})
    print("Synthetic trace and 16 negative controls passed")


def reject(label, fn, *args):
    try:
        fn(*args)
    except ValueError as exc:
        if label not in str(exc):
            raise
    else:
        raise ValueError(f"Negative control passed unexpectedly — {label}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", nargs="?", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    check_shader()
    print("Hand material perfusion math matches the Blender profile in 54 channel checks")
    if args.self_test:
        self_test()
        if args.log is None:
            return
    rows, curls = read((args.log or DEFAULT).read_text(errors="replace"))
    for key in ("peak", "rms", "delta", "rms_delta", "shift", "rms_slope", "slope_change",
                "depth_error", "mesh_error", "uv_error", "travel", "local_change"):
        value, frame = max((getattr(r, key), i) for i, r in enumerate(rows))
        print(f"{key:16s} max {value:.7f} at capture {frame}, Blender {rows[frame].sample:.2f}")
    ratios = verify(rows, curls)
    for phase, (d, p) in ratios.items():
        print(f"{phase} median depth/rest, dorsal {d:.3f}, palmar {p:.3f}")
    compare_source(rows)
    compare(rows, reference())
    print(f"Skin deformation checks passed across {len(rows)} captures")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as exc:
        sys.exit(f"Fold check failed — {exc}")
