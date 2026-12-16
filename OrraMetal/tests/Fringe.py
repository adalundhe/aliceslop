"""Measure temporal stability on held full-size Bell Street frames at yaw -0.17.

A held pose isolates jitter. Never compare these numbers to a moving shot
without tracking its landmarks and verifying the lamp placement again.
"""
from pathlib import Path
from statistics import pstdev
from subprocess import check_output
import sys

def measure(folder, rect):
    x, y, w, h = rect
    result = check_output([
        "ffmpeg", "-v", "error", "-start_number", "16", "-i", str(folder / "%04d.png"),
        "-vf", f"crop={w}:{h}:{x}:{y}", "-frames:v", "24", "-pix_fmt", "rgb24",
        "-f", "rawvideo", "-"
    ])
    samples = w*h
    if len(result) != 3*samples*24:
        raise ValueError(f"Need frames 16 through 39 in {folder}")
    luma = [.2126*r+.7152*g+.0722*b for r,g,b in zip(result[::3],result[1::3],result[2::3])]
    values = [luma[i::samples] for i in range(samples)]
    sd = sorted(pstdev(seq) for seq in values)
    swing = sorted(max(seq)-min(seq) for seq in values)
    median = sorted(sum(seq)/24 for seq in values)[samples//2]
    print(f"{rect} median Y {median:.1f}, p95 sigma {sd[int(samples*.95)]:.1f}, "
          f"p95 range {swing[int(samples*.95)]:.1f}, peak range {swing[-1]:.1f}")
    return sd[int(samples*.95)]

if __name__ == "__main__":
    for name in sys.argv[1:]:
        print(name)
        for patch in [(1064,56,31,24),(1036,17,31,15),(966,10,150,80),(824,427,58,38)]:
            measure(Path(name), patch)
