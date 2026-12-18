"""Check one exact source handoff without writing to the supplied checkout."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

BASE = Path(__file__).resolve().parent

def expect(path, want):
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise ValueError(f"Unexpected object at {path}")
    actual = sha256(path.read_bytes()).hexdigest() if path.is_file() else "-"
    if actual != want:
        raise ValueError(f"Unexpected file at {path} (expected {want}, found {actual})")

def check(group, source, post, art_root=None):
    folder = BASE / group
    manifest = json.loads((folder / "Paths.json").read_text())
    root = source.resolve(strict=True)
    if art_root is not None and (post or group != "Metered"):
        raise ValueError("Only the original integration base has a separate Maya source root")
    original = art_root.resolve(strict=True) if art_root else root
    def locate(name):
        return (original if name.startswith("Art/Maya/") else root) / name
    changes = folder / "Movement.patch"
    with TemporaryDirectory(prefix="Nell-verify-") as sandbox:
        scratch = Path(sandbox)
        for name, pair in manifest.items():
            rel = Path(name)
            if rel.is_absolute() or ".." in rel.parts or not rel.parts or len(pair) != 2:
                raise ValueError(f"Invalid path entry {name!r}")
            old = locate(name)
            if old.resolve() != old:
                raise ValueError(f"Linked path {old}")
            expect(old, pair[post])
            if pair[post] != "-":
                current = scratch / rel
                current.parent.mkdir(parents=True, exist_ok=True)
                current.write_bytes(old.read_bytes())
        def apply(reverse):
            args = ["git","apply","--whitespace=nowarn","-p2"] + (["--reverse"] if reverse else [])
            subprocess.run(args + ["--check", str(changes)], cwd=scratch, check=True)
            subprocess.run(args + [str(changes)], cwd=scratch, check=True)
            which = 0 if reverse else 1
            for name, pair in manifest.items():
                expect(scratch / name, pair[which])
            expected = {k for k,p in manifest.items() if p[which] != "-"}
            found = {str(p.relative_to(scratch)) for p in scratch.rglob("*") if p.is_file()}
            if expected != found:
                raise ValueError(f"Unexpected path changes {expected ^ found}")
        apply(post)
        apply(not post)
        for name, pair in manifest.items():
            expect(locate(name), pair[post])
    print(f"{group} checked {len(manifest)} paths and reversed cleanly in a temporary directory.")

if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("group", choices=["04-to-07","06-to-07","Joined418-to-433","Metered"])
    parser.add_argument("root", type=Path, help="Checkout with the selected complete set of originals or revised files")
    parser.add_argument("--after", action="store_true", help="Check revised files and test reversal first")
    parser.add_argument("--art-root", type=Path, help="Original project root containing the three authored Maya sources")
    args = parser.parse_args()
    try:
        check(args.group, args.root, args.after, args.art_root)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print(exc, file=sys.stderr)
        sys.exit(1)
