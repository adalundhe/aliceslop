"""Compare the seven AC groom captures. Print JSON only after every check passes.

python3 -B OrraMetal/tests/FrameIdentity.py [Saved/OrraMetal/FibreACbase Saved/OrraMetal/FibreAC2]

The launch logs identify archived shots. PNGs have no embedded receipt, so
this transcript records equality and file hashes at comparison time.
"""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import zlib

from Movie import ROOT, SHA256, record
from Still import ASSETS


MODES = {"portrait": (16, []), "wide": (60, ["--walk"]), "orbit": (60, ["--orbit"])}
for mode in ("coverage", "current", "depth", "materials"):
    MODES[mode] = (4, ["--inspect", mode])


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read(path, limit):
    require(path.is_file() and path.resolve() == path, f"missing or redirected file {path}")
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    require(0 < len(data) <= limit, f"empty or oversized file {path}")
    return data


def verify_png(data, path):
    # Runtime's native 8-bit RGBA output. Check even if both copies were truncated alike.
    header = b"\x89PNG\r\n\x1a\n" + struct.pack(">I4sIIBBBBB", 13, b"IHDR", 1920, 1080, 8, 6, 0, 0, 0)
    require(data.startswith(header), f"unexpected PNG format {path}")
    pos, compressed = 8, bytearray()
    while pos + 12 <= len(data):
        size, kind = struct.unpack_from(">I4s", data, pos)
        end = pos + 8 + size
        require(end + 4 <= len(data) and zlib.crc32(data[pos+4:end]) == struct.unpack_from(">I", data, end)[0],
                f"damaged PNG chunk {path}")
        if kind == b"IDAT":
            compressed.extend(data[pos+8:end])
        if kind == b"IEND":
            require(size == 0 and end + 4 == len(data), f"bad PNG end {path}")
            stream = zlib.decompressobj()
            expected = (1 + 4 * 1920) * 1080
            pixels = stream.decompress(compressed, expected + 1)
            require(stream.eof and not stream.unused_data and len(pixels) == expected,
                    f"incomplete PNG pixels {path}")
            return
        pos = end + 4
    raise ValueError(f"missing PNG end {path}")


def digest(value):
    return isinstance(value, str) and re.fullmatch(SHA256, value)


def hashes(table):
    return isinstance(table, dict) and all(key and digest(value) for key, value in table.items())


def launches(root):
    expected = set(MODES) | {name + ".log" for name in MODES}
    require({p.name for p in root.iterdir()} - {"build.log"} == expected, f"unexpected capture set {root}")
    shots, builds, assets = {}, set(), None
    for name, (count, flags) in MODES.items():
        log = root / (name + ".log")
        raw = read(log, 65536)
        lines = raw.decode().splitlines()
        claims = [line for line in lines if line.startswith("Saint Orra build ")]
        match = len(claims) == 1 and re.fullmatch(rf"Saint Orra build ({SHA256}) shot ({SHA256})", claims[0])
        require(match and lines[-1].startswith(f"Rendered {count} at 1920x1080 in ")
                and sum(line.startswith("Rendered ") for line in lines) == 1, f"incomplete launch {log}")
        build, shot = match.groups()
        info = record("Shots", shot, 65536)
        options = ["--width", "1920", "--frames", str(count), *flags]
        require(info["version"] == 1 and info.get("build") == build and info.get("options") == options
                and info.get("scripted") is True and info.get("gpu") == "Apple M5 Max", f"wrong shot {log}")
        if assets is None:
            assets = info.get("assets")
            require(hashes(assets) and (len(assets) == 31 or assets.keys() == ASSETS) and all(
                f"AliceSlop/Content/Orra/{item}.orra" in assets
                for item in ("cast", "nell_groom", "nell_drape", "nell_lock_field")), f"bad assets {log}")
        require(info.get("assets") == assets, f"asset mismatch {log}")
        builds.add(build)
        shots[name] = {"shot": shot, "options": options, "log_sha256": sha256(raw).hexdigest()}
    require(len(builds) == 1 and len({s["shot"] for s in shots.values()}) == len(MODES),
            f"mixed builds or repeated shots {root}")
    build_id = builds.pop()
    archive = record("Builds", build_id, 1 << 20)
    products = archive.get("sha256")
    binaries = {"Saved/OrraMetal/SaintOrra", "Saved/OrraMetal/Glass.metallib"}
    require(archive["version"] == 2 and digest(archive.get("compile_sha256"))
            and hashes(products) and binaries <= products.keys(), f"bad build {build_id}")
    return {"build": build_id, "shots": shots}, assets


def compare(before, after):
    first, assets = launches(before)
    second, other = launches(after)
    require(first["build"] != second["build"], "expected distinct builds")
    require(assets == other, "capture assets differ")
    frames = {}
    for name, (count, _) in MODES.items():
        names = [f"{i:04d}.png" for i in range(count)]
        for root in (before, after):
            folder = root / name
            require(folder.resolve() == folder and sorted(p.name for p in folder.iterdir()) == names,
                    f"missing or extra frames in {folder}")
        for filename in names:
            key = f"{name}/{filename}"
            left, right = before / key, after / key
            data = read(left, 16 << 20)
            require(data == read(right, 16 << 20) and not left.samefile(right), f"changed or aliased {key}")
            verify_png(data, left)
            frames[key] = sha256(data).hexdigest()
    return {"before": first, "after": second, "assets": assets, "gpu": "Apple M5 Max",
            "count": len(frames), "identical_png_sha256": frames}


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="*", type=Path)
    paths = parser.parse_args().captures or [ROOT / "FibreACbase", ROOT / "FibreAC2"]
    if len(paths) != 2:
        parser.error("supply both capture directories")
    try:
        print(json.dumps(compare(*(p.resolve(strict=True) for p in paths)), indent=2, sort_keys=True))
    except (OSError, ValueError, zlib.error) as error:
        parser.error(str(error))
