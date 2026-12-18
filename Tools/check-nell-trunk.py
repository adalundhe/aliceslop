#!/usr/bin/env python3
"""Review 60 Hz Yard torso and jump timing, one independent shot at a time.

    python3 -B Tools/check-nell-trunk.py --review-stations
    python3 -B Tools/check-nell-trunk.py --self-test AliceSlop/Saved/NellReviewStation5.log
    python3 -B Tools/check-nell-trunk.py --historical AliceSlop/Saved/NellYardCourse.log

TRUNK records facing-space rotations before whole-body action transforms.
AXIS removes root translation and retains facing. The live solve supplies
18 trunk and eight neck points. Historical logs could substitute a recording.
MUSCLE records signed chest drive before damping, brace and relative lengths.
Station 5 compares the simulation with VIEW world positions, both final
REST leg chains and the lower of the two deformed SOLE meshes on support.
Inspection thresholds below are specific to Nell and these station timings.
They are neither anatomical limits nor a measure of rendered image quality.
"""
import argparse
import contextlib
import io
import math
import re
import sys
from pathlib import Path


SAVED = Path(__file__).resolve().parents[1] / "AliceSlop/Saved"
ROUTES = {3: 8, 4: 9, 5: 3, 6: 0, 7: 1, 8: 2, 9: 5}
SHOT = 480
WIDTH = dict(COURSE=8, TRUNK=16, AXIS=79, MUSCLE=6, REST=37, VIEW=7)
ROW = re.compile(r"\bYARD_(MOTION|REVIEW_STATION|COURSE|TRUNK|AXIS|MUSCLE|REST|VIEW|SOLE)\b(.*)")
# Local trigger, name, direction in the level, receiving leg (left = 0).
BOUNDS = ((168, "left step", (0, -1), 0), (222, "right step", (0, 1), 1),
          (276, "backstep", (-1, 0), 1))


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read(lines, historical=False, station=None):
    rows = {key: [] for key in WIDTH}
    sole = {}
    headers = {}
    for line in lines:
        match = ROW.search(line)
        if not match:
            continue
        key, fields = match[1], match[2].split()
        if key == "SOLE":
            # Emitted only on unattached, grounded frames.
            require(len(fields) == 6, "incomplete YARD_SOLE")
            frame, height = int(fields[0]), float(fields[1])
            require(frame not in sole and math.isfinite(height), f"invalid YARD_SOLE at f{frame}")
            sole[frame] = height
            continue
        if key not in rows:
            require(key not in headers, f"duplicate YARD_{key}")
            headers[key] = fields
            continue
        number = len(rows[key])
        require(len(fields) == WIDTH[key]+1 and fields[0] == str(number),
                f"expected complete YARD_{key} at f{number}, got {fields[:1]}")
        data = tuple(map(float, fields[1:]))
        require(all(map(math.isfinite, data)), f"nonfinite {key} at f{number}")
        rows[key].append(data)

    motion = headers.get("MOTION", [])
    require(len(motion) == 3 and motion[1] == "60", "missing 60 Hz YARD_MOTION header")
    count = int(motion[2])
    stations = list(ROUTES)
    if "REVIEW_STATION" in headers:
        number, length = map(int, headers["REVIEW_STATION"])
        require(number in ROUTES and length == SHOT, "unexpected station or duration")
        stations = [number]
    require(station is None or stations == [station], f"expected station {station}")
    require(count == SHOT*len(stations), f"expected {SHOT*len(stations)} frames, header says {count}")
    for key, values in rows.items():
        if key == "MUSCLE" and historical and not values:
            continue
        if key in ("REST", "VIEW") and 5 not in stations and not values:
            continue
        require(len(values) == count, f"YARD_{key} coverage {len(values)}/{count}")
    for i, (route, mode, ground, crouch, dodge, speed, _, _) in enumerate(rows["COURSE"]):
        require(route == ROUTES[stations[i//SHOT]] and ground in (0, 1) and crouch in (0, 1)
                and mode in range(9) and dodge in range(4) and speed >= 0, f"invalid course state at f{i}")
        require(0 <= rows["AXIS"][i][0] <= 1, f"invalid yoke blend at f{i}")
        if rows["MUSCLE"]:
            _, _, _, brace, shortest, longest = rows["MUSCLE"][i]
            require(0 <= brace <= 1 and 0 < shortest <= longest, f"invalid brace or length at f{i}")
    rows["SOLE"] = [sole.get(i) for i in range(count)]
    return stations, rows


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def basis(angles):
    # UE rotator columns in forward, right, up order.
    p, y, r = map(math.radians, angles)
    sp, sy, sr = map(math.sin, (p, y, r))
    cp, cy, cr = map(math.cos, (p, y, r))
    return ((cp*cy, cp*sy, sp), (sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp),
            (-cr*sp*cy-sr*sy, sr*cy-cr*sp*sy, cr*cp))


def relative(parent, child):
    return tuple(tuple(dot(axis, p) for p in parent) for axis in child)


def degrees(a, b):
    cosine = (sum(map(dot, a, b))-1)/2
    return math.degrees(math.acos(min(1., max(-1., cosine))))


def angles(frame):
    forward, right, up = frame
    return tuple(map(math.degrees, (math.atan2(forward[2], math.hypot(*forward[:2])),
                                    math.atan2(forward[1], forward[0]), math.atan2(-right[2], up[2]))))


def difference(a, b):
    return tuple(x-y for x, y in zip(a, b))


def continuous(points, frames, trunk, start, issues):
    # A projected clavicle cannot exceed the full bind lever. RootFor()
    # and NellShoulder() supply the same XZ pivot and radius on both sides.
    reach, f = max((math.dist(t[j:j+2], (4.2, 134.2)), i)
                   for i, t in enumerate(trunk) for j in (12, 14))
    if reach > math.dist((-1., 15.75, 135.6), (4.2, 2.1, 134.2)) + .002:
        issues.append(f"clavicle projection exceeds its bind length at f{start+f}")
    extent, f = max((math.hypot(*p), i) for i, chain in enumerate(points) for p in chain)
    if extent > 200:
        issues.append(f"axis marker {extent:.2f} cm from actor root at f{start+f}")
    links = [(math.dist(a, b), i, j) for i, chain in enumerate(points)
             for j, (a, b) in enumerate(zip(chain, chain[1:]))]
    # Existing captures span about 1-4 cm per marker pair. Include the
    # independently written 17->18 junction, particularly through turnover.
    for length, i, j in (min(links), max(links)):
        if not .35 <= length <= 5.:
            issues.append(f"axis link {j}->{j+1} spans {length:.2f} cm at f{start+i}")
    steps = [list(map(difference, b, a)) for a, b in zip(points, points[1:])]
    jumps = []
    for k, step in enumerate(steps):
        for j, delta in enumerate(step):
            # Nell-Movement.md compares both step size and the residual
            # from adjacent velocities. A fast, smooth roll can have big steps.
            size = math.hypot(*delta)
            if size <= 4:
                continue
            neighbors = [steps[q][j] for q in (k-1, k+1) if 0 <= q < len(steps)]
            residual = math.dist(delta, [sum(v)/len(v) for v in zip(*neighbors)])
            if size > 20 or residual > 4:
                jumps.append((residual, size, k+1, j))
    if jumps:
        residual, size, i, j = max(jumps)
        issues.append(f"axis {j} step {size:.2f} cm, residual {residual:.2f} cm at f{start+i}")
    changes = [list(map(relative, a, b)) for a, b in zip(frames, frames[1:])]
    angle, i, segment = max((degrees(a, b), i, j) for i in range(1, len(frames))
                            for j, (a, b) in enumerate(zip(frames[i-1], frames[i])))
    turn, n = max((max(map(degrees, a, b)), k+2) for k, (a, b) in enumerate(zip(changes, changes[1:])))
    shoulder, f = max((math.dist(a[j:j+2], b[j:j+2]), k+1)
                      for k, (a, b) in enumerate(zip(trunk, trunk[1:])) for j in (12, 14))
    peak, k = max((math.hypot(*v), k+1) for k, row in enumerate(steps) for v in row)
    name = ("hip", "lumbar", "ribs", "chest")[segment]
    print(f"  peak step {name} {angle:.2f}° f{start+i}, axis {peak:.2f} cm f{start+k}, "
          f"links {min(links)[0]:.2f}..{max(links)[0]:.2f} cm, shoulder XZ {shoulder:.2f} cm f{start+f}")
    if angle > 12:
        issues.append(f"{name} changes {angle:.2f}° in one frame at f{start+i}")
    if turn > 6:
        issues.append(f"rotation step changes by {turn:.2f}° at f{start+n}")
    if shoulder > 2:
        issues.append(f"local shoulder XZ jumps {shoulder:.2f} cm at f{start+f}")


def motion(course, axis, frames, points, muscle, start, issues):
    # Exclude quiet Listening and stationary hangs from the activity test.
    live = [a[0] < .5 and bool(c[1] not in (0, 2) or c[4] or c[5] > 55)
            for c, a in zip(course, axis)]
    pairs = [i for i in range(1, len(live)) if live[i] and live[i-1]]
    require(len(pairs) >= 30, "insufficient adjacent live movement samples")
    relative_chest = [angles(relative(f[0], f[3])) for f in frames]
    flat = 0
    for i in range(1, len(live)):
        frozen = live[i] and live[i-1] and degrees(frames[i][3], frames[i-1][3]) < .01
        flat = flat+1 if frozen else 0
        if flat == 30:
            issues.append(f"chest nearly stationary during movement at f{start+i-flat}–{start+i}")

    def profile(values, threshold):
        samples = sorted(values[i] for i in pairs)
        low, high = samples[len(samples)//20], samples[-1-len(samples)//20]
        changing = sum(abs(values[i]-values[i-1]) > threshold for i in pairs)/len(pairs)
        return low, high, changing

    summary = []
    for label, values in zip(("pitch", "yaw", "roll"), zip(*(angles(f[3]) for f in frames))):
        low, high, rate = profile(values, .01)
        summary.append(f"{label} {low:+.2f}..{high:+.2f}° ({rate:.0%})")
        if high-low < .5 or rate < .1:
            issues.append(f"little chest {label} in the facing frame")
    print(f"  facing frame, 5–95% of {len(pairs)} active pairs (>0.01° per step)  " + ", ".join(summary))
    summary = []
    for label, values, minimum in zip(("pitch", "twist", "side"), zip(*relative_chest), (.5, 2., 1.)):
        low, high, rate = profile(values, .025)
        summary.append(f"{label} {low:+.2f}..{high:+.2f}° ({rate:.0%})")
        if high-low < minimum or rate < .15:
            issues.append(f"little sustained relative {label} during travel")
        if label != "pitch":
            # Require changes of support in the uninterrupted walk.
            sides = [math.copysign(1, values[i]) for i in pairs if abs(values[i]) > minimum/2]
            if course[0][0] == 8 and sum(a != b for a, b in zip(sides, sides[1:])) < 3:
                issues.append(f"walking {label} lacks alternating sides")
    print("  chest in pelvis frame, 5–95% (>0.025° per step)  " + ", ".join(summary))

    # A rotating rigid rod can have lively world-space endpoints. Check
    # adjacent joint rotations and a rigid-motion-invariant curve measure.
    rates = []
    for j, name in enumerate(("hip/lumbar", "lumbar/ribs", "ribs/chest")):
        joint = [relative(f[j], f[j+1]) for f in frames]
        rate = sum(degrees(joint[i], joint[i-1]) > .025 for i in pairs)/len(pairs)
        rates.append(f"{name} {rate:.0%}")
        if rate < .1:
            issues.append(f"little articulation at {name}")
    chords = [(math.dist(p[0], p[17]), math.dist(p[5], p[17]), math.dist(p[0], p[5])) for p in points]
    rate = sum(math.dist(chords[i], chords[i-1]) > .0005 for i in pairs)/len(pairs)
    print("  changing relative rotations  " + ", ".join(rates) + f", axis shape {rate:.0%}")
    if rate < .1:
        issues.append("spine markers move as a rigid unit")
    if not muscle:
        print("  historical recording lacks muscle evidence")
        return
    summary = []
    for name, values in zip(("pitch", "yaw", "roll", "brace", "shortest", "longest"), zip(*muscle)):
        low, high, rate = profile(values, .0001)
        summary.append(f"{name} {low:+.3f}..{high:+.3f} ({rate:.0%})")
        if rate < .05:
            issues.append(f"static or sparse muscle {name} during movement")
    print("  muscle angles (°), brace and length ratios, 5–95% (>0.0001 change)  " + ", ".join(summary))
    shortest, lo = min((m[4], i) for i, m in enumerate(muscle))
    longest, hi = max((m[5], i) for i, m in enumerate(muscle))
    print(f"  relative length extrema {shortest:.3f} f{start+lo}, {longest:.3f} f{start+hi}")
    if shortest < .1 or longest > 3:
        issues.append("extreme relative muscle length")
    step, i = max((math.dist(muscle[i][:3], muscle[i-1][:3]), i) for i in range(1, len(muscle)))
    if step > 8:
        issues.append(f"muscle contribution jumps {step:.2f}° at f{start+i}")


def preload(station, course, trunk, points, muscle, start, issues):
    # OrraCourse.h supplies fixed input times for the running and standing
    # jumps. At the wall the trigger is positional, so report a lookback.
    cues = {4: (294,), 6: (None,), 9: (56, 188, 335)}.get(station, ())
    launches = [i for i in range(1, len(course)) if course[i-1][2] and not course[i][2]
                and course[i][1] == 0 and course[i][4] == 0 and course[i][7] > 50]
    if len(launches) != len(cues):
        issues.append(f"expected {len(cues)} rising takeoffs, observed {len(launches)}")
    z = [p[0][2] for p in points]
    pitch = [t[9] for t in trunk]
    for cue, air in zip(cues, launches):
        first = cue if cue is not None else max(0, air-24)
        last = air-1
        if first >= last or not all(c[2] for c in course[first:air]):
            issues.append(f"no continuous grounded preparation before f{start+air}")
            continue
        bottom = min(range(first, air), key=z.__getitem__)
        if cue is None:
            # Wall entry is triggered by position. The 24-frame search can
            # start during vault recovery. Locate the last supported crest
            # of the waist before the sustained dip, independent of pitch.
            crest = next((i for i in range(bottom-1, first, -1)
                          if z[i-1] < z[i] >= z[i+1] and z[i]-z[bottom] >= 1.), first)
            print(f"  positional launch search f{start+first}, supported crest f{start+crest}")
            first = crest
        fold = min(range(first, air), key=pitch.__getitem__)
        down, up = z[first]-z[bottom], z[last]-z[bottom]
        bend, release = pitch[first]-pitch[fold], pitch[last]-pitch[fold]
        lowering = sum(z[i]-z[i+1] > .1 for i in range(first, bottom))
        rising = sum(z[i+1]-z[i] > .1 for i in range(bottom, last))
        origin = "cue" if cue is not None else "lookback"
        onset = next((f"f{start+i}" for i in range(first, bottom+1) if z[first]-z[i] >= 1.), "absent")
        print(f"  {origin} f{start+first} → 1 cm dip {onset} → low f{start+bottom} → airborne f{start+air} "
              f"({course[air][5]:.0f} cm/s), grounded waist down/up {down:.2f}/{up:.2f} cm "
              f"over {lowering}/{rising} steps, chest fold/open {bend:.2f}/{release:.2f}° "
              f"at f{start+fold}")
        if muscle:
            print("    brace and muscle pitch at start, low, final support  " +
                  " → ".join(f"{muscle[i][3]:.3f} {muscle[i][0]:+.2f}°" for i in (first, bottom, last)))
        if min(lowering, rising) < 3 or min(down, up) < 2 or min(bend, release) < 2:
            issues.append(f"weak or abrupt grounded preparation before f{start+air}")
        if station == 9:
            # Compare the release with the first 60 Hz spring review. The
            # runner opened >30° in four frames and the backward leap
            # arched to +17.5° while still rising. Catch both independently.
            end = min(air+16, len(course))
            change, step = max((pitch[i]-pitch[i-4], i) for i in range(fold+4, end))
            arch = max(pitch[air:end])
            print(f"    largest four-frame release {change:.2f}° ending f{start+step}, "
                  f"maximum early-flight pitch {arch:+.2f}°")
            if change > 25.:
                issues.append(f"abrupt opening at f{start+step}")
            if cue == 188 and arch > 8.:
                issues.append(f"backward arch after f{start+air}")


def short_steps(course, points, rest, view, sole, start, issues):
    """Station 5 has three isolated 800 ms bounds on a level deck, facing +X."""
    expected = {cue+j for cue, *_ in BOUNDS for j in range(48)}
    actual = {i for i, row in enumerate(course) if row[4] == 1}
    if actual != expected:
        issues.append(f"unexpected short step timing at f{start+min(actual ^ expected)}")

    for cue, name, direction, lead in BOUNDS:
        first = start+cue
        c, v, legs, soles = (stream[cue:cue+48] for stream in (course, view, rest, sole))
        waist = [row[0] for row in points[cue:cue+48]]
        # Two 120 Hz ticks per recorded frame. The tap commits at the
        # first tick's end. Independent ballistic prediction from release
        # at 33.5% to reception at 71%, with Yard gravity in cm/s².
        air = [j for j, row in enumerate(c) if not row[2]]
        if air != list(range(16, 34)) or any(row[1] for row in c):
            issues.append(f"{name} flight expected f{first+16}–{first+33}, got offsets {air}")
        for j, row in enumerate(c):
            t = (j+.5)/60 - .335*.80
            height, speed = (680*t*(.300-t), 1360*(.150-t)) if 0 < t < .300 else (0., 0.)
            if (abs(row[6]-c[0][6]-height) > .05 or abs(row[7]-speed) > .2
                    or abs(row[6]-v[j][2]) > .01):
                issues.append(f"{name} ballistic flight mismatch at f{first+j}")
                break
        xy = [difference(p[:2], v[0][:2]) for p in v]
        travel = [dot(p, direction) for p in xy]
        across = max(abs(dot(p, (-direction[1], direction[0]))) for p in xy)
        # Hem load can shorten the 145 cm bound by up to 6%. Once both
        # boots are clear, neither the speed nor the heading can change.
        if not 136.2 <= travel[-1] <= 145.1 or across > .5:
            issues.append(f"{name} wrong lane or distance at f{first} ({travel[-1]:.2f} cm, {across:.2f} across)")
        if not 282 <= c[17][5] <= 301 or any(abs(c[j][5]-c[17][5]) > .25 or
                abs(60*(travel[j]-travel[j-1])-c[j][5]) > .25 for j in range(17, 34)):
            issues.append(f"{name} inconsistent horizontal flight speed at f{first+17}–{first+33}")

        # The pelvis must pass from the pushing leg to the receiving
        # leg. Check the lumbar origin and the independently placed hip
        # sockets. Neither column tilt alone nor root travel qualifies.
        side = 2*lead-1
        for source, lateral in (("waist", [p[1] for p in waist]),
                                ("hips", [(r[20]+r[29])/2 for r in legs])):
            push = side*sum(lateral[5:10])/5
            catch = side*sum(lateral[35:40])/5
            if push > -1 or catch < 1 or catch-push < 4:
                issues.append(f"{name} weak {source} weight transfer at f{first} ({push:+.2f} → {catch:+.2f} cm)")
        z = [p[2] for p in waist]
        load = min(range(16), key=z.__getitem__)
        low = min(range(34, 48), key=z.__getitem__)
        if not 6 <= load <= 13 or z[0]-z[load] < 5 or z[15]-z[load] < 2.5:
            issues.append(f"{name} missing grounded push at f{first+load}")
        # The action ends 12 cm low and she stands through the settle after
        # it, so the rise inside these frames is smaller than the dip.
        if not 36 <= low <= 42 or z[34]-z[low] < 2.5 or z[47]-z[low] < 4:
            issues.append(f"{name} missing yielding reception at f{first+low}")

        # REST is root-relative, in world axes. SOLE is the minimum
        # boot vertex across both feet. Distinguish the receiving side
        # with the ankle gap, then check its knee and world-space hold.
        k, other = 19+9*lead, 19+9*(1-lead)
        gap = legs[34][other+8]-legs[34][k+8]
        if gap < 2 or abs(legs[47][other+8]-legs[47][k+8]) > 3:
            issues.append(f"{name} incorrect receiving boot or gather at f{first+34} (gap {gap:.2f} cm)")
        for j, h in enumerate(soles):
            if (16 <= j <= 33 and h is not None) or (not 16 <= j <= 33 and (h is None or abs(h) > .5)):
                issues.append(f"{name} inconsistent sole support at f{first+j} ({h} cm)")
                break
        ankle = [tuple(r[k+6+d]+p[d] for d in (0, 1)) for r, p in zip(legs, v)]
        drift = max(math.dist(ankle[34], a) for a in ankle[35:42])
        if drift > 7:
            issues.append(f"{name} receiving ankle travels {drift:.2f} cm after f{first+34}")
        flex = []
        for j in range(32, 42):
            r = legs[j]
            thigh = difference(r[k+3:k+6], r[k:k+3])
            shin = difference(r[k+6:k+9], r[k+3:k+6])
            length = math.hypot(*thigh)*math.hypot(*shin)
            require(length > 0, f"{name} collapsed leg at f{first+j}")
            flex.append(math.degrees(math.acos(min(1., max(-1., dot(thigh, shin)/length)))))
        bend = max(flex[4:])-min(flex[:3])
        if bend < 6:
            issues.append(f"{name} receiving knee failed to yield at f{first+34} ({bend:.2f}°)")
        contact = next((f"f{first+j}" for j in range(1, 48) if c[j][2] and not c[j-1][2]), "absent")
        print(f"  {name} {travel[-1]:.1f} cm, {len(air)} air frames, peak {max(r[6] for r in c)-c[0][6]:.2f} cm, "
              f"hips {push:+.2f} → {catch:+.2f} cm, contact {contact} → low f{first+low}, "
              f"knee +{bend:.1f}°, ankle drift {drift:.2f} cm")


def report(station, rows, start):
    course, trunk, axis, muscle = (rows[key][start:start+SHOT] for key in ("COURSE", "TRUNK", "AXIS", "MUSCLE"))
    frames = [[basis(t[j:j+3]) for j in range(0, 12, 3)] for t in trunk]
    points = [[a[j:j+3] for j in range(1, 79, 3)] for a in axis]
    issues = []
    print(f"Station {station}  f{start}–{start+SHOT-1}")
    continuous(points, frames, trunk, start, issues)
    motion(course, axis, frames, points, muscle, start, issues)
    preload(station, course, trunk, points, muscle, start, issues)
    if station == 5:
        rest, view, sole = (rows[key][start:start+SHOT] for key in ("REST", "VIEW", "SOLE"))
        short_steps(course, points, rest, view, sole, start, issues)
    for problem in issues:
        print("  REVIEW  " + problem)
    return issues


def negative_tests(path, rows, stations):
    """Damage a copy of each stream in isolation. Never write to the course."""
    require(stations == list(ROUTES) or stations == [5], "self-test needs station 5 or all seven shots")
    with path.open() as stream:
        try:
            read(line for line in stream if 'YARD_MUSCLE 151 ' not in line)
        except ValueError as e:
            require("YARD_MUSCLE at f151" in str(e), str(e))
        else:
            raise ValueError("accepted a missing muscle frame")

    baseline = {}

    def reject(station, key, change, reason):
        start = stations.index(station)*SHOT
        sample = {k:v[start:start+SHOT] for k,v in rows.items()}
        with contextlib.redirect_stdout(io.StringIO()):
            if station not in baseline:
                baseline[station] = report(station, sample, 0)
            require(not any(reason in e for e in baseline[station]), f"defect already in source log: {reason}")
            sample[key] = [change(i,row,sample) for i,row in enumerate(sample[key])]
            errors = report(station, sample, 0)
        require(any(reason in e for e in errors), f"missed {reason}, reported {errors}")

    # Keep the real root translation while taking all curvature out of the motion.
    def rigid(i, row, sample):
        rest = sample['AXIS'][0]
        delta = difference(row[1:4],rest[1:4])
        return row[:1]+tuple(x+delta[j%3] for j,x in enumerate(rest[1:]))

    reject(5, "MUSCLE", lambda i,t,s: s["MUSCLE"][0], "static or sparse muscle pitch")
    reject(5, "AXIS", lambda i,t,s: t[:55]+(t[55]+82.,)+t[56:] if i==299 else t, "axis link")
    print("Rejected a missing muscle frame, frozen drive and split neck.")
    if stations == list(ROUTES):
        reject(3, "AXIS", rigid, "move as a rigid unit")
        reject(9, "TRUNK", lambda i,t,s: t[:9]+(-1.,)+t[10:] if 335<=i<381 else t,
               "grounded preparation")
        reject(9, "TRUNK", lambda i,t,s: t[:9]+(17.,)+t[10:] if 188<i<270 and
               not s["COURSE"][i][2] else t, "backward arch")
        print("Rejected a rigid spine, absent fold and backward arch.")
    for cue, name, _, _ in BOUNDS:
        # Preserve the action flag and horizontal travel. Ground the root
        # in one trial, then independently remove only lateral loading.
        reject(5, "COURSE", lambda i,t,s: t[:2]+(1.,)+t[3:6]+(s["COURSE"][cue][6], 0.)
               if 16 <= i-cue <= 33 else t, f"{name} flight expected")
        reject(5, "AXIS", lambda i,t,s: t[:1]+tuple(x-t[2] if j%3 == 1 else x
               for j,x in enumerate(t[1:])) if 0 <= i-cue <= 47 else t, f"{name} weak waist weight transfer")
        reject(5, "REST", lambda i,t,s: t[:19]+t[28:]+t[19:28] if 34 <= i-cue <= 41 else t,
               f"{name} incorrect receiving boot")
    print("Rejected absent air, absent weight transfer and switched receiving legs on all three short steps.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("logs", nargs="*", type=Path)
    parser.add_argument("--review-stations", action="store_true", help="read the seven saved station logs")
    parser.add_argument("--historical", action="store_true", help="allow a recording with no MUSCLE stream")
    parser.add_argument("--self-test", action="store_true", help="test defects on a current course or station 5 log")
    args = parser.parse_args()
    if args.self_test and (args.historical or args.review_stations):
        parser.error("self-test needs a current course or station 5 log path")
    if bool(args.logs) == args.review_stations:
        parser.error("provide log paths or --review-stations")
    inputs = ([(SAVED/f"NellReviewStation{s}.log", s) for s in ROUTES]
              if args.review_stations else [(path, None) for path in args.logs])
    failed = False
    for path, station in inputs:
        try:
            with path.open() as stream:
                stations, rows = read(stream, args.historical, station)
            for i, number in enumerate(stations):
                if report(number, rows, i*SHOT):
                    failed = True
            if args.self_test:
                negative_tests(path, rows, stations)
        except (OSError, ValueError) as error:
            print(f"{path}  {error}", file=sys.stderr)
            failed = True
    print("Review adjacent frames and full-speed film. Markers cannot verify skin, contact or visual quality.")
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
