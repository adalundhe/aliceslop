#!/usr/bin/env python3
"""Find one-frame snaps in Nell's recorded joints.

Reads the final joint chains (YARD_REST), the fitted spine (YARD_AXIS) and the
actor position (YARD_VIEW) from a Yard course or station log at 60 Hz and
rebuilds each joint's world path. A joint that is moved between two frames
and then carries on as before shows two opposite changes of velocity on
consecutive frames. A contact, a push or a catch shows one change, so a boot
that stops dead on the floor is not a snap and a boot that jumps and then
stops is.

A snap of a few centimetres reads as a stutter at full speed. It usually
means a target switched on a flag: a plant released, a mode entered, a blend
that started from one instead of the value before it.

    python3 -B Tools/check-nell-snaps.py AliceSlop/Saved/NellReviewCourse.log
    python3 -B Tools/check-nell-snaps.py NEW.log --baseline OLD.log
    python3 -B Tools/check-nell-snaps.py --self-test

With --baseline the check fails when a station has more snaps than the same
station in the older log, or a larger one. Without it the check fails on any
snap over --limit. Positions are joint centres. They say nothing about skin,
cloth or hair. Inspect those in the film.

It also fails a leg that leaves the body's range without any snap: an ankle
more than 20 cm above its own hip while the spine is upright. A smooth
runaway in the leg solve did exactly that on 13 December and passed every
other check.
"""
import argparse
import math
import re
import sys

FPS = 60.0
SHOT = 480
ROW = re.compile(r'YARD_(VIEW|REST|AXIS) (-?\d+) (.*)$')
NAMES = ('left shoulder', 'left elbow', 'left wrist', 'right shoulder', 'right elbow', 'right wrist',
         'left hip', 'left knee', 'left ankle', 'right hip', 'right knee', 'right ankle')
SPINE = ((0, 'sacrum'), (17, 'base of neck'), (25, 'base of skull'))


def read(path):
    view, rest, axis = {}, {}, {}
    with open(path, errors='replace') as log:
        for line in log:
            found = ROW.search(line)
            if not found:
                continue
            try:
                values = [float(x) for x in found.group(3).split()]
            except ValueError:
                continue
            frame = int(found.group(2))
            if found.group(1) == 'VIEW' and len(values) >= 3:
                view.setdefault(frame, values[:3])
            elif found.group(1) == 'REST' and len(values) >= 37:
                rest.setdefault(frame, values[1:37])
            elif found.group(1) == 'AXIS' and len(values) == 79:
                axis.setdefault(frame, values[1:])
    return view, rest, axis


def paths(view, rest, axis):
    """World position of every recorded point on every frame."""
    out = {}
    for frame, root in view.items():
        here = {'root': tuple(root)}
        if frame in rest:
            for k, name in enumerate(NAMES):
                r = rest[frame][3*k:3*k+3]
                here[name] = (root[0]+r[0], root[1]+r[1], root[2]+r[2])
        if frame in axis:
            for k, name in SPINE:
                r = axis[frame][3*k:3*k+3]
                here[name] = (root[0]+r[0], root[1]+r[1], root[2]+r[2])
        out[frame] = here
    return out


