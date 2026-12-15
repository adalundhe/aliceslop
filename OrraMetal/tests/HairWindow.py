"""Measure native 1080p Bell Street --jump run --yaw -1.46 PNGs (ReviewU.md).

python3 -B OrraMetal/tests/HairWindow.py Saved/OrraMetal/Run{CoverageW,CurrentW,V,W}

Supply --inspect coverage, --inspect current, then one or more beauty takes.
Use matching motion, jitter, lens and exposure. Current is the jittered single
frame, so this checks loss during reconstruction only at this window crossing.
Keep Fringe.py and a moving visual check for jitter and trails. The limits
below apply only to this fixture, with 18 rows and three locks per row.
"""
import argparse
from pathlib import Path
from statistics import mean
from struct import unpack
from subprocess import check_output


BOXES = {125: (1059, 402), 126: (1055, 400), 127: (1050, 394), 128: (1047, 390)}
SIZE = 18


def patch(folder, frame):
    path = folder / f"{frame:04d}.png"
    with path.open("rb") as image:
        header = image.read(24)
    if header[:8] != b"\x89PNG\r\n\x1a\n" or unpack(">II", header[16:24]) != (1920, 1080):
        raise ValueError(f"Expected a native 1920x1080 PNG at {path}")
    x, y = BOXES[frame]
    red = check_output([
        "ffmpeg", "-v", "error", "-threads", "1", "-i", str(path), "-frames:v", "1",
        "-vf", f"crop={2*SIZE}:{SIZE}:{x}:{y},extractplanes=r", "-f", "rawvideo", "-"
    ])
    if len(red) != 2 * SIZE * SIZE:
        raise ValueError(f"Expected an 8-bit red channel at {path}")
    rows = [red[i:i+2*SIZE] for i in range(0, len(red), 2*SIZE)]
    return b"".join(r[:SIZE] for r in rows), b"".join(r[SIZE:] for r in rows)


def measure(folder, frame, cores, reference, sample):
    hair, glass = sample
    # A lost row retains no dark sample in any high-coverage lock. Check
    # separated runs too, since one dark clump can pass a darkness test.
    lost = sum(min(hair[i] for i in row) >= 80 for row in cores)
    split = 0
    for i in range(0, len(hair), SIZE):
        row = hair[i:i+SIZE]
        split += sum(v < 100 and (x == 0 or row[x-1] >= 100) for x, v in enumerate(row)) == 3
    # Width in display pixels of equivalent red contrast, averaged over rows.
    # This is a brightness proxy, never the physical opacity of a strand.
    if min(glass) < 120:
        raise ValueError(f"Window control moved at {folder} frame {frame}")
    width = SIZE * (1 - mean(hair) / mean(glass))
    errors = sorted(abs(hair[i] - reference[i]) for row in cores for i in row)
    mae, p95 = mean(errors), errors[int(.95 * len(errors))]
    print(f"{frame} {folder.name:18} {mean(glass):6.1f} {sum(v < 80 for v in hair):4}"
          f" {width:6.2f} {lost:4} {split:5} {len(errors):4} {mae:6.2f} {p95:4}")
    return lost <= 1 and split >= 16 and mae <= 10 and p95 <= 24


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("coverage", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("beauty", nargs="+", type=Path)
    parser.add_argument("--check", action="store_true", help="fail on any beauty take outside tolerance")
    args = parser.parse_args()
    failures = []
    print("frm take                glassR  <80  width lost split core    MAE  p95")
    for frame in BOXES:
        alpha, glass = patch(args.coverage, frame)
        cores = [[i for i in range(y, y+SIZE) if alpha[i] >= 230] for y in range(0, len(alpha), SIZE)]
        if max(glass) or not all(cores):
            raise ValueError(f"Check lock and window placement in the coverage pass at frame {frame}")
        print(f"{frame} {args.coverage.name:18} {mean(glass):6.1f}      {sum(alpha)/(SIZE*255):6.2f} px/row alpha")
        current = patch(args.current, frame)
        reference = current[0]
        if not measure(args.current, frame, cores, reference, current):
            raise ValueError(f"Check current-frame lock visibility at frame {frame}")
        for folder in args.beauty:
            if folder.samefile(args.current):
                raise ValueError("Supply a separate reconstruction for comparison")
            if not measure(folder, frame, cores, reference, patch(folder, frame)):
                failures.append(f"{folder.name}/{frame}")
    if args.check and failures:
        raise SystemExit("Hair reconstruction outside fixture tolerance at " + ", ".join(failures))


if __name__ == "__main__":
    main()
