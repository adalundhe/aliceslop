#!/usr/bin/env python3
"""Check a complete 16 s, 60 Hz dry Yard Quiet capture.

    python3 Tools/check-nell-quiet.py
    python3 Tools/check-nell-quiet.py AliceSlop/Saved/NellReviewQuiet.log
    python3 Tools/check-nell-quiet.py --self-test

The quiet state may borrow body phrases. Its gaze must remain independent
of those phrases and the lens. FIXATION reports world surface and socket
midpoint, then the smoothed target in skull space. LOOK reports Euler control
angles and the mean aim of the pair, before blink compensation. TUCK is
sparse. Its contact count covers the full hand collider, while its position
is the mean of the index and middle pads in cm relative to Nell. It does
not identify individual fingers, visible hairs or the final encoded pixels.
"""
import argparse
from collections import namedtuple
import math
from pathlib import Path
import re
import runpy
import sys

performance = runpy.run_path(str(Path(__file__).with_name('check-yard-performance.py')))
check = performance['check']
intervals = performance['intervals']
FPS, COUNT = 60, 960
MODES = ('rest', 'reflect', 'attend', 'settle')
HAIR = 1  # FOrraIdleGesture::Hair
Tuck = namedtuple('Tuck', 'contacts x y z')
SCHEMA = {
    **performance['SCHEMA'],
    'FIXATION': namedtuple('Fixation', 'piece x y z ox oy oz u v w'),
    'THOUGHT': namedtuple('Thought', 'mode calm x y subject'),
    'GESTURE': namedtuple('Gesture', 'kind blend x y'),
    'WATER': namedtuple('Water', 'film boots upper hem wet_reference'),
}


def read(lines):
    tables = {key: [] for key in SCHEMA}
    tucks = {}
    pattern = re.compile(r'\bYARD_(THOUGHT|GESTURE|LOOK|WATER|VIEW|TUCK|FIXATION)\b(.*)')
    for line in lines:
        check('NaNs found on Bounds' not in line and 'Ensure condition failed:' not in line, line)
        match = pattern.search(line)
        if not match:
            continue
        key, data = match.groups()
        frame, *fields = data.split()
        frame = int(frame)
        values = list(map(float, fields))
        if key == 'TUCK':
            check(0 <= frame < COUNT and frame not in tucks, f'invalid or duplicate TUCK f{frame}')
            check(len(values)==len(Tuck._fields) and all(map(math.isfinite,values)),line)
            tucks[frame] = Tuck(*values)
            continue
        check(frame == len(tables[key]), f'{key} expected f{len(tables[key])}, saw f{frame}')
        check(len(values) == len(SCHEMA[key]._fields) and all(map(math.isfinite, values)), line)
        tables[key].append(SCHEMA[key](*values))
    for key, series in tables.items():
        check(len(series) == COUNT, f'{key} has {len(series)}/{COUNT} frames')
    tables['TUCK'] = tucks
    return tables


