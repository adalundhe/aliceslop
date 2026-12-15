"""Exercise changed order and missed, crossed and duplicate station IDs."""
import copy
import json
import sys
from pathlib import Path
from dry_profile import profile, storage
from displacement import controls


def run(source, output, measures):
    original = json.loads(source.read_text())
    changed = copy.deepcopy(original)
    rows = changed["resources"]
    rows.reverse()
    for record in rows:
        record["values"]["widthCm"] = 0.0
    output.write_text(json.dumps(changed))
    if profile(output, measures) != original:
        raise ValueError("Catalog order changed the dry binding")
    for error in ("missing", "crossed", "repeated", "unknown"):
        sample = copy.deepcopy(changed)
        rows = sample["resources"]
        if error == "missing":
            rows.pop()
        elif error == "crossed":
            rows[0]["id"], rows[1]["id"] = rows[1]["id"], rows[0]["id"]
        elif error == "repeated":
            rows[1]["uuid"] = rows[0]["uuid"]
        elif error == "unknown":
            rows[0]["uuid"] = "71991f38-f31e-5307-a8f1-77e082a6a5a7"
        output.write_text(json.dumps(sample))
        try:
            profile(output, measures)
        except ValueError:
            continue
        raise RuntimeError(f"Failed to reject {error} tissue")
    changed["resources"] = list(reversed(original["resources"]))
    output.write_text(json.dumps(changed))
    print("Dry measurements stable under reorder. Rejected four broken bindings.")


if __name__ == "__main__":
    run(*map(Path, sys.argv[1:4]))
    # All five failures would make a storage calculation unphysical.
    for args in ((2., 1., 1.45, 2.), (1., 1., 0., 2.), (-1., 1., 1., 1.),
                 (1., float('nan'), 1., 1.), (1., 2., 1., 0.)):
        try:
            storage(*args)
        except ValueError:
            continue
        raise ValueError(f"Admitted impossible solid or pore volume {args}")
    # A linear expansion with scale 1 -> 2 has volume (1 + t)^3 / 6.
    p = ((0,0,0),(1,0,0),(0,1,0),(0,0,1))
    q = [tuple(2*x for x in row) for row in p]
    tri = ((1,2,3),(0,2,1),(0,1,3),(0,3,2))
    c = controls(p,q,tri)
    if any(abs(6*x - 2**i) > 1.e-10 for i,x in enumerate(c)):
        raise ValueError("Cubic determinant error")
    print("Rejected five impossible stocks. Cubic control volumes agree.")
