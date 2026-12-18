"""Inspect the actual render telemetry, in addition to headless simulation checks."""
import math
import re
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
compare_rig = "--compare-rig" in sys.argv
path = Path(sys.argv[1]) if len(sys.argv) > 1 and not compare_rig else root / "AliceSlop/Saved/NellYardCourse.log"
# The former twelve-shot timing below can only inspect an explicitly supplied
# historical log. Never use it to judge a current run or select an old capture.
if path.name == "NellYardCourse.log" or "YARD_MOTION live-course-v2" in path.read_text(errors="replace"):
    import runpy
    current = runpy.run_path(str(Path(__file__).with_name('check-nell-transitions.py')))
    with path.open() as stream:
        rows = current['read'](stream, None, True)
    failures = current['report'](rows, 8)
    if compare_rig:
        def tracks(logfile):
            result = {}
            with logfile.open() as log:
                for line in log:
                    if "YARD_JOINT " in line:
                        f, _, limb, *v = map(float, line.split("YARD_JOINT ")[1].split())
                        result[int(f), int(limb)] = v[5:8]
            return result
        course = tracks(path)
        for name, chapter in [("NellYardJoints.log", 3), ("NellYardRun.log", 1)]:
            study = tracks(path.with_name(name))
            if len(study) != 480 * 4:
                raise ValueError(f"{name} requires 480 full samples")
            peak = max(math.dist(study[f, k], course[chapter*480+f, k])
                       for k in range(4) for f in range(480))
            print(f"{name} peak separation {peak:.3f} cm")
            failures |= peak >= 1.
    sys.exit(failures)

joints, soles, states, trunk = {}, {}, {}, {}
hips, braces, hangs = {}, {}, {}
views, clearances = {}, {}
for line in path.read_text(errors="replace").splitlines():
    assert "NaNs found on Bounds" not in line and "Ensure condition failed:" not in line, line
    if "YARD_VIEW " in line:
        frame,*v = map(float, line.split("YARD_VIEW ")[1].split())
        views[int(frame)] = v
    elif "YARD_OVER " in line:
        frame,part,phase,dist = line.split("YARD_OVER ")[1].split()
        clearances[int(frame),part] = float(dist)
    elif "YARD_JOINT " in line:
        frame, mode, limb, *values = map(float, line.split("YARD_JOINT ")[1].split())
        assert len(values) == 11 and all(map(math.isfinite, values)), line
        key = int(frame), int(limb)
        assert key not in joints, key
        joints[key] = int(mode), values
    elif "YARD_HIPS " in line:
        frame, span, adjustment = map(float, line.split("YARD_HIPS ")[1].split())
        assert frame not in hips and math.isfinite(adjustment), line
        assert abs(span - 17.6) < .001, f"Hip sockets moved relative to each other at {frame}"
        hips[int(frame)] = span, adjustment
    elif "YARD_BRACE " in line:
        frame, limb, seconds, height, gap = map(float, line.split("YARD_BRACE ")[1].split())
        braces[int(frame), int(limb)] = height, gap
    elif "YARD_HANG " in line:
        frame, speed, lag, yaw, side = map(float, line.split("YARD_HANG ")[1].split())
        hangs[int(frame)] = speed, lag, yaw, side
    elif "YARD_TRUNK " in line:
        frame, *values = map(float, line.split("YARD_TRUNK ")[1].split())
        assert len(values) == 16 and all(map(math.isfinite, values)), line
        assert frame not in trunk
        trunk[int(frame)] = values
    elif "YARD_SOLE " in line:
        frame, *values = map(float, line.split("YARD_SOLE ")[1].split())
        assert len(values) == 5 and all(map(math.isfinite, values)), line
        soles[int(frame)] = values
    elif "YARD " in line:
        fields = line.split("YARD ")[1].split()
        if fields[0].isdigit():
            states[int(fields[0])] = line

