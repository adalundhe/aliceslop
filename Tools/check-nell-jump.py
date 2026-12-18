#!/usr/bin/env python3
"""Measure Nell's three station 9 jumps from the live 60 Hz limb chains.

    python3 -B Tools/check-nell-jump.py --self-test AliceSlop/Saved/NellReviewStation9.log

Also accepts a complete seven-shot Course. Frames use the input log's numbering.
These regression limits describe the three jumps of route 5 at their scripted
speeds. They do not define human joint limits. Inspect the film separately.
"""
import argparse
import math
from pathlib import Path
import runpy
from statistics import median
import sys
from typing import NamedTuple


trunk = runpy.run_path(str(Path(__file__).with_name("check-nell-trunk.py")))
require, difference, dot = (trunk[k] for k in ("require", "difference", "dot"))
SHOT = trunk["SHOT"]
CUES = (56, 188, 335, SHOT)


def read(lines):
    def current():
        for line in lines:
            if "YARD_MOTION " in line:
                require("YARD_MOTION live-course-v2 60 " in line, "expected a current live 60 Hz take")
            yield line

    stations, streams = trunk["read"](current())
    require(9 in stations, "expected station 9 or a complete Course")
    start = stations.index(9)*SHOT
    rows = {k: streams[k][start:start+SHOT] for k in ("COURSE", "REST", "AXIS", "TRUNK", "VIEW", "SOLE")}
    require(len(rows["REST"]) == SHOT, "missing final YARD_REST chains")
    require(len(rows["VIEW"]) == SHOT, "missing YARD_VIEW actor positions")
    return start, rows


def fold(upper, lower):
    # Both vectors point distally. A straight elbow measures zero flexion.
    norm = math.hypot(*upper)*math.hypot(*lower)
    require(norm > 0, "collapsed limb in YARD_REST")
    return math.degrees(math.acos(max(-1., min(1., dot(upper, lower)/norm))))


def sagittal(vector):
    # OrraCourse.h route 5 faces +X even in retreat. Positive swings forward.
    require(math.hypot(vector[0], vector[2]) > 0, "undefined sagittal angle")
    return math.degrees(math.atan2(vector[0], -vector[2]))


def sample(chain, pose, side):
    # OrraArt writes left/right arms followed by left/right legs in world
    # axes minus actor translation. The first scalar is the Listening blend.
    arm = 1+side*9
    leg = arm+18
    shoulder, elbow, wrist, hip, knee = (chain[j:j+3] for j in (arm, arm+3, arm+6, leg, leg+3))
    upper = difference(elbow, shoulder)
    local = tuple(dot(upper, axis) for axis in trunk["basis"](pose[9:12]))
    return dict(arm=sagittal(upper), local=sagittal(local),
                elbow=fold(upper, difference(wrist, elbow)), wrist=wrist[0]-shoulder[0],
                thigh=sagittal(difference(knee, hip)))


def targets(pose, chain):
    # Use the same instant on both sides. Independent extrema can combine
    # an early elbow bend with a later wrist return that never coexist.
    issues = []
    if pose[6]-pose[9] <= 2.5:
        issues.append("sternum needs >2.5° further forward curl than ribs")
    for side, label in enumerate(("left", "right")):
        m = sample(chain, pose, side)
        if m["elbow"] <= 70:
            issues.append(f"{label} elbow fold needs >70°")
        if m["wrist"] <= -21:
            issues.append(f"{label} wrist trails shoulder by at least 21 cm")
    return issues


def handoffs(rows, cue, air, land):
    # Limit the comparison to the two supported Listening fades. The toe
    # rocker, flight, impact and the subsequent gathering steps are separate.
    rest, course, axis = rows["REST"], rows["COURSE"], rows["AXIS"]
    release = next((i for i in range(cue, air) if rest[i][0] == 0), None)
    resume = next((i for i in range(land, len(rest)) if rest[i][0] > 0), None)
    require(release is not None and release > cue and resume is not None and resume > land,
            "missing standing entry or return fade")
    seated = next((i for i in range(resume, len(rest)) if rest[i][0] >= .999), None)
    require(seated is not None and seated > resume and
            min(axis[i][3] for i in range(land, resume)) < axis[resume][3],
            "standing return must follow absorption and reach Listening")

    def move(i, j):
        # REST retains facing. Add the actual VIEW root even at zero speed.
        return tuple(rest[i][j+k]-rest[i-1][j+k] + rows["VIEW"][i][k]-rows["VIEW"][i-1][k]
                     for k in (0, 1))

    for phase, frames in (("entry", range(cue, release+1)), ("return", range(resume, seated))):
        for i in frames:
            require(all(course[k][2] and course[k][5] == 0 and rows["SOLE"][k] is not None
                        and abs(rows["SOLE"][k]) <= 1. for k in (i-1, i)),
                    f"standing {phase} lacks stationary sole support at local f{i}")
            for side, j in (("left", 25), ("right", 34)):
                step = move(i, j)
                adjacent = tuple((x+y)/2 for x, y in zip(move(i-1, j), move(i+1, j)))
                yield phase, side, i, math.hypot(*step), math.dist(step, adjacent)


