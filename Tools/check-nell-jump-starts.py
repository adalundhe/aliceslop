#!/usr/bin/env python3
"""Check the isolated YardJumpStarts take. Optionally contrast a station 9 run.

    python3 -B Tools/check-nell-jump-starts.py starts.log [station9.log]

All distances in cm, time in 60 Hz frames. These are regression limits for
the three open-floor cues in OrraCourse.h. The film still needs visual review.
"""
import argparse
import math
from pathlib import Path
import re
import runpy
from statistics import median
import sys


jump = runpy.run_path(str(Path(__file__).with_name("check-nell-jump.py")))
require, SHOT = jump["require"], jump["SHOT"]
WIDTH = {"INPUT": 3, "COURSE": 8, "VIEW": 7, "REST": 37, "SOLE": 5}
ROW = re.compile(r"\bYARD_(MOTION|REVIEW_STATION|INPUT|COURSE|VIEW|REST|SOLE)\b(.*)")
DIAG = math.sqrt(.5)
CUES = ((16, "forward", (1, 0)), (176, "right", (0, 1)), (336, "forward left", (DIAG, -DIAG)))


def read(lines):
    rows = {k: {} for k in WIDTH}
    headers = {"MOTION": ["live-course-v2", "60", str(SHOT)], "REVIEW_STATION": ["5", str(SHOT)]}
    for line in lines:
        match = ROW.search(line)
        if not match:
            continue
        key, fields = match[1], match[2].split()
        if key not in rows:
            require(headers.pop(key, None) == fields, f"invalid or duplicate YARD_{key}")
            continue
        require(len(fields) == 1+WIDTH[key], f"incomplete YARD_{key}")
        frame, values = int(fields[0]), tuple(map(float, fields[1:]))
        require(0 <= frame < SHOT and frame not in rows[key] and all(map(math.isfinite, values)),
                f"invalid or repeated YARD_{key} at f{frame}")
        rows[key][frame] = values
    require(not headers, f"missing headers {list(headers)}")
    for key, frames in rows.items():
        if key != "SOLE":
            require(len(frames) == SHOT, f"YARD_{key} coverage {len(frames)}/{SHOT}")
    return {k: [frames.get(i) for i in range(SHOT)] for k, frames in rows.items()}


def flight(course, cue, end):
    frames = [i for i in range(cue, end) if not course[i][2]]
    require(frames and frames[-1]-frames[0]+1 == len(frames), f"expected one flight after f{cue}")
    air, land = frames[0], frames[-1]+1
    require(cue < air and land < end and course[air][7] > 0 > course[land-1][7],
            f"missing support, rise or descent after f{cue}")
    return air, land


def boots(rest, air, land):
    # REST has final left and right chains in world axes with root removed.
    # Remove each hip as well. Root translation and pelvic twist alone must
    # not count as a leg sweep. Sample before the last contact handoff.
    for lo, hi in ((.15, .32), (.40, .57), (.64, .79)):
        window = rest[air+round(lo*(land-air)):air+round(hi*(land-air))]
        require(len(window) >= 3, f"short flight at f{air}")
        yield tuple(median(c[j+6]-c[j] for c in window) for j in (19, 28, 20, 29))