# The twelve takes have 240 frames each. Change these marks alongside OrraYardFilm.
count = 12 * 240
assert set(joints) == {(f, l) for f in range(count) for l in range(4)}, "Incomplete capture"
assert set(trunk) == set(hips) == set(range(count))
print(f"Hip socket spacing held at 17.6 cm for {len(hips)} frames")
assert set(range(0, count, 6)) <= states.keys()
assert set(range(9)) == {mode for mode, _ in joints.values()}, "Missing traversal phase"
for frame, pattern in ((234, "Z=222.00"), (714, "X=478.00"), (1260, "Z=300.00"),
                       (1332, "Z=300.00"), (1434, "Z=300.00")):
    assert pattern in states[frame] and "mode 0 " in states[frame], states[frame]
for act in (1, 2, 3):
    assert any(f"action 0/{act}/" in states[f] for f in range(1680, 1920, 6))
assert re.search(r"contact [1-9]\d*/[1-9]\d*/[1-9]\d*", states[1194])
for (frame, limb), (mode, v) in joints.items():
    if mode:
        assert v[0] <= 133.1 and v[1] <= (52.1 if limb < 2 else 46.1), (frame, limb, v)

def analyse(start, stop, limbs):
    rows = [(frame, joints[frame, limb][1]) for frame in range(start, stop) for limb in limbs]
    peaks = [max((v[i], f) for f, v in rows) for i in (2, 3, 4)]
    print(f"{start / 30:.2f}–{stop / 30:.2f} s   peak degrees/frame (frame)  " +
          "  ".join(f"{val:.2f} ({f})" for val, f in peaks))
    return peaks

print("Timber vault and high wall")
for start in (0, 2400):
    def limb(i, n):
        return joints[start+i, n][1]
    assert "Z=222.00" in states[start+234] and "mode 0 " in states[start+234]
    # One free palm holds the rail while both feet fold away to the other side.
    assert all(abs(limb(i,0)[5]-555)<1 and abs(limb(i,0)[7]-100.4)<1 for i in range(40,52))
    push = [limb(i,3) for i in range(35,55)]
    assert all(limb(46,n)[0] > 95 and limb(46,n)[6]>60 for n in (2,3))
    for part in ("legL","legR","skirt"):
        closest=min(d for (f,p),d in clearances.items() if p==part and start<=f<start+90)
        assert 0<=closest<999, (part,closest)
    low=min(range(75,93),key=lambda i:limb(i,2)[8])
    assert limb(low,2)[8] < -30 and trunk[start+low][9] < -38, "Lost wall jump preload"
    assert hangs[start+124][2] > 25 and hangs[start+124][1] < -1, "Lost gaze or hip lag"
    # The first boot braces while the other is free. The later contact
    # allows for a small residual when the wall is outside the leg's reach.
    assert abs(braces[start+157,3][1]) < 1 and braces[start+157,2][1] > 10
    for i in range(165,171):
        for n,z in ((3,64.6),(2,77.3)):
            height, gap = braces[start+i,n]
            assert abs(height-z)<2 and abs(gap)<2, (start+i, n, height, gap)
    assert limb(197,2)[7] > 229 and limb(197,3)[7] < 222, "High wall lost the leading leg"
    assert trunk[start+216][9] < -40 and trunk[start+237][9] > -15, "Check recovery on the deck"
    t = trunk[start+50]
    assert t[1]-t[10] > 22 and t[0]-t[9] > 34 and t[11] < -45, "Vault lost twist, fold or tilt"
    print(f"Take {start//240+1}  push-off knee peak change {max(v[3] for v in push):.2f}°, "
          f"pelvis to sternum yaw {t[1]-t[10]:.1f}°")
    analyse(start+35,start+76,[2,3])

fast, slow = (next(f for f in range(start+55,start+90) if joints[f,2][0]==0)
              for start in (2400,2640))
assert joints[2676,2][0]==5 and slow-2640>fast-2400, "Walking approach missed the rail"
assert joints[fast,2][1][10]>300 and 60<joints[slow,2][1][10]<100, "Lost approach speed response"
print(f"Rail exit speed, sprint {joints[fast,2][1][10]} vs walk {joints[slow,2][1][10]} cm/s")
walk=[trunk[i] for i in range(2188,2208)]
run=[trunk[i] for i in range(2230,2296)]
def span(rows, i):
    return max(r[i] for r in rows) - min(r[i] for r in rows)

