#!/usr/bin/env python3
"""Compare the projected finger folds in Glove and the final Yard Hands movie.

    python3 -B Tools/check-nell-crease.py
    python3 -B Tools/check-nell-crease.py --yard other.mp4 --profiles
    /Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13 -B Tools/check-nell-crease.py

Requires FFmpeg, FFprobe and NumPy. This diagnostic leaves both clips untouched.
It projects the exported NP01 hand through the authored camera, follows NF01's
principal crease and samples the two flanks plus the middle of the joint. All
measurements use 1440 x 1036 display pixels, with no image registration or
exposure correction. The even, zero-based Blender frames have exact matches
in the 60 Hz clip. The fist occludes most dorsal surfaces and is excluded.

Width and trough location are in the NF01 rest chart, not posed world mm.
Depth is contrast in display code values, not geometry. For the physical
displacement and full-take continuity use check-nell-fold.py. These signals
include lighting, postprocessing and encoding. Edge selection requires a
clear boundary in both images and cannot prove perfect pose registration.
"""
import argparse
import json
import math
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib

try:
    import numpy as np
except ImportError:
    sys.exit("NumPy is required. Run with the bundled Blender Python as shown in this tool's docstring.")


ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "AliceSlop/Content/Orra"
STAGE = ROOT / "AliceSlop/Source/AliceSlop/OrraGloveStage.h"
PHASES = {"open": (0, 4, 8, 10, 12, 148, 152, 156, 160, 164, 166),
          "extended": (*range(20, 31, 2), *range(122, 139, 2)),
          "return": tuple(range(104, 121, 2))}
FRAMES = sorted({f for frames in PHASES.values() for f in frames})
OFFSETS = np.round(np.arange(-1.2, 1.21, .05), 2)
WRIST = np.array([8.015, -26.673, 88.668])


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def matrix(q):
    x, y, z, w = q
    return np.eye(3)+2*np.array([[-y*y-z*z, x*y-w*z, x*z+w*y],
                                 [x*y+w*z, -z*z-x*x, y*z-w*x],
                                 [x*z-w*y, y*z+w*x, -x*x-y*y]])


class Geometry:
    def __init__(self):
        stage = STAGE.read_text()
        self.focal = 720./math.tan(math.radians(float(re.search(r"Fov=([0-9.]+)", stage)[1]))/2)
        self.camera = np.array([list(map(float, re.findall(r"-?\d+\.\d+", line)))
                                for line in stage.splitlines() if "{FVector(" in line])
        require(self.camera.shape == (168, 26), "Expected 168 glove camera records")
        nf = (DATA/"nell_digit_folds.orra").read_bytes()
        require(nf[:4] == b"NF01", "Wrong crease file format")
        self.arcs = np.frombuffer(nf, "<f4", offset=4).reshape(2, 5, 4043, 12)[0, :, :3720]
        self.arcs = self.arcs.reshape(5, 93, 40, 12).astype(float)
        packed = (DATA/"nell_glove_surface.orra").read_bytes()
        raw = zlib.decompress(memoryview(packed)[4:])
        require(struct.unpack_from("<I", packed)[0] == len(raw) and
                struct.unpack_from("<4sIII", raw) == (b"NP01", 0, 169, 4), "Wrong hand clip format")
        # Positions and normals have independently permuted moving/static rows.
        off = 16
        self.channels = {}
        for j in range(4):
            n, moving, fixed = struct.unpack_from("<3I", raw, off)
            require(n == moving+fixed == 89465, "Invalid NP01 channel")
            off += 12
            size = fixed+169*moving
            if j in (0, 2):
                ids = np.frombuffer(raw, "<i4", n, off)
                require(np.array_equal(np.sort(ids), np.arange(n)), "Invalid NP01 row order")
                index = np.argsort(ids)[:20215]
                rest = np.frombuffer(raw, "<f4", 3*n, off+4*n).reshape(n, 3)[index]
                samples = np.frombuffer(raw, "<i2", 3*size, off+16*n).reshape(size, 3)
                self.channels[j] = (index, rest, samples, moving, fixed)
            off += 16*n+6*size
        require(off == len(raw), "Truncated or trailing hand clip data")

    def sample(self, j, f):
        index, rest, samples, moving, fixed = self.channels[j]
        source = np.where(index < moving, index+(f+1)*moving+fixed, index-moving)
        points = samples[source]*.0005
        if j == 0:
            points += rest
        return points.reshape(5, 4043, 3)[:, :3720].reshape(5, 93, 40, 3)

    def project(self, f):
        row = self.camera[f]
        hand, camera = matrix(row[17:21]), matrix(row[21:25])
        point = ((self.sample(0, f)-WRIST) @ hand.T-row[6:9]) @ camera
        require(point[..., 0].min() > 0, "Projected hand behind the camera")
        xy = point[..., 1:]/point[..., :1]*[self.focal, -self.focal]+[719.5, 517.5]
        return xy, self.sample(2, f) @ hand.T @ camera


