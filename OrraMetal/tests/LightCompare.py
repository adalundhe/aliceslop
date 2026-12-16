"""Compare two verified native stills across a single lighting switch.

    python3 -B OrraMetal/tests/LightCompare.py FolderA FolderB 8

Verify each capture with Still.py at launch. This checks those receipts again
against the original photos and the exact input stamps after a later build.
No resampling, registration, exposure matching or secondary image files.
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from subprocess import check_output
import json
import re

from Still import ROOT, record, require


def load(folder, number):
    folder = folder.absolute()
    path = folder / "frames.json"
    launch = Path(str(folder) + ".log").read_text()
    pins = re.findall(r"^Stills SHA-256 ([a-f0-9]{64})\b", launch, re.M)
    require(len(pins) == 1, "expected one launch pin per folder")
    manifest = record(path, pins[0], 1 << 20, {})
    note = manifest["receipt"]
    match = re.fullmatch(r"Saint Orra build ([a-f0-9]{64}) shot ([a-f0-9]{64}) take ([a-f0-9]{64})", note)
    require(match and note in launch, "missing launch identifiers")
    build, shot_id, take_id = match.groups()
    shot = record(ROOT / "Shots" / (shot_id + ".json"), shot_id, 65536, {})
    take = record(ROOT / "Takes" / (take_id + ".json"), take_id, 4096, {})
    require(take.pop("launch") == note.rsplit(" take ", 1)[0] and shot["build"] == build, "unrelated shot")
    require(any(x.startswith("{") and pins[0] in x and "manifest_sha256" in x
                and json.loads(x).get("manifest_sha256") == pins[0] and json.loads(x).get("receipt") == note
                for x in launch.splitlines()), "no Still.py receipt recorded in launch log")
    require((take["width"], take["height"]) == (3840, 2160), "expected 3840 x 2160")
    image = folder / f"{number:04d}.png"
    require(not image.is_symlink() and image.is_file(), "absent or aliased still")
    raw = image.read_bytes()
    require([number, image.name, sha256(raw).hexdigest()] in manifest["frames"], "wrong frame")
    rgb = check_output(["ffmpeg", "-v", "error", "-threads", "1", "-i", "pipe:0", "-filter_threads", "1",
                        "-frames:v", "1", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], input=raw)
    require(len(rgb) == 3840*2160*3, "unexpected decoded extent")
    return shot, take, rgb


def compare(a, b, width):
    require(len(a) == len(b) and len(a) > 0 and len(a) % (width * 3) == 0, "mismatched images")
    count = len(a) // 3
    codes = [0] * 256
    total = 0
    peak = 0
    where = None
    for start in range(0, len(a), 3 * width):
        x, y = a[start:start+3*width], b[start:start+3*width]
        if x == y:
            codes[0] += width
            continue
        for i in range(0, len(x), 3):
            r, g, b1 = abs(x[i]-y[i]), abs(x[i+1]-y[i+1]), abs(x[i+2]-y[i+2])
            d = max(r, g, b1)
            codes[d] += 1
            total += r + g + b1
            if d > peak:
                where = [i//3, start//(3*width), list(x[i:i+3]), list(y[i:i+3])]
                peak = d
    return dict(pixels=count, changed=count-codes[0], mean_absolute_rgb=total/(3*count),
                above_1=sum(codes[2:]), above_4=sum(codes[5:]), above_16=sum(codes[17:]),
                maximum=peak, first_max_xy_rgb=where)


def pair(folder_a, folder_b, number, switch):
    sa, ta, a = load(folder_a, number)
    sb, tb, b = load(folder_b, number)
    values = []
    for shot in (sa, sb):
        options = shot["options"]
        flag = "--" + switch
        require(options.count(flag) == 1, f"expected one {flag}")
        i = options.index(flag)
        value = options[i + 1]
        del options[i:i+2]
        if switch == "rays":
            actual = shot.pop("ray_mode")
            require(value == actual or value == "auto" and actual in ("hardware", "software"),
                    "requested backend and actual backend differ")
            value = actual
        values.append(value)
    require(values[0] != values[1], "same modes")
    require(sa == sb and ta == tb, "only change the selected switch on one build, GPU and input trace")
    return dict(build=sa["build"], frame=number, switch=switch, modes=values,
                **compare(a, b, ta["width"]))


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path)
    parser.add_argument("frame", type=int)
    parser.add_argument("--switch", choices=["rays", "lighting", "samples"], default="rays")
    args = parser.parse_args()
    print(json.dumps(pair(args.first, args.second, args.frame, args.switch)))


