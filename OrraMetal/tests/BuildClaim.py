# After a successful Metal build, run from the project root with
# python3 Tools/serial-unreal.py python3 -B OrraMetal/tests/BuildClaim.py
# Only the disposable copy is launched. No assets are needed.
from hashlib import sha256
import json
import os
from pathlib import Path
from shutil import copy2
from subprocess import run
from tempfile import TemporaryDirectory


out = Path("Saved/OrraMetal")
engine = out / "SaintOrra"
library = out / "Glass.metallib"
project = Path(__file__).resolve().parents[2]


def check(root, label, table, *, wrong_name=False, control=False):
    manifest = {"version": 2, "compile_sha256": sha256(b"fixture").hexdigest(),
                "sha256": table, "units": {}, "metal": []}
    data = (json.dumps(manifest, sort_keys=True, indent=2) + "\n").encode()
    claim = sha256(data + b"\n" if wrong_name else data).hexdigest()
    with (root / out / "Builds" / (claim + ".json")).open("xb") as stream:
        stream.write(data)
    capture = root / "capture"
    result = run([root / engine, "--capture", capture, "--frames", "1", "--width", "640"],
                 cwd=root, env=dict(os.environ, ORRA_BUILD_ID=claim), timeout=10,
                 capture_output=True, text=True)
    # A matching claim reaches the first deliberately absent asset.
    marker = "Missing or oversized shot asset" if control else "Build receipt"
    if result.returncode != 1 or marker not in result.stderr or capture.exists():
        raise AssertionError(f"{label}: exit {result.returncode}, stderr {result.stderr!r}")


with TemporaryDirectory() as scratch:
    root = Path(scratch).resolve()
    (root / out / "Builds").mkdir(parents=True)
    products = {}
    for product in (engine, library):
        original = project / product
        products[str(product)] = sha256(original.read_bytes()).hexdigest()
        copy2(original, root / product)
        if sha256((root / product).read_bytes()).hexdigest() != products[str(product)]:
            raise AssertionError(f"changed during copy: {product}")
    check(root, "matching products", products, control=True)
    for product in products:
        check(root, product, {**products, product: sha256(b"different product").hexdigest()})
    check(root, "wrong manifest filename", products, wrong_name=True)
    check(root, "malformed digest", {**products, "OrraMetal/Runtime.mm": "not-a-digest"})
    check(root, "malformed digest table", list(products.values()))

print("Build receipt control reached asset loading and five false claims were rejected")
