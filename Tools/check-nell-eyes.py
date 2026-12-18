#!/usr/bin/env python3
"""Measure paired eye-area light and colour in the two Listening deliveries.

    python3 -B Tools/check-nell-eyes.py
    python3 -B Tools/check-nell-eyes.py --yard next.mp4 --log next.log
    python3 -B Tools/check-nell-eyes.py --preflight

Uses FFmpeg, FFprobe and NumPy. Track the authored pupil from the rest UV,
evaluated cornea, skull and camera. Compare identical pixel windows in both
movies, with no registration, exposure correction or temporal interpolation.
Only the 96 exact frame pairs are eligible. Separate blinks from open eyes
and exclude the release into the next pose. Screen sides are viewer-relative.

An iris is only about eight delivery pixels across. These are neighbourhood
samples, not material IDs. They include lashes, partial coverage, compression,
shading, any registration error and the renderer's temporal filtering. Eye
peak is the brightest local pixel, not necessarily a corneal reflection.
The one-to-three pixel contrast ratio is invariant to uniform exposure gain
and offset in display space. Grain and aliasing can raise it too. Compare
it with the gradient correlation, which penalizes displaced or noisy edges.
"""
import argparse
import ast
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib

try:
    import numpy as np
except ImportError:
    folder = Path("/Applications/Blender.app/Contents/Resources")
    python = next(folder.glob("*/python/bin/python3.*"), None)
    if not python or python.resolve() == Path(sys.executable).resolve():
        sys.exit("Requires NumPy, as shipped with Blender.")
    os.execv(python, [str(python), *sys.argv])

ROOT = Path(__file__).resolve().parents[1]
GAME = ROOT / "AliceSlop"
DATA = GAME / "Content/Orra"
SOURCE = GAME / "Source/AliceSlop"
WIDTH, HEIGHT = 1008, 1288
X, Y, W, H = 480, 126, 138, 116


def check(ok, why):
    if not ok:
        raise ValueError(why)


