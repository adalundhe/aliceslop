"""Exercise a sealed Z or newer MP4 or MOV in a disposable directory.

Usage: python3 -B OrraMetal/tests/MovieProofTest.py Previews/Saint-Orra-Dash-Z.mp4 330
"""
from argparse import ArgumentParser
from contextlib import contextmanager
from hashlib import sha256
import json
from pathlib import Path
import re
from tempfile import TemporaryDirectory
from unittest.mock import patch

import Movie


@contextmanager
def rejected(reason):
    try:
        yield
    except ValueError as error:
        if reason not in str(error):
            raise AssertionError(f"expected {reason!r}, got {error!r}") from error
    else:
        raise AssertionError(f"expected rejection for {reason!r}")


def copy_fixture(source, root):
    movie = root / ("sample" + source.suffix.lower())
    digest = sha256()
    with source.open("rb") as original, movie.open("xb") as copy:
        for chunk in iter(lambda: original.read(1 << 20), b""):
            digest.update(chunk)
            copy.write(chunk)

    def copy_record(folder, filename, limit):
        original = Movie.ROOT / folder / filename
        if original.resolve() != original or not original.is_file():
            raise ValueError(f"missing or redirected {folder} record")
        with original.open("rb") as stream:
            data = stream.read(limit + 1)
        if len(data) > limit:
            raise ValueError(f"oversized {folder} record")
        path = root / folder / filename
        path.parent.mkdir()
        path.write_bytes(data)
        return path

    seal = copy_record("Movies", digest.hexdigest() + ".txt", 256)
    note = seal.read_text(encoding="utf-8")
    match = re.fullmatch(r"Saint Orra build ([0-9a-f]{64}) shot ([0-9a-f]{64}) take ([0-9a-f]{64})", note)
    if not match:
        raise ValueError("expected a sealed Saint Orra movie with a take identifier")
    build, shot, take = match.groups()
    records = [copy_record("Builds", build + ".json", 1 << 20),
               copy_record("Shots", shot + ".json", 65536),
               copy_record("Takes", take + ".json", 4096)]
    return movie, seal, note, records


def check_records(root, note, records, pictures):
    build, shot, take = records
    original = json.loads(take.read_bytes())
    video = {field: original[field] for field in ("width", "height")}

    # Reuse the verifier's MOV metadata interface for the record-only cases.
    # The full media checks below exercise the input's actual container.
    def check(description):
        metadata = {"tags": {"com.apple.quicktime.description": description}}
        Movie.verify_proof(root / "metadata.mov", metadata, video, pictures)

    def store(folder, value):
        data = json.dumps(value, sort_keys=True).encode()
        digest = sha256(data).hexdigest()
        (root / folder / (digest + ".json")).write_bytes(data)
        return digest

    check(note)
    for path in records:
        data = path.read_bytes()
        path.write_bytes(data + b" ")  # Valid JSON with the wrong digest.
        with rejected(f"invalid {path.parent.name} record size or SHA-256"):
            check(note)
        path.write_bytes(data)

    # Recompute hashes so the semantic checks must reject the broken links.
    launch = note.rsplit(" take ", 1)[0]
    wrong = sha256(b"other launch").hexdigest()
    for edit in ({"launch": launch.replace(shot.stem, wrong)}, {"start_tick": -1},
                 {"width": video["width"] + 1}, {"pictures": pictures + 1}, {"stamps": "bad"}):
        changed = store("Takes", dict(original, **edit))
        with rejected("inconsistent recording receipt"):
            check(f"{launch} take {changed}")
    changed = store("Takes", dict(original, input_ticks=2 * pictures + 1))
    with rejected("input tape length does not match take"):
        check(f"{launch} take {changed}")
    other_shot = store("Shots", dict(json.loads(shot.read_bytes()), build=wrong))
    other_launch = f"Saint Orra build {build.stem} shot {other_shot}"
    changed = store("Takes", dict(original, launch=other_launch))
    with rejected("shot does not identify the embedded build"):
        check(f"{other_launch} take {changed}")
    check(note)


def exercise(source, pictures):
    with TemporaryDirectory() as scratch:
        root = Path(scratch).resolve()
        movie, seal, note, records = copy_fixture(source, root)
        with patch.object(Movie, "ROOT", root):
            Movie.verify(movie, pictures, proof=True)
            check_records(root, note, records, pictures)
            wrong_take = sha256(b"other take").hexdigest()
            seal.write_bytes(note.replace(records[-1].stem, wrong_take).encode())
            with rejected("wrong export record for take"):
                Movie.verify(movie, pictures, proof=True)
            seal.write_bytes(note.encode())
            # Empty ISO BMFF free space preserves the streams, timing and
            # metadata. The verifier must reach the final byte check.
            with movie.open("ab") as stream:
                stream.write(b"\x00\x00\x00\x08free")
            with rejected("no export record matches these bytes"):
                Movie.verify(movie, pictures, proof=True)
    print(f"Movie proof regression checks passed for {source.name}")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    parser.add_argument("pictures", type=int)
    args = parser.parse_args()
    if args.pictures <= 0 or args.path.suffix.lower() not in (".mov", ".mp4") or not args.path.is_file():
        parser.error("expected an existing MP4 or MOV and a positive picture count")
    exercise(args.path, args.pictures)
