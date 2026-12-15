"""Exercise provenance in disposable fixture directories without invoking make."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from subprocess import run
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch


SCRIPT = Path(__file__).resolve().parents[1] / "Provenance.py"
sys.path.insert(0, str(SCRIPT.parent))
import Provenance as guard

OUT = "Saved/OrraMetal/"
MAKE = """OUT := Saved/OrraMetal
OPTICS := AliceSlop/Shaders/Private
OBJECTS := $(addprefix $(OUT)/,Game.o Runtime.o)
$(OUT)/Glass.metallib: OrraMetal/Common.h $(OPTICS)/Look.ush OrraMetal/Glass.metal
$(OUT)/SaintOrra: $(OBJECTS)
"""
GAME_DEPS = """Saved/OrraMetal/Game.o: OrraMetal/Game.cpp \\
  OrraMetal/Common.h AliceSlop/Source/My\\ Header.inl
OrraMetal/Common.h:
AliceSlop/Source/My\\ Header.inl:
"""


def fixture(root, start):
    files = {
        "OrraMetal/Makefile": MAKE,
        "OrraMetal/build.sh": "build",
        "Play Saint Orra Metal.command": "launch",
        "OrraMetal/Game.cpp": "game",
        "OrraMetal/Runtime.mm": "main",
        "OrraMetal/Common.h": "#pragma once\nshared\n",
        "AliceSlop/Source/My Header.inl": "movement",
        "AliceSlop/Shaders/Private/Look.ush": "#pragma once\nlook\n",
        "OrraMetal/Glass.metal": "shader\n",
        OUT + "Game.o": "object",
        OUT + "Game.d": GAME_DEPS,
        OUT + "Runtime.o": "other",
        OUT + "Runtime.d": "Saved/OrraMetal/Runtime.o: OrraMetal/Runtime.mm\n",
        OUT + "Glass.metal": "shared\nlook\nshader\n",
        OUT + "Glass.metallib": "library",
        OUT + "SaintOrra": "binary",
    }
    for i, (name, value) in enumerate(files.items()):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(value)
        os.utime(path, (start + i, start + i))
    (root / OUT / "SaintOrra").chmod(0o700)
    return files


def check(root, *args, reject=None):
    job = run([sys.executable, "-B", SCRIPT, *args], cwd=root, text=True,
              capture_output=True, timeout=5)
    assert not job.stdout and str(root) not in job.stderr and "Traceback" not in job.stderr, job
    if reject:
        assert job.returncode == 1 and reject in job.stderr and "sha256" not in job.stderr, job
        return
    match = re.fullmatch(r"Saint Orra build sha256 ([a-f0-9]{64})\n", job.stderr)
    assert job.returncode == 0 and match, job
    return match.group(1)


with TemporaryDirectory() as scratch:
    root = Path(scratch) / "private name"
    files = fixture(root, 1000)
    baseline = check(root)
    builds = root / OUT / "Builds"
    assert not builds.exists()
    assert check(root, "--record") == check(root, "--record") == baseline
    sidecar = builds / (baseline + ".json")
    raw = sidecar.read_bytes()
    assert sha256(raw).hexdigest() == baseline and str(root).encode() not in raw
    record = json.loads(raw)
    assert set(record["sha256"]) == {n for n in files if not n.endswith((".d", ".o"))}
    assert record["units"]["OrraMetal/Game.cpp"] == ["AliceSlop/Source/My Header.inl", "OrraMetal/Common.h"]
    assert record["metal"][1] == "AliceSlop/Shaders/Private/Look.ush"
    other = Path(scratch) / "second"
    fixture(other, 2000)
    (other / OUT / "tests-Retired.d").write_text("missing")
    (other / "OrraMetal/Unlinked.cpp").write_text("unused")
    assert check(other) == baseline

    # Change each class of content without changing its timestamp.
    for name in ("OrraMetal/Game.cpp", "AliceSlop/Source/My Header.inl", "Play Saint Orra Metal.command",
                 OUT + "SaintOrra", OUT + "Glass.metallib", "AliceSlop/Shaders/Private/Look.ush"):
        fixture(root, 1000)
        for part in ([name, OUT + "Glass.metal"] if name.endswith(".ush") else [name]):
            path = root / part
            stamp = path.stat().st_mtime
            path.write_text(files[part].replace("look", "new") if name.endswith(".ush") else "updated")
            os.utime(path, (stamp, stamp))
        assert check(root, "--record") != baseline
    assert sidecar.read_bytes() == raw and len(list(builds.iterdir())) == 7

    for name in ("OrraMetal/Common.h", OUT + "Game.d", OUT + "Game.o", OUT + "Glass.metallib"):
        fixture(root, 1000)
        (root / name).unlink()
        check(root, "--record", reject="missing")
    for name in ("OrraMetal/Game.cpp", OUT + "Game.o", "OrraMetal/Glass.metal", OUT + "Glass.metal"):
        fixture(root, 1000)
        (root / name).touch()
        check(root, reject="stale")
    for deps in (GAME_DEPS.replace("Game.o", "Old.o"), GAME_DEPS.split("OrraMetal/Common.h:")[0],
                 GAME_DEPS.replace("OrraMetal/Common.h", str(root / "local.h")),
                 GAME_DEPS.replace("OrraMetal/Common.h", "OrraMetal/../../outside.h")):
        fixture(root, 1000)
        (root / OUT / "Game.d").write_text(deps)
        check(root, reject="rejected")
    fixture(root, 1000)
    (root / OUT / "Glass.metal").write_text("different")
    check(root, reject="assembled")
    fixture(root, 1000)
    with (root / "OrraMetal/Game.cpp").open("wb") as large:
        large.truncate((16 << 20) + 1)
    check(root, reject="budget")
    fixture(root, 1000)
    sidecar.write_text("corrupt")
    check(root, "--record", reject="differs")
    assert sidecar.read_text() == "corrupt"


def exercise_guard():
    fixture(Path.cwd(), 1000)
    source = Path("AliceSlop/Source/AliceSlop")
    source.mkdir()
    (source.parent / "My Header.inl").rename(source / "My Header.inl")
    header = source / "New.h"
    header.write_text("before")
    os.utime(header, (1000, 1000))
    dep = Path(OUT + "Game.d")
    dep.write_text(GAME_DEPS.replace("AliceSlop/Source/", str(source) + "/"))
    test = Path("OrraMetal/tests/ExampleTest.cpp")
    test.parent.mkdir()
    test.write_text("test")
    Path(OUT + "tests-ExampleTest.o").write_text("object")
    Path(OUT + "ExampleTest").write_text("executable")
    Path(OUT + "tests-ExampleTest.d").write_text(
        OUT + "tests-ExampleTest.o: OrraMetal/tests/ExampleTest.cpp OrraMetal/tests/../Common.h\n"
        "OrraMetal/tests/../Common.h:\n")

    clock = 2_000_000_000

    def simulate(args, outputs=(), edit=None):
        # Only mimic writes. Never spawn make or execute a fixture binary.
        def compile_files(command, *, input, text):
            nonlocal clock
            assert command[:6] == ["make", "-s", "-f", "OrraMetal/Makefile", "-f", "-"] and text
            if edit:
                edit()
            for name in outputs:
                clock += 1
                os.utime(OUT + name, (clock, clock))
            return SimpleNamespace(returncode=0)

        with patch.object(guard.subprocess, "run", side_effect=compile_files) as fake:
            guard.build(args)
            return fake.call_args.kwargs["input"]

    def reject(action, reason):
        try:
            action()
        except guard.InvalidBuild as error:
            assert reason in str(error), error
        else:
            raise AssertionError("guard accepted " + reason)

    game = ["Game.o", "Runtime.o", "Glass.metallib", "SaintOrra"]
    # Verify a new Objective C++ Metal test without enumerating cases
    # in the build guard. Reject an ambiguous or substituted translation unit.
    mm = Path("OrraMetal/tests/Submitted.mm")
    mm.write_text("geometry")
    obj = Path(OUT + "tests-Submitted.o")
    rule = f"{obj}: {mm}\n".encode()
    assert guard.dependencies(obj, rule) == [mm]
    def rejects_rule(record):
        try:
            guard.dependencies(obj, record)
        except guard.InvalidBuild:
            return
        raise AssertionError("accepted mismatched source")
    rejects_rule(rule.replace(b".mm", b".cpp"))
    mm.with_suffix(".cpp").write_text("duplicate stem")
    rejects_rule(rule)
    mm.with_suffix(".cpp").unlink()
    mm.unlink()
    rejects_rule(rule)
    example = ["tests-ExampleTest.o", "ExampleTest"]
    assert "tests-ExampleTest.o: orra_recompile" in simulate(["check"], game + example)
    first = guard.checked_snapshot()
    # App-only builds preserve the original test receipts. Selecting the
    # test later still checks its source against the last real test build.
    original = guard.previous()
    assert OUT not in simulate([])
    assert OUT not in simulate(["check"])
    assert OUT not in simulate([], edit=lambda: test.write_text("independent edit"))
    for name in example:
        assert guard.previous()[OUT + name] == original[OUT + name]
    assert guard.checked_snapshot() == first
    flags = simulate([OUT + "ExampleTest"], example)
    assert "tests-ExampleTest.o: orra_recompile" in flags and "Game.o" not in flags
    (test.parent / "Local.hpp").write_text("test only")
    flags = simulate(["check"], example)
    assert "tests-ExampleTest.o: orra_recompile" in flags and "Game.o" not in flags
    assert guard.checked_snapshot() == first

    # A test-only build under new flags must leave the old launcher and
    # every untouched product unverified, including the Metal library.
    guard.MAKE.write_text(MAKE + "CXXFLAGS := -O2\n")
    flags = simulate([OUT + "ExampleTest"], ["Game.o", *example])
    assert "Game.o: orra_recompile" in flags and "tests-ExampleTest.o: orra_recompile" in flags
    reject(guard.checked_snapshot, "stale")
    flags = simulate([], game[1:])
    assert "Runtime.o: orra_recompile" in flags and "Game.o" not in flags
    assert ".PHONY: " + OUT + "Glass.metallib" in flags and ".PHONY: " + OUT + "SaintOrra" in flags
    assert guard.checked_snapshot()["compile_sha256"] != first["compile_sha256"]

    # The compiler discovers a new header. An editor replaces it between
    # the read and the output writes, even restoring its earlier mtime.
    unit = Path("OrraMetal/Game.cpp")
    unit.write_text("new include")
    os.utime(unit, (1000, 1000))

    def race():
        rule = dep.read_text().replace("\nOrraMetal/Common.h:", f" {header}\nOrraMetal/Common.h:")
        dep.write_text(rule + f"{header}:\n")
        header.write_text("after")
        os.utime(header, (1000, 1000))

    reject(lambda: simulate([], ["Game.o", "SaintOrra"], race), "changed during build")
    reject(guard.checked_snapshot, "unverified")
    flags = simulate([], ["Game.o", "SaintOrra"])
    assert "Game.o: orra_recompile" in flags and "Runtime.o" not in flags
    assert str(header) in guard.checked_snapshot()["units"]["OrraMetal/Game.cpp"]

    # A quoted include now resolves in the source directory before -I.
    # The previous .d still points at the unchanged shared header.
    shadow = Path("OrraMetal/My Header.inl")
    shadow.write_text("local")
    os.utime(shadow, (1000, 1000))
    reject(guard.checked_snapshot, "unverified")
    flags = simulate([OUT + "ExampleTest"], example)
    assert "tests-ExampleTest.o: orra_recompile" in flags
    reject(guard.checked_snapshot, "unverified")
    updated = dep.read_text().replace(str(source) + "/My", "OrraMetal/My")
    flags = simulate([], ["Game.o", "Runtime.o", "SaintOrra"], lambda: dep.write_text(updated))
    assert "Game.o: orra_recompile" in flags and "Glass.metallib" not in flags
    units = guard.checked_snapshot()["units"]
    assert str(shadow) in units["OrraMetal/Game.cpp"]
    assert OUT not in simulate(["check"])
    # Nested relative includes participate in both the dependency digest
    # and the search path check. Restoring an old mtime cannot hide a change.
    nested = Path("OrraMetal/Lighting/Test/Shared.h")
    nested.parent.mkdir(parents=True)
    nested.write_text("first")
    reject(guard.checked_snapshot, "unverified")
    rule = dep.read_text().replace("\nOrraMetal/Common.h:", f" {nested}\nOrraMetal/Common.h:")
    dep.write_text(rule + f"{nested}:\n")
    simulate([], ["Game.o", "Runtime.o", "SaintOrra"])
    assert str(nested) in guard.checked_snapshot()["units"]["OrraMetal/Game.cpp"]
    nested.write_text("other")
    os.utime(nested, (1000, 1000))
    reject(guard.checked_snapshot, "unverified")
    flags = simulate([], ["Game.o", "SaintOrra"])
    assert "Game.o: orra_recompile" in flags and "Runtime.o" not in flags
    guard.checked_snapshot()

    # A new header can also appear while make runs, before clang reports it.
    added = Path("OrraMetal/New.h")
    reject(lambda: simulate([], edit=lambda: added.write_text("late")), "header names changed")
    reject(guard.checked_snapshot, "unverified")


with TemporaryDirectory() as scratch:
    project = Path.cwd()
    try:
        os.chdir(scratch)
        with patch.dict(os.environ, {}, clear=True), patch.object(guard, "toolchain", return_value="fixture"):
            exercise_guard()
    finally:
        os.chdir(project)

print("Provenance fixtures passed")
