"""Measure RGB evidence from native 3840 x 2160 PNG windows, without resampling.

    python3 -B OrraMetal/tests/LightingFrames.py Saved/OrraMetal/Lighting/L00

The name is a prefix. Brush and Current carry frames 581..591 from --yaw .065
--ev .17. Held and HeldCurrent carry frames 16..23 from --hold --yaw -.17.
Both Current captures use --inspect current. Verify against launch pins with
Still.py first. Metrics here measure fixed screen patches, not world tracks.
"""
from argparse import ArgumentParser
import json
from pathlib import Path
from statistics import mean
from subprocess import check_output


def read(base, suffix, frame, box):
    x, y, w, h = box
    name = Path(f"{base}-{suffix}") / f"{frame:04d}.png"
    with name.open("rb") as stream:
        header = stream.read(24)
    if header[16:24] != bytes.fromhex("00000f0000000870"):
        raise ValueError(f"expected native 4K {name}")
    data = check_output(["ffmpeg", "-v", "error", "-threads", "1", "-i", name,
                         "-filter_threads", "1", "-vf", f"crop={w}:{h}:{x}:{y}",
                         "-pix_fmt", "rgb24", "-f", "rawvideo", "-"])
    if len(data) != 3 * w * h:
        raise ValueError(f"unexpected crop {name}")
    return [.2126*r + .7152*g + .0722*b for r, g, b in zip(data[::3], data[1::3], data[2::3])]


def region(data, width, x, y, w, h):
    return [data[i*width+j] for i in range(y, y+h) for j in range(x, x+w)]


def mae(a, b):
    return mean(map(abs, (x-y for x, y in zip(a, b))))


def moving(base):
    current, history = [], []
    print("Frame  Cheek current, resolved   Cheek and stud Y' under 3x3 min    Lash |dx| current, resolved")
    for frame in range(581, 592):
        samples = []
        for label, patches in (("Current", current), ("Brush", history)):
            cheek = read(base, label, frame, (2216, 1050, 68, 56))
            patches.append(region(cheek, 68, 4, 6, 48, 38))
            jewel = read(base, label, frame, (3245, 1328, 3, 3))
            lash = read(base, label, frame, (2058, 797, 120, 40))
            gradient = mean(abs(c-b) for j, (b, c) in enumerate(zip(lash, lash[1:])) if j % 120 != 119)
            samples.append((mean(region(cheek, 68, 41, 36, 5, 5)),
                            region(cheek, 68, 49, 30, 3, 3), jewel, gradient))
        orig, out = samples
        print(f"{frame:4}   {orig[0]:6.2f}  {out[0]:6.2f}       "
              f"{min(orig[1])-out[1][4]:6.2f}   {min(orig[2])-out[2][4]:6.2f}             "
              f"{orig[3]:6.2f} {out[3]:6.2f}")
    delay = {delta: round(mean(mae(history[k], current[k-delta]) for k in range(4, 9)), 4)
             for delta in range(-2, 5)}
    print("MAE vs same patch at frame - offset", json.dumps(delay))


def steady(base):
    for name, box in (("lashes", (1984, 716, 292, 208)), ("lamp", (1890, 0, 360, 216)),
                      ("fibre", (2540, 718, 246, 248)), ("lamp core", (2040, 43, 45, 40))):
        for label in ("HeldCurrent", "Held"):
            frames = [read(base, label, frame, box) for frame in range(16, 24)]
            change = [abs(b-a) for p, q in zip(frames, frames[1:]) for a, b in zip(p, q)]
            gradient = mean(abs(c-b) for p in frames for j, (b, c) in enumerate(zip(p, p[1:]))
                            if j % box[2] != box[2]-1)
            print(f"{label:12} {name:10} mean |dt| {mean(change):.3f} "
                  f"p99 {sorted(change)[len(change)*99//100]:.3f} peak {max(change):.2f} |dx| {gradient:.3f}")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prefix")
    parser.add_argument("--mode", choices=("steady", "moving", "both"), default="both")
    args = parser.parse_args()
    if args.mode != "steady":
        moving(args.prefix)
    if args.mode != "moving":
        steady(args.prefix)
