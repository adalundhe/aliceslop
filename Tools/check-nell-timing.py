"""Locate changes of cadence in matched, fixed-camera Unreal captures.

Run python3 Tools/check-nell-timing.py [--clip walk] [--top 4].
Requires ffmpeg and ffprobe. Frame numbers match take%04d.png.

This measures image change. Lighting, rain, occlusion and moving props count.
An abrupt physical event can be intentional. Review the listed frames in
context. No single score measures animation quality or anatomical motion.
"""
import argparse
import json
import statistics
import subprocess
from fractions import Fraction
from pathlib import Path


PREVIEWS = Path(__file__).resolve().parents[1] / "Previews"
FPS = 30
# Each range is a continuous take. The second half of Nell.mp4 moves the
# camera. Reject comparisons across that transition and the climb cut.
CLIPS = {
    "walk": ("Nell-Walk.mp4", 1600, [("walk", 0, 240)]),
    "climb": ("Nell-Climb.mp4", 1600, [("side", 0, 120), ("back", 120, 240)]),
    "idle": ("Nell.mp4", 1920, [("idle", 0, 240)]),
}
# Downweight tiny codec differences and cap the influence of glints.
WEIGHT = bytes(max(0, min(delta - 1, 48)) for delta in range(256))


def changes(path, width, stop, torso):
    """Return mean absolute luma change ending at each source frame."""
    info = subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0",
        "-show_entries", "stream=width,height,avg_frame_rate,r_frame_rate",
        "-of", "json", str(path),
    ])
    stream = json.loads(info)["streams"][0]
    if ((stream["width"], stream["height"]) != (width, 1200) or
            any(Fraction(stream[key]) != FPS for key in ("avg_frame_rate", "r_frame_rate"))):
        raise ValueError(f"Expected {width} × 1200 at {FPS} fps in {path}")
    height = 1200 * 320 // width
    # Spatial averaging before differencing reduces texture crawl. Preserve
    # every time sample, including repeated frames. tblend omits frame zero.
    # A red warning line crosses the floor and disappears in one frame in
    # the baseline walk (206 → 207). Keep the lamp and that strip of floor
    # out of both walk measurements. --full-frame includes boots and effects.
    crop = "crop=240:192:64:0," if torso else ""
    filters = (f"trim=end_frame={stop},scale=320:{height}:flags=area,"
               f"{crop}format=gray,tblend=all_mode=difference")
    data = subprocess.check_output([
        "ffmpeg", "-v", "error", "-xerror", "-i", str(path), "-an",
        "-vf", filters, "-fps_mode", "passthrough", "-pix_fmt", "gray",
        "-f", "rawvideo", "-",
    ])
    size = 240 * 192 if torso else 320 * height
    if len(data) != (stop - 1) * size:
        raise ValueError(f"Expected {stop - 1} frame differences from {path}")
    pixels = memoryview(data.translate(WEIGHT))
    return [None] + [sum(pixels[i:i + size]) / size for i in range(0, len(pixels), size)]


def cadence(activity, start, stop):
    """Compare each transition with its immediate temporal neighbourhood.

    Measure departures from a five-sample median. A steady pan and monotonic
    ramps have zero residual, even at the start of motion. A repeated frame
    produces a dip. A sudden displacement produces a peak. Keep the sign.
    """
    residual = {}
    for n in range(start + 3, stop - 2):
        expected = statistics.median(activity[n-2:n+3])
        residual[n] = activity[n] - expected
    return residual


def report(label, activity, start, stop, count):
    residual = cadence(activity, start, stop)
    magnitudes = [abs(d) for d in residual.values()]
    p95 = statistics.quantiles(magnitudes, n=100, method="inclusive")[94]
    mean = statistics.mean(activity[start+1:stop])
    total = sum(activity[start+1:stop])
    relative = f"{100*sum(magnitudes)/total:.2f}%" if total > 0 else "n/a"
    print(f"  {label:<4}  mean change {mean:.4f}   p95 departure {p95:.4f}"
          f"   absolute departures / total change {relative}")
    taken = []
    for n in sorted(residual, key=lambda i: abs(residual[i]), reverse=True):
        # Avoid reporting several frames of one event as distinct spikes.
        if not residual[n] or any(abs(n - prev) < 6 for prev in taken):
            continue
        window = " ".join(f"{x:.3f}" for x in activity[n-2:n+3])
        print(f"        {n-1:03d} → {n:03d}  {n/FPS:5.2f}s  {residual[n]:+.4f}   {window}")
        taken.append(n)
        if len(taken) == count:
            break


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clip", choices=CLIPS, action="append", help="Repeat to select several studies")
    parser.add_argument("--old", type=Path, default=PREVIEWS / "Previous/Nell-Timing")
    parser.add_argument("--new", type=Path, default=PREVIEWS)
    parser.add_argument("--top", type=int, default=3, help="Events per take")
    parser.add_argument("--full-frame", action="store_true", help="Include the walk's lamp and floor")
    args = parser.parse_args()
    if args.top < 1:
        parser.error("--top must be positive")
    print("Mean change is a motion proxy in luma levels per frame.")
    print("Departure is the difference from a five-transition median.")
    print("Rows show zero-based frame pairs, time, signed departure and five changes.")
    print("Check lighting, fast actions and contacts before judging a spike.")
    for name in args.clip or CLIPS:
        filename, width, takes = CLIPS[name]
        end = takes[-1][2]
        torso = name == "walk" and not args.full_frame
        old = changes(args.old / filename, width, end, torso)
        new = changes(args.new / filename, width, end, torso)
        for take, start, stop in takes:
            region = "upper walk crop" if torso else "full frame"
            print(f"\n{filename} · {take} · frames {start}–{stop-1} · {region}")
            report("old", old, start, stop, args.top)
            report("new", new, start, stop, args.top)


if __name__ == "__main__":
    main()