def verify_tucks(gestures, tucks, report=True):
    # OrraArt emits only while Uses(1) is true. A positive envelope can
    # round to 0.000000 in GESTURE at either endpoint.
    spans = intervals(i for i,g in enumerate(gestures) if g.kind==HAIR)
    for i,t in tucks.items():
        check(i < len(gestures) and gestures[i].kind==HAIR, f'TUCK outside hair gesture at f{i}')
        # ND01 has 31,640 stations including the pinned ones.
        check(int(t.contacts)==t.contacts and 0 <= t.contacts <= 31640, f'invalid station count at f{i}')
        # The quiet camera holds the actor facing +X. Contact should occur
        # on the raised right side, never while the hand rests by the skirt.
        if t.contacts:
            check(gestures[i].blend>.72 and -16<t.x<24 and 3<t.y<27 and 132<t.z<175,
                  f'contact outside temple reach at f{i} {t}')
    complete = 0
    for start,end in spans:
        for i in range(start,end+1):
            check(i in tucks or (i in (start,end) and not gestures[i].blend),
                  f'missing TUCK at f{i}')
        frames = [i for i in range(start,end+1) if i in tucks]
        pads = [tucks[i][1:] for i in frames]
        steps = [tuple(b-a for a,b in zip(p,q)) for p,q in zip(pads,pads[1:])]
        # The current 3.08–3.45 s reach sweeps out from the waist in a
        # broad arc. Bound the frame derivatives, not one seed's path.
        for j,v in enumerate(steps):
            check(math.hypot(*v)*FPS < 360, f'tuck pad jump at f{frames[j+1]}')
            if j:
                check(math.dist(v,steps[j-1])*FPS**2 < 4500,
                      f'tuck velocity snap at f{frames[j+1]}')
        # A later choice may be cut short by the end of the film. Still
        # require at least one complete reach, stroke and release per take.
        if start==0 or end==len(gestures)-1:
            continue
        complete += 1
        check(len(frames)>2*FPS, f'truncated tuck {start}–{end}')
        check(pads[0][2]<100 and pads[-1][2]<100 and math.dist(pads[0],pads[-1])<15,
              f'hand failed to return after tuck {start}–{end}')
        raised = [tucks[i] for i in frames if gestures[i].blend>.985]
        check(len(raised)>FPS//4 and raised[0].x-raised[-1].x>3,
              f'missing rearward temple stroke {start}–{end}')
        hits = [i for i in frames if tucks[i].contacts>0]
        runs = intervals(hits)
        check(any(b-a+1>=FPS//10 for a,b in runs), f'no sustained groom contact {start}–{end}')
        check(hits[0]-start>=FPS//4 and end-hits[-1]>=FPS//4,
              f'missing free approach or release {start}–{end}')
        travel = sum(math.dist(tucks[i-1][1:],tucks[i][1:]) for i in hits)
        check(travel>1., f'hand frozen during contact {start}–{end}')
        if report:
            peak = int(max(tucks[i].contacts for i in hits))
            print(f'Hair tuck {start}–{end}, contact {runs}, peak {peak} stations, '
                  f'{travel:.2f} cm pad travel during contact, {(end-hits[-1])/FPS:.2f} s clear on return')
    check(complete, 'missing complete hair tuck')


def follow(targets, omega):
    """Convolve the hand cue with the step response of the neck spring."""
    increments = [q-p for p, q in zip([0., *targets], targets)]
    kernel = [1-(1+omega*i/FPS)*math.exp(-omega*i/FPS) for i in range(1, COUNT+1)]
    return [sum(d*k for d,k in zip(increments[i::-1], kernel)) for i in range(COUNT)]


def local_ray(yaw, pitch, roll, point, origin):
    # UE's rotated X, Y, Z axes, with positive pitch toward world +Z.
    y, p, r = map(math.radians, (yaw, pitch, roll))
    cy, sy, cp, sp, cr, sr = math.cos(y), math.sin(y), math.cos(p), math.sin(p), math.cos(r), math.sin(r)
    axes = ((cp*cy, cp*sy, sp),
            (sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp),
            (-cr*sp*cy-sr*sy, -cr*sp*sy+sr*cy, cr*cp))
    return tuple(sum(a*(b-c) for a,b,c in zip(axis,point,origin)) for axis in axes)


def optical_mean(x, y, z):
    # Compute the two rotations independently from the socket spacing.
    eyes = [(math.degrees(math.atan2(y+side*3.04519, x)),
             math.degrees(math.atan2(z-side*.015, math.hypot(x,y+side*3.04519)))) for side in (-1,1)]
    return tuple((a+b)*.5 for a,b in zip(*eyes))


def verify(rows, base, report=True):
    thoughts, look, water, view = (rows[k] for k in ('THOUGHT', 'LOOK', 'WATER', 'VIEW'))
    gestures = rows['GESTURE']
    verify_tucks(gestures, rows['TUCK'], report)
    # Evaluate ambient choices independently of a look at a hand. Measure
    # optical compensation against the actual combined aim below.
    ambient = [(t.x-g.x, t.y-g.y) for t,g in zip(thoughts, gestures)]
    hand_yaw = follow([.40*g.x for g in gestures], 6.)
    hand_nod = follow([.46*g.y for g in gestures], 5.2)
    yaw = [r.yaw-h for r,h in zip(look, hand_yaw)]
    starts, speeds, errors = [], [], []
    last_shift = -2*FPS
    for f, (t, r, w, v) in enumerate(zip(thoughts, look, water, view)):
        g = gestures[f]
        check(g.kind in range(4) and 0 <= g.blend <= 1, f'invalid gesture at f{f} {g}')
        check((g.kind != 0 or not any(g[1:])) and
              abs(g.x) <= 2.51 and -5.01 <= g.y <= .01, f'invalid hand aim at f{f} {g}')
        check(not any(w), f'non-dry exposure at f{f} {w}')
        target = rows['FIXATION'][f]
        check(target.piece >= 0 and t.subject == r.subject == 1000+target.piece,
              f'missing scene fixation at f{f} {t.subject}/{r.subject}')
        check(38 < math.dist(target[1:4],target[4:7]) < 3800, f'unreachable Yard surface at f{f}')
        check(t.calm == 1 and t.mode in range(4), f'quiet gaze lost at f{f} {t}')
        check(math.dist(v[:3], (-155, 0, 0)) < .001 and v.clearance == 1 and
              math.dist(v[3:6], view[0][3:6]) < .001, f'camera or actor moved at f{f}')
        check(97 <= r.source <= 288 and all(0 <= a <= 1 for a in (r.weight, *r[8:]))
              and r.effort < .01 and r.jaw < .25, f'non-resting controls at f{f} {r}')
        x, y = ambient[f]
        check(abs(x) <= 3.71 and -3.11 <= y <= .33, f'ambient gaze sweep at f{f} {x}/{y}')
        if not f or t.mode != thoughts[f-1].mode:
            starts.append(f)
            if not f:
                check(t.mode == 0 and t.x == t.y == 0, 'opening must be at rest')
            else:
                prev = int(thoughts[f-1].mode)
                check(t.mode in ((1, 2), (3,), (3,), (0,))[prev], f'illegal transition at f{f}')
                check(f-starts[-2] >= int(FPS*(3.6 if prev == 0 else 2.15))-1,
                      f'truncated {MODES[prev]} at f{f}')
        if f:
            speeds.append(FPS*math.dist(ambient[f], ambient[f-1]))
            if speeds[-1] >= .01:
                last_shift = f
            check(FPS*math.dist(g[2:], gestures[f-1][2:]) < 18., f'hand gaze snap at f{f}')
            check(FPS*math.dist(t[2:4], thoughts[f-1][2:4]) < 49., f'combined gaze snap at f{f}')
            check(math.dist(r[3:6], look[f-1][3:6])*FPS < 8., f'head snap at f{f}')
            if abs(r.source-look[f-1].source) > 1.:
                check(max(r.weight, look[f-1].weight) < .06, f'visible phrase splice at f{f}')
        # Rest may select another rest point. Time settling from the
        # measured shift, even if the mode stays the same throughout.
        if f-last_shift >= 1.8*FPS:
            check(abs(yaw[f]-base['yaw']-.34*x) < .02 and
                  abs(r.pitch+.34*r.breath-hand_nod[f]-base['pitch']-.47*y) < .02,
                  f'neck failed to take up or release the hand and quiet gaze at f{f}')
        # During a handoff angular acquisition and vergence have different
        # clocks. After settling, both must resolve the actual world point.
        expected = local_ray(r.yaw,r.pitch,r.roll,target[1:4],target[4:7])
        if f >= FPS and all(rows['FIXATION'][k][:4] == target[:4] for k in range(f-FPS,f)):
            # Common-axis drift is bounded at .16 by .085 degrees. It
            # rotates the binocular ray without changing focus distance.
            check(abs(math.hypot(*expected)-math.hypot(*target[7:])) < 1.,
                  f'world focus distance missed at f{f}')
            check(math.dist(expected,target[7:]) < .004*math.hypot(*expected)+.3,
                  f'world anchor missed at f{f}')
        error = math.dist(optical_mean(*target[7:]), (r.eye_yaw,r.eye_pitch))
        errors.append(error)
        check(error < .0012, f'binocular aim mismatch {error:.5f} deg at f{f}')
        check(abs(r.roll-base['roll']) < 1.26, f'excess tilt at f{f}')

    points = [p[1:4] for p in rows['FIXATION']]
    check(max(math.dist(p,points[0]) for p in points) > 8., 'frozen scene target')
    check(sum(a==b for a,b in zip(points,points[1:])) > 6*FPS, 'missing world-space holds')

    # Same hold and speed criteria as OrraTest, with an independent check
    # that multiple long holds are separated by real, eased eye movement.
    holds = intervals(i+1 for i, speed in enumerate(speeds) if speed < .01)
    shifts = intervals(i+1 for i, speed in enumerate(speeds) if speed >= .01)
    still = sum(b-a+1 for a, b in holds)
    check(still > .8*len(speeds) and sum(b-a+1 >= FPS for a,b in holds) >= 3,
          f'insufficient dwell {holds}')
    check(2 <= len(shifts) <= 8 and max(speeds) < 49 and all(b-a >= 2 for a,b in shifts),
          f'absent, sudden or repeated shifts {shifts}, peak {max(speeds):.2f} deg/s')
    check(any(t.mode == 3 for t in thoughts) and max(math.hypot(*a) for a in ambient) > 1.,
          'missing distinct thought and return')
    check(max(math.hypot(g.x,g.y) for g in gestures) > 1., 'missing hand-directed glance')

    # A body that stays frozen while only the eyes move can still pass
    # the sum above. At each sustained glance check the delayed neck share.
    responses = []
    for i in starts:
        t = thoughts[i]
        if t.mode not in (1, 2) or i+2*FPS >= COUNT:
            continue
        k = i+2*FPS
        dx = ambient[k][0]-ambient[i-1][0]
        if abs(dx) > .5:
            early = abs((yaw[i+round(.133*FPS)]-yaw[i-1])/dx)
            late = (yaw[k]-yaw[i-1])/dx
            check(early < .05 and .30 < late < .38, f'neck lead/follow at f{i}: {early:.3f}/{late:.3f}')
            responses.append(i)
    check(responses, 'missing sustained lateral glance with delayed neck follow')
    blinks = intervals(i for i,r in enumerate(look) if r.blink >= .5)
    check(any(a > 0 and b < COUNT-1 and max(r.blink for r in look[a:b+1]) > .9
              for a,b in blinks), f'no full blink and reopening {blinks}')
    for name, minimum in [('breath', .25), ('jaw', .01), ('lips', .025), ('weight', .65), ('source', 20.)]:
        trace = [getattr(r, name) for r in look]
        check(max(trace)-min(trace) > minimum, f'frozen {name}')
    if report:
        print(f'{COUNT} frames at {FPS} Hz, dry, fixed camera, living scene fixation')
        print('States', [(f, MODES[int(thoughts[f].mode)]) for f in starts])
        print(f'Ambient dwell {still/len(speeds):.1%}, shifts {shifts}, peak {max(speeds):.2f} deg/s')
        print(f'Neck follow {responses}, worst eye/head residual {max(errors):.5f} deg, blinks {blinks}')


def self_test(base):
    # Synthetic control trace distinct from the deterministic runtime seed.
    lines = []
    hand = [max(0., min(1., (i/FPS-.4)/.7, (3.2-i/FPS)/.8)) for i in range(COUNT)]
    def ease(t):
        t = min(1., max(0., t))
        return t*t*(3-2*t)
    tuck = [ease(i/FPS-11)*ease(14.3-i/FPS) for i in range(COUNT)]
    glance = [(-2*h+2.5*a, -5*h-.8*a) for h,a in zip(hand,tuck)]
    hand_yaw = follow([.40*x for x,y in glance], 6.)
    hand_nod = follow([.46*y for x,y in glance], 5.2)
    for f in range(COUNT):
        k = f*30./FPS
        mode = 0 if k < 120 or k >= 300 else 1 if k < 210 else 3
        def pulse(index):
            return max(0., min(1., (index-120)/8., (218-index)/8.))
        u = .5+.5*math.sin(.05*k)
        x, y = pulse(k)+glance[f][0], -2*pulse(k)+glance[f][1]
        neck = .34*pulse(k-12)+hand_yaw[f]
        nod = -.94*pulse(k-12)+hand_nod[f]-.34*u
        origin = (-150., 0., 155.)
        point = (1270., 1420.*math.tan(math.radians(x)), 155.+1420.*math.tan(math.radians(y-1.)))
        ray = local_ray(base['yaw']+neck,base['pitch']+nod,base['roll'],point,origin)
        for key, data in (
            ('FIXATION', (7, *point, *origin, *ray)),
            ('THOUGHT', (mode, 1, x, y, 1007)),
            ('GESTURE', (HAIR if tuck[f] else 2 if hand[f] else 0, hand[f]+tuck[f], *glance[f])),
            ('LOOK', (97+u*30, u, 1007, base['yaw']+neck, base['pitch']+nod, base['roll'],
                      *optical_mean(*ray), int(42 <= k <= 47),
                      .03+.03*u, .44-.08*u, u, 0)),
            ('WATER', (0, 0, 0, 0, 0)), ('VIEW', (-155, 0, 0, 24, 0, 151, 1))):
            lines.append(f'LogTemp: Display: YARD_{key} {f} '+' '.join(map(str, data)))
        if tuck[f]:
            a = tuck[f]
            x = -5+a*(12-10*ease(f/FPS-12.1))
            contacts = 7 if 12.5 <= f/FPS <= 13. else 0
            lines.append(f'YARD_TUCK {f} {contacts} {x} {28-13*a} {74+80*a}')
    rows = read(lines)
    verify(rows, base, False)
    tucks = rows['TUCK']
    mid = round(12.7*FPS)
    for label,corrupt in (
        ('lost collider', {i:t._replace(contacts=0.) for i,t in tucks.items()}),
        ('one-frame touch', {i:t._replace(contacts=float(i==mid)) for i,t in tucks.items()}),
        ('missing pad', {i:t for i,t in tucks.items() if i!=mid}),
        ('fractional stations', {**tucks, mid:tucks[mid]._replace(contacts=1.25)}),
        ('no return', {i:tucks[13*FPS]._replace(contacts=0.) if i>13*FPS else t for i,t in tucks.items()}),
        ('stuck contact', {i:t._replace(contacts=7.) if i>mid else t for i,t in tucks.items()}),
        ('pad jump', {**tucks, mid:tucks[mid]._replace(y=24.)}),
        ('wrong hand', {i:t._replace(y=-t.y) for i,t in tucks.items()}),
        ('outside gesture', {**tucks, 20:tucks[mid]}),
        ('no stroke', {i:t._replace(x=0.) for i,t in tucks.items()})):
        try:
            verify_tucks(rows['GESTURE'],corrupt,False)
        except ValueError:
            continue
        raise ValueError('accepted tuck with '+label)
    for key, changes in [('THOUGHT', dict(subject=0)), ('THOUGHT', dict(calm=0)),
                         ('THOUGHT', dict(mode=2)), ('LOOK', dict(source=280)),
                         ('LOOK', dict(subject=2)), ('LOOK', dict(eye_pitch=3.)),
                         ('GESTURE', dict(y=-5.)), ('GESTURE', dict(blend=1.)),
                         ('WATER', dict(hem=.00001)), ('WATER', dict(wet_reference=1)),
                         ('VIEW', dict(cx=25)), ('FIXATION',dict(piece=-1)), ('FIXATION',dict(w=0))]:
        old = rows[key][round(FPS*4.8)]
        rows[key][round(FPS*4.8)] = old._replace(**changes)
        try:
            verify(rows, base, False)
        except ValueError:
            pass
        else:
            raise ValueError(f'negative probe accepted {key} {changes}')
        rows[key][round(FPS*4.8)] = old
    # A gaze sum can be correct even when only the eyes follow the hand.
    frozen = [r._replace(pitch=r.pitch-d, eye_pitch=r.eye_pitch+d)
              for r,d in zip(rows['LOOK'],hand_nod)]
    try:
        verify(dict(rows, LOOK=frozen), base, False)
    except ValueError:
        pass
    else:
        raise ValueError('accepted frozen neck during a hand-directed glance')
    for channel in ('blink', 'weight', 'breath', 'source', 'jaw', 'lips'):
        frozen = [r._replace(**{channel: getattr(rows['LOOK'][0], channel)}) for r in rows['LOOK']]
        try:
            verify(dict(rows, LOOK=frozen), base, False)
        except ValueError:
            continue
        raise ValueError(f'accepted frozen {channel}')
    duplicate = next(line for line in lines if 'YARD_TUCK ' in line)
    for bad in (lines[:-1], lines+[lines[-1]], lines+[duplicate],
                [lines[0].replace(' 7 ', ' nan ')]+lines[1:]):
        try:
            read(bad)
        except ValueError:
            continue
        raise ValueError('accepted incomplete, duplicate or non-finite log')
    print('Quiet control tests passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', nargs='?', type=Path, default=performance['ROOT']/'Saved/NellYardQuiet.log')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    try:
        base = {key: v[0] for key, v in performance['blender_curves']().items()}
        if args.self_test:
            self_test(base)
        else:
            with args.log.open(errors='replace') as source:
                lines=source.readlines()
            verify(read(lines), base)
            series={95735:[],68793:[]}
            for line in lines:
                if 'YARD_MEMBRANE ' not in line: continue
                frame, count, weight, peak=line.split('YARD_MEMBRANE ')[1].split()
                values=series[int(count)]
                check(int(frame)==len(values) and float(weight)==0., 'Missing or recorded quiet expression')
                check(math.isfinite(float(peak)) and float(peak)>=0., 'Invalid membrane solve')
                values.append(float(peak))
            for n,values in series.items():
                check(len(values)==COUNT and max(values)-min(values)>.00001, f'Frozen membrane {n}')
                print(f'{n} sites, live displacement {min(values):.5f} to {max(values):.5f} mm')
    except (ValueError, OSError) as exc:
        sys.exit(f'Quiet check failed: {exc}')