def ankle_pops(samples):
    # In this take the old straight-leg projection moved a planted ankle
    # 2.5–3.5 cm in one frame. Require an abrupt change as well as travel.
    return [event for event in samples if min(event[3:]) > 1.5]


def arm_release(rest, side):
    # Watch the approach up to the running cue. Subtract clavicle
    # translation so acceleration of the root cannot mask a local snap.
    j = 1 + side*9
    arm = [difference(r[j+3:j+6], r[j:j+3]) for r in rest[:CUES[0]+1]]
    return max((math.dist(arm[i], [(a+b)*.5 for a, b in zip(arm[i-1], arm[i+1])]), i)
               for i in range(1, len(arm)-1))


class Silhouette(NamedTuple):
    stagger: float
    lead: float
    ankle_z_gap: float
    reach_l: float
    reach_r: float
    width: float
    lean: float


def silhouette(c, right_lead=False):
    # REST stores each final chain in world axes with the root removed.
    # Remove each socket too, so a pelvis shift alone cannot fake a split.
    # Use the foot that was free before takeoff through reception.
    left, right = c[25]-c[19], c[34]-c[28]
    lead, other = (right,left) if right_lead else (left,right)
    gap = (c[27]-c[21])-(c[36]-c[30])
    lean = math.degrees(math.atan2(c[1]+c[10]-c[19]-c[28], c[3]+c[12]-c[21]-c[30]))
    return Silhouette(lead-other, lead, -gap if right_lead else gap,
                      c[7]-c[1], c[16]-c[10], c[17]-c[8], lean)


def profile(rows, air, apex, land, right_lead=False):
    # Phase medians compare the two crossings and the shorter straight jump
    # at equivalent points. A one-frame leg kick cannot satisfy the test.
    def window(first, end):
        require(end-first >= 3, "too few flight frames for directional checks")
        poses = (silhouette(c,right_lead) for c in rows["REST"][first:end])
        return Silhouette(*map(median, zip(*poses)))

    up, down = apex-air, land-apex
    return (rows["VIEW"][land][0]-rows["VIEW"][air][0],
            window(air+round(.3*up), air+round(.7*up)),
            window(apex-round(.2*up), apex+round(.2*down)+1),
            window(apex+round(.6*down), land))


def directions(profiles):
    # At 540 cm/s the old median apex staggers were +36.5 and -13.2 cm.
    # Both flights used virtually identical ankle heights and arm widths.
    # Measure the forward/backward contrast independently of root motion.
    issues = []
    dx, rise, peak, receive = profiles["standing"]
    if abs(dx) > 1 or max(abs(p.stagger) for p in (rise, peak, receive)) > 9:
        issues.append("standing jump lost its paired stance")
    for name, sign, spread in (("running", 1, 38), ("backward", -1, 26)):
        travel, early, high, late = profiles[name]
        if sign*travel < 100:
            issues.append(f"{name} crossing has wrong or missing signed root travel")
        if sign*high.stagger < spread:
            issues.append(f"{name} needs at least {spread} cm ankle separation toward travel at apex")
        if sign*late.lead < 6 or sign*late.stagger < 10:
            issues.append(f"{name} receiving boot fails to reach in the travel direction")
        if all(abs(p.reach_l-p.reach_r) < 8 and abs(p.width-q.width) < 8
               for p,q in ((early,rise), (high,peak))):
            issues.append(f"{name} arms lack stagger or spread relative to standing")
    phases = list(zip(profiles["running"][1:3], profiles["backward"][1:3]))
    if all(abs(a.ankle_z_gap-b.ankle_z_gap) < 3 for a,b in phases):
        issues.append("forward and backward flights repeat the same ankle lift")
    if all(max(abs(a.reach_l-b.reach_l), abs(a.reach_r-b.reach_r), abs(a.width-b.width)) < 5
           and abs(a.lean-b.lean) < 5 for a,b in phases):
        issues.append("forward and backward flights repeat the same upper body")
    return issues


