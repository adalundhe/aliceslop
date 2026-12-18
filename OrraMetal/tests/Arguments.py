"""Reject invalid launches before loading Metal or opening a live save."""

import os
import re
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

engine = Path("Saved/OrraMetal/SaintOrra").resolve()
cases = [
    ("--player-route", "invalid", "--movie", "test.mp4"),
    ("--player-route", "phrasing"),
    ("--player-route", "phrasing", "--frames", "599", "--movie", "test.mp4"),
    ("--player-route", "phrasing", "--site", "8", "--movie", "test.mp4"),
    ("--player-route", "guards", "--jump", "run", "--movie", "test.mp4"),
    ("--player-route", "guards", "--parry-route", "--movie", "test.mp4"),
    ("--player-route", "guards", "--player-route", "guards", "--movie", "test.mp4"),
    ("--player-route", "guards", "--live-player", "return", "--movie", "test.mp4"),
    ("--live-player", "crouch", "--live-test", "8"),
    ("--live-player", "crouch", "--frames", "480"),
    ("--live-player", "stow", "--write-tape", "test.ortp", "--movie", "test.mp4"),
    ("--rays", "approximate"), ("--rays", "auto", "--rays", "hardware"), ("--rays",),
    ("--samples", "3"), ("--samples", "4", "--samples", "4"),
    ("--lighting", "bogus"), ("--lighting", "hybrid", "--lighting", "dynamic"),
    ("--lighting", "dynamic", "--bake", "missing"),
    ("--bake", "missing", "--lighting", "dynamic"),
    ("--bake", "absent"), ("--bake", "absent", "--bake", "another"),
    ("--study",),
    ("--study", "--site", "14", "--movie", "test.mp4"),
    ("--study", "--creature", "19", "--hold", "--movie", "test.mp4"),
    ("--study", "--study", "--site", "15", "--movie", "test.mp4"),
    ("--play-tape", "absent.ortp", "--movie", "test.mp4"),
    ("--play-tape", "occupied.ortp"),
    ("--play-tape", "occupied.ortp", "--frames", "300", "--movie", "test.mp4"),
    ("--play-tape", "occupied.ortp", "--jump", "run", "--movie", "test.mp4"),
    ("--play-tape", "occupied.ortp", "--site", "0", "--movie", "test.mp4"),
    ("--play-tape", "occupied.ortp", "--write-tape", "copy.ortp", "--movie", "test.mp4"),
    ("--write-tape", "occupied.ortp", "--movie", "test.mp4", "--jump", "dash"),
    ("--write-tape", "copy.ortp", "--movie", "test.mp4", "--walk"),
    ("--write-tape", "copy.mp4", "--movie", "test.mp4", "--jump", "dash"),
    ("--stair-return",),
    ("--stair-return", "--frames", "1439", "--movie", "test.mp4"),
    ("--stair-return", "--choir-test", "--movie", "test.mp4"),
    ("--stair-return", "--write-tape", "test.ortp", "--movie", "test.mp4"),
    ("--stair-return", "--walk", "--movie", "test.mp4"),
    ("--choir-test",),
    ("--choir-test", "--frames", "1619", "--movie", "test.mp4"),
    ("--choir-test", "--jump", "run", "--movie", "test.mp4"),
    ("--choir-test", "--choir-test", "--movie", "test.mp4"),
    ("--choir-test", "--site", "15", "--movie", "test.mp4"),
    ("--choir-test", "--yaw", "0", "--movie", "test.mp4"),
    ("--choir-test", "--write-tape", "test.ortp", "--movie", "test.mp4"),
    ("--choir-test", "--traverse", "--movie", "test.mp4"),
    ("--stride-test", "180"),
    ("--stride-test", "119", "--movie", "test.mp4"),
    ("--stride-test", "205", "--movie", "test.mp4"),
    ("--stride-test", "180", "--frames", "359", "--movie", "test.mp4"),
    ("--stride-test", "180", "--jump", "dash", "--movie", "test.mp4"),
    ("--stride-test", "180", "--live-test", "4", "--movie", "test.mp4"),
    ("--stride-test", "180", "--stride-test", "146", "--movie", "test.mp4"),
    ("--stride-test", "180", "--hold", "--capture", "short"),
    ("--jump",),
    ("--jump", "vertical"),
    ("--jump", "vertical", "--profile"),
    ("--jump", "run", "--traverse", "--movie", "test.mp4"),
    ("--jump", "back", "--seam-test", "--movie", "test.mp4"),
    ("--jump", "walk", "--orbit", "--movie", "test.mp4"),
    ("--jump", "forward", "--tour", "--movie", "test.mp4"),
    ("--jump", "right", "--bestiary", "--capture", "short"),
    ("--jump", "left", "--yaw", "nan", "--capture", "short"),
    ("--jump", "unknown", "--movie", "test.mp4"),
    ("--jump", "run", "--frames", "179", "--capture", "short"),
    ("--jump", "dash", "--frames", "299", "--movie", "test.mp4"),
    ("--jump", "dash", "--frames", "240", "--capture", "short"),
    ("--jump", "dash", "--jump", "run", "--movie", "test.mp4"),
    ("--jump", "back", "--jump", "left", "--movie", "test.mp4"),
    ("--jump", "run", "--site", "0", "--movie", "test.mp4"),
    ("--jump", "vertical", "--creature", "2", "--capture", "short"),
    ("--jump", "forward", "--hold", "--movie", "test.mp4"),
    ("--jump", "right", "--walk", "--movie", "test.mp4"),
    ("--jump", "walk", "--replay-test", "3", "--movie", "test.mp4"),
    ("--jump", "walk", "--live-test", "3", "--movie", "test.mp4"),
    ("--tour", "--yaw", "0.2", "--movie", "test.mp4"),
    ("--bestiary", "--yaw", "0.1", "--movie", "test.mp4"),
    ("--walk", "--capture", "short", "--frames", "41"),
    ("--walk", "--tour", "--movie", "test.mp4"),
    ("--walk", "--bestiary", "--movie", "test.mp4"),
    ("--site", "3", "--creature", "2", "--review"),
    ("--site", "1", "--bestiary", "--movie", "test.mp4"),
    ("--site", "-1", "--review"),
    ("--site", "7", "--review"),
    ("--site", "31", "--review"),
    ("--site", "9", "--bestiary", "--movie", "test.mp4"),
    ("--site", "0", "--replay-test", "3", "--movie", "test.mp4"),
    ("--site", "0"),
    ("--inspect", "beauty"),
    ("--inspect", "lightning"),
    ("--frames", "1"),
    ("--orbit",),
    ("--orbit", "--portrait-arc", "--movie", "test.mp4"),
    ("--portrait-arc", "--hold", "--movie", "test.mp4"),
    ("--portrait-arc", "--frames", "119", "--movie", "test.mp4"),
    ("--portrait-arc", "--yaw", "0", "--movie", "test.mp4"),
    ("--portrait-arc", "--jump", "left", "--movie", "test.mp4"),
    ("--portrait-arc", "--walk", "--movie", "test.mp4"),
    ("--portrait-arc", "--review"),
    ("--orbit", "--hold", "--movie", "orbit.mp4"),
    ("--movie", ""),
    ("--site", "0oops", "--review"),
    ("--yaw", "1rad", "--review"),
    ("--ev", "nan"),
    ("--live-test", "2"),
    ("--live-rest", "2"),
    ("--capture-through", "2", "--frames", "2", "--capture", "short"),
    ("--capture-through", "-1", "--frames", "2", "--capture", "short"),
    ("--capture-through", "0", "--frames", "2", "--movie", "test.mp4"),
    ("--capture-through", "0", "--capture", "short"),
    ("--capture-through", "0", "--capture-from", "1", "--frames", "2", "--capture", "short"),
    ("--capture-through", "0", "--capture-through", "1", "--frames", "2", "--capture", "short"),
    ("--capture-through", "1", "--light-survey", "--frames", "2", "--capture", "short"),
    ("--capture-from", "2", "--frames", "2", "--capture", "short"),
    ("--capture-from", "-1", "--frames", "10", "--capture", "short"),
    ("--capture-from", "2", "--frames", "10", "--movie", "test.mp4"),
    ("--capture-from", "2", "--capture", "short"),
    ("--capture-from", "1", "--capture-from", "2", "--frames", "10", "--capture", "short"),
    ("--live-rest", "5", "--live-test", "3"),
    ("--live-returns", "5"),
    ("--live-returns", "6", "--traverse"),
    ("--width", "3840", "--width", "1920", "--review"),
    ("--width", "3840", "--seam-test"),
    ("--replay-test", "4"),
    ("--movie", "occupied.mp4"),
    ("--capture", "Saved"),
]
with TemporaryDirectory() as scratch:
    save = Path(scratch) / "Saved/OrraMetal/Progress.orcp"
    save.parent.mkdir(parents=True)
    movie = Path(scratch) / "occupied.mp4"
    save.write_bytes(b"player")
    movie.write_bytes(b"previous")
    (Path(scratch) / "occupied.ortp").write_bytes(b"preserve")
    # Keep the disposable save root independent of the required session settings.
    env = dict(os.environ, ORRA_CONFIG_ROOT=str(Path(__file__).resolve().parents[1]))
    for options in cases:
        result = run([engine, *options], cwd=scratch, env=env, capture_output=True, timeout=5)
        assert result.returncode == 1 and re.fullmatch(
            rb"Worker team [0-9]+ threads, barrier spin [0-9]+ us, task scheduler [0-9]+ threads\n"
            rb"Saint Orra: [^\n]+\n", result.stderr), (options, result)
        assert b"Metal" not in result.stderr, (options, result)
        if "--bake" in options and "dynamic" in options:
            assert b"A named bake requires hybrid lighting" in result.stderr, (options, result)
        if "--rays" in options:
            if options.count("--rays") == 2:
                assert b"Repeated ray backend" in result.stderr, (options, result)
            elif "approximate" in options:
                assert b"Choose auto, off, software or hardware rays" in result.stderr, (options, result)
        if options[:3] == ("--jump", "dash", "--frames"):
            assert b"at least 300 frames" in result.stderr, (options, result)
        assert save.read_bytes() == b"player" and movie.read_bytes() == b"previous"
        assert (Path(scratch) / "occupied.ortp").read_bytes() == b"preserve"
        assert not (Path(scratch) / "short").exists() and not (Path(scratch) / "test.mp4").exists()
print(f"{len(cases)} malformed or unsafe launches rejected without changing the test save or movie")
