"""Measure persistence where fingertips uncover Nell's left temple.

Use independent 1664 x 936 movie exports, --yaw -.66 --zoom .34 --ev .44
at 60 fps with identical tick, exposure and jitter. Give the --inspect current
take first. Include original zero-based frames 530 to 550 in each. Supply
--first 530 for short exports which start on the original frame 530.

    python3 -B OrraMetal/tests/TempleHistory.py current.mp4 beauty.mp4 --vectors vectors.mp4 --check

The broad crop includes the moving guard's rim. The same highlight on the same
moving surface can legitimately survive reprojection. A matching --inspect
vectors export isolates pixels where a fast opaque surface or lock gave way
to a much slower one. With --vectors the gate applies to that subset. Without
it the same gate applies to the entire mixed crop.

This compares encoded 8-bit luma in the marked crop. It does not establish
hair motion, contact, true radiance, cadence or stationary hair stability.
"""

import argparse
import json
from pathlib import Path
from subprocess import check_output


X, Y, W, H = 742, 132, 164, 78
START, END = 530, 550


def crop(path, first, speed=False):
    metadata = json.loads(check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-print_format", "json",
        "-show_entries", "stream=width,height,avg_frame_rate,pix_fmt", str(path)
    ]))["streams"][0]
    if (metadata["width"], metadata["height"], metadata["avg_frame_rate"], metadata["pix_fmt"]) != (
            1664, 936, "60/1", "yuv420p"):
        raise ValueError(f"Expected 1664x936 60 fps yuv420p at {path}, got {metadata}")
    count = END - START + 1
    plane = "format=rgb24,extractplanes=r" if speed else "extractplanes=y"
    raw = check_output([
        "ffmpeg", "-v", "error", "-threads", "1", "-filter_threads", "1",
        "-ss", f"{(START-first)/60:.6f}", "-i", str(path), "-an", "-frames:v", str(count),
        "-vf", f"crop={W}:{H}:{X}:{Y},{plane}", "-f", "rawvideo", "-"
    ])
    if len(raw) != count*W*H:
        raise ValueError(f"Missing frames {START} to {END} in {path}")
    return [raw[i:i+W*H] for i in range(0, len(raw), W*H)]


def reveals(current):
    # A bright area has vacated this address. Keep the dark interior
    # of the newly visible area. Exclude subpixel transitions on its edge.
    neighbours = (-W-1, -W, -W+1, -1, 0, 1, W-1, W, W+1)
    samples = []
    for t in range(2, len(current)-1):
        now = current[t]
        for y in range(1, H-1):
            for x in range(1, W-1):
                i = y*W+x
                if now[i] > 85 or current[t+1][i] > 95:
                    continue
                if max(current[t-2][i], current[t-1][i]) < 128:
                    continue
                if max(now[i+j] for j in neighbours) < 98:
                    samples.append((t, i))
    if len(samples) < 500:
        raise ValueError(f"Only {len(samples)} newly visible samples. Check framing and timestamps.")
    return samples


def transitions(samples, speed):
    # Red in --inspect vectors is the clamped composite speed in px/frame.
    # The generous gap tolerates 4:2:0 colour mixing around thin edges.
    result = [(t, i) for t, i in samples
              if speed[t][i] <= 97 and max(speed[t-1][i], speed[t-2][i]) >= 214]
    if len(result) < 250:
        raise ValueError("Too few fast-to-slow samples. Check the vectors export and framing.")
    return result


def compare(current, samples, speed, path, first):
    beauty = crop(path, first)
    # Check alignment on the bright cores too. A darkened take cannot pass
    # simply because it no longer leaves bright trails.
    cores = [abs(b[i]-c[i]) for b, c in zip(beauty, current)
             for i in range(W, W*H-W) if min(c[i-1:i+2]) > 136]
    if len(cores) < 500 or sorted(cores)[len(cores)//2] > 8:
        raise ValueError(f"Check framing, exposure, jitter and timing for {path}")
    print(path.name)
    passed = report("whole crop", current, beauty, samples)
    temple = [(t, i) for t, i in samples
              if (790 <= X+i%W < 900 and 135 <= Y+i//W < 160)
              or (758 <= X+i%W < 780 and 176 <= Y+i//W < 201)]
    if len(temple) < 250:
        raise ValueError("Check the left temple framing.")
    report("hair and eye", current, beauty, temple)
    if speed:
        passed = report("fast to slow", current, beauty, transitions(samples, speed))
    return passed


def report(label, current, beauty, samples):
    errors = sorted((beauty[t][i]-current[t][i], t, i) for t, i in samples)
    high = sum(e > 24 for e, _, _ in errors)
    p95 = errors[int(.95*len(errors))][0]
    peak, t, i = errors[-1]
    print(f"  {label:12}   {len(samples)} reveals   p95 {p95} Y'   "
          f"{high} over +24   peak {peak} at frame {START+t} ({X+i%W},{Y+i//W})")
    return p95 <= 12 and high <= .01*len(errors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("current", type=Path)
    parser.add_argument("beauty", nargs="+", type=Path)
    parser.add_argument("--vectors", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--first", type=int, default=0)
    args = parser.parse_args()
    if not 0 <= args.first <= START:
        parser.error(f"--first must be in 0..{START}")
    for path in [args.current, *args.beauty, args.vectors]:
        if path and not path.is_file():
            parser.error(f"Missing movie {path}")
    if args.vectors and any(args.vectors.samefile(p) for p in [args.current, *args.beauty]):
        parser.error("Supply a separate vectors export.")
    current = crop(args.current, args.first)
    samples = reveals(current)
    speed = crop(args.vectors, args.first, True) if args.vectors else None
    failed = []
    for path in args.beauty:
        if path.samefile(args.current):
            parser.error("Supply independent current and beauty exports.")
        if not compare(current, samples, speed, path, args.first):
            failed.append(path.name)
    if args.check and failed:
        raise SystemExit("Large positive trails in " + ", ".join(failed))


if __name__ == "__main__":
    main()
