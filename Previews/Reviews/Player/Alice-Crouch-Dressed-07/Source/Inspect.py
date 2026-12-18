"""Independent checks on the packaged samples. Run with Python 3.10 or later."""
from collections import Counter
from hashlib import sha256
import json
from math import isclose, isfinite
from pathlib import Path
import sys

base = Path(__file__).resolve().parent
def fail_when(condition, message):
    if condition:
        raise ValueError(message)

def digest(p):
    h = sha256()
    with p.open("rb") as stream:
        for block in iter(lambda: stream.read(1024*1024), b""):
            h.update(block)
    return h.hexdigest()

def inspect():
    if len(sys.argv) > 2:
        raise SystemExit("Usage: python3 Inspect.py [directory-with-both-films]")
    evidence = base / "Checks"
    data = json.loads((evidence / "Every433" / "All.json").read_bytes())
    fail_when(len(data["records"]) != 840, "Wrong number of displayed poses")
    fail_when(any(data[k] for k in ("repeatedDifferences", "contacts", "unverifiedBrackets")), "Unresolved contact")
    if len(sys.argv) == 2:
        home = Path(sys.argv[1])
        for tag, root in (("profile",home), ("reverse",home/"SwordSide")):
            r = data["registered"][tag]
            fail_when(digest(root/"Pace.mp4") != r["movie"], "Different film")
            fail_when(digest(root/"Evidence"/"Pace.ortp") != r["input"], "Different tape")
    order = set("skin glove nail mount pommel grip guard blade".split())
    covered = Counter()
    observations = []
    for frame,row in enumerate(data["records"]):
        fail_when(row["frame"] != frame or row["contacts"] or row["positive"] or row["bracket"], f"Bad record at {frame}")
        notes = []
        for part, detail in row["items"].items():
            fail_when(part not in order or detail is None, f"Unknown part on {frame}")
            fail_when(detail["frame"] != frame or part != detail["part"], "Mismatched part")
            p,q = detail["witness"]
            fail_when(len(p)!=3 or len(q)!=3 or not all(map(isfinite, p+q)), f"Invalid sample at {frame}")
            fail_when(detail["hits"] or detail["probeUnder"] < 1, f"Unconfirmed bracket at {frame}")
            fail_when(any(abs(p[k]-q[k])>2e-7 for k in [0,2]), f"Different footprint at {frame}")
            margin = p[1] - q[1]
            fail_when(margin<=0 or not isclose(margin,-detail["outCm"],abs_tol=2e-7), f"Unclear pose at {frame}")
            notes.append((margin,frame,part))
            covered[part]+=1
        fail_when(len(notes) != row["measurements"], "Coverage mismatch")
        if not notes:
            fail_when(row["closest"] is not None, "Unexpected closest part")
            continue
        fail_when(not isclose(min(notes)[0],-row["closest"]["outCm"],abs_tol=2e-7), "Wrong frame minimum")
        observations.extend(notes)
    fail_when(set(covered)!=order or len(observations)!=3140, "Missing piece of fitted equipment")
    gap,frame,part = min(observations)
    total = data["all"]
    fail_when(840-len({m[1] for m in observations}) != total["disjoint"], "Unmatched disjoint frames")
    fail_when(frame != total["limiting"]["frame"] or part != total["limiting"]["part"], "Wrong limiting part")
    print(f"{len(observations)} signed lateral samples. Smallest margin {gap:.6f} cm at picture {frame}, {part}.")
    pose = json.loads((evidence/"Audit433-native.json").read_bytes())
    for tag in ("04", "07"):
        q = pose[tag]["steady"]
        for side in ("shield", "sword"):
            arm = q[side+"0"]
            turns = arm["displayTurns"]
            cycles = [b-a for a,b in zip(turns,turns[2:])]
            fail_when(any(f not in range(325,459) for f in turns) or min(cycles) < 1, "Invalid time")
            print(f"{tag} {side} arm   {arm['displaySpan']:.2f} degrees   {len(turns)} reversals   {min(cycles)} to {max(cycles)} frames per full swing")
        print(f"{tag} blade   {q['blade0']['displaySpan']:.2f} degrees")
    print("The contact check uses final 60 Hz samples. It cannot test collisions between pictures.")

if __name__=="__main__":
    inspect()