def check(rows, running=None):
    course, view, rest, sole = (rows[k] for k in ("COURSE", "VIEW", "REST", "SOLE"))
    issues = []
    for i, (route, mode, ground, crouch, dodge, speed, z, vz) in enumerate(course):
        require(route == 10 and mode == crouch == dodge == 0 and ground in (0, 1) and speed >= 0,
                f"expected free route 10 at f{i}")
        require(bool(ground) == (sole[i] is not None), f"ground and YARD_SOLE disagree at f{i}")
        require(abs(z-view[i][2]) < .02 and (not ground or (abs(z-view[0][2]) < .1 and vz == 0)),
                f"inconsistent floor or actor height at f{i}")
        expected = next(((*direction, int(i == cue)) for cue, _, direction in CUES if cue <= i < cue+52),
                        (0, 0, 0))
        require(math.dist(rows["INPUT"][i], expected) < .0001, f"wrong direction or jump input at f{i}")
    require(all(row[2] for row in course[:CUES[0][0]]), "airborne before first cue")
    for index, (cue, name, direction) in enumerate(CUES):
        end = CUES[index+1][0] if index+1 < len(CUES) else SHOT
        air, land = flight(course, cue, end)
        require(air-cue >= 24 and land-air >= 20 and end-land >= 12, f"{name} truncated transfer")
        require(all(course[i][5] < 1 and math.dist(view[i][:2], view[start][:2]) < .2
                    for start in (cue-10, end-10) for i in range(start, start+10)),
                f"{name} must start and finish stationary")
        require(all(abs(sole[i][0]) <= 1 for i in (*range(cue-1, air), land, end-1)),
                f"{name} lost sole support on gather, contact or return")
        apex = max(range(air, land), key=lambda i: view[i][2])
        require(view[apex][2]-view[land][2] > 20 and course[air-1][5] > 45,
                f"{name} lacks supported push or lift")
        for i in range(air, land):
            step = tuple((view[i][k]-view[i-1][k])*60 for k in (0, 1))
            require(course[i][5] > 25 and math.dist(step, [x*course[i][5] for x in direction]) < 2,
                    f"{name} travel disagrees with heading or speed at f{i}")

        def hip(i):
            return (rest[i][21]+rest[i][30])*.5

        load = hip(cue-1)-min(map(hip, range(cue, air)))
        catch = hip(end-1)-min(map(hip, range(land, land+12)))
        if load < 5 or catch < 2:
            issues.append(f"{name} lacks hip compression before release or after landing")
        early, mid, late = boots(rest, air, land)
        print(f"{name} f{cue} → air f{air} → apex f{apex} → ground f{land}, "
              f"release {course[air][5]:.1f} cm/s, load/catch {load:.1f}/{catch:.1f} cm")
        print("  ankles relative to hips (Lx Rx Ly Ry), early → middle → approach in cm")
        print("  " + " → ".join(" ".join(f"{x:+.1f}" for x in phase) for phase in (early, mid, late)))
        if index == 0:
            split = abs(mid[0]-mid[1])
            # A visually paired flight can still snap to the ordinary
            # running cycle on the last frame. Check both feet at contact.
            strike_pose = rest[land]
            landing_split = abs(strike_pose[25]-strike_pose[34])
            landing_height = abs(strike_pose[27]-strike_pose[36])
            print(f"  touchdown split {landing_split:.1f} cm, ankle height difference {landing_height:.1f} cm")
            if landing_split > 10 or landing_height > 4:
                issues.append("forward start loses its two-foot catch at contact")
            if split > 9 or abs(late[0]-late[1]) > 12:
                issues.append("forward start separates into a running stride before reception")
            if max(early[:2]) > -3 or min(late[:2]) < 4 or any(
                    late[k]-mid[k] < 4 or mid[k]-early[k] < 3 for k in (0, 1)):
                issues.append("both ankles must trail, gather and advance through the forward jump")
            if running is not None:
                run_cue, stop = jump["CUES"][:2]
                start, strike = flight(running["COURSE"], run_cue, stop)
                _, peak, _ = boots(running["REST"], start, strike)
                leg = median(r[36]-r[27] for r in running["REST"][start-3:start])
                running_split = (peak[1]-peak[0]) if leg>0 else (peak[0]-peak[1])
                speed = running["COURSE"][start][5]
                for label,chain in (('running',running["REST"][start:strike]),('from rest',rest[air:land])):
                    # Yard-specific art direction for a contained arm swing.
                    # Measure each wrist from its own shoulder after IK.
                    top = max(r[j+6]-r[j] for j in (3,12) for r in chain)
                    width = max(abs(r[17]-r[8]) for r in chain)
                    print(f"  {label} peak wrist above shoulder {top:+.1f} cm, maximum span {width:.1f} cm")
                    if top > 14 or width > 92:
                        issues.append(f"{label} forward arm sweep breaks the compact silhouette")
                print(f"  run vs rest, load {start-run_cue}/{air-cue} frames, "
                      f"speed {speed:.1f}/{course[air][5]:.1f} cm/s, split {running_split:.1f}/{split:.1f} cm")
                if (running["COURSE"][run_cue-1][5] < 300 or start-run_cue >= air-cue or
                        speed <= course[air][5]+50 or running_split < split+25 or
                        running["VIEW"][strike][0]-running["VIEW"][start][0] < 100):
                    issues.append("station 9 needs a forward run-in, shorter load, faster release and split legs")
        else:
            # Rightward travel leads with the right boot. Left diagonal
            # travel reverses that lead, so check the actual signed reach.
            outside = 3 if direction[1] > 0 else 2
            if math.copysign(1, direction[1])*mid[outside] < 3 or mid[3]-mid[2] < 4:
                issues.append(f"{name} needs a lateral reach with the outside boot")
    return issues


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("starts", type=Path)
    parser.add_argument("run", nargs="?", type=Path)
    args = parser.parse_args()
    try:
        with args.starts.open() as stream:
            rows = read(stream)
        running = None
        if args.run:
            with args.run.open() as stream:
                _, running = jump["read"](stream)
        issues = check(rows, running)
    except (OSError, ValueError) as error:
        issues = [str(error)]
    for issue in issues:
        print(f"FAIL {issue}", file=sys.stderr)
    return int(bool(issues))


if __name__ == "__main__":
    sys.exit(main())
