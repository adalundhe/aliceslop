"""Compare static sphere casts on the same Apple Silicon machine.

From the AliceSlop root run
python3 -B Tools/serial-unreal.py python3 -B Tools/Physics/CompareCasts.py
The separate Jolt checkout is read-only. No downloads or runtime changes.
"""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess

ROOT = Path(__file__).resolve().parents[2]
LAB = ROOT / "Saved/OrraMetal/Physics/JoltLab"


def call(*argv):
    subprocess.run([str(a) for a in argv], cwd=ROOT, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--jolt", type=Path, default=ROOT.parent / "JoltPhysics")
    args = parser.parse_args()
    lock = ROOT / "AliceSlop/Saved/UnrealJob.lock"
    if "ORRA_JOB_FD" not in os.environ or not os.path.samestat(
        os.fstat(int(os.environ["ORRA_JOB_FD"])), lock.stat()
    ):
        parser.error("Run with Tools/serial-unreal.py")
    source = args.jolt.resolve()
    if not (source / "Build/CMakeLists.txt").is_file():
        parser.error("Missing Jolt Build/CMakeLists.txt")
    call("git", "-C", source, "rev-parse", "HEAD")
    call("git", "-C", source, "status", "--short", "--", "Jolt", "Build")
    call("xcrun", "clang++", "--version")
    build = LAB / "Build"
    build.mkdir(parents=True, exist_ok=True)
    call("cmake", "-S", source / "Build", "-B", build,
         "-DCMAKE_BUILD_TYPE=Distribution", "-DCMAKE_OSX_ARCHITECTURES=arm64",
         "-DINTERPROCEDURAL_OPTIMIZATION=OFF", "-DTARGET_VIEWER=OFF",
         "-DTARGET_HELLO_WORLD=OFF", "-DTARGET_SAMPLES=OFF",
         "-DTARGET_PERFORMANCE_TEST=OFF", "-DTARGET_UNIT_TESTS=OFF",
         "-DJPH_USE_MTL=OFF", "-DJPH_USE_VK=OFF", "-DENABLE_INSTALL=OFF",
         "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")
    call("cmake", "--build", build, "--target", "Jolt", "--parallel", "4")
    rows = json.loads((build / "compile_commands.json").read_text())
    defines = [x for x in shlex.split(rows[0]["command"]) if x.startswith("-D")]
    target = LAB / "CompareCasts"
    call("xcrun", "clang++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror",
         "-IOrraMetal/Engine/Compat", "-IAliceSlop/Source/AliceSlop", "-IOrraMetal",
         "-IOrraMetal/Engine/Core", "-IOrraMetal/Game",
         "-fno-rtti", "-ffp-contract=on", "-I" + str(source), *defines,
         Path(__file__).with_suffix(".cpp"), build / "libJolt.a", "-pthread", "-o", target)
    call(target)


if __name__ == "__main__":
    main()

