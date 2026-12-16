#!/usr/bin/env python3
"""Paired 4K60 screen-space transient audit. Read RainVisibility.md for controls.

    python3 -B rain_visibility.py before.mp4 after.mp4 --frames 3:27
    python3 -B rain_visibility.py before.mp4 after.mp4 --frames 3:65 --exclude 30:43

Outputs JSON to stdout. Intervals are zero-based, end-exclusive. No video edits.
"""
import argparse
from fractions import Fraction
import json
from pathlib import Path
import subprocess
import sys

try:
    import numpy as np
except ImportError:
    sys.exit("Requires NumPy. Use Blender's bundled Python as documented in RainVisibility.md.")


DEFAULTS = ["passage:1488,444,180,168", "facade:3300,168,180,168"]
LEVELS = (1, 2, 4, 8)


def interval(text):
    start, end = map(int, text.split(":"))
    if not 0 <= start < end:
        raise ValueError("Expected a nonempty, zero-based START:END interval")
    return start, end


def regions(specs, scale):
    boxes = {}
    for spec in specs:
        name, coords = spec.split(":")
        x, y, w, h = map(int, coords.split(","))
        if (not name or name in boxes or min(x, y) < 0 or min(w, h) < 36
                or x+w > 3840 or y+h > 2160 or any(i % scale for i in (x, y, w, h))):
            raise ValueError(f"Invalid region {spec}. Use unique names and multiples of {scale}.")
        boxes[name] = (x, y, w, h)
    return boxes


def decode(path, boxes, start, end):
    """Crop before transfer. Serial decodes preserve all adjacent source frames."""
    source = str(path.resolve(strict=True))
    probe = subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_packets",
        "-show_entries", "stream=width,height,codec_name,pix_fmt,color_range,color_space,time_base:packet=pts",
        "-of", "json", source])
    data = json.loads(probe)
    info, = data["streams"]
    pts = sorted(int(p["pts"]) for p in data["packets"])
    tick = Fraction(info["time_base"])
    if (info["width"], info["height"]) != (3840, 2160) or end >= len(pts):
        raise ValueError(f"{path} needs 3840x2160 and frames through {end} inclusive")
    if any((t-pts[0])*tick*60 != i for i, t in enumerate(pts[:end+1])):
        raise ValueError(f"{path} needs consecutive 60 Hz presentation timestamps")
    info.update(path=source, video_packets=len(pts), initial_pts=pts[0])

    n = len(boxes)
    width = max(w for _, _, w, _ in boxes.values())
    height = max(h for _, _, _, h in boxes.values())
    frames = end-start+2
    size = frames * n * width * height
    if size > 16 * 1024**2 or width * height > 512**2 or n > 8:
        raise ValueError("Shorten the interval or reduce the number or dimensions of the regions")
    graph = f"[0:v:0]trim=start_frame={start-1}:end_frame={end+1},format=gray"
    if n == 1:
        x, y, w, h = next(iter(boxes.values()))
        graph += f",crop={w}:{h}:{x}:{y}[out]"
    else:
        graph += f",split={n}" + "".join(f"[a{i}]" for i in range(n))
        for i, (x, y, w, h) in enumerate(boxes.values()):
            graph += f";[a{i}]crop={w}:{h}:{x}:{y},pad={width}:{height}:0:0[b{i}]"
        graph += ";" + "".join(f"[b{i}]" for i in range(n)) + f"hstack=inputs={n}[out]"
    raw = subprocess.check_output([
        "ffmpeg", "-nostdin", "-v", "error", "-xerror", "-threads", "1", "-noautorotate",
        "-filter_complex_threads", "1", "-i", source, "-filter_complex", graph,
        "-map", "[out]", "-frames:v", str(frames), "-fps_mode", "passthrough",
        "-pix_fmt", "gray", "-f", "rawvideo", "-"])
    if len(raw) != size:
        raise ValueError(f"{path} returned {len(raw)} of {size} expected bytes")
    stack = np.frombuffer(raw, np.uint8).reshape(frames, height, n, width)
    return info, {k: stack[:, :h, i, :w] for i, (k, (_, _, w, h)) in enumerate(boxes.items())}


def oriented(pulse, valid, step):
    """Twice the ridge prominence, supported at 4 of 5 points including centre."""
    def shift(arr, dy, dx):
        return np.roll(arr, (-dy, -dx), (0, 1))

    ridge = np.maximum(0, 2*pulse - shift(pulse, 0, step) - shift(pulse, 0, -step))
    ridge[~(valid & shift(valid, 0, step) & shift(valid, 0, -step))] = 0
    best = np.zeros_like(ridge)
    for slope in (-.5, 0., .5):
        taps = np.stack([shift(ridge, k*step, round(k*step*slope)) for k in (-2, -1, 1, 2)])
        taps.partition(1, axis=0)
        np.maximum(best, np.minimum(ridge, taps[1]), out=best)
    return best


