#!/usr/bin/env python3
"""Require performed gameplay states in each independently recorded route."""
from collections import Counter
from pathlib import Path
import argparse
import math
import runpy
import struct

BASE = Path(__file__).resolve().parents[1] / "AliceSlop/Saved"
DIR = BASE/"OrraYardCourse"
ROUTES = [8, 9, 3, 0, 1, 2, 5]
COUNT = 480*len(ROUTES)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def check_boot_force(text, count):
    previous = {2: (0., 0.), 3: (0., 0.)}
    last = {2: -1, 3: -1}
    peak = {2: [0., 0.], 3: [0., 0.]}
    for line in text.splitlines():
        if "YARD_FOOT_FORCE " not in line:
            continue
        fields = line.split("YARD_FOOT_FORCE ", 1)[1].split()
        i, leg = map(int, fields[:2])
        require(leg in last and i == last[leg]+1 and len(fields) == 8, f"Missing boot force at {i}")
        last[leg] = i
        calf, shin, a, b, used_a, used_b = map(float, fields[2:])
        require(all(math.isfinite(x) and x >= 0 for x in (calf, shin, a, b, used_a, used_b))
                and max(a, b) <= 1., f"Invalid motor output at {i}")
        peak[leg] = [max(p, x) for p, x in zip(peak[leg], (calf, shin))]
        # At a camera cut the rig initializes afresh. Every other sample
        # must receive the previous drive for that same leg.
        if i % 480:
            require((used_a, used_b) == previous[leg], f"Stale boot feedback on leg {leg} frame {i}")
        previous[leg] = a, b
    for leg in (2, 3):
        require(last[leg] == count-1 and min(peak[leg]) > 0., f"Missing active motor on leg {leg}")
    print(f"Verified {2*count} per-leg motor samples. Peak calf and shin force in N {peak}")


def check_motion(text):
    require(text.count(f"YARD_MOTION live-course-v2 60 {COUNT}") == 1,
            "Wrong motion version or frame count. Re-record the live course.")
    check_boot_force(text, COUNT)
    for field, width in (("SEGMENT",48),("HEAD_ROT",4),("AXIAL_FORCE",4),("MUSCLE",6),("SOURCE_AXIS",79),("AXIS_FIT",6)):
        token = f"YARD_{field} "
        values = [line.split(token,1)[1].split() for line in text.splitlines() if token in line]
        require(len(values)==COUNT and all(v and v[0]==str(i) and len(v)==width+1 and
                all(math.isfinite(float(x)) for x in v[1:]) for i,v in enumerate(values)),
                f"Missing or invalid {field} evidence. Re-record the live course.")
        if field in ("SEGMENT", "HEAD_ROT"):
            require(all(abs(math.hypot(*map(float, row[j:j+4]))-1.) < 1e-5
                        for row in values for j in range(1, width+1, 4)), f"Invalid {field} rotations")
    check_routes(records_for(text, ROUTES))


def check_capture():
    text = (BASE/"NellYardCourse.log").read_text()
    require(text.count("YARD_STRAND_RENDER 1") == 1,
            "No production strand render evidence. Re-record the live course.")
    check_motion(text)
    checks = runpy.run_path(str(Path(__file__).with_name("check-nell-materials.py")))
    require("ORRA PORTRAIT HAIR enabled 68791 inner curves, 94570 total" in text and
            "ORRA PORTRAIT HAIR hidden" not in text, "Incomplete live groom")
    print(checks["widths"]("Course", text))
    print(checks["samples"]("Course", text, frame_count=COUNT))
    check_media()


