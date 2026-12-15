"""Report local linear chart and display-code differences after changing chart resolution.

From the project root pass the directories for the original and candidate
captures. Use 1920 x 1080, frame 15, idle portrait yaw 0 and profiles at
-0.75 and +0.75 respectively. Diagnostic frame 3 is at -0.75 radians.
"""
from pathlib import Path
from subprocess import check_output
from sys import argv


def read(folder, shot, index):
    path = folder / shot / f"{index:04d}.png"
    frame = check_output(["ffmpeg", "-v", "error", "-i", str(path),
                          "-pix_fmt", "rgb24", "-f", "rawvideo", "-"])
    if len(frame) != 1920*1080*3:
        raise ValueError(f"Wrong frame size for {path}")
    return frame


def report(name, pair, box):
    x, y, w, h = box
    a, b = pair
    delta = [abs(a[i]-b[i]) for row in range(y, y+h)
             for i in range(3*(1920*row+x), 3*(1920*row+x+w))]
    delta.sort()
    print(f"{name:18} {str(box):23} mean {sum(delta)/len(delta):6.3f}  "
          f"p99 {delta[99*len(delta)//100]:3}  max {delta[-1]:3}")


if __name__ == "__main__":
    old, new = map(Path, argv[1:])
    print(old, new)
    for shot, box in [
        ("portrait", (710, 202, 500, 518)),
        ("profile", (800, 245, 536, 545)),
        ("reverse", (646, 245, 536, 545)),
    ]:
        pair = [read(root, shot, 15) for root in (old, new)]
        report(shot, pair, box)
        if shot == "profile":
            report("temple", pair, (1192, 460, 64, 64))
    for mode in ("normals", "side", "optics", "chart"):
        report(mode, [read(root, mode, 3) for root in (old, new)], (1100, 324, 229, 286))