class Distribution:
    """Accumulate exact integer area sums. Memory does not grow with the number of centres."""
    def __init__(self, unit):
        self.unit = unit
        self.bins = np.zeros(255*unit+1, np.int64)
        self.peak = 0
        self.location = None
        self.frames = 0

    def record(self, values, mask, frame, offset, factor):
        arr = values[mask]
        self.bins += np.bincount(arr, minlength=self.bins.size)
        peak = int(arr.max())
        self.frames += int(peak >= 2*self.unit)
        if peak > self.peak:
            self.peak = peak
            y, x = np.unravel_index(np.argmax(np.where(mask, values, -1)), values.shape)
            self.location = [frame, int(offset[0]+x*factor), int(offset[1]+y*factor)]

    def summary(self):
        n = int(self.bins.sum())
        q = np.searchsorted(self.bins.cumsum(), n*.999)
        axis = np.arange(self.bins.size)/self.unit
        return {"rms": float(np.sqrt((self.bins*axis**2).sum()/n)),
                "p999": float(q/self.unit), "max": self.peak/self.unit,
                "peak_frame_x_y_4k": self.location, "frames_ge2": self.frames,
                "ppm_ge": [round(float(self.bins[i*self.unit:].sum())*1e6/n, 3) for i in LEVELS]}


def analyse(pair, box, centres, start, scale):
    x, y, w, h = box
    area = scale**2
    step = max(1, round(3/scale))
    border = 3*step
    total = used = 0
    empty = []
    light = []
    names = ("bright", "bright_fall", "bright_cross", "dark", "dark_fall", "dark_cross")
    metrics = [{name: Distribution(2*area) for name in names} for _ in pair]
    for frame in centres:
        triplets = []
        for clip in pair:
            a = clip[frame-start:frame-start+3]
            triplets.append(a.reshape(3, h//scale, scale, w//scale, scale).sum((2, 4), dtype=np.int16))
        mask = np.ones_like(triplets[0][0], bool)
        for prev, _, nxt in triplets:
            mask &= (np.abs(prev-nxt) <= 3*area) & (np.minimum(prev, nxt) >= 5*area)
            mask &= np.maximum(prev, nxt) <= 200*area
            bg = prev+nxt
            for axis in (0, 1):
                for sign in (-1, 1):
                    mask &= np.abs(bg-np.roll(bg, sign*step, axis)) <= 12*area
        # No wrapped samples contribute. Preserve the support halo for the line probes.
        core = np.zeros_like(mask)
        cut = np.s_[border:-border, border:-border]
        core[cut] = mask[cut]
        total += mask[cut].size
        if not core.any():
            empty.append(frame)
            continue
        used += int(core.sum())
        light.append([float(np.mean(b[core])/area) for _, b, _ in triplets])
        for hist, (a, b, c) in zip(metrics, triplets):
            for prefix, sign in (("bright", 1), ("dark", -1)):
                pulse = np.maximum(0, np.minimum(sign*(b-a), sign*(b-c)))
                hist[prefix].record(2*pulse, core, frame, (x, y), scale)
                hist[prefix+"_fall"].record(oriented(pulse, mask, step), core, frame, (x, y), scale)
                hist[prefix+"_cross"].record(oriented(pulse.T, mask.T, step).T, core, frame, (x, y), scale)
    result = {"valid": used, "possible": total, "empty_frames": empty, "probe_span_px": 4*step}
    if used:
        result["mean_frame_luma"] = np.mean(light, axis=0).tolist()
        for label, stats in zip(("before", "after"), metrics):
            result[label] = {k: value.summary() for k, value in stats.items()}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--frames", type=interval, default=(3, 27), metavar="START:END")
    parser.add_argument("--exclude", type=interval, action="append", default=[], metavar="START:END")
    parser.add_argument("--roi", action="append", metavar="NAME:X,Y,W,H")
    parser.add_argument("--scale", type=int, choices=(2, 3, 4), default=3)
    args = parser.parse_args()
    start, end = args.frames
    if start < 1:
        parser.error("A centre needs its predecessor. First usable centre is 1.")
    boxes = regions(args.roi or DEFAULTS, args.scale)
    before, left = decode(args.before, boxes, start, end)
    after, right = decode(args.after, boxes, start, end)
    # Reject common illumination changes in either film and their temporal neighbours.
    flashes = set()
    for movie in (left, right):
        for region in movie.values():
            medians = np.median(region, axis=(1, 2))
            for t in np.flatnonzero(np.abs(np.diff(medians)) > 4):
                flashes.update((int(t+start-1), int(t+start)))
    centres = [i for i in range(start, end)
               if not any(lo-1 <= i <= hi for lo, hi in args.exclude)
               and not flashes.intersection((i-1, i, i+1))]
    if not centres:
        parser.error("All triplets excluded. Choose a steady interval.")
    result = {"inputs": [before, after], "window": [start, end], "excluded_ranges": args.exclude,
              "brightness_change_frames": sorted(flashes), "centres": centres, "regions_xywh": boxes,
              "levels": LEVELS, "signal": "8-bit decoded gray codes. Content and codec can both contribute."}
    for scale in (1, args.scale):
        result[str(3840//scale)] = {
            k: analyse((left[k], right[k]), box, centres, start, scale) for k, box in boxes.items()}
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as problem:
        sys.exit(str(problem))
