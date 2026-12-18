#!/usr/bin/env python3
"""Adjacent-frame stability for Bell Street at 1280x720. Requires ffmpeg only.

python3 measure.py 0000-png-directory [street-again.mp4 ...] [--csv pairs.csv]
Values are full-range 8-bit display luma. Compare fixes
within one format. H.264 also changes residuals through quantization and prediction.
"""
import argparse
import csv
import math
from pathlib import Path
import statistics
import subprocess

W, H = 1280, 720
REGIONS = {"left": (280, 395, 440, 475), "right": (840, 410, 990, 510),
           "upper": (401, 270, 519, 344), "bridge": (410, 39, 570, 119)}


def frames(path):
    if path.is_dir():
        names = sorted(p.name for p in path.glob("[0-9]*.png"))
        if not names or names != [f"{i:04}.png" for i in range(len(names))]:
            raise ValueError(f"{path} needs contiguous PNGs from 0000.png")
        source = ["-start_number", "0", "-i", str(path / "%04d.png")]
    else:
        source = ["-i", str(path)]
    # Decode to RGB before converting both input types to the same luma scale.
    # PGM framing validates every image's dimensions without an ffprobe pass.
    command = ["ffmpeg", "-nostdin", "-v", "error", "-xerror", "-threads", "2",
               *source, "-map", "0:v:0", "-filter_threads", "1", "-vf",
               "format=rgb24,scale=out_color_matrix=bt709:out_range=full,format=gray",
               "-fps_mode", "passthrough", "-c:v", "pgm", "-f", "image2pipe", "-"]
    with subprocess.Popen(command, stdout=subprocess.PIPE) as proc:
        try:
            while True:
                marker = proc.stdout.readline()
                if not marker:
                    break
                if (marker != b"P5\n" or proc.stdout.readline().split() != [b"1280", b"720"]
                        or proc.stdout.readline().strip() != b"255"):
                    raise ValueError(f"{path} requires {W}x{H} pictures")
                frame = proc.stdout.read(W * H)
                if len(frame) != W * H:
                    raise ValueError(f"Truncated frame in {path}")
                yield frame
            if proc.wait():
                raise RuntimeError(f"ffmpeg could not decode {path}")
        finally:
            if proc.poll() is None:
                proc.kill()


def patches(bounds):
    x0, y0, x1, y1 = bounds
    for iy in range(2):
        for ix in range(4):
            c = (y0 + (2*iy+1)*(y1-y0)//4)*W + x0 + (2*ix+1)*(x1-x0)//8
            # Disjoint fit and evaluation grids within the same patch.
            yield tuple([c + y*W + x for y in range(start, 14, 4)
                         for x in range(start, 14, 4)] for start in (-13, -11))


def register(a, b, points):
    # Translation from zero-mean squared error, insensitive to a local DC shift.
    def loss(x, y):
        d = y*W + x
        s = q = 0
        for i in points:
            v = b[i+d] - a[i]
            s += v
            q += v*v
        return q*len(points) - s*s

    x = y = 0
    for step, radius in ((2, 6), (1, 1)):
        _, _, x, y = min((loss(u, v), u*u+v*v, u, v)
                         for u in range(x-radius, x+radius+1, step)
                         for v in range(y-radius, y+radius+1, step))
    center = loss(x, y)

    def offset(left, right):
        curvature = left + right - 2*center
        # Sparse sampling can produce unequal side scores at an exact match.
        if center == 0 or curvature <= 0:
            return 0.
        return max(-.5, min(.5, .5*(left-right)/curvature))

    return (x + offset(loss(x-1, y), loss(x+1, y)),
            y + offset(loss(x, y-1), loss(x, y+1)), max(abs(x), abs(y)) == 7)


def sample(frame, grid, x, y):
    u, v = math.floor(x), math.floor(y)
    p, q = x-u, y-v
    shift = v*W + u
    return [((1-p)*frame[i]+p*frame[i+1])*(1-q)
            + ((1-p)*frame[i+W]+p*frame[i+W+1])*q for i in (k+shift for k in grid)]


def metrics(a, b, tiles):
    raw = dc = ac = detail = distance = boundary = count = signed = 0
    for fit, grid in tiles:
        dx, dy, edge = register(a, b, fit)
        boundary += edge
        distance += math.hypot(dx, dy)
        # Midpoint warping gives both images the same interpolation footprint.
        first = sample(a, grid, -dx/2, -dy/2)
        second = sample(b, grid, dx/2, dy/2)
        delta = [v-u for u, v in zip(first, second)]
        shift = sum(delta)/len(grid)
        signed += shift*len(grid)
        dc += shift*shift*len(grid)
        ac += sum((v-shift)**2 for v in delta)
        raw += sum((b[i]-a[i])**2 for i in grid)
        # Unwarped high-frequency energy to expose loss of real spatial detail.
        detail += sum((b[i]-.25*(b[i-1]+b[i+1]+b[i-W]+b[i+W]))**2 for i in grid)
        count += len(grid)
    return (distance/len(tiles), signed/count, math.sqrt(dc/count), math.sqrt(raw/count),
            math.sqrt(ac/count), math.sqrt(detail/count), boundary/len(tiles))


def measure(path, expected, writer):
    tiles = {name: list(patches(bounds)) for name, bounds in REGIONS.items()}
    series = {name: [] for name in tiles}
    previous = None
    n = 0
    for n, picture in enumerate(frames(path), 1):
        if previous is not None:
            for name, locations in tiles.items():
                row = metrics(previous, picture, locations)
                series[name].append(row)
                if writer:
                    writer.writerow((str(path), n-1, name, *row))
        previous = picture
    if n < 2 or (expected and n != expected):
        raise ValueError(f"{path} decoded {n} pictures, expected {expected or 'at least two'}")
    print(f"{path}  {n} pictures")
    print("region    motion_px  DC_rms  raw_rms  residual  res_p95  worst_at  detail  limit_pct")
    for name, rows in series.items():
        motion, _, dc, raw, ac, detail, edge = zip(*rows)
        p95 = sorted(ac)[math.ceil(.95*len(ac))-1]
        print(f"{name:8}  {statistics.mean(motion):8.3f}  {statistics.mean(dc):6.3f}"
              f"  {statistics.mean(raw):7.3f}  {statistics.mean(ac):8.3f}  {p95:7.3f}"
              f"  {ac.index(max(ac))+1:8d}  {statistics.mean(detail):6.3f}  {100*statistics.mean(edge):9.2f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", nargs="+", type=Path)
    parser.add_argument("--expect", type=int, help="required number of decoded pictures per input")
    parser.add_argument("--csv", type=Path, help="per-transition data, indexed by destination frame")
    args = parser.parse_args()
    output = args.csv.open("x", newline="") if args.csv else None
    try:
        writer = csv.writer(output) if output else None
        if writer:
            writer.writerow(("input", "frame", "region", "motion_px", "signed_dc", "dc_rms",
                             "raw_rms", "residual_rms", "detail_rms", "limit_fraction"))
        for path in args.inputs:
            measure(path, args.expect, writer)
    finally:
        if output:
            output.close()
