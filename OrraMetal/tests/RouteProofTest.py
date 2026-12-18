"""Keep the two capture validators aligned with the native player route table."""
from hashlib import sha256
from pathlib import Path
import re
from struct import pack_into

import Movie
import Playback
from Still import PLAYER_SECONDS, settings


# A host projection with an independently configured height distinguishes
# implicit dimensions from the native 16:9 --width calculation.
DEFAULTS = Movie.launch_defaults({"defaults": dict(
    width=1280, height=800, samples=4, preferred_fps=60, rays="software",
    lighting="hybrid", exposure=.48, zoom_min=-.65, zoom_max=1.75)})


def verify(name, count, *more, ticks=None, sparse=False, defaults=DEFAULTS, width=3840):
    take = dict(pictures=count, width=width if width is not None else defaults["width"],
                height=width * 9 // 16 if width is not None else defaults["height"],
                input_ticks=count * 2 if ticks is None else ticks)
    size = [] if width is None else ["--width", str(width)]
    options = ["--player-route", name, *size, "--frames", str(count), *more]
    return settings(options, options.copy(), take, sparse, defaults)


def reject(*args, check=verify, **kwargs):
    try:
        check(*args, **kwargs)
    except ValueError:
        return
    raise AssertionError((args, kwargs))


def playback():
    digest = "a" * 64
    replay = ["--play-tape", digest]
    size = ["--width", "1920"]
    source = dict(options=["--jump", "dash"], defaults=DEFAULTS)
    recorded = dict(options=replay, defaults=DEFAULTS)
    native = dict(width=1280, height=800)
    Playback.check_replay(source, recorded, digest, native)
    wide = dict(source, options=source["options"] + size)
    explicit = dict(recorded, options=replay + size)
    hd = dict(width=1920, height=1080)
    Playback.check_replay(wide, explicit, digest, hd)
    for original, again, take in (
            (wide, recorded, hd), (source, explicit, native), (wide, explicit, native),
            (source, recorded, dict(width=1280, height=720)),
            (source, dict(recorded, defaults=dict(DEFAULTS, samples=1)), native),
            (wide, dict(explicit, options=replay + size + size), hd),
            (wide, dict(explicit, options=replay + size + ["--yaw", "1"]), hd)):
        reject(original, again, digest, take, check=Playback.check_replay)
    missing = DEFAULTS.copy()
    del missing["samples"]
    reject(dict(source, defaults=missing), check=Playback.render_size)
    for options, mark in ((["--jump", "dash"], 1), (["--jump", "dash-blocked"], 0),
                          (["--stride-test", "144"], 1), (["--parry-route"], 2),
                          (["--replay-test", "4"], 0)):
        assert Playback.opening_mark(options) == mark
    reject(["--player-route", "unknown"], check=Playback.opening_mark)

    def tape(version, row, lane=0):
        data = bytearray(304 + row * 23)
        pack_into("<4sBBHII", data, 0, b"ORTP", version, lane, 0, 120, 23)
        return data + sha256(data).digest()

    assert Playback.tape_header(tape(4, 168)) == (0, 23)
    for invalid in (tape(3, 164), tape(3, 168), tape(4, 164), tape(4, 168, 11), tape(4, 168)[:-1]):
        reject(invalid, check=Playback.tape_header)


def main():
    game = Path(__file__).resolve().parents[1] / "Game"
    table = (game / "Characters/Nell/PlayerRoute.hpp").read_text()
    marks = (game / "Runtime/StartMark.hpp").read_text()
    names = re.search(r"enum class StartMark\s*:\s*uint8_t\s*{([^}]*)}", marks)[1]
    lanes = [name.strip() for name in names.split(",")]
    assert lanes[-1] == "Count"
    declared = re.findall(r'"([^"]+)",\s*Move::\w+,\s*StartMark::(\w+),\s*(\d+)\s*}', table)
    assert len(declared) == len(PLAYER_SECONDS)
    assert PLAYER_SECONDS == {name: int(n) for name, _, n in declared}
    assert Playback.PLAYER_MARKS == {name: lanes.index(mark) for name, mark, _ in declared}
    playback()
    for name, seconds in PLAYER_SECONDS.items():
        n = seconds * 60
        assert Playback.opening_mark(["--player-route", name]) == Playback.PLAYER_MARKS[name]
        assert verify(name, n, width=None) == (n, 1280, 800, 0, n)
        assert verify(name, n, width=1920) == (n, 1920, 1080, 0, n)
        reject(name, n, "--zoom", ".5", defaults=dict(DEFAULTS, zoom_min=.6))
        assert verify(name, n, "--zoom", ".5", "--yaw", "-1.62", "--capture-from", str(n-1)) == (
            n, 3840, 2160, n-1, n)
        assert verify(name, n, "--capture-through", "0") == (n, 3840, 2160, 0, 1)
        assert verify(name, n, "--capture-through", "9", "--capture-from", "6") == (n, 3840, 2160, 6, 10)
        reject(name, n, "--capture-from", "6", "--capture-through", "5")
        reject(name, n, "--capture-through", str(n))
        reject(name, n, "--capture-through", "0", "--capture-through", "1")
        reject(name, n, "--capture-through", "0", ticks=2)
        reject(name, n, "--capture-through", "0", "--light-survey")
        reject(name, n-1)
        reject(name, n+1)
        reject(name, n, ticks=2*n-1)
        reject(name, n, ticks=0)
        reject(name, n, "--player-route", name)
        reject(name, n, "--live-player", name)
        reject(name, n, "--zoom", ".49")
        for opt in ("--parry-route", "--traverse", "--walk", "--hold", "--orbit",
                    "--portrait-arc", "--study", "--choir-test", "--stair-return"):
            reject(name, n, opt)
        for flag, value in (("--creature", "21"), ("--site", "0"), ("--jump", "run"),
                            ("--stride-test", "144"), ("--play-tape", "a"*64)):
            reject(name, n, flag, value)
        reject(name, n, "--tour", sparse=True)
    reject("return-other", 360)
    print(f"{len(declared)} player routes verified for native stills, opening marks, replay sizes and ORTP v4")


if __name__ == "__main__":
    main()