def records_for(text, routes):
    records = []
    for line in text.splitlines():
        if "YARD_COURSE " not in line:
            continue
        frame, route, mode, ground, sneak, dodge, speed, z, vz = map(float, line.split("YARD_COURSE ")[1].split())
        require(frame == len(records) and frame < 480*len(routes) and route == routes[int(frame)//480],
                f"Route or timing error {frame}")
        require(all(map(math.isfinite, (speed,z,vz))), f"Bad transform {frame}")
        records.append((int(mode),bool(ground),bool(sneak),int(dodge),speed,z,vz))
    expected = len(routes)*480
    require(len(records)==expected, f"Incomplete course {len(records)}/{expected}")
    return records


def check_routes(records):
    for section, route in enumerate(ROUTES):
        rows = records[section*480:section*480+480]
        modes = Counter(row[0] for row in rows)
        dodges = Counter(row[3] for row in rows)
        print(f'{section*8:2d}s  traversal {dict(modes)}  evasions {dict(dodges)}  max height {max(row[5] for row in rows):.1f}')
        if route==8:
            require(sum(r[1] and 75<r[4]<150 for r in rows)>=220, "Unsustained walk")
            require(all(r[1] and r[4]<5 for r in rows[-60:]), "Missing quiet stop")
        if route==9:
            for name, condition in [
                    ('walk', lambda r: r[1] and not r[2] and 75<r[4]<150),
                    ('crouch', lambda r: r[2] and r[4]<5),
                    ('creep', lambda r: r[2] and r[4]>50),
                    ('sprint', lambda r: r[1] and r[4]>350),
                    ('jump', lambda r: not r[1] and r[6]>50),
                    ('fall', lambda r: not r[1] and r[6]<-50)]:
                frames = sum(condition(r) for r in rows)
                print(f'  {name} {frames} frames')
                require(frames>=6, f'{name} absent')
            require(all(r[1] and r[4]<5 for r in rows[-10:]), "No recovery")
        if route==3:
            require(all(dodges[k]>=4 for k in (1,2,3)), "Missing dodge, roll or dash")
        if route==0:
            require(all(modes[k] for k in (1,2,3,5)) and rows[-1][5]>210, "Incomplete wall sequence")
        if route==1:
            require(modes[4] and modes[2], "Missing ledge descent")
        if route==2:
            require(all(modes[k] for k in (6,7,8)), "Missing ladder transition")
        if route==5:
            require(sum(a[1] and not b[1] for a,b in zip(rows,rows[1:]))==3 and rows[-1][5]>290, "Missing crossing or standing jump")


def check_media():
    require((DIR/'mix.f32').stat().st_size==COUNT*800*2*4, "Wrong audio duration")
    stamp = 0
    for frame in range(COUNT):
        name = DIR/f'take{frame:04d}.png'
        with name.open('rb') as src:
            require(struct.unpack('>II',src.read(24)[16:24])==(2560,1440), f"Bad image {frame}")
        ts = name.stat().st_mtime_ns
        require(ts>=stamp,f"Stale shot at {frame}")
        stamp=ts


def review_stations():
    """Validate each simulation separately. These logs cannot certify a film."""
    probes = runpy.run_path(str(Path(__file__).with_name("check-nell-transitions.py")))
    records = []
    flagged = []
    for station, route in enumerate(ROUTES, start=3):
        text = (BASE/f"NellReviewStation{station}.log").read_text()
        print(f"Station {station}")
        require(text.count(f"YARD_REVIEW_STATION {station} 480") == 1 and
                text.count("YARD_MOTION live-course-v2 60 480") == 1, "Wrong station or motion revision")
        records.extend(records_for(text, [route]))
        if probes["report"](probes["read"](text.splitlines(), 480, True), 8):
            flagged.append(station)
    check_routes(records)
    require(not flagged, f"Review transitions in stations {flagged}")
    print("Seven individual pose reviews passed. Rendering, audio and live performance remain separate checks.")


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    review = parser.add_mutually_exclusive_group()
    review.add_argument("--review-stations", action="store_true",
                        help="check the seven independent simulation logs without accepting them as a film")
    review.add_argument("--review-log", type=Path,
                        help="check the motion of all seven routes in a single numerical run")
    args = parser.parse_args()
    if args.review_stations:
        review_stations()
    elif args.review_log:
        check_motion(args.review_log.read_text())
        print("Course motion records passed. Rendering and audio were not checked.")
    else:
        check_capture()
