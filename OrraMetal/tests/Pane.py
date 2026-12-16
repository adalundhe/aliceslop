"""Report raw shadow steps on fixed 1920x1080 Bell Street portrait plates.

Use --inspect visibility --frames 4 with the default camera. Steps on
feature boundaries are expected. Only compare like poses at these sites.
"""
from pathlib import Path
from statistics import mean
from subprocess import check_output
import sys


def measure(path):
    width = 1920
    pixels = check_output(["ffmpeg", "-v", "error", "-i", str(path), "-pix_fmt", "rgb24",
                           "-f", "rawvideo", "-"])
    if len(pixels) != width * 1080 * 3:
        raise ValueError("Wrong visibility plate size")
    print(path)
    for name, (x, y, w, h) in [
        ("forehead", (892, 268, 158, 64)),
        ("nose bridge", (923, 334, 90, 150)),
        ("cheek", (1050, 477, 65, 56)),
    ]:
        indices = [3 * (row * width + col) for row in range(y, y+h) for col in range(x, x+w)]
        if any(max(pixels[i:i+3]) != min(pixels[i:i+3]) for i in indices):
            raise ValueError("Expected a greyscale visibility plate")
        delta = [abs(pixels[i] - pixels[i+offset]) for i in indices for offset in (3, width*3)]
        print(f"{name}  mean {mean(pixels[i] for i in indices):.2f}  "
              f"steps >=6 {sum(d >= 6 for d in delta)}/{len(delta)}  peak {max(delta)}")


if __name__ == "__main__":
    for folder in sys.argv[1:]:
        measure(Path(folder) / "visibility" / "0003.png")

