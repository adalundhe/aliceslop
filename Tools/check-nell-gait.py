#!/usr/bin/env python3
"""Check that Nell's arms swing with the opposite leg in a recorded walk.

Reads the final joint chains (YARD_REST) and actor position (YARD_VIEW) from
a Yard course, station or context log at 60 Hz. For every span of steady
ground travel it compares each wrist, relative to its shoulder, with each
ankle, relative to its hip, along the direction of travel. In human walking
and running an arm goes forward with the opposite leg. A positive same-side
correlation is a pacing gait and fails. A span ends where she leaves the
ground, so the arms of a jump are never judged as a stride.

At a walk it also compares the upper body with the hips. The hips may swing
widely. The base of the neck and the base of the skull, from the fitted spine
(YARD_AXIS), must stay within a share of the sideways travel of the hip
sockets, and the sternum must stay close to level (YARD_TRUNK). The reference
walk and a filmed walker are recorded in Nell-Movement.md.

When a walk ends in a stop it follows both ankles to rest. A boot that
reaches forward and is then drawn back as it lands fails, and so does a
planted boot that is dragged along the floor (YARD_PLANT, when recorded).

The report also lists how quickly each walk reached its pace and how quickly
it stopped. Those two lines are measurements for review. They do not fail.

    python3 -B Tools/check-nell-gait.py AliceSlop/Saved/NellReviewStation3.log --require-walk
    python3 -B Tools/check-nell-gait.py --self-test

Joint positions are final rendered chains with the actor position removed.
They say nothing about sleeves, the sword, the buckler or the skirt. Inspect
those in the film.
"""
import argparse
import math
import re
import sys

FPS = 60.0
SHOT = 480          # course stations are cut every 480 frames
CHAINS = ('left arm', 'right arm', 'left leg', 'right leg')
ROW = re.compile(r'YARD_(REST|VIEW|AXIS|TRUNK|PLANT) (\d+) (.*)$')
WALK = 150.0        # cm/s, the fastest pace still treated as a walk
NECK, SKULL = 17, 25    # fitted spine points at the base of the neck and skull


def read(path):
    rest, view = {}, {}
    AXIS.clear()
    TRUNK.clear()
    PLANT.clear()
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
            if found.group(1) == 'REST' and len(values) >= 37:
                rest.setdefault(frame, values[1:37])
            elif found.group(1) == 'VIEW' and len(values) >= 3:
                view.setdefault(frame, values[:3])
            elif found.group(1) == 'AXIS' and len(values) == 79:
                AXIS.setdefault(frame, values[1:])
            elif found.group(1) == 'TRUNK' and len(values) == 16:
                TRUNK.setdefault(frame, values)
            elif found.group(1) == 'PLANT' and len(values) == 3:
                PLANT[frame, int(values[0])] = math.hypot(values[1], values[2])
    frames = sorted(set(rest) & set(view))
    return frames, rest, view


AXIS, TRUNK, PLANT = {}, {}, {}


def drawn_back(travel):
    """How far a boot ends behind the furthest point it reached, in cm."""
    return max(travel) - travel[-1]


