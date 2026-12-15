"""Check matching Applause inputs and their independent native playbacks.

python3 -B OrraMetal/tests/RecallProof.py [--release] [--contacts] <directory with the three route prefixes>
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import re
from struct import pack, unpack_from

import Playback
from Playback import HEADER, ROW, require


# F is a single press. The two later actions are native J and K intents.
ROUTES = {"applause-recall": (187, 1 << 5), "applause-rest": (360, 0),
          "applause-other": (194, 1 << 6), "applause-release": (189, 1 << 5)}


def check_inputs(route, data):
    require(len(data) == HEADER + 360 * ROW + Playback.SEAL
            and unpack_from("<4sBBHII", data) == (b"ORTP", 4, 2, 0, 120, 360)
            and unpack_from("<Q", data, 208) == (0,)
            and unpack_from("<b", data, 261) == (21,), "wrong Applause opening or duration")
    at, bit = ROUTES[route]
    camera = pack("<fff", -.55, -.082, 1.03)
    for i in range(360):
        row = HEADER + i * ROW
        flags = unpack_from("<6Bi", data, row + 24)
        press = bit if i == at else 0
        hold = (bit << 16) if at <= i < at + 2 else 0
        require(unpack_from("<ff", data, row) == (0., 0.)
                and data[row + 8:row + 20] == camera
                and flags == (0, 0, 0, int(i == 0), 0, 0, 0)
                and unpack_from("<BBI", data, row + 162) == (int(i == 87), 0, press | hold),
                f"{route} unexpected command or camera at {i}")


def verify(route, base, save=False, *, on_receipt=None):
    # Includes both sealed movies, equal dimensions and stamps, independent
    # command reconstruction and rejection of a re-sealed false origin.
    data, source, replay = Playback.verify(base, 180, save)
    check_inputs(route, data)
    options = source["options"].copy()
    require(options.count("--player-route") == options.count("--contact-trace") == 1,
            f"{route} missing route or observation trace")
    index = options.index("--player-route") + 1
    require(options[index] == route, f"{route} wrong route name")
    options[index] = "<route>"
    hardware = source["gpu"], source.get("ray_mode")
    require(hardware[1] and hardware == (replay["gpu"], replay.get("ray_mode")), "different replay backend")
    width = int(options[options.index("--width") + 1]) if "--width" in options else 3840
    log = Playback.overview(Path(base + "-source.log"), 180, source["options"], on_receipt=on_receipt)
    again = Playback.read(Path(base + "-again.log"), 4 << 20).decode()
    for text in (log, again):
        require(re.findall(r"^Rendered (\d+) at (\d+)x(\d+) in ", text, re.M)
                == [("180", str(width), str(width * 9 // 16))], f"{route} wrong native output")
    launch = f"Saint Orra build {data[16:80].decode()} shot {data[80:144].decode()}"
    require(re.findall(r"^Playback .+$", again, re.M)
            == [f"Playback {sha256(data).hexdigest()}, claimed source {launch}"],
            f"{route} mismatched replay log")
    frames = re.findall(r"^Witness frame (\d+) boundary (\d+) ", log, re.M)
    require(frames == [(str(i), str(2 * i + 2)) for i in range(180)], f"{route} incomplete trace")
    word = f"{ROUTES[route][1]:03x}"
    require(re.findall(r"^Player route requests (\w+) committed (\w+) ", log, re.M) == [(word, word)],
            f"{route} missing native action report")
    return data, (hardware, options)


def triplet(directory, *, release=False, contacts=False):
    from RecallContacts import Episode

    opening = None
    reference = settings = None
    first_route = "applause-release" if release else "applause-recall"
    end = ROUTES[first_route][0]
    for route in (first_route, "applause-rest", "applause-other"):
        episode = Episode()
        data, actual = verify(route, str(directory / route), on_receipt=episode.observe if contacts else None)
        if contacts:
            first, second = episode.check(reciprocal=route != "applause-rest")
            if opening is None:
                opening = first
            require(first == opening, f"{route} different first contact")
            frames = ", ".join(str(r.frame) for r in second)
            print(f"{route} two contacts at {first.instant} and {second[0].instant} ticks, "
                  f"second reported in frame(s) {frames}")
        if reference is None:
            reference, settings = data, actual
            continue
        require(actual == settings and reference[:80] == data[:80]
                and reference[144:HEADER] == data[144:HEADER], f"{route} different settings or opening")
        for i in range(end):
            row = HEADER + ROW * i
            require(reference[row:row + ROW] == data[row:row + ROW], f"{route} first divergence at {i}")
        print(f"Matched {first_route} and {route} through command {end - 1}.")
    print(f"Matched 360 view commands and {end} rows before the second input.")
    print("Input and playback checks do not establish a successful return or a readable transition.")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--release", action="store_true", help="require J at 189 instead of 187")
    parser.add_argument("--contacts", action="store_true",
                        help="also require two contacts, with equal and opposite second transfers on J and K")
    args = parser.parse_args()
    try:
        triplet(args.directory, release=args.release, contacts=args.contacts)
    except (OSError, ValueError) as error:
        parser.error(str(error))