assert span(walk,1) > 2*span(walk,10) and span(walk,2)>4, "Walk lost pelvic rotation or tilt"
assert max(v[9] for v in run)<-18 and max(v[3] for v in run)<-14, "Missing sustained lean"
assert min(trunk[i][9] for i in range(2214,2225)) < min(v[9] for v in run)-5, "Check acceleration"
for name, a, b, minimum in (("hip to chest yaw",1,10,8), ("side bend",2,11,5),
                           ("shoulder reach",12,14,1.5), ("shoulder height",13,15,.35)):
    diff = [v[a]-v[b] for v in run]
    print(f"{name} range {min(diff):.2f} to {max(diff):.2f}")
    assert min(diff)<0<max(diff) and max(diff)-min(diff)>minimum, name

print("Legs, in order from thigh to knee to ankle")
for first in (1250, 1322):
    peaks = analyse(first, first + 15, [2, 3])
    # Detect a return to the sudden pose swap at a far edge.
    assert max(val for val, _ in peaks) < 29, "Check landing anticipation and support handover"
analyse(865, 903, [2, 3])
print("Arms, in order from shoulder to elbow to wrist")
analyse(152, 199, [0, 1])
analyse(252, 312, [0, 1])
print("Standing jumps on gallery and yard floor")
for start in (1366,2348):
    low = min(range(start, start+20), key=lambda f: joints[f, 2][1][8])
    lumbar = min(range(start, start+20), key=lambda f: trunk[f][3])
    launch = min(f for f in range(start,start+30) if f not in soles)
    touch = min(f for f in soles if f > launch)
    print(f"Lowest pelvis at {low/30:.3f} s, airborne at {launch/30:.3f} s, "
          f"support at {touch/30:.3f} s")
    assert 12 <= low-start <= 15 and low < lumbar <= low+3
    assert 22 <= launch-start <= 24 and 14 <= touch-launch <= 17
    assert all(abs(soles[f][0]) < .25 for f in range(start,launch))
    assert joints[low,2][1][8] < -30 and trunk[low][9] < -39
    assert max(abs(joints[f,2][1][5]-joints[f,3][1][5]) for f in range(launch,touch)) < 6
    for n in (2,3):
        flex = joints[low,n][1][0]
        assert flex > 100 and flex - joints[launch-1,n][1][0] > 65, "Insufficient leg drive"
assert min(v[0] for v in soles.values()) >= -.25, "Inspect lowest ground sample"
print(f"{len(joints)} joint samples, {len(soles)} ground samples")

def compare_study(name, start):
    distances = {}
    for line in path.with_name(name).read_text(errors="replace").splitlines():
        if "YARD_JOINT " not in line:
            continue
        frame, mode, limb_id, *v = map(float, line.split("YARD_JOINT ")[1].split())
        expected_mode, ref = joints[frame+start, limb_id]
        assert mode == expected_mode, (frame, mode, expected_mode)
        distances[frame, limb_id] = math.dist(v[5:8], ref[5:8])
    assert len(distances) == 960, "Re-record the eight second joint view"
    worst = max(distances, key=distances.get)
    print(f"{name} vs clean view, peak displacement {distances[worst]:.3f} cm at {worst}")
    assert all(d < 1.0 for d in distances.values()), "Check camera takes for pose drift"

if compare_rig:
    compare_study("NellYardJoints.log", 2400)
    compare_study("NellYardRun.log", 2160)


assert len(views)==count
for axis in range(3):
    drift=[views[f][axis+3]-views[f][axis] for f in range(2230,2296)]
    print(f"Camera offset span {axis}: {max(drift)-min(drift):.4f} cm")
    assert max(drift)-min(drift)<.05

if compare_rig:
    plans=[]
    for line in path.with_name("NellYardContext.log").read_text(errors="replace").splitlines():
        if "YARD_PLAN " in line:
            f,move,support,*rest=line.split("YARD_PLAN ")[1].split()
            plans.append((int(move),int(support)))
        if "YARD_OVER " in line:
            assert float(line.split()[-1]) >= 0, line
    assert plans==[(3,1),(3,0),(4,0),(2,1)], plans
