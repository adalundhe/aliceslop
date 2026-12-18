"""Recompute the arm ranges and frequency from the two native actor records using only Python."""
from pathlib import Path
from hashlib import sha256
from struct import iter_unpack
from math import atan2, degrees, hypot, isfinite, isclose, dist
import csv
import json
import sys

ROOT = Path(__file__).resolve().parent / "Checks"
WIDTH = 171
TIMES = 1680

def require(ok, why):
    if not ok:
        raise ValueError(why)

def measured(name, code, counts):
    raw = name.read_bytes()
    require(sha256(raw).hexdigest() == counts[name.suffix[1:]], f"{name.name} signature")
    data = list(iter_unpack(code, raw))
    require(len(data) == TIMES and all(all(map(isfinite,row)) for row in data), f"{name.name} shape")
    return data

def forward(x, y):
    return degrees(atan2(x, -y))

def extremes(data):
    # Accept a change of direction after two degrees of motion away from the last extremum.
    s = 0
    i = 0
    hits = []
    for k in range(1,len(data)):
        delta = data[k] - data[i]
        if s == 0:
            if abs(delta) >= 2:
                s = 1 if delta > 0 else -1
                i = k
        elif delta*s >= 0:
            i = k
        elif delta*s < -2:
            hits.append(i)
            s = -s
            i = k
    return hits

def position(matrix, p):
    return tuple(sum(matrix[4*j+k]*e for j,e in enumerate([*p,1.0])) for k in range(3))

def turn(a,b):
    # Relative rotation from two consecutive column-major rigid transforms.
    c = [[sum(a[4*k+i]*b[4*k+j] for k in range(3)) for j in range(3)] for i in range(3)]
    y = hypot(c[2][1]-c[1][2],c[0][2]-c[2][0],c[1][0]-c[0][1])
    return degrees(atan2(y, sum(c[k][k] for k in range(3))-1.0))

def read(tag):
    root = ROOT / "Signals" / tag
    idx = json.loads((root/"Index.json").read_text())
    stem = root / "crouch-pace"
    keys = idx["matchedLoadedActorStreams"]
    rows = measured(stem.with_suffix(".body"), "<171f", keys)
    equipment = measured(stem.with_suffix(".carried"), "<16f", idx["bindings"])
    poses = measured(stem.with_suffix(".palette"), "<288f", keys)
    path = stem.with_suffix(".events")
    require(sha256(path.read_bytes()).hexdigest() == keys["events"], "Event stream")
    require(path.read_text().splitlines()[0] == "# 1680 171 11", "Body layout")
    out = []
    for t,r in enumerate(rows):
        require(r[3] == 0, "Only the recorded forward-facing case is registered here")
        def arm(j):
            i = 24+3*j
            return forward(r[i+3]-r[i],r[i+5]-r[i+2])
        a,b = [position(equipment[t],p) for p in idx["localBladeCm"]]
        for target,point in zip([a,b],idx["localBladeCm"]):
            require(dist(target,position(poses[t][128:144],point))<0.0001,"Weapon disagrees with grip")
        out.append((arm(8),arm(16),forward(b[0]-a[0],b[2]-a[2])-90))
    return rows,poses,out

def check():
    note = json.loads((ROOT/"Audit433-native.json").read_text())
    totals = json.loads((ROOT/"Rotation433-native.json").read_text())
    readings = [read(label) for label in ("04","07")]
    old,new = readings
    for index,(x,y) in enumerate(zip(old[0], new[0])):
        require(x[:48] == y[:48] and x[60:72] == y[60:72] and x[84:] == y[84:], f"Lower body, trunk or support changed at {index}")
        p,q=old[1][index],new[1][index]
        require(p[:48] == q[:48] and p[144:] == q[144:], f"Changed non-arm matrix at {index}")
        if 186<=index<498:
            require(x==y and old[1][index]==new[1][index], f"Slow approach changed at {index}")
    for label,(rows,bones,tracks) in zip(("04","07"),readings):
        for col,key in enumerate(("shield0","sword0","blade0")):
            report = note[label]["steady"][key]
            f = [angles[col] for angles in tracks[651:918:2]]
            require(len(f)==134,"Missing frame")
            span = max(f)-min(f)
            at = [325+i for i in extremes(f)]
            require(at==report["displayTurns"] and abs(span-report["displaySpan"])<0.0001, f"Different sweep on {label} {key}")
            periods = [b-a for a,b in zip(at,at[2:])]
            print(label,key[:-1],f"{span:.2f}° at speed, {len(at)} reversals, {periods} frames per measured swing",file=sys.stderr)
        for k,kind in [(3,"shield upper"),(6,"sword upper")]:
            for stage,start,end in (("atSpeed",325,459),("wholeFast",249,546)):
                a = [b[16*k:16*k+16] for b in bones[2*start+1:2*end:2]]
                turns = [turn(u,v) for u,v in zip(a,a[1:])]
                item=totals[label][stage]["screen"][kind]
                require(isclose(sum(turns),item["path"],abs_tol=.001) and isclose(max(turns),item["step"],abs_tol=.0001),f"Rotation mismatch on {label} {stage} {kind}")
    print("All 1,680 pairs agree outside the arms, including every sole sample.",file=sys.stderr)
    if len(sys.argv)>1:
        if sys.argv[1:]!=["--csv"]:
            raise ValueError("Use --csv for a comma-separated file on standard output")
        wr=csv.writer(sys.stdout,lineterminator="\n")
        wr.writerow(["frame","command","time_s","speed_cm_s"]+[tag+"_"+arm+"_deg" for tag in ("earlier","revised") for arm in ("shield","sword","blade")])
        for i in range(840):
            t=2*i+1
            wr.writerow([i,t,f"{i/60:.6f}",f"{old[0][t][4]:.6f}"]+[f"{v:.6f}" for v in (*old[2][t],*new[2][t])])
if __name__=="__main__":
    check()