def halt(span, rest, view, settle=100):
    """Both ankles from the last steady frame to rest, along the old heading."""
    ux, uy = span['heading']
    frames = [f for f in range(span['last'], span['last']+settle)
              if f in rest and f in view and f//SHOT == span['last']//SHOT]
    if len(frames) < 30:
        return None
    here = view[frames[-1]]
    before = view[frames[-6]]
    if math.hypot(here[0]-before[0], here[1]-before[1]) > .05:
        return None                     # she did not come to rest in this shot
    result = dict(back=[], drag=None, frames=(frames[0], frames[-1]))
    for chain in (2, 3):
        travel = []
        for f in frames:
            ankle = joint(rest[f], chain, 2)
            travel.append((view[f][0]+ankle[0])*ux + (view[f][1]+ankle[1])*uy)
        result['back'].append(drawn_back(travel))
    drags = [(PLANT[f, leg], f) for f in frames for leg in (2, 3) if (f, leg) in PLANT]
    if drags:
        result['drag'] = max(drags)
    return result


def sway(span, rest):
    """Sideways travel of hips, neck and skull across the direction of travel."""
    frames = [f for f in range(span['first'], span['last']+1) if f in AXIS and f in TRUNK and f in rest]
    if len(frames) < 60:
        return None
    ux, uy = span['heading']

    def across(v):
        return -v[0]*uy + v[1]*ux

    def travel(values):
        return max(values) - min(values)
    hips = travel([(across(joint(rest[f], 2, 0)) + across(joint(rest[f], 3, 0)))/2 for f in frames])
    neck = travel([across(AXIS[f][3*NECK:3*NECK+3]) for f in frames])
    skull = travel([across(AXIS[f][3*SKULL:3*SKULL+3]) for f in frames])
    roll = [TRUNK[f][11] for f in frames]
    return dict(hips=hips, neck=neck, skull=skull, tilt=travel(roll)/2)


def joint(row, chain, index):
    at = 9*chain + 3*index
    return row[at:at+3]


def correlation(a, b):
    n = len(a)
    mean_a, mean_b = sum(a)/n, sum(b)/n
    ab = sum((x-mean_a)*(y-mean_b) for x, y in zip(a, b))
    aa = sum((x-mean_a)**2 for x in a)
    bb = sum((y-mean_b)**2 for y in b)
    return ab/math.sqrt(aa*bb) if aa > 0 and bb > 0 else 0.0


def analyse(frames, rest, view, low=60.0, high=620.0, tolerance=.08, least=100, climb=30.0, level=2.0):
    """Yield one record per steady travel span that never crosses a cut or a flight."""
    speed, rise = {}, {}
    for frame in frames:
        before, after = frame-1, frame+1
        if before in view and after in view and before//SHOT == after//SHOT:
            dx = view[after][0]-view[before][0]
            dy = view[after][1]-view[before][1]
            speed[frame] = (dx*FPS/2, dy*FPS/2)
            rise[frame] = (view[after][2]-view[before][2])*FPS/2
    spans, run = [], []
    for frame in frames:
        v = speed.get(frame)
        pace = math.hypot(*v) if v else 0.0
        # The root height is the sole point. It only changes off the ground.
        afoot = v is not None and low <= pace <= high and abs(rise[frame]) <= climb
        steady = afoot
        if steady and run:
            first = math.hypot(*speed[run[0]])
            steady = (frame == run[-1]+1 and frame//SHOT == run[0]//SHOT
                      and abs(pace-first) <= tolerance*first
                      and abs(view[frame][2]-view[run[0]][2]) <= level)
            if not steady:
                spans.append(run)
                run = [frame] if afoot else []
                continue
        if steady:
            run.append(frame)
        elif run:
            spans.append(run)
            run = []
    if run:
        spans.append(run)
    for span in spans:
        if len(span) < least:
            continue
        vx = sum(speed[f][0] for f in span)/len(span)
        vy = sum(speed[f][1] for f in span)/len(span)
        pace = math.hypot(vx, vy)
        ux, uy = vx/pace, vy/pace
        series = []
        for chain in range(4):
            values = []
            for f in span:
                root, tip = joint(rest[f], chain, 0), joint(rest[f], chain, 2)
                values.append((tip[0]-root[0])*ux + (tip[1]-root[1])*uy)
            series.append(values)
        yield dict(first=span[0], last=span[-1], pace=pace, series=series, heading=(ux, uy),
                   own=(correlation(series[0], series[2]), correlation(series[1], series[3])),
                   across=(correlation(series[0], series[3]), correlation(series[1], series[2])),
                   swing=tuple(max(s)-min(s) for s in series))


def transitions(frames, view, span):
    """Seconds from first movement to 90% of pace, and from last pace to rest."""
    def pace_at(frame):
        before, after = frame-1, frame+1
        if before in view and after in view and before//SHOT == after//SHOT:
            return math.hypot(view[after][0]-view[before][0], view[after][1]-view[before][1])*FPS/2
        return None
    start = stop = None
    frame = span['first']
    while frame-1 in view and (frame-1)//SHOT == span['first']//SHOT and (pace_at(frame-1) or 0) >= 1.0:
        frame -= 1
    reach = frame
    while reach <= span['last'] and (pace_at(reach) or 0) < .9*span['pace']:
        reach += 1
    if (pace_at(frame-1) is not None and pace_at(frame-1) < 1.0) or frame % SHOT <= 1:
        start = (reach-frame)/FPS
    frame = span['last']
    while frame+1 in view and (frame+1)//SHOT == span['last']//SHOT and (pace_at(frame+1) or 0) >= 1.0:
        frame += 1
    leave = frame
    while leave >= span['first'] and (pace_at(leave) or 0) < .9*span['pace']:
        leave -= 1
    if pace_at(frame+1) is not None and pace_at(frame+1) < 1.0:
        stop = (frame-leave)/FPS
    return start, stop


def report(path, require_walk, limit, share, level):
    frames, rest, view = read(path)
    if not frames:
        print(f'{path}: no YARD_REST and YARD_VIEW rows')
        return 1
    failed = found = 0
    for span in analyse(frames, rest, view):
        found += 1
        start, stop = transitions(frames, view, span)
        ok = max(span['own']) <= limit and min(span['across']) >= -limit
        failed += not ok
        print(f"frames {span['first']}-{span['last']} at {span['pace']:.0f} cm/s: "
              f"arm against own leg {span['own'][0]:+.2f} left, {span['own'][1]:+.2f} right; "
              f"against opposite leg {span['across'][0]:+.2f} left, {span['across'][1]:+.2f} right; "
              f"wrist swing {span['swing'][0]:.1f} and {span['swing'][1]:.1f} cm "
              f"{'ok' if ok else 'FAILED: arms swing with the same-side leg'}")
        body = sway(span, rest) if span['pace'] <= WALK else None
        if body:
            quiet = (body['neck'] <= share*body['hips'] and body['skull'] <= share*body['hips']
                     and body['tilt'] <= level)
            failed += not quiet
            print(f"    side to side: hips {body['hips']:.1f} cm, base of neck {body['neck']:.1f} cm, "
                  f"base of skull {body['skull']:.1f} cm; sternum tilts {body['tilt']:.1f} deg each way "
                  f"{'ok' if quiet else 'FAILED: the upper body sways with the hips'}")
        elif span['pace'] <= WALK:
            print('    side to side: no YARD_AXIS and YARD_TRUNK rows in this span, not checked')
        ending = halt(span, rest, view) if span['pace'] <= WALK else None
        if ending:
            dragged = ending['drag'] is not None and ending['drag'][0] > 1.
            pulled = max(ending['back']) > 2.
            failed += dragged or pulled
            drag = 'not recorded' if ending['drag'] is None else f"{ending['drag'][0]:.2f} cm at frame {ending['drag'][1]}"
            print(f"    stop, frames {ending['frames'][0]}-{ending['frames'][1]}: boots end {ending['back'][0]:.1f} and "
                  f"{ending['back'][1]:.1f} cm behind their furthest reach; planted boot dragged {drag} "
                  f"{'ok' if not (dragged or pulled) else 'FAILED: a boot is drawn back or dragged at the stop'}")
        timing = []
        if start is not None:
            timing.append(f'reached 90% of pace {start:.2f} s after first movement')
        if stop is not None:
            timing.append(f'came to rest {stop:.2f} s after leaving it')
        if timing:
            print('    for review, not a failure: ' + ', '.join(timing))
    if not found:
        print(f'{path}: no steady travel of {100/FPS:.1f} s or longer')
        return 1 if require_walk else 0
    print(f'{found} steady span(s), {failed} failed')
    return 1 if failed else 0


def self_test():
    def fake(same_side):
        frames, rest, view = [], {}, {}
        for f in range(300):
            phase = 2*math.pi*f/69.0
            x = 118.0*f/FPS
            left_leg, right_leg = 30*math.sin(phase), -30*math.sin(phase)
            sign = 1 if same_side else -1
            left_arm, right_arm = sign*10*math.sin(phase), -sign*10*math.sin(phase)
            row = []
            for chain, reach in enumerate((left_arm, right_arm, left_leg, right_leg)):
                side = -15 if chain % 2 == 0 else 15
                top = 130 if chain < 2 else 85
                row += [0, side, top, reach/2, side, top-30, reach, side, top-60]
            frames.append(f)
            rest[f] = row
            view[f] = [x, 0.0, 0.0]
        return frames, rest, view
    good = list(analyse(*fake(False)))
    bad = list(analyse(*fake(True)))
    assert len(good) == 1 and len(bad) == 1, (len(good), len(bad))
    assert max(good[0]['own']) < -.9 and min(good[0]['across']) > .9, good[0]
    assert min(bad[0]['own']) > .9 and max(bad[0]['across']) < -.9, bad[0]
    assert abs(good[0]['pace']-118) < 1
    # A jump in the middle of a run at one ground speed. The arms of the
    # flight must not be judged as a stride, and no span may cross it.
    frames, rest, view = fake(False)
    for f in range(130, 171):
        view[f][2] = 97.5*math.sin(math.pi*(f-130)/40.0)
        for chain in (0, 1):
            rest[f][9*chain+6] = 30.0
    leap = list(analyse(frames, rest, view))
    assert len(leap) == 2 and leap[0]['last'] < 131 and leap[1]['first'] > 169, [(x['first'], x['last']) for x in leap]
    assert all(max(x['own']) < -.9 for x in leap), [x['own'] for x in leap]
    for f in range(130, 171):
        view[f][2] = 0.0
    assert max(next(analyse(frames, rest, view))['own']) > -.9
    # The hips swing 12 cm in both. One upper body follows them, one stays.
    frames, rest, view = fake(False)
    for follows, expected in ((.8, False), (.2, True)):
        AXIS.clear()
        TRUNK.clear()
        for f in frames:
            lean = math.sin(2*math.pi*f/69.0 + math.pi/2)
            for chain in (2, 3):
                rest[f][9*chain+1] = (-9 if chain == 2 else 9) + 6*lean
            AXIS[f] = sum(([0.0, 6*follows*lean, 95.0 + 1.8*k] for k in range(26)), [])
            TRUNK[f] = [0.0]*11 + [(1-expected)*3.0*lean] + [0.0]*4
        span = next(analyse(frames, rest, view))
        body = sway(span, rest)
        quiet = body['neck'] <= .35*body['hips'] and body['skull'] <= .35*body['hips'] and body['tilt'] <= 1.5
        assert abs(body['hips']-12) < .2 and quiet == expected, (body, expected)
    assert drawn_back([0, 12, 24, 33.6, 30, 26]) > 7 and drawn_back([0, 12, 24, 26, 26]) == 0
    print('self-test passed: opposed arms accepted, same-side arms rejected; a flight ends the span; '
          'a quiet upper body accepted, one that sways with the hips rejected; '
          'a boot drawn back at the stop is measured')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('log', nargs='?')
    parser.add_argument('--require-walk', action='store_true',
                        help='fail when the log has no steady travel to examine')
    parser.add_argument('--limit', type=float, default=-.5,
                        help='largest accepted same-side correlation (default -0.5)')
    parser.add_argument('--share', type=float, default=.35,
                        help='largest sideways travel of neck and skull against the hips at a walk (default 0.35)')
    parser.add_argument('--level', type=float, default=1.5,
                        help='largest sternum tilt each way at a walk, in degrees (default 1.5)')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.log:
        parser.error('give a log or --self-test')
    return report(args.log, args.require_walk, args.limit, args.share, args.level)


if __name__ == '__main__':
    sys.exit(main())