def snaps(points, limit):
    """Yield (frame, joint, cm) for each position step of limit cm or more."""
    def change(name, f):
        a, b, c = points[f-1].get(name), points[f].get(name), points[f+1].get(name)
        if not (a and b and c):
            return None
        return tuple(c[i]-2*b[i]+a[i] for i in range(3))
    found = {}
    for f in sorted(points):
        if any(g not in points for g in (f-1, f+1, f+2)):
            continue
        if len({g//SHOT for g in (f-1, f, f+1, f+2)}) > 1:
            continue                    # a cut between shots is not a snap
        for name in points[f]:
            first, second = change(name, f), change(name, f+1)
            if not first or not second:
                continue
            m1, m2 = math.hypot(*first), math.hypot(*second)
            if min(m1, m2) < limit:
                continue
            if sum(x*y for x, y in zip(first, second))/(m1*m2) < -.6:
                size = min(m1, m2)
                if f+1 not in found or size > found[f+1][1]:
                    found[f+1] = (name, size)
    for f in sorted(found):
        yield f, found[f][0], found[f][1]


def runaway(view, rest, axis, margin=20.0):
    """Yield (first, last, side, cm) for each run of frames with an ankle above its hip while she is upright."""
    run = None
    for frame in sorted(rest):
        row = rest[frame]
        upright = True
        if frame in axis:
            upright = axis[frame][3*25+2]-axis[frame][2] > 30.0
        else:
            upright = (row[2]+row[11])/2 > (row[20]+row[29])/2 + 30.0     # shoulders well above hips
        worst = None
        for side, hip, ankle in (('left', 6, 8), ('right', 9, 11)):
            over = row[3*ankle+2]-row[3*hip+2]
            if upright and over > margin and (worst is None or over > worst[1]):
                worst = (side, over)
        if worst and run and run[1] == frame-1 and run[2] == worst[0] and frame//SHOT == run[0]//SHOT:
            run = (run[0], frame, run[2], max(run[3], worst[1]))
        else:
            if run:
                yield run
            run = (frame, frame, worst[0], worst[1]) if worst else None
    if run:
        yield run


def by_station(items):
    table = {}
    for frame, name, size in items:
        table.setdefault(frame//SHOT, []).append((frame, name, size))
    return table


def describe(frame, name, size, single):
    when = frame/FPS
    place = f'frame {frame}' if single else f'route {frame//SHOT+1} frame {frame % SHOT} (film {int(when//60)}:{when % 60:05.2f})'
    return f'  {place}: {name} moves {size:.1f} cm between two frames and carries on'


def report(path, limit, baseline):
    view, rest, axis = read(path)
    if not view or not rest:
        print(f'{path}: no YARD_VIEW and YARD_REST rows')
        return 1
    single = max(view) < SHOT
    found = list(snaps(paths(view, rest, axis), limit))
    print(f'{path}: {len(found)} snap(s) of {limit:g} cm or more in {len(view)} frames')
    for item in found:
        print(describe(*item, single))
    wild = list(runaway(view, rest, axis))
    for first, last, side, over in wild:
        where = f'frames {first}-{last}' if single else f'route {first//SHOT+1} frames {first % SHOT}-{last % SHOT}'
        print(f'  {where}: {side} ankle up to {over:.0f} cm above its hip while she is upright FAILED: outside the leg\'s range')
    if baseline is None:
        return 1 if found or wild else 0
    old_view, old_rest, old_axis = read(baseline)
    old = by_station(snaps(paths(old_view, old_rest, old_axis), limit))
    new = by_station(found)
    failed = 0
    for station in sorted(set(old) | set(new)):
        a, b = old.get(station, []), new.get(station, [])
        worst_a = max((s for _, _, s in a), default=0.)
        worst_b = max((s for _, _, s in b), default=0.)
        worse = len(b) > len(a) or worst_b > worst_a+.5
        failed += worse
        print(f'route {station+1}: {len(a)} before, largest {worst_a:.1f} cm; {len(b)} now, largest {worst_b:.1f} cm'
              f'{" FAILED: more or larger snaps than the baseline" if worse else ""}')
    return 1 if failed or wild else 0


def self_test():
    def log(disturb):
        view, rest = {}, {}
        for f in range(120):
            view[f] = [2.0*f, 0.0, 0.0]
            row = [0.0]*36
            for k in range(12):
                row[3*k:3*k+3] = [5.0*math.sin(f/9.0+k), 10.0*(k % 2), 100.0-8.0*k]
            rest[f] = row
        disturb(view, rest)
        return list(snaps(paths(view, rest, {}), 2.0))

    def teleport(view, rest):
        for f in range(60, 120):
            rest[f][24] += 3.0          # left ankle steps 3 cm at frame 60 and stays there

    def contact(view, rest):
        for f in range(60, 120):
            rest[f][33] = rest[59][33] - 2.0*(f-59)     # right ankle stops in the world at frame 60

    def launch(view, rest):
        for f in range(60, 120):
            view[f][2] = 5.0*(f-59)     # the root leaves the floor at 300 cm/s
    assert log(lambda v, r: None) == []
    hit = log(teleport)
    assert len(hit) == 1 and hit[0][0] == 60 and hit[0][1] == 'left ankle' and abs(hit[0][2]-3.0) < .2, hit
    assert log(contact) == [], log(contact)
    assert log(launch) == [], log(launch)
    # A leg swung smoothly above the hip with the spine upright has no snap and must still be reported.
    view, rest = {}, {}
    for f in range(60):
        view[f] = [0.0, 0.0, 0.0]
        row = [0.0]*36
        for k in range(12):
            row[3*k+2] = (130.0, 105.0, 80.0, 130.0, 105.0, 80.0, 86.0, 49.0, 10.0, 86.0, 49.0, 10.0)[k]
        if 20 <= f < 40:
            row[3*11+2] = 86.0+30.0*math.sin(math.pi*(f-20)/20.0)+21.0
        rest[f] = row
    wild = list(runaway(view, rest, {}))
    assert len(wild) == 1 and wild[0][2] == 'right' and wild[0][0] == 20 and 49 < wild[0][3] < 52, wild
    print('self-test passed: a 3 cm step is found on its frame; a boot stopping on the floor '
          'and a take-off are not snaps; an ankle carried above its hip is reported')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('log', nargs='?')
    parser.add_argument('--limit', type=float, default=2.0, help='smallest step reported, in cm (default 2)')
    parser.add_argument('--baseline', help='an older log to compare with, station by station')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.log:
        parser.error('give a log or --self-test')
    return report(args.log, args.limit, args.baseline)


if __name__ == '__main__':
    sys.exit(main())