def validate(path, rate):
    source = subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                                      "stream=width,height,r_frame_rate,nb_frames", "-of", "json", str(path)])
    meta, = json.loads(source)["streams"]
    require(meta["width"]*1036 == 1440*meta["height"] and meta["r_frame_rate"] == f"{rate}/1"
            and meta.get("nb_frames") == str(7*rate), f"Expected a seven-second {rate} Hz Glove take at {path}")


def frames(path, rate):
    select = "+".join(f"eq(n,{f*rate//24})" for f in FRAMES)
    cmd = ["ffmpeg", "-v", "error", "-threads", "1", "-i", str(path), "-vf",
           f"select='{select}',scale=1440:1036:flags=lanczos", "-fps_mode", "passthrough",
           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as proc:
        for f in FRAMES:
            data = proc.stdout.read(1036*1440*3)
            require(len(data) == 1036*1440*3, f"Missing paired frame {f} from {path}")
            yield np.frombuffer(data, "u1").reshape(1036, 1440, 3)
        require(proc.wait() == 0, f"Decode failed for {path}")


def rgb(images, xy):
    """Bilinear lookup at projected coordinates in both films."""
    x, y = np.moveaxis(np.clip(xy, 0, [1438.999, 1034.999]), -1, 0)
    i, j = x.astype(int), y.astype(int)
    a, b = (x-i)[..., None], (y-j)[..., None]
    return ((1-b)*((1-a)*images[:, j, i]+a*images[:, j, i+1])
            + b*((1-a)*images[:, j+1, i]+a*images[:, j+1, i+1]))


def edges(images, xy):
    """Strongest silhouette edge within 10 pixels of each projected extremity."""
    rows = np.arange(44, 82, 2)
    axis = xy.mean(1)
    tangent = axis[rows+2]-axis[rows-2]
    tangent /= np.linalg.norm(tangent, axis=-1)[:, None]
    normal = np.stack([tangent[:, 1], -tangent[:, 0]], axis=-1)
    offsets = np.arange(-10, 10.1, .2)
    pairs = []
    for sign in (-1, 1):
        points = xy[rows]
        pick = np.argmax(np.sum(points*normal[:, None, :]*sign, axis=-1), axis=1)
        at = points[np.arange(len(pick)), pick]
        sample = rgb(images, at[:, None, :]+normal[:, None, :]*sign*offsets[None, :, None])
        contrast = np.linalg.norm(sample[:, :, 10:]-sample[:, :, :-10], axis=-1)
        bins = offsets[5:-5]
        peak = bins[contrast.argmax(axis=-1)]
        clear = (contrast.max(axis=-1) > 55).all(0) & (abs(peak).max(0) < 5)
        weights = contrast*np.exp(-.5*(bins[None, None, :]-peak[:, :, None])**2)
        centre = np.sum(weights*bins, axis=-1)/(weights.sum(-1)+1.e-7)
        pairs.extend(abs(centre[0, clear]-centre[1, clear]))
    return pairs


def fold(images, xy, normals, arcs, joint):
    # NF01 field 1 is the signed distance to the main crease. Interpolate
    # across the skin rings and use only columns facing the lens.
    cols = np.arange(-7, 8)
    rings = slice(joint-5, joint+6)
    distance = arcs[rings][:, cols, 1].T
    points = xy[rings][:, cols].swapaxes(0, 1)
    require(np.all(np.diff(distance, axis=1) > 0) and np.max(distance[:, 0]) <= OFFSETS[0]
            and np.min(distance[:, -1]) >= OFFSETS[-1], "Invalid NF01 crease coordinates")
    paths = np.array([np.stack([np.interp(OFFSETS, d, p[:, k]) for k in (0, 1)], axis=1)
                      for d, p in zip(distance, points)])
    visible = (normals[joint, cols, 0] < -.45) & np.all((paths > 0) & (paths < [1439, 1035]), axis=(1, 2))
    sample = rgb(images, paths)
    luma = sample @ np.array([.2126, .7152, .0722])
    # Sample the adjacent banks without including the next fold or sleeve.
    left = (OFFSETS >= -.45) & (OFFSETS <= -.21)
    right = (OFFSETS >= .48) & (OFFSETS <= .70)
    centre = (OFFSETS >= -.10) & (OFFSETS <= .30)
    for side, field in (("lit", (cols >= 2) & (cols <= 5)), ("middle", abs(cols) <= 1),
                        ("shade", (cols >= -6) & (cols <= -3))):
        mask = field & visible
        if mask.sum() < 2:
            continue
        profile = luma[:, mask].mean(1)
        banks = (profile[:, left].mean(1)+profile[:, right].mean(1))/2.
        trough = profile[:, centre].min(1)
        position = OFFSETS[centre][profile[:, centre].argmin(1)]
        redness = (sample[..., 0]-sample[..., 1])[:, mask].mean(1)
        colour = redness[:, centre].max(1)-(redness[:, left].mean(1)+redness[:, right].mean(1))/2.
        width = (profile[:, (OFFSETS >= -.3) & (OFFSETS <= .5)] < ((banks+trough)/2)[:, None]).sum(1)*.05
        yield side, np.stack([banks-trough, banks, colour, position, width]), profile


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--reference", type=Path, default=ROOT/"Previews/Nell-Night-Glove.mp4")
    parser.add_argument("--yard", type=Path, default=ROOT/"Previews/Nell-Yard-Hands.mp4")
    parser.add_argument("--profiles", action="store_true", help="Print median cross-sections every 0.2 chart mm")
    args = parser.parse_args()
    validate(args.reference, 24)
    validate(args.yard, 60)
    geometry = Geometry()
    groups = {k: {} for k in PHASES}
    for f, a, b in zip(FRAMES, frames(args.reference, 24), frames(args.yard, 60), strict=True):
        xy, normals = geometry.project(f)
        images = np.stack([a, b])
        group = next(groups[k] for k, ids in PHASES.items() if f in ids)
        for d, digit in ((1, "index"), (2, "middle")):
            group.setdefault(digit, []).extend(edges(images, xy[d]))
            for row, joint in ((36, "PIP"), (64, "DIP")):
                for side, stats, profile in fold(images, xy[d], normals[d], geometry.arcs[d], row):
                    group.setdefault((digit, joint, side), []).append((stats, profile))
    print(f"{len(FRAMES)} exact frame pairs. Medians shown as Blender/Yard. Y and R-G range over 255 codes.")
    print("Drop = bank mean minus trough. R-G = local redness increase. Centre and half-depth width in chart mm.")
    if args.profiles:
        print("Profile offsets", OFFSETS[::4])
    for name, group in groups.items():
        print(f"\n{name} ({len(PHASES[name])} pairs)")
        for key, values in group.items():
            require(len(values), f"No valid measurements for {name} {key}")
            if isinstance(key, str):
                p50, p90 = np.percentile(values, [50, 90])
                print(f"{key} {len(values)} edges, median/P90 absolute discrepancy {p50:.2f}/{p90:.2f} px")
                continue
            samples, profiles = zip(*values)
            fields = ("drop", "banks", "R-G", "centre", "width")
            report = "  ".join(f"{s} {a:.2f}/{b:.2f}" for s, (a, b) in zip(fields, np.median(samples, 0)))
            print(f"  {key[1]} {key[2]:6s} n={len(values):2d}  {report}")
            if args.profiles:
                for label, profile in zip(("Blender", "Yard"), np.median(profiles, 0)):
                    print("   ", label, profile[::4].round(1))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, struct.error, zlib.error, subprocess.CalledProcessError) as exc:
        sys.exit(f"Crease diagnostic failed — {exc}")
