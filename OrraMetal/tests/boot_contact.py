"""Reproduce the flat-ground Stride contact check without loading a renderer."""

from pathlib import Path
import struct
import subprocess
import sys
import os
import zlib


ROOT = Path(__file__).resolve().parents[2]


def lower_boot_points(path):
    # Read the same ORR2 rows as Nell.cpp. Skip face and groom data, and
    # stream other pieces rather than building a second copy of Nell.
    with path.open("rb") as archive:
        compressed = archive.read(4) == b"ORZ1"
        archive.seek(8 if compressed else 0)
        inflator = zlib.decompressobj()
        data = bytearray()

        def take(size):
            while len(data) < size:
                chunk = archive.read(16384)
                if not chunk:
                    raise ValueError("Incomplete cast archive")
                data.extend(inflator.decompress(chunk) if compressed else chunk)
            head = data[:size]
            del data[:size]
            return head

        def skip(size):
            while size:
                n = min(size, 65536)
                take(n)
                size -= n

        tag, count = struct.unpack("<4sI", take(8))
        if tag != b"ORR2" or not 0 < count < 4096:
            raise ValueError("Expected ORR2 cast data")
        parts = [b"legL", b"legR"]
        points = {}
        for _ in range(count):
            actor, part, n, flags = struct.unpack("<32s16sII", take(56))
            part = part.rstrip(b"\0")
            if not 0 < n < 16000000 or n % 3 or flags > 3:
                raise ValueError("Invalid cast part")
            if actor.rstrip(b"\0") == b"nell" and part in parts:
                rows = struct.iter_unpack("<fff28x", take(n * 40))
                points[parts.index(part)] = sorted({p for p in rows if p[2] < 3})
                if len(points) == 2:
                    return points
            else:
                skip(n * 40)
            if flags & 1:
                skip(2 * (n // 3))
            if flags & 2:
                skip(8 * n)
        raise ValueError("Both Nell leg parts are required")


def main():
    if sys.argv[1:] not in ([], ["--built"]):
        raise SystemExit("Usage: boot_contact.py [--built]")
    if not os.environ.get("ORRA_JOB_FD"):
        os.chdir(ROOT)
        os.execv(sys.executable, [sys.executable, "-B", "Tools/serial-unreal.py",
                                  sys.executable, "-B", "OrraMetal/tests/boot_contact.py", *sys.argv[1:]])
    binary = "Saved/OrraMetal/BootContact"
    if not sys.argv[1:]:
        subprocess.run(["/bin/bash", "OrraMetal/build.sh", binary], cwd=ROOT, check=True)
    points = lower_boot_points(ROOT / "AliceSlop/Content/Orra/cast.orra")
    rows = "".join(f"{side} {x} {y} {z}\n" for side in (0, 1) for x, y, z in points[side])
    return subprocess.run([binary], input=rows, text=True, cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