def cast_eye():
    raw = (DATA / "cast.orra").read_bytes()
    if raw[:4] == b"ORZ1":
        raw = zlib.decompress(raw[8:])
    check(raw[:4] == b"ORR2", "Expected ORR2 cast")
    offset = 8
    for _ in range(struct.unpack_from("<I", raw, 4)[0]):
        actor, part, n, flags = struct.unpack_from("<32s16sII", raw, offset)
        offset += 56
        if actor.rstrip(b"\0") == b"nell" and part.rstrip(b"\0") == b"head":
            check(flags == 3 and n % 3 == 0, "Missing head UV or tags")
            tags = np.frombuffer(raw, "<u2", n//3, offset+40*n)
            eye = ((tags & 255) == 12).repeat(3)
            p = np.frombuffer(raw, "<f4", n*10, offset).reshape(n, 10)[eye, :3]
            uv = np.frombuffer(raw, "<f4", n*2, offset+40*n+2*(n//3)).reshape(n, 2)[eye]
            return p, uv*1254.
        offset += 40*n + (2*(n//3) if flags & 1 else 0) + (8*n if flags & 2 else 0)
    raise ValueError("Missing Nell head")


def samples():
    # Bind by exact rest positions. Split normals can duplicate an eye vertex.
    p, uv = cast_eye()
    raw = zlib.decompress((DATA / "nell_performance.orra").read_bytes()[4:])
    check(struct.unpack_from("<4siii", raw) == (b"NP01", 97, 192, 5), "Expected Listening NP01")
    offset = 16
    for _ in range(5):
        n, m, k = struct.unpack_from("<iii", raw, offset)
        offset += 12
        if n == 23647:
            check(n == m+k, "Sparse eye clip")
            bind = np.frombuffer(raw, "<f4", 3*n, offset+4*n).reshape(n, 3)
            delta = np.frombuffer(raw, "<i2", 3*(k+192*m), offset+16*n).reshape(-1, 3)
            _, first, inv = np.unique(np.vstack((p, bind)), axis=0, return_index=True, return_inverse=True)
            src = first[inv[len(p):]]
            check(src.max() < len(p), "Stale cast eye bind")
            chart = uv[src]
            break
        offset += 16*(m+k)+6*(k+192*m)
    else:
        raise ValueError("Missing NP01 cornea")
    # Same local least-squares interpolation as Art/nell_fixation.py.
    tree = ast.parse((ROOT / "Art/nell_fixation.py").read_text())
    centres = next(ast.literal_eval(s.value) for s in tree.body if isinstance(s, ast.Assign)
                   and any(isinstance(t, ast.Name) and t.id == "PUPILS" for t in s.targets))
    pairs = []
    for c in centres.values():
        ids = np.flatnonzero((np.linalg.norm(chart-c, axis=1) < 3.) & (bind[:, 0] > 7.))
        points = np.c_[chart[ids]-c, np.ones(len(ids))]
        check(np.linalg.matrix_rank(points) == 3, "Pupil not resolved in rest UV")
        index = np.where(ids < m, ids + np.arange(0, 192, 2)[:, None]*m + k, ids-m)
        pairs.append(np.linalg.pinv(points)[2] @ (bind[ids]+delta[index]*.0005))
    return np.stack(pairs, axis=1)


def rotation(q):
    x, y, z, w = q
    return np.eye(3)+2*np.array([[-y*y-z*z, x*y-w*z, x*z+w*y],
                                 [x*y+w*z, -z*z-x*x, y*z-w*x],
                                 [x*z-w*y, y*z+w*x, -x*x-y*y]])


def stage_camera():
    stage = (SOURCE / "OrraNightStanding.h").read_text()
    vector = lambda s: np.fromstring(s, sep=",")
    eye = vector(re.search(r"Eye=FVector\(([^)]+)", stage)[1])
    camera = rotation(vector(re.search(r"Camera=FQuat\(([^)]+)", stage)[1]))
    focal = .5*WIDTH/math.tan(math.radians(float(re.search(r"Fov=([\d.]+)", stage)[1]))/2)
    return eye, camera, focal


def project():
    pose = (SOURCE / "OrraListeningStage.inl").read_text()
    skull = re.findall(r"{FVector\(([^)]*)\),FQuat\(([^)]*)\)", pose)
    check(len(skull) == 192, "Expected 192 Listening poses")
    vector = lambda s: np.fromstring(s, sep=",")
    eye, camera, focal = stage_camera()
    pivot = json.loads((ROOT / "Art/Anatomy/NellJaw.json").read_text())["pivot_cm"]
    pairs = []
    for (p, q), points in zip(skull[::2], samples(), strict=True):
        view = ((points-pivot) @ rotation(vector(q)).T + vector(p) - eye) @ camera
        xy = view[:, 1:]/view[:, :1]*[focal, -focal] + [(WIDTH-1)/2-X, (HEIGHT-1)/2-Y]
        check(np.all((xy > 23) & (xy < [W-23, H-23])), "Pupil left standing crop")
        pairs.append(xy[np.argsort(xy[:, 0])])
    return pairs


def clip(path, step, rate, count):
    meta = subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "v:0",
                                    "-show_entries", "stream=width,height,r_frame_rate,nb_frames",
                                    "-of", "json", str(path)])
    info, = json.loads(meta)["streams"]
    check(info["width"] * HEIGHT == info["height"] * WIDTH and info["width"] >= WIDTH and
          (info["r_frame_rate"], info.get("nb_frames")) == (f"{rate}/1", str(count)),
          f"Unexpected Listening clip at {path}")
    vf = f"select='not(mod(n,{step}))',scale={WIDTH}:{HEIGHT}:flags=lanczos,crop={W}:{H}:{X}:{Y}"
    raw = subprocess.check_output(["ffmpeg", "-v", "error", "-nostdin", "-i", str(path), "-vf", vf,
                                   "-frames:v", "96", "-fps_mode", "passthrough", "-pix_fmt",
                                   "rgb24", "-f", "rawvideo", "-"])
    return np.frombuffer(raw, "u1").reshape(96, H, W, 3)


def lighting_frames(production=False):
    # Read the actual Unreal render before groom resolve or encoding. Keep
    # this quick light isolation test separate from the delivery numbers.
    folder = GAME / "Saved"
    if not production:
        folder /= "NellReviewFrames"
    folder /= "OrraYardListening"
    raw = subprocess.check_output([
        "ffmpeg", "-nostdin", "-v", "error", "-i", str(folder / "take%04d.png"),
        "-vf", f"select='not(mod(n,5))',scale={WIDTH}:{HEIGHT}:flags=lanczos,crop={W}:{H}:{X}:{Y}",
        "-frames:v", "5", "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"])
    return np.frombuffer(raw, "u1").reshape(5, H, W, 3)


def measure(images, pair, side):
    # Rotate the sample windows with the head. Keep native pixel centres.
    y, x = np.indices((H, W)) - pair[side, ::-1, None, None]
    a, b = (pair[1]-pair[0])/np.linalg.norm(pair[1]-pair[0])
    u, v = (x*a+y*b)*(1-2*side), y*a-x*b
    r = np.hypot(u, v)

    def box(l, h, top, bottom):
        return (u >= l) & (u <= h) & (v >= top) & (v <= bottom)

    regions = dict(eye=box(-8, 8, -2.3, 2.5), iris=(r > 1.7) & (r < 3.6) & (v > -1.2) & (v < 2.3),
                   pupil=r < 1.56, sclera=box(-6.8, -4.7, -1.6, 1.65) | box(4.7, 6.8, -1, 1.8),
                   inner=box(7, 10, -.5, 2.7), upper=box(-7, 7, -7, -4), brow=box(-7, 7, -11, -8),
                   forehead=box(-5, 5, -21, -15), lower=box(-6, 6, 4.5, 8), cheek=box(-8, 5, 10, 17),
                   bridge=box(17, 20, -2.5, 10.5))
    # A dark lower rim can visually extend the opening even when the wet
    # margins agree in 3D. Compare the transition itself at delivery size.
    # These are rows relative to the moving pupil, not vertex distances.
    for name, row in [('lash', -2), ('rim', 4), ('sill', 5), ('recovery', 6)]:
        regions[name] = box(-3, 3, row-.5, row+.5)
    for name, region in regions.items():
        pixels = images[:, region]
        luma = pixels @ np.array([.2126, .7152, .0722])
        yield name, np.column_stack([luma.mean(1), luma.std(1), luma.max(1), pixels.mean(1)])


def edge_stats(luma):
    # Gradients share the same midpoints and footprints at both spacings.
    def differences(d):
        start = (3-d)//2
        stop = start + d
        gx = luma[:, 1:-1, stop:stop+w-3] - luma[:, 1:-1, start:start+w-3]
        gy = luma[:, stop:stop+h-3, 1:-1] - luma[:, start:start+h-3, 1:-1]
        return np.concatenate((gx.reshape(2, -1), gy.reshape(2, -1)), axis=1)

    _, h, w = luma.shape
    short, long = differences(1), differences(3)
    rms = np.sqrt(np.mean(short**2, axis=1))
    ratio = rms / np.maximum(1e-9, np.sqrt(np.mean(long**2, axis=1)))
    correlation = np.mean(short[0]*short[1]) / max(1e-9, rms.prod())
    return [*rms, *ratio, correlation]


def edge_report(images, pairs, side, exact):
    for state, mask in (("open", exact[:, 9] <= .1), ("blink", exact[:, 9] > .1)):
        rows = []
        for j in np.flatnonzero(mask & (exact[:, 2] >= .99999)):
            x, y = np.rint(pairs[j][side]).astype(int)
            patch = images[:, j, y-6:y+7, x-11:x+12]
            rows.append(edge_stats(patch @ np.array([.2126, .7152, .0722])))
        if rows:
            a, b, c, d, corr = np.median(rows, axis=0)
            print(f"  {state} edges n={len(rows)}   1px RMS {a:.2f}/{b:.2f}   "
                  f"1px/3px {c:.3f}/{d:.3f}   correlation {corr:.3f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--yard", type=Path)
    parser.add_argument("--log", type=Path)
    tests=parser.add_mutually_exclusive_group()
    tests.add_argument("--preflight", action="store_true", help="Measure the five unencoded pairs from nell-yard-light.sh")
    tests.add_argument("--opening", action="store_true", help="Measure the first five aligned unencoded pairs in the production render")
    args = parser.parse_args()
    if args.preflight and (args.log or args.yard):
        parser.error("Preflight reads the separate review directory and log")
    logfile = args.log or GAME / "Saved" / ("NellLightListening.log" if args.preflight else "NellYardListening.log")
    records = re.findall(r"YARD_LOOK ([^\n]+)", logfile.read_text(errors="replace"))
    looks = np.array([np.fromstring(s, sep=" ") for s in records])
    if args.opening:
        check(not args.yard, "The opening is measured from the raw production frames")
        looks = looks[:21]
    count = 21 if args.preflight or args.opening else 720
    check(looks.shape == (count, 14) and np.array_equal(looks[:, 0], np.arange(count)), "Missing YARD_LOOK frames")
    exact = looks[:480:5]
    # The 60 Hz float clock accumulates up to .0023 source frames of drift.
    check(np.max(abs(exact[:, 1]-(97+2*np.arange(len(exact))))) < .003, "Listening clock changed")
    pairs = project()
    night = clip(ROOT / "Previews/Nell-Night-Listening.mp4", 2, 24, 192)
    if args.preflight or args.opening:
        print("Lighting preflight" if args.preflight else "Production opening", "before groom resolve or encoding")
        images = np.stack([night[:len(exact)], lighting_frames(args.opening)])
    else:
        images = np.stack([night, clip(args.yard or ROOT / "Previews/Nell-Yard-Listening.mp4", 5, 60, 720)])
    ids = np.flatnonzero((exact[:, 9] <= .1) & (exact[:, 2] >= .99999))
    check(len(ids) > 0, "No open eyes")
    print(f"{len(ids)}/{len(exact)} open exact pairs. Median display codes, Blender/Yard, per-window contrast is luma SD.")
    for side, label in enumerate(("screen left", "screen right")):
        result = {}
        for j in ids:
            for key, stats in measure(images[:, j], pairs[j], side):
                result.setdefault(key, []).append(stats)
        print(label)
        edge_report(images, pairs, side, exact)
        for name, rows in result.items():
            stats = np.median(rows, axis=0)
            print(f"  {name:9s}", "  ".join(f"{field} {a:.1f}/{b:.1f}"
                  for field, (a, b) in zip(("Y", "SD", "peak", "R", "G", "B"), stats.T)))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, struct.error, subprocess.CalledProcessError, zlib.error) as exc:
        sys.exit(f"Eye diagnostic failed — {exc}")
