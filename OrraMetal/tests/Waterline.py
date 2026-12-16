"""Measure the front Bell Street eye passes, frame 3 of 1920x1080."""
from pathlib import Path
from statistics import mean
from subprocess import check_output
import sys


def plate(folder, name):
    path = Path(folder) / name / "0003.png"
    data = check_output(["ffmpeg", "-v", "error", "-i", str(path), "-pix_fmt", "rgb24",
                         "-f", "rawvideo", "-"])
    if len(data) != 1920 * 1080 * 3:
        raise ValueError("expected a 1080p RGB plate")
    return data


def report(folder):
    wet = plate(folder, "tear")
    shot = plate(folder, "portrait")
    for eye, x in enumerate([850, 1065]):
        pixels = [3 * (y * 1920 + u) for y in range(360, 490) for u in range(x - 66, x + 66)]
        red = [wet[i] for i in pixels]
        print(folder, "screen left" if not eye else "screen right",
              "red support", sum(r > 0 for r in red), "sum / 255", round(sum(red) / 255, 2),
              "peak", max(red))
        if not (Path(folder) / "globe").is_dir():
            continue
        disc = plate(folder, "globe")
        iris = [mean(shot[i:i+3]) for i in pixels if disc[i] > 225]
        if len(iris) < 300:
            raise ValueError("missing iris or camera mismatch")
        print("iris pixels", len(iris), "mean", round(mean(iris), 2), "max", round(max(iris), 2))
        # Compare the shadow and cheek along the same columns. The brow
        # and inner corners fall outside this strip. Front view only.
        for depth in [12, 27]:
            band = []
            for u in range(x-18, x+19):
                last = max(y for y in range(360, 490) if disc[3*(1920*y+u)+2] > 70)
                i = 3 * ((last + depth) * 1920 + u)
                band.append(shot[i:i+3])
            print(f"+{depth}px below globe", [round(mean(ch), 2) for ch in zip(*band)])


for folder in sys.argv[1:]:
    report(folder)
