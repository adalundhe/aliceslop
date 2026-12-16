"""Verify a completed native PNG export against the digest from its trusted launch log.

python3 -B OrraMetal/tests/Still.py DIRECTORY MANIFEST_SHA256 [--reject-swap EARLIER_PNG] [-- EXACT_SHOT_OPTIONS...]

Keep the pin separately from the pictures. A hash supplied by the picture directory
cannot establish who made it. This checks the currently installed engine and assets.
"""
from argparse import ArgumentParser
from hashlib import sha256
import json
from math import isfinite
import os
from pathlib import Path
import re
import stat
import struct
import sys
import zlib

from Movie import PLAYER_SECONDS, ROOT, SHA256, unique_fields


PRODUCTS = {"Saved/OrraMetal/SaintOrra", "Saved/OrraMetal/Glass.metallib"}
ASSETS = {"Art/Surfaces/" + name for name in """
    NellPigment.png NellDetail.png NellOrbit.png NellWindowTone.png NellWindowResponse.png
    NellWindowRelief.png NellWindowFilm.png NellFreckle.png NellWindowIris.png NellFanlight.png
    Cloth_diff.jpg Cloth_nor_dx.jpg Hide_diff.jpg Hide_nor_dx.jpg Street_diff.jpg Street_nor_dx.jpg
    Brick_diff.jpg Brick_nor_dx.jpg Wood_diff.jpg NellSideDermis.png NellSideZones.png
    OrraStratum.png OrraLividity.png OrraLamella.png OrraFracture.png
    NellOralResponse.png NellOralRelief.png Cloth_arm.jpg NellMicrorelief.png NellWeave.png NellDermalGrain.png""".split()}
ASSETS.add("OrraMetal/ListeningCloth.orra")
ASSETS.add("Art/Foundry/Fittings.orra")
ASSETS.add("Art/Foundry/Quarry.orra")
ASSETS.add("Art/Anatomy/Ashmouth/Flight.orra")
ASSETS.add("Art/Anatomy/Pillar/Effigy.orra")
ASSETS.add("Art/Anatomy/KilnMaw/Hound.orra")
ASSETS.add("Art/Anatomy/Ferry/Crossing.orra")
ASSETS.update({"Art/Anatomy/Applause/Listener.orra", "Art/Anatomy/Applause/Hands.orra",
               "Art/Anatomy/Balcony/Fall.orra", "Art/Anatomy/StormRook/Flight.orra"})
ASSETS.update("AliceSlop/Content/Orra/" + name + ".orra" for name in """
    cast chorus lastcall vigil district nell_groom nell_lock_field nell_drape nell_cervical
    nell_neck nell_performance nell_tissue nell_yoke nell_labial
    nell_hands nell_glove_binding nell_glove_rest nell_hand_chart nell_digit_folds nell_hand_weather nell_sash nell_seams nell_bias""".split())


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(item):
    return isinstance(item, str) and re.fullmatch(SHA256, item)


def stamp(info):
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


def checked(path, limit, seen, inspect):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode) and path.resolve() == path and 0 < before.st_size <= limit,
            f"invalid, redirected or oversized file {path}")
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW), "rb") as stream:
        seen[path] = stamp(before)
        require(stamp(os.fstat(stream.fileno())) == seen[path], f"replaced {path}")
        value = inspect(stream, before.st_size)
        require(stream.tell() == before.st_size, f"incomplete read of {path}")
        return value


def record(path, pin, limit, seen):
    data = checked(path, limit, seen, lambda stream, size: stream.read(size))
    require(sha256(data).hexdigest() == pin, f"incorrect SHA-256 for {path}")
    obj = json.loads(data.decode(), object_pairs_hook=unique_fields)
    require(isinstance(obj, dict) and type(obj.get("version")) is int, f"bad record {path}")
    return obj


def file_hash(stream, remaining):
    h = sha256()
    while remaining:
        block = stream.read(min(remaining, 1 << 20))
        require(block, "truncated asset or build product")
        h.update(block)
        remaining -= len(block)
    return h.hexdigest()