def loaded_ankle(rows, air, right):
    # During the last 50 ms of recorded contact the root moves 27 cm.
    # Allow the ankle to pivot over the tread, but do not let a low boot
    # following the pelvis count as a plant. These are world axes.
    j = 34 if right else 25
    times = range(air-4, air)
    points = [tuple(rows["VIEW"][i][k]+rows["REST"][i][j+k] for k in (0, 1))
              for i in times]
    heights = [rows["SOLE"][i] for i in times]
    require(all(z is not None for z in heights), "missing sole sample at takeoff")
    return max(math.dist(a,b) for a in points for b in points), max(map(abs, heights))


def running_catch(rows, cue, air, land, right_lead):
    # Ankle separation alone can hide two superimposed thighs. Test the
    # descent as well as the point where the leg carries the hips.
    rest, sole = rows["REST"], rows["SOLE"]
    front, back = (28, 19) if right_lead else (19, 28)

    def thigh(i, j):
        c = rest[i]
        return sagittal(difference(c[j+3:j+6], c[j:j+3]))

    def height(i):
        return (rest[i][21]+rest[i][30])*.5

    split = [thigh(i, front)-thigh(i, back) for i in range(land-10, land)]
    low = min(range(land, land+14), key=height)
    load = height(cue)-min(map(height, range(cue, air)))
    catch = height(land)-height(low)
    print(f"  running preparation {load:.1f} cm, final ten frames minimum thigh separation "
          f"{min(split):.1f}°, first compression {catch:.1f} cm at +{low-land}, sole {sole[low]} cm")
    if load < 8:
        yield "running approach lacks a supported crouch"
    if min(split) < 20 or split[0] < 40:
        yield "running thighs close together before the first foot arrives"
    if height(land) > 79 or catch < 3 or max(map(height, range(land, low+1))) > height(land)+.4:
        yield "running hips fail to yield through contact"
    if low-land > 6 or any(h is None or abs(h) > 1 for h in sole[land:low+1]):
        yield "running compression misses the first ground support"


def report(start, rows):
    course, rest, axis, torso = (rows[k] for k in ("COURSE", "REST", "AXIS", "TRUNK"))
    require(all(row[1] == row[4] == 0 for row in course), "unexpected traversal or evasion")
    require(all(row[2] for row in course[:CUES[0]]), "airborne before first jump")
    issues = []
    for side, label in enumerate(("left", "right")):
        residual, frame = arm_release(rest, side)
        print(f"Approach {label} upper arm residual {residual:.3f} cm at f{start+frame}")
        if residual > 1.:
            issues.append(f"{label} arm correction exceeds 1 cm at f{start+frame}")
    print("Angles in degrees, +X forward. Arm and thigh measured from down, "
          "local arm from sternum, wrist in cm forward of shoulder.")
    profiles = {}
    for name, cue, end in zip(("running", "backward", "standing"), CUES, CUES[1:]):
        flight = [i for i in range(cue, end) if not course[i][2]]
        require(flight and flight == list(range(flight[0], flight[-1]+1)), f"{name} needs one flight")
        air, land = flight[0], flight[-1]+1
        require(cue < air and land < end and course[air][7] > 0 > course[land-1][7],
                f"{name} missing support, rise or descent")
        low = min(range(cue, air), key=lambda i: axis[i][3])
        bend = min(range(cue, air), key=lambda i: torso[i][9])
        apex = max(flight, key=lambda i: course[i][6])
        right_lead = False
        if name == 'running':
            # Use the last supported samples to identify the driving knee,
            # never the apex or the receiving step being tested.
            free = rest[air-3:air]
            right_lead = median(c[36]-c[27] for c in free)>0
            side = 'right' if right_lead else 'left'
            lift = median(silhouette(c,right_lead).ankle_z_gap for c in free)
            reach = median(silhouette(c,right_lead).stagger for c in free)
            print(f"  final support, {side} boot, lift {lift:.1f} cm, split {reach:.1f} cm")
            if lift<7 or reach<8:
                issues.append('running free knee needs to pass the support leg before lift-off')
            issues.extend(running_catch(rows, cue, air, land, right_lead))
        if name != 'standing':
            # The retreat presses off the reaching foot. In the run it is
            # the leg opposite the knee identified during support above.
            right_support = name == 'running' and not right_lead
            span, gap = loaded_ankle(rows, air, right_support)
            print(f"  {name} last 50 ms, world ankle span {span:.2f} cm, peak sole gap {gap:.2f} cm")
            if span > 6 or gap > 1:
                issues.append(f"{name} loses its stationary push before release")
        profiles[name] = profile(rows, air, apex, land, right_lead)
        phases = (bend, air, apex, land)
        print(f"{name} cue f{start+cue}, waist low f{start+low}, "
              f"fold → air → apex → contact  " + " → ".join(f"f{start+i}" for i in phases))
        t = torso[bend]
        print(f"  peak fold sternum {t[9]:+.3f}°, ribs {t[6]:+.3f}°, curl {t[6]-t[9]:+.3f}°")
        dx, *poses = profiles[name]
        print(f"  travel X {dx:+.1f} cm, medians rise → apex → reception (cm, lean in degrees)")
        for field in Silhouette._fields:
            print(f"    {field} " + " ".join(f"{getattr(p,field):+.1f}" for p in poses))
        if name == "standing":
            require(all(row[5] == 0 for row in course[cue:land]), "final jump traversed horizontally")
            require(cue < bend < air-1 and rest[bend][0] == axis[bend][0] == 0,
                    "standing peak fold needs live supported movement")
            issues.extend(f"f{start+bend} {issue}" for issue in targets(t, rest[bend]))
            samples = list(handoffs(rows, cue, air, land))
            for phase in ("entry", "return"):
                window = [e for e in samples if e[0] == phase]
                _, side, i, step, residual = max(window, key=lambda e: e[3])
                print(f"  {phase} f{start+window[0][2]}–{start+window[-1][2]} worst XY step "
                      f"{side} {step:.2f} cm f{start+i}, residual {residual:.2f} cm")
            for phase, side, i, step, residual in ankle_pops(samples):
                issues.append(f"f{start+i} standing {phase} {side} ankle pop "
                              f"{step:.2f} cm XY, residual {residual:.2f} cm")
        for side, label in enumerate(("left", "right")):
            m = {i: sample(rest[i], torso[i], side) for i in range(cue, land+1)}
            print("  "+label+"  " + "   ".join(
                k+" "+" ".join(f"{m[i][k]:+.1f}" for i in phases) for k in m[bend]))
            back = min(range(cue, air), key=lambda i: m[i]["wrist"])
            drive = max(range(bend, apex+1), key=lambda i: m[i]["arm"])
            tuck = max(flight, key=lambda i: m[i]["thigh"])
            print(f"    rear wrist {m[back]['wrist']:+.2f} cm f{start+back}, "
                  f"drive {m[drive]['arm']:+.2f}° f{start+drive}, "
                  f"tuck {m[tuck]['thigh']:+.2f}° f{start+tuck}")
            if name == "standing":
                if not m[bend]["arm"] < 0 < m[drive]["arm"]:
                    issues.append(f"{label} shoulder fails to sweep back then forward")
                if m[tuck]["thigh"] <= max(m[air]["thigh"], m[land-1]["thigh"]):
                    issues.append(f"{label} thigh shows no tuck between release and arrival")
    return issues + directions(profiles)


