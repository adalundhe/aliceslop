"""Final-pixel gate for the 1920x1080, 60fps dry Nell brush at yaw .065 EV .17.

The two original aperture centres were obtained independently from the posed
NP01 eye and corneal projection. Search a small box near each to tolerate
movement of the virtual image after refraction. Require a dark central
pupil, a legible upper iris and pigmentation wrapping the aperture. Limits
are art checks for this exposure, not physiological luminance estimates.
"""
import argparse
from pathlib import Path
from statistics import median
from subprocess import check_output

X, Y, W, H = 740, 366, 424, 150
AIM = {471: [(864, 474), (1069, 447)], 721: [(846, 464), (1051, 448)]}


def samples(movie):
    size = check_output(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                         "stream=width,height,r_frame_rate", "-of", "csv=p=0", movie], text=True)
    if size.strip() != "1920,1080,60/1":
        raise ValueError(f"Wrong camera grid or rate {size!r}")
    frames = [t + k for t in AIM for k in (-1, 0, 1)]
    select = "+".join(f"eq(n,{t})" for t in frames)
    raw = check_output(["ffmpeg", "-nostdin", "-v", "error", "-threads", "2", "-i", movie,
                        "-vf", f"select='{select}',crop={W}:{H}:{X}:{Y},format=gray",
                        "-fps_mode", "passthrough", "-pix_fmt", "gray", "-f", "rawvideo", "-"])
    if len(raw) != W*H*len(frames):
        raise ValueError("The brush film must include frame 722")
    return {t: raw[i*W*H:(i+1)*W*H] for i, t in enumerate(frames)}


def eye(crop, x, y):
    def point(u, v):
        return crop[(v-Y)*W + u-X]

    def band(u, v, a, b, c, d):
        return [point(u+i, v+j) for i in range(a, b) for j in range(c, d)]

    def score(u, v):
        core = median(band(u, v, -2, 3, -1, 2))
        left = median(band(u, v, -11, -5, -2, 3))
        right = median(band(u, v, 6, 12, -2, 3))
        # Prefer a dark minimum with two bright sides. Limit deviations
        # from the refracted pupil so a stray dark lash cannot win.
        return min(left, right) - core - .43*((x-u)**2 + (y-v)**2)

    _, u, v = max((score(u, v), u, v) for u in range(x-4, x+5) for v in range(y-4, y+5))
    core = median(band(u, v, -2, 3, -1, 2))
    top = band(u, v, -9, 10, -12, -5)
    ring = min(median(band(u, v, a, a+6, -2, 3)) for a in [-11, 6])
    dark = sum(p < 18 for p in top)/len(top)
    return (u, v, core, ring, median(top), dark)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("movie", type=Path)
    args = parser.parse_args()
    fields = samples(args.movie)
    failed = 0
    for t, centres in AIM.items():
        for x, y in centres:
            for frame in (t-1, t, t+1):
                u, v, core, ring, top, dark = eye(fields[frame], x, y)
                ok = core < 17 and ring-core >= 18 and top >= 24 and dark <= .27
                print(f"{frame}: ({u}, {v}) Y' pupil {core:g} rim {ring:g} upper {top:g} "
                      f"near-black {dark:.1%} {'OK' if ok else 'FAIL'}")
                failed += not ok
    if failed:
        raise SystemExit(f"{failed} unreadable iris samples")


if __name__ == "__main__":
    main()