def png(stream, size, width, height):
    # Verify one native non-interlaced RGBA8 image with bounded inflation.
    sha = sha256()

    def read(n):
        data = stream.read(n)
        require(len(data) == n, "truncated PNG")
        sha.update(data)
        return data

    header = struct.pack(">I4sIIBBBBB", 13, b"IHDR", width, height, 8, 6, 0, 0, 0)
    require(read(8) == b"\x89PNG\r\n\x1a\n" and read(len(header)) == header
            and read(4) == struct.pack(">I", zlib.crc32(header[4:])), "wrong PNG size or format")
    stride, total = 4 * width + 1, 0
    inflate = zlib.decompressobj()
    for _ in range(20000):
        n, tag = struct.unpack(">I4s", read(8))
        require(n <= 1 << 20 and tag in (b"IDAT", b"sRGB", b"eXIf", b"IEND"), "unexpected PNG chunk")
        data = read(n)
        require(read(4) == struct.pack(">I", zlib.crc32(tag + data)), "bad PNG CRC")
        if tag == b"IEND":
            require(not n and stream.tell() == size and inflate.eof and total == stride * height,
                    "incomplete PNG or trailing bytes")
            return sha.hexdigest()
        if tag == b"IDAT":
            while data:
                block = inflate.decompress(data, min(1 << 20, stride * height + 1 - total))
                require(not inflate.unused_data and total + len(block) <= stride * height
                        and all(v <= 4 for v in block[(-total) % stride::stride]), "invalid PNG rows")
                total += len(block)
                data = inflate.unconsumed_tail
        else:
            require(not total, "nonconsecutive PNG data")
    raise ValueError("too many PNG chunks")


