"""Bind one IntentProbe result to both movies and the exact recorded route."""
from argparse import ArgumentParser
from pathlib import Path
import re
from struct import unpack_from

import Playback
from Playback import require


# ORTP v4 PlayerIntent wire bits. Keep this check independent of the queue.
BITS = {"applause-none": 0, "applause-j": 1 << 5, "applause-k": 1 << 6}


def verify(route, base):
    log = Playback.read(Path(base + "-cpu.log"), 1 << 20).decode()
    require(re.findall(r"^Verified route (\S+) samples=(\d+)$", log, re.M) == [(route, "216")],
            "missing or ambiguous CPU verdict")
    motors = re.findall(r"^Motor (\d+) (\d+)$", log, re.M)
    require(len(motors) == 216, "incomplete CPU trace")
    data, source, replay = Playback.verify(base, 360, False)
    options = source["options"].copy()
    require("--player-route" in options and options[options.index("--player-route") + 1] == route,
            "wrong route in source shot")
    options[options.index("--player-route") + 1] = "<input>"
    hardware = source["gpu"], source.get("ray_mode")
    require(hardware[1] and hardware == (replay["gpu"], replay.get("ray_mode")),
            "missing or different GPU or ray backend")
    require(unpack_from("<BB", data, 4) == (4, 2) and unpack_from("<I", data, 12) == (720,),
            "expected six seconds at the Applause opening on ORTP v4")
    opening, = unpack_from("<Q", data, 216)
    require(re.findall(r"^Opening motor (\d+)$", log, re.M) == [str(opening)], "CPU opening differs")
    bit = BITS[route]
    for i in range(720):
        row = Playback.HEADER + Playback.ROW * i
        x, y = unpack_from("<ff", data, row)
        flags = unpack_from("<6Bi", data, row + 24)
        parry, focus, actions = unpack_from("<BBI", data, row + 162)
        word = (bit if i == 72 else 0) | ((bit << 16) if 72 <= i < 74 else 0)
        require(x == y == 0 and flags == (0, 0, 0, int(i == 0), 0, 0, 0)
                and (parry, focus, actions) == (0, 0, word), f"unexpected input or cut at {i}")
        if i < len(motors):
            motor, = unpack_from("<Q", data, row + 66)
            require(motors[i] == (str(i), str(motor)), f"first CPU motor mismatch at {i}")
    print(f"Matched {route} inputs over 720 samples and CPU motor state over the first 216")
    return data, (hardware, options)


def triplet(directory):
    baseline = None
    for route in BITS:
        data, settings = verify(route, str(directory / route))
        if baseline is None:
            baseline, reference = data, settings
            continue
        # Shot IDs vary with the route. Build, assets and opening state must agree.
        require(reference == settings and baseline[:80] == data[:80]
                and baseline[144:Playback.HEADER] == data[144:Playback.HEADER],
                f"{route} differs in settings, build, assets or opening")
        for i in range(720):
            row = Playback.HEADER + i * Playback.ROW
            # After the first edge, the actors and the responsive view can legitimately differ.
            fields = slice(row, row + Playback.ROW) if i < 72 else slice(row + 8, row + 20)
            require(baseline[fields] == data[fields], f"{route} baseline or camera input differs at {i}")
    print("Matched all 72 pre-edge rows and 720 raw camera commands across the three routes")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("route", choices=[*BITS, "triplet"])
    parser.add_argument("base", help="file prefix, or the directory of route-named prefixes for triplet")
    args = parser.parse_args()
    try:
        if args.route == "triplet":
            triplet(Path(args.base))
        else:
            verify(args.route, args.base)
    except (ValueError, OSError) as error:
        parser.error(str(error))
