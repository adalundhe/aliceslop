"""Keep the two capture validators aligned with the native player route table."""
from pathlib import Path
import re

from Still import PLAYER_SECONDS, settings


def verify(name, count, *more, ticks=None, sparse=False):
    take = dict(pictures=count, width=3840, height=2160,
                input_ticks=count * 2 if ticks is None else ticks)
    options = ["--player-route", name, "--width", "3840", "--frames", str(count), *more]
    return settings(options, options.copy(), take, sparse)


def reject(*args, **kwargs):
    try:
        verify(*args, **kwargs)
    except ValueError:
        return
    raise AssertionError((args, kwargs))


def main():
    table = (Path(__file__).resolve().parents[1] / "PlayerRoute.hpp").read_text()
    declared = re.findall(r'"([^"]+)",\s*Move::\w+,\s*StartMark::\w+,\s*(\d+)\s*}', table)
    assert len(declared) == len(PLAYER_SECONDS)
    assert PLAYER_SECONDS == {name: int(n) for name, n in declared}
    for name, seconds in PLAYER_SECONDS.items():
        n = seconds * 60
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
    print(f"{len(declared)} player routes verified for native still sequences")


if __name__ == "__main__":
    main()