def settings(options, expected, take, sparse):
    require(isinstance(options, list) and all(isinstance(s, str) and 0 < len(s) <= 256 for s in options)
            and (expected is None or options == expected), "unexpected shot options")
    flags = "--detail --study --review --traverse --walk --orbit --portrait-arc --profile --contact-trace --light-survey --unculled --tour --hold --bestiary --choir-test --stair-return --parry-route --rain-test".split()
    integers = "--climate --samples --capture-from --capture-through --palm --nails --wrist --width --frames --site --creature --stride-test".split()
    values = integers + "--bake --lighting --rays --inspect --yaw --zoom --ev --play-tape --jump --player-route".split()
    args, it = {}, iter(options)
    for key in it:
        require(key in flags or key in values, f"invalid capture option {key!r}")
        value = next(it, "") if key in values else True
        require(value and (value is True or not value.startswith("--")), f"missing value for {key}")
        if key in integers:
            require(re.fullmatch(r"[+]?[0-9]+", value), f"invalid integer for {key}")
            value = int(value)
        args[key] = value
    require("--light-survey" not in args or (options.count("--light-survey") == 1
            and not sparse and "--profile" not in args), "invalid static light survey")
    require("--contact-trace" not in args or (options.count("--contact-trace") == 1
            and "--profile" not in args), "invalid contact trace")
    require("--climate" not in args or (options.count("--climate") == 1 and 0 <= args["--climate"] < 4320
            and not {"--rain-test", "--play-tape"} & args.keys()), "invalid climate phase")
    require("--bake" not in args or (options.count("--bake") == 1 and digest(args["--bake"])
            and args.get("--lighting", "hybrid") == "hybrid"), "invalid light atlas")
    require(options.count("--lighting") <= 1 and args.get("--lighting", "hybrid") in ("hybrid", "dynamic")
            and options.count("--samples") <= 1 and args.get("--samples", 4) in (2, 4, 8),
            "invalid lighting or sampling mode")
    modes = """beauty materials normals depth coverage lighting source history vectors current optics chart
               diffuse specular crown window visibility side pigment socket lids tear globe actors bounce shadows clay outline film film-sites tissue pores injury gas deposit indirect rays transmission reflections roughness surface-normal facet-normal fibre-response fibre-axis sky-access liquid-index shore-index""".split()
    require(args.get("--inspect", "beauty") in modes and sparse is bool({"--tour", "--bestiary"} & args.keys()),
            "invalid diagnostic or sampling mode")
    count, width, height = (take[k] for k in ("pictures", "width", "height"))
    require(1 <= count <= 7200 and count == args.get("--frames", count)
            and 320 <= width <= 8192 and width == args.get("--width", 3840)
            and height == width * 9 // 16, "invalid capture length or dimensions")
    site = args.get("--site", 0)
    if "--zoom" in args:
        require(-.65 <= float(args["--zoom"]) <= 1.75 and not {"--study", "--orbit", "--play-tape", "--choir-test", "--tour", "--bestiary"} & args.keys(), "invalid camera distance")
    views = {"--wrist", "--palm", "--nails"} & args.keys()
    if views:
        require(len(views) == 1 and args[next(iter(views))] in (1, 2) and args.get("--creature") == 21
                and "--study" in args and "--detail" not in args, "invalid hand study")
    if "--detail" in args:
        require("--study" in args and "--creature" in args, "invalid detail study")
    if "--study" in args:
        require((site == 15 or "--creature" in args or "--bestiary" in args or "--tour" in args)
                and not {"--hold", "--traverse", "--yaw", "--orbit", "--portrait-arc"} & args.keys(),
                "invalid actor study")
    require((site <= 6 or 8 <= site < 31 or site == 100) and args.get("--creature", 0) < 36
            and isfinite(float(args.get("--yaw", 0))) and abs(float(args.get("--ev", 0))) <= 12,
            "invalid camera, site or exposure")
    routes = {"--player-route", "--parry-route", "--stair-return", "--choir-test", "--jump", "--stride-test", "--tour", "--bestiary", "--walk", "--orbit", "--portrait-arc",
              "--play-tape"} & args.keys()
    require(len(routes) <= 1, "incompatible capture routes")
    motion = bool({"--player-route", "--parry-route", "--stair-return", "--choir-test", "--jump", "--stride-test"} & routes)
    if "--player-route" in args:
        require(options.count("--player-route") == 1 and
                count == PLAYER_SECONDS.get(args["--player-route"], -1) * 60 and
                float(args.get("--zoom", 1)) >= .5 and
                not {"--hold", "--traverse", "--site", "--creature", "--study"} & args.keys(),
                "invalid player take")
    if "--parry-route" in args:
        require(count >= 346 and options.count("--parry-route") == 1 and
                not {"--hold", "--traverse", "--site", "--creature", "--study"} & args.keys(),
                "invalid parry take")
    if "--choir-test" in args or "--stair-return" in args:
        minimum = 1440 if "--stair-return" in args else 1620
        require(count >= minimum and not {"--yaw", "--hold", "--traverse", "--site", "--creature"} & args.keys(),
                "invalid choir take")
    if "--jump" in args:
        jump = args["--jump"]
        require(jump in "vertical forward back left right walk run dash dash-blocked".split()
                and count >= (300 if jump.startswith("dash") else 180), "invalid jump take")
    if "--stride-test" in args:
        require(120 <= args["--stride-test"] <= 204 and count >= 360, "invalid stride take")
    ticks = take["input_ticks"]
    if "--play-tape" in args:
        require(digest(args["--play-tape"]) and not motion and not sparse and "--frames" not in args
                and ticks in (2 * count - 1, 2 * count), "inconsistent replay take")
    else:
        require(ticks == (2 * count if motion else 0) and not (motion and sparse), "wrong input tick count")
    first = args.get("--capture-from", 0)
    require(0 <= first < count and ("--capture-from" not in args or
            ("--frames" in args and not sparse and options.count("--capture-from")==1)),
            "invalid first native picture")
    last = args.get("--capture-through", count - 1)
    require(first <= last < count and ("--capture-through" not in args or
            ("--frames" in args and not sparse and "--light-survey" not in args
             and options.count("--capture-through") == 1)), "invalid last native picture")
    return count, width, height, first, last + 1


class WrongPicture(ValueError):
    pass


def picture(path, index, pin, w, h, seen):
    try:
        result = checked(path, 5 * w * h + (1 << 20), seen,
                         lambda stream, size: png(stream, size, w, h))
    except (OSError, ValueError, zlib.error) as error:
        raise ValueError(f"frame {index} ({path.name}) — {error}") from error
    if result != pin:
        raise WrongPicture(f"frame {index} ({path.name}) — PNG SHA-256 mismatch")


def verify(folder, pin, expected=None, reject_swap=None):
    require(digest(pin), "expected a lowercase SHA-256 from the launch log")
    folder = folder.parent.resolve() / folder.name
    require(folder.is_dir() and not folder.is_symlink(), "expected a capture directory")
    seen = {folder: stamp(folder.stat())}
    receipt = record(folder / "frames.json", pin, 1 << 20, seen)
    require(receipt["version"] == 1 and set(receipt) == {"version", "receipt", "sparse", "frames"},
            "unknown still receipt format")
    note = receipt["receipt"]
    match = re.fullmatch(rf"Saint Orra build ({SHA256}) shot ({SHA256}) take ({SHA256})", note)
    require(match, "invalid launch identifiers")
    build_id, shot_id, take_id = match.groups()
    build = record(ROOT / "Builds" / (build_id + ".json"), build_id, 1 << 20, seen)
    shot = record(ROOT / "Shots" / (shot_id + ".json"), shot_id, 65536, seen)
    take = record(ROOT / "Takes" / (take_id + ".json"), take_id, 4096, seen)
    require(build["version"] == 2 and digest(build["compile_sha256"]) and isinstance(build["sha256"], dict)
            and PRODUCTS <= build["sha256"].keys() and all(k and digest(v) for k, v in build["sha256"].items()),
            "invalid build")
    require(shot["version"] == 1 and shot["build"] == build_id and shot["scripted"] is True
            and isinstance(shot["gpu"], str) and shot["gpu"] and isinstance(shot["assets"], dict)
            and shot["assets"].keys() == ASSETS and all(digest(v) for v in shot["assets"].values()),
            "wrong shot, GPU or asset inventory")
    require(take["version"] == 1 and take["launch"] == note.rsplit(" take ", 1)[0] and digest(take["stamps"])
            and all(type(take[k]) is int for k in ("width", "height", "pictures", "input_ticks", "start_tick"))
            and 0 <= take["start_tick"] < 1 << 64, "wrong take")
    options = shot["options"]
    backend = shot.get("ray_mode", "off")
    require(backend in ("hardware", "software", "off") and options.count("--rays") <= 1,
            "invalid recorded ray backend")
    if "--rays" in options:
        i = options.index("--rays") + 1
        require("ray_mode" in shot and i < len(options) and
                (options[i] == backend or (options[i] == "auto" and backend != "off")),
                "selected ray backend does not match request")
    count, w, h, first, past_last = settings(shot["options"], expected, take, receipt["sparse"])
    indices = [i for i in range(first, past_last) if not receipt["sparse"] or i % 6 == 5 or i + 1 == count]
    rows = receipt["frames"]
    require(isinstance(rows, list) and len(rows) == len(indices), "wrong manifest frame count")
    names = {f"{i:04d}.png" for i in indices} | {"frames.json"}
    with os.scandir(folder) as entries:
        for entry in entries:
            require(entry.name in names, f"unexpected entry {entry.name!r}")
            names.remove(entry.name)
    rejected = None
    for i, row in zip(indices, rows):
        name = f"{i:04d}.png"
        require(name not in names and isinstance(row, list) and len(row) == 3 and type(row[0]) is int
                and row[:2] == [i, name] and digest(row[2]), f"missing or incorrect frame {i} ({name})")
        picture(folder / name, i, row[2], w, h, seen)
        # Exercise a different, valid image after a good prefix when possible.
        # Bad dimensions, missing files and decode failures never count as success.
        if reject_swap is not None and i == indices[min(1, len(indices) - 1)]:
            try:
                picture(reject_swap.absolute(), i, row[2], w, h, seen)
            except WrongPicture:
                rejected = i
            else:
                raise ValueError(f"frame {i} accepted the swap, choose a different picture")
    # Only open locally declared paths. Receipt keys are never instructions.
    for keys, table in ((PRODUCTS, build["sha256"]), (ASSETS, shot["assets"])):
        for name in sorted(keys):
            path = ROOT.parents[1] / name
            require(checked(path, 512 << 20, seen, file_hash) == table[name], f"changed input {name}")
    for path, before in seen.items():
        require(stamp(path.lstat()) == before, f"changed during verification {path}")
    return {"receipt": note, "options": shot["options"], "gpu": shot["gpu"], "ray_mode": backend, "assets": len(ASSETS),
            "rejected_swap_index": rejected,
            "pictures": count, "pngs": len(rows), "width": w, "height": h, "manifest_sha256": pin}


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("manifest_sha256")
    parser.add_argument("--reject-swap", type=Path,
                        help="reject a different valid PNG at the second saved frame (first if alone)")
    split = sys.argv.index("--") if "--" in sys.argv else len(sys.argv)
    args = parser.parse_args(sys.argv[1:split])
    try:
        options = sys.argv[split + 1:] if split < len(sys.argv) else None
        print(json.dumps(verify(args.directory, args.manifest_sha256, options, args.reject_swap), sort_keys=True))
    except (ValueError, KeyError, TypeError, OSError, RuntimeError) as error:
        parser.error(str(error))
