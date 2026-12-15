"""Check projected lash coverage on the dry 1080p .065-rad portrait.

Capture the normal film and --inspect coverage with identical arguments.
The mask comes from the original Metal optical-depth accumulation. Use
the eye on the unobstructed side of the groom. Keep its visible width
and the number of independently resolved tips separate from the root.
"""
import argparse
from pathlib import Path
from statistics import median
from subprocess import check_output

# Upper and lower margin estimates bound the two search bands only.
# Inspect each frame's column, allowing for natural slope and saccades.
X,Y,W,H = 982,354,174,158
SCENES = {0:(435,446),38:(None,448),442:(None,447),471:(441,453),721:(441,454)}


def crops(movie):
    fmt = check_output(["ffprobe","-v","error","-select_streams","v:0","-show_entries",
                        "stream=width,height,r_frame_rate","-of","csv=p=0",movie],text=True)
    if fmt.strip()!="1920,1080,60/1":
        raise ValueError("Expected native 1920x1080 at 60 Hz")
    frames = sorted({t+k for t in SCENES for k in (-1,0,1) if t+k>=0})
    selection = "+".join(f"eq(n,{t})" for t in frames)
    raw = check_output(["ffmpeg","-nostdin","-v","error","-threads","2","-i",movie,
                       "-vf",f"select='{selection}',crop={W}:{H}:{X}:{Y},format=gray",
                       "-fps_mode","passthrough","-pix_fmt","gray","-f","rawvideo","-"])
    if len(raw)!=len(frames)*W*H:
        raise ValueError("The mask needs the entire first inspection through frame 722")
    return {t:raw[i*W*H:(i+1)*W*H] for i,t in enumerate(frames)}


def measure(image, bands):
    # Across the unclipped portion of the upper and lower lids.
    upper, lower = bands
    for label in (("upper","lower") if upper else ("closed",)):
        first, last = {"upper":(386,upper), "lower":(lower,480), "closed": (422,474)}[label]
        depth, span, heights = [], [], []
        for x in range(1043,1102):
            column = [image[(y-Y)*W+x-X] for y in range(first,last)]
            occupied = [y for y,p in enumerate(column) if p>34]
            depth.append(sum(column)/255)
            if occupied:
                heights.append(occupied[0]+first)
                span.append(occupied[-1]-occupied[0]+1)
        # A blank pass, flat thick stripe, or single row of flat pixels
        # must all fail. Dense head-hair at a bad camera angle also fails.
        effective = sum(depth)/len(depth)
        extent = median(span) if span else 0
        jitter = median(abs(a-b) for a,b in zip(heights, heights[1:])) if len(heights)>1 else 0
        yield label, len(span), effective, extent, jitter


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("movie", type=Path)
    args = arg.parse_args()
    count = 0
    for frame,image in crops(args.movie).items():
        t = min(SCENES, key=lambda n:abs(n-frame))
        for label, width, depth, span, jitter in measure(image,SCENES[t]):
            valid = (width>=37 and .55<depth<8 and 3<=span<=21 and (jitter>=1 or label!="upper"))
            print(f"{frame} {label} occupied {width}/59 depth {depth:.2f} px "
                  f"span {span:g} px tip variation {jitter:g} px {'OK' if valid else 'FAIL'}")
            count += not valid
    if count:
        raise SystemExit(f"{count} failed lash coverage samples")


if __name__=="__main__":
    main()