def negative_tests():
    # A known three-point pose makes the tests independent of whether
    # the supplied take already has these defects. Leave its data untouched.
    pose = [0.]*16
    pose[6], pose[9] = -24., -28.
    arm = [10., 0., 120., -10., 0., 100., 5., 8., 85.]
    leg = [0., 0., 80., 16., 0., 50., 0., 0., 10.]
    chain = [0.]+arm*2+leg*2
    for right in (False, True):
        rows = {"REST": [chain.copy() for _ in range(30)], "SOLE": [.09]*30}
        for i,c in enumerate(rows["REST"]):
            c[21] = c[30] = {1:68., 15:74., 16:72., 17:66.}.get(i,80.)
            c[22], c[31] = (0.,32.) if right else (32.,0.)
        require(not list(running_catch(rows, 0, 3, 15, right)), "rejected supported landing")
        rows["SOLE"][17] = 4.
        rows["REST"][10][22] = rows["REST"][10][31]
        issues = list(running_catch(rows, 0, 3, 15, right))
        require(any("thighs" in e for e in issues) and any("support" in e for e in issues),
                "missed closed thighs or floating landing")
        load = dict(VIEW=[(i*9, i*2) for i in range(4)], SOLE=[.09]*4,
                    REST=[chain.copy() for _ in range(4)])
        j = 34 if right else 25
        for i, row in enumerate(load["REST"]):
            row[j], row[j+1] = -i*9, -i*2
        require(loaded_ankle(load, 4, right) == (0., .09), "missed a stationary plant")
        require(loaded_ankle(load, 4, not right)[0] > 27, "accepted a sliding support")
        load["REST"][1][j+1] += 9
        require(loaded_ankle(load, 4, right)[0] == 9, "missed lateral slip between endpoints")
    # A compact synthetic flight separates signed travel from the visible
    # ankle and arm positions. Damage one measure without changing the rest.
    def crossing(sign, straight=False):
        c = chain.copy()
        if not straight:
            c[25], c[34] = 24*sign, -20*sign
            c[27] += 5*sign
            c[7] += 15*sign
        # A single correct split at the apex cannot hide a repeated pose.
        rest = [c]*21
        rest[10] = c.copy()
        rest[10][25], rest[10][34] = 24*sign, -20*sign
        return profile(dict(REST=rest, VIEW=[(9*i*sign,) for i in range(21)]), 0, 10, 20)

    good = dict(running=crossing(1), backward=crossing(-1), standing=crossing(0))
    require(not directions(good), "rejected distinct directional crossings")
    for name, sign in (("running",1), ("backward",-1)):
        bad = directions({**good, name: crossing(sign, straight=True)})
        require(all(any(e.startswith(name+" "+k) for e in bad)
                    for k in ("needs", "receiving", "arms")), f"accepted straight pose during {name} travel")
        dx, early, high, late = good[name]
        faults = {"signed root": (-dx, early, high, late),
                  "receiving boot": (dx, early, high, late._replace(lead=-late.lead)),
                  "ankle lift": (dx, early._replace(ankle_z_gap=-early.ankle_z_gap),
                                 high._replace(ankle_z_gap=-high.ankle_z_gap), late),
                  "upper body": (dx, early._replace(reach_l=-5-15*sign),
                                 high._replace(reach_l=-5-15*sign), late)}
        for reason, faulty in faults.items():
            require(any(reason in e for e in directions({**good, name: faulty})),
                    f"missed {name} {reason} regression")
    print("Rejected translated standing poses, reversed travel, lost landing reach and duplicated lifts or arms.")

    m = sample(chain, pose, 0)
    require(not targets(pose, chain) and abs(m["elbow"]-90) < .001 and m["arm"] == -45
            and m["wrist"] == -5 and m["thigh"] > 0, "failed signed angle or fold control")
    for side, label in enumerate(("left", "right")):
        approach = [chain.copy() for _ in range(CUES[0]+1)]
        approach[18][4+side*9] += 2.
        require(arm_release(approach, side) == (2., 18) and arm_release(approach, 1-side)[0] == 0.,
                f"missed independent {label} arm snap")
        for offset, issue in (([-30., 0., 80.], "elbow"), ([-12., 0., 120.], "wrist")):
            damaged = chain.copy()
            j = 7+9*side
            damaged[j:j+3] = offset
            require(any(e.startswith(label+" "+issue) for e in targets(pose, damaged)),
                    f"missed {label} {issue} defect")
    pose[9] = pose[6]
    require(targets(pose, chain)[0].startswith("sternum"), "missed rigid upper chest")
    print("Rejected straight elbows, excessive wrist trails on each side and locked sternum.")

    # Deliberate movement outside each fade must not mask the quiet windows.
    blend = (1, 1, .9, .6, .3, 0, 0, 0, 0, 0, 0, .2, .5, .8, 1, 1, 1)
    fixture = dict(REST=[[b]+chain[1:] for b in blend], VIEW=[(0., 0.)]*len(blend),
                   SOLE=[.09]*len(blend), COURSE=[(5, 0, 1, 0, 0, 0)]*len(blend),
                   AXIS=[(0, 0, 0, abs(i-9)) for i in range(len(blend))])
    fixture["COURSE"][7] = (5, 0, 0, 0, 0, 0)
    fixture["SOLE"][7] = None
    fixture["REST"][7][25] += 5.
    fixture["REST"][15][35] -= 5.
    require(not ankle_pops(handoffs(fixture, 2, 7, 8)), "flagged flight or recovery step")
    # A moving actor origin with both world-space ankle points held fixed.
    fixture["VIEW"][4] = (3., 0.)
    for j in (25, 34):
        fixture["REST"][4][j] -= 3.
    require(not ankle_pops(handoffs(fixture, 2, 7, 8)), "ignored root translation")
    for phase, i in (("entry", 2), ("return", 13)):
        for side, j in (("left", 25), ("right", 35)):
            fixture["REST"][i][j] += 2.5
            found = ankle_pops(handoffs(fixture, 2, 7, 8))
            require(any(e[:3] == (phase, side, i) for e in found), f"missed {phase} {side} ankle pop")
            fixture["REST"][i][j] -= 2.5
    print("Rejected ankle pops on both sides of both fades. Flight and recovery steps excluded.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path, nargs="?", default=trunk["SAVED"]/"NellReviewStation9.log")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    try:
        if args.self_test:
            negative_tests()
        with args.log.open() as lines:
            issues = report(*read(lines))
        for issue in issues:
            print("REVIEW  "+issue)
        return int(bool(issues))
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
