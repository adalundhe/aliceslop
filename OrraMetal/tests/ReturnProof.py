"""Check the four Bell Street inputs against two complete exports and a loaded CPU run.

Run from the project root with the CPU trace, source MP4, ORTP, source
profile log, playback MP4 and playback log in that order. Both movies are
checked in full by the existing proof and playback verifier.
"""
from argparse import ArgumentParser
from hashlib import sha256
from math import isclose
from pathlib import Path
import re

import Movie
import Playback
from Playback import require


TAPS = (87, 210, 424, 539)
PROFILE = re.compile(r"^Parry receipt (\d+) caller (\d+) channel (\d+) station (\d+) "
                     r"site (\d+) probe (\d+) at (\d+) \+ (\d+\.\d+)$", re.MULTILINE)
CONFIRMED = re.compile(r"^Confirmed (\d+) caller (\d+) channel (\d+) site (\d+) "
                       r"station (\d+) probe (\d+) at (\d+) \+ (\d+\.\d+), "
                       r"wrong owner same crossing, incoming (\d+)$", re.MULTILINE)


FIRST = re.compile(r"^First contact (\d+), F at (-?\d+), supplied wrong owner ([01]), "
                   r"resolved (\d+), incoming part (\d+)$", re.MULTILINE)


def preliminary(trace):
    # The loaded test deliberately keeps its monotone serial through review()
    # across one idle trial and nine owner/control pairs before it records.
    ages = (9, 10, 11, 12, 17, 25, 26, 27, 28)
    pre, _, rest = trace.partition("Confirmed ")
    rows = [tuple(map(int, row)) for row in FIRST.findall(pre)]
    require(len(rows) == 1 + 2 * len(ages) and "First contact " not in rest,
            "incomplete or reordered CPU preamble")
    reference, tap, wrong, sound, _ = rows[0]
    require((tap, wrong) == (-1, 0) and sound & 0xf0 != 64, "unexpected idle success")
    for age, control, actual in zip(ages, rows[1::2], rows[2::2]):
        tick, tap, wrong, sound, site = control
        require(tap == reference - age + 1 and wrong and sound & 0xf0 != 64,
                f"invalid negative control for age {age}")
        require(actual[:3] == (tick, tap, 0) and actual[4] == site,
                f"different preliminary crossing for age {age}")
    return len(rows)


def check_returns(trace, profile, taps):
    reported = PROFILE.findall(profile)
    controls = CONFIRMED.findall(trace)
    require(len(reported) == len(controls) == len(taps) == 4, "expected four paired receipts")
    offset = preliminary(trace)
    for i, (result, control, tap) in enumerate(zip(reported, controls, taps)):
        serial, caller, channel, station, site, probe, tick = map(int, result[:7])
        fraction = float(result[7])
        require(serial == i + 1 and caller > 0 and channel in (1, 2) and 0 <= fraction <= 1,
                f"invalid or reused receipt {i + 1}")
        require((site == 20 and station < 152) or (site, station) in ((18, 152), (19, 153)),
                f"wrong equipment on return {i + 1}")
        expected = (serial + offset, caller, channel, site, station, probe, tick, site)
        actual = tuple(map(int, control[:7] + control[8:]))
        require(expected == actual and isclose(fraction, float(control[7]), abs_tol=1.e-6),
                f"CPU and native receipts differ on return {i + 1}")
        age = tick - tap + 1
        require(11 <= age <= 26, f"out of window at {tick}")
        print(f"Input {tap}, age {age}, caller {caller}, channel {channel}, site {site}, "
              f"station {station}, probe {probe}, crossing {tick} + {fraction:.6f}")


def export(path):
    require(path.suffix == ".mp4", "expected MP4")
    launch = Playback.movie(str(path.with_suffix("")), 360, False)
    take = launch[3]
    require((take["width"], take["height"], take["input_ticks"]) == (3840, 2160, 720),
            "expected the full 4K route")
    print(Movie.mp4_description(path))
    return launch


def verify(trace, clip, tape, profile, replay, playback):
    source = export(clip)
    again = export(replay)
    log = Playback.read(profile, 4 << 20).decode()
    restored = Playback.read(playback, 4 << 20).decode()
    data = Playback.read(tape, Playback.HEADER + Playback.ROW * 720 + Playback.SEAL)
    recorded = re.findall(rf"^Recorded (\d+) ticks, tape SHA-256 ({Movie.SHA256})$", log, re.MULTILINE)
    digest = Playback.bind(data, source, again, recorded)
    require(data[4] == 4 and data[5] == 2 and "--parry-route" in source[2]["options"],
            "expected ORTP v4 from the opposed route")
    require(f"Playback {digest}, claimed source Saint Orra build {source[0]} shot {source[1]}" in restored,
            "playback log does not identify this recording")
    taps = tuple(i for i in range(720) if data[Playback.HEADER + Playback.ROWS[4] * i + 162])
    require(taps == TAPS, "fixed input edges changed")
    check_returns(Playback.read(trace, 1 << 20).decode(), log, taps)
    # Test a different origin while leaving the original tape untouched.
    other = bytearray(data)
    other[80:144] = again[1].encode()
    other[-Playback.SEAL:] = sha256(other[:-Playback.SEAL]).digest()
    try:
        Playback.bind(other, source, again, recorded)
    except ValueError as error:
        if str(error) != "false recording shot":
            raise
    else:
        raise ValueError("accepted a re-sealed false origin")
    print("ORTP SHA-256", digest)
    print("720 command and state stamps", source[3]["stamps"])
    print("Four CPU counterfactuals, two sealed 4K60 exports and original inputs verified. False origin rejected.")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    for name in ("trace", "clip", "tape", "profile", "replay", "playback"):
        parser.add_argument(name, type=Path)
    try:
        verify(**vars(parser.parse_args()))
    except (ValueError, OSError) as error:
        parser.error(str(error))
