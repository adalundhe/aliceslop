#!/usr/bin/env python3
"""Compare the standing Yard figure to the evaluated Blender Listening take.

    python3 Tools/check-nell-idle.py --self-test
    python3 Tools/check-nell-idle.py [AliceSlop/Saved/NellYardListening.log]
    python3 Tools/check-nell-idle.py --walk [AliceSlop/Saved/NellYardWalk.log]

All comparisons are in cm, facing +X. REST measures final scene components
relative to the actor. JOINT reports pre-floor world markers rounded to .01 cm.
This checks wrists, hand orientation, solved finger bends, gaze and foot placement.
"""
import argparse
import json
import math
from pathlib import Path
import re
import runpy
import sys

# Reuse the independent packed Blender facial curve decoder and clock checks.
face = runpy.run_path(str(Path(__file__).with_name('check-yard-performance.py')))
ROOT = face['ROOT']
check = face['check']
NAMES = 'L.shoulder L.elbow L.wrist R.shoulder R.elbow R.wrist L.hip L.knee L.ankle R.hip R.knee R.ankle'.split()
# Shoulder -> elbow -> wrist and hip -> knee -> ankle offsets from the cast.
LINKS = [((-2.88, sign*6.165, -27.9), (11.895, sign*4.758, -19.032)) for sign in (-1, 1)]
LINKS += [((1.2, 0., -36.7), (-2., 0., -39.3))]*2
HAND = json.loads((ROOT.parent/'Art/Anatomy/NellHand.json').read_text())
PASSIVE = [HAND['flexors'][name][-1]*.55 for name in ('Base', 'Middle', 'Tip')]


def cross(a, b):
    x, y, z = a[:3]
    i, j, k = b[:3]
    return (y*k-z*j, z*i-x*k, x*j-y*i)


def rotate(q, p):
    v = cross(q, p)
    return tuple(x+2*(q[3]*y+z) for x, y, z in zip(p, v, cross(q, v)))


def angle(a, b):
    cosine = sum(x*y for x, y in zip(a, b))/math.hypot(*a)/math.hypot(*b)
    return math.degrees(math.acos(max(-1., min(1., cosine))))


def source():
    data = (ROOT/'Source/AliceSlop/OrraNightIdle.h').read_text()
    poses = []
    error = 0.
    for row in data.splitlines():
        if not row.strip().startswith('{FVector('):
            continue
        def groups(kind):
            return [tuple(map(float, s.split(','))) for s in re.findall(kind+r'\(([^)]+)\)', row)]
        v, q = groups('FVector'), groups('FQuat')
        check(len(v) == 15 and len(q) == 14 and all(abs(math.hypot(*a)-1.) < 1.e-6 for a in q)
              and all(math.isfinite(x) for p in v for x in p), 'Invalid Blender pose')
        markers, tips = [], []
        for limb, (j, k) in enumerate(((1, 2), (8, 8), (4, 5), (11, 11))):
            p = v[j]
            markers.append(p)
            for i, link in enumerate(LINKS[limb]):
                d = rotate(q[k+i], link)
                p = tuple(x+y for x, y in zip(p, d))
                error = max(error, math.dist(p, v[j+1+i]))
                markers.append(p)
            if limb < 2:
                tips.append(angle(d, rotate(q[k+2], (3.4, 0., -10.))))
        # Finger is the final driver response. Raw is a second block of
        # direct inputs and must never be summed into this reference.
        digits = list(map(float, re.findall(r'([-e+.\d]+)f\b', row)))
        check(len(digits) == 80 and all(abs(x) <= 1. for x in digits), 'Missing Finger / Raw data')
        output = tuple(digits[side*40+d*4+j] for side in range(2) for d in range(1, 5) for j in range(3))
        # Each wrist's extension about its local axis drives passive curl.
        # Project the hand's forward vector onto the forearm's up vector.
        wrist = []
        for k in (3, 9):
            up, forward = rotate(q[k], (0., 0., 1.)), rotate(q[k+1], (1., 0., 0.))
            pitch = math.degrees(math.asin(sum(a*b for a, b in zip(up, forward))))
            wrist.append(max(-1., min(1., pitch/48.)))
        poses.append((markers, tips, output, wrist))
    check(len(poses) == 192 and error < .003, f'Blender FK error {error:.5f} cm across {len(poses)} poses')
    for j in (0, 2, 3, 5, 6, 9):
        check(max(math.dist(row[0][j], poses[0][0][j]) for row in poses) > 1., f'Frozen source {NAMES[j]}')
    check(max(row[2][1]-poses[0][2][1] for row in poses) > .1, 'Missing left index fidget')
    print(f'Blender 97–288, maximum FK residual {10*error:.5f} mm')
    return poses


def sample(poses, look):
    # Interpolate the independent FK positions. Positional tolerances
    # include the slight arc from interpolating rotations in the runtime.
    t = look.source-97.
    check(0. <= t <= 191. and 0. <= look.weight <= 1., 'Invalid source time or blend')
    keys = [poses[min(191, max(0, int(t)+offset))] for offset in (-1, 0, 1, 2)]
    def blend(base, p, a, b, n):
        value = face['interpolate'](p, a, b, n, t-int(t))
        return base+look.weight*(value-base)
    def interpolate(base, *channels):
        return tuple(map(blend, base, *channels))
    positions, tips, digits, wrists = zip(*keys)
    wrist = interpolate(poses[0][3], *wrists)
    # Between phrases, the recorded flexors yield to passive wrist
    # tension. The direct Blender sliders for this take are all zero.
    passive = [extension*gain for extension in wrist for _ in range(4) for gain in PASSIVE]
    return (list(map(interpolate, poses[0][0], *positions)), interpolate(poses[0][1], *tips),
            interpolate(passive, *digits))


def read(path, count):
    look, view = face['read_log'](path, count)
    tables = {key: {} for key in ('REST', 'JOINT', 'HIPS', 'SOLE')}
    for line in path.read_text(errors='replace').splitlines():
        m = re.search(r'\bYARD_(REST|JOINT|HIPS|SOLE) (\d+) (.*)', line)
        if not m:
            continue
        kind, f = m[1], int(m[2])
        values = list(map(float, m[3].split()))
        check(len(values) == dict(REST=37, JOINT=13, HIPS=2, SOLE=5)[kind]
              and all(map(math.isfinite, values)) and f in range(count), line)
        key = f
        if kind == 'JOINT':
            mode, limb, *values = values
            check(mode == 0 and limb in range(4), line)
            key = (f, int(limb))
        check(key not in tables[kind], f'Duplicate {kind} {key}')
        tables[kind][key] = values
    for key, rows in tables.items():
        expected = count*(4 if key == 'JOINT' else 1)
        check(len(rows) == expected, f'{len(rows)} of {expected} {key} entries')
    measured, alpha, tips = [], [], []
    for f, camera in enumerate(view):
        weight, *coords = tables['REST'][f]
        check(0. <= weight <= 1., f'Invalid seating alpha f{f}')
        alpha.append(weight)
        width, lift = tables['HIPS'][f]
        check(abs(width-17.6) < .001, f'Hip separation f{f}')
        joints = [coords[i:i+3] for i in range(0, 36, 3)]
        check(abs(math.dist(joints[6], joints[9])-width) < .001, f'Socket separation f{f}')
        # Check final endpoints in the fitted figure before removing its shared lift.
        angles = []
        for limb in range(4):
            row = tables['JOINT'][f, limb]
            expected = [v-o for v, o in zip(row[5:8], camera[:3])]
            expected[2] += lift
            check(math.dist(expected, joints[3*limb+2]) < .011,
                  f'Final component and solver diverged at {NAMES[3*limb+2]} f{f}')
            angles.append(row[1])
        for p in joints:
            p[2] -= lift
        measured.append(joints)
        tips.append(angles[:2])
    return look, view, tables['SOLE'], measured, alpha, tips


def compare(frames, expected, measured, alpha, tips, report=True):
    # The two-link leg solve may redirect a knee when the outsole meets
    # the deck. Arm coordinates must stay true to the recorded performance.
    check(all(alpha[f] >= .99999 for f in frames), 'Legacy pose takeover during standing')
    failures = []
    for j, name in enumerate(NAMES):
        worst, at = max((math.dist(measured[f][j], expected[f][0][j]), f) for f in frames)
        limit = (.005, .015, .025, .005, .015, .025, .075, .55, .12, .075, .55, .12)[j]
        if report:
            print(f'  {name:11} max {worst*10:7.3f} mm f{at}')
        if worst > limit:
            failures.append(f'{name} drift {10*worst:.3f} mm f{at}')
        if j in (8, 11):
            drift = max(math.dist(measured[f][j], measured[frames[0]][j]) for f in frames)
            if report:
                print(f'    displacement from first plant {10*drift:.3f} mm')
            if drift > .09:
                failures.append(f'{name} moved {10*drift:.3f} mm while planted')
    for side in (0, 1):
        err, at = max((abs(tips[f][side]-expected[f][1][side]), f) for f in frames)
        if err > .05:
            failures.append(f'Hand {side} angular drift {err:.3f} degrees f{at}')
    check(not failures, ', '.join(failures))


def check_digits(frames, expected, digits, report=True, limit=.00025):
    for side in range(2):
        err, f, index = max((abs(digits[i, side][j]-expected[i][2][side*12+j]), i, j)
                            for i in frames for j in range(12))
        if report:
            print(f'Hand {side} maximum solved bend error {err:.6f} over {len(frames)} samples')
        check(err < limit, f'Finger response error {err:.6f} side {side} finger {1+index//3} joint {index%3} f{f}')


def hands(path, count, frames, look, expected):
    digits = {}
    for f, side, rest in re.findall(r'\bYARD_DIGITS (\d+) ([01]) (.*)', path.read_text(errors='replace')):
        key = (int(f), int(side))
        values = tuple(map(float, rest.split()))
        check(key[0] < count and key not in digits and len(values) == 12 and all(abs(x) <= 1. for x in values),
              f'Invalid or duplicate DIGITS {key}')
        digits[key] = values
    check(len(digits) == 2*count, f'{len(digits)} of {2*count} DIGITS entries')
    full = [i for i in frames if look[i].weight == 1.]
    check(len(full) >= min(450, len(frames)), 'Insufficient full-weight finger samples')
    check_digits(full, expected, digits)
    # The nonlinear closure lead c*x*(1-x) on a blended input departs
    # from the blend of the outputs by c*x²*w*(1-w). Here c <= .43 and
    # x <= .224, giving at most .0054, plus wrist angle interpolation.
    partial = [i for i in frames if look[i].weight < 1.]
    if partial:
        check_digits(partial, expected, digits, limit=.006)


def check_live(look):
    # Demand a release, a quiet wait and a new phrase. Restarting a clock
    # at frame 97 with full weight would otherwise match the source exactly.
    tail = look[480:]
    quiet = [i for i, r in enumerate(tail) if r.weight < .015]
    check(quiet and max(r.weight for r in tail[quiet[0]:]) > .65, 'No live release and return')
    entries = [i for i in range(480, len(look)) if abs(look[i].source-look[i-1].source) > 2]
    check(entries and all(max(look[i].weight, look[i-1].weight) < .06 for i in entries),
          'Displayed hard rewind or missing phrase selection')
    check(any(abs(r.source-(97+.4*i)) > 5 for i, r in enumerate(tail) if r.weight > .6),
          'Opening phrase replayed on an 8 s loop')
    for key, limit in [('eye_yaw', .5), ('yaw', .5), ('breath', .15)]:
        values = [getattr(r, key) for r in tail]
        check(max(values)-min(values) > limit, f'Frozen live {key}')
    print('New live phrase entries', [(i, look[i].source) for i in entries])


def verify(poses, path, walk):
    count = 720
    look, view, sole, measured, alpha, tips = read(path, count)
    expected = [sample(poses, r) for r in look]
    if walk:
        frames = list(range(30))
        check(max(alpha[95:420]) < .02 and alpha[-1] > .9, 'Walk did not release or return to rest')
        check(sole[479][2] == 0. and look[479].weight > .7, 'Walk did not stop and reacquire focus')
        check(all(sole[i][2] == 0. and -.03 <= sole[i][0] <= .17 and sole[i][1] >= 0.
                  for i in range(470, 720)), 'Unstable ground contact at walk stop')
        print(f'Walk return alpha {alpha[-1]:.4f}, source weight {look[-1].weight:.4f}')
        for i in range(480, count):
            check(alpha[i]>.999, f'Lost supported stance at {i}')
            for j in (0, 1, 2, 3, 4, 5):
                dist=math.dist(measured[i][j],expected[i][0][j])
                check(dist<.05, f'Post-walk {NAMES[j]} off track at {i}, {dist:.4f} cm')
        for j in (2, 5, 8, 11):
            dist = math.dist(measured[-1][j], expected[-1][0][j])
            print(f'  {NAMES[j]} residual while settling {dist:.3f} cm')
            check(dist < (3 if j in (2, 5) else 4), f'Walk did not return to {NAMES[j]}')
    else:
        frames = list(range(count))
        curves, pure = face['reference'](look, 60, count, path)
        face['gestures'](look, curves, pure, 60)
        check_live(look)
    check(all(math.dist(view[f][:3], view[0][:3]) < .001 and sole[f][2] == 0.
              and -.03 <= sole[f][0] <= .17 and sole[f][1] >= 0 for f in frames),
          'Lost ground contact or moved the root during standing')
    print(f'{path.name}: {len(frames)} standing samples, actor-space FK errors')
    compare(frames, expected, measured, alpha, tips)
    hands(path, count, frames, look, expected)


def fixtures(poses):
    curves, angles = face['blender_curves'](), face['orientations']()
    for key, values in curves.items():
        for j, value in enumerate(values):
            source = 97+j
            def evaluate(t):
                if key in ('yaw', 'pitch', 'roll'):
                    return angles(t)[key]
                return face['at'](values, t)
            a = evaluate(source)
            check(abs(a-value) < .00005, f'Lost key {key} at {source}')
            if 0 < j < 191:
                h = .000001
                jump = abs(evaluate(source+h)-2*a+evaluate(source-h))/h
                check(jump < .0001, f'Discontinuous velocity in {key} at {source}')
            if key == 'blink' and j < 191:
                lo, hi = sorted((a, values[j+1]))
                check(all(lo-1.e-10 <= evaluate(source+i/32.) <= hi+1.e-10 for i in range(1, 32)),
                      f'Eyelid overshoot at {source}')
    print('Interpolation preserves all keys, continuous velocity and blink bounds')
    # Test against independent FK, including a single late overwrite that
    # would disappear in a mean error or a selected-frame comparison.
    frames = range(192)
    measured = [list(row[0]) for row in poses]
    tips = [list(row[1]) for row in poses]
    digits = {(i, side): row[2][side*12:(side+1)*12] for i, row in enumerate(poses) for side in range(2)}
    weights = [1.]*192
    compare(frames, poses, measured, weights, tips, False)
    check_digits(frames, poses, digits, False)
    legacy = [row[:] for row in measured]
    legacy[137][2] = (14.38, -13.71, 103.56)
    doubled = {key: [min(1., 2*x) for x in values] for key, values in digits.items()}
    slide = [row[:] for row in measured]
    slide[91][8] = tuple(x+.06 for x in slide[91][8])
    for defect, points, alpha, bends in [('frozen', [measured[0]]*192, weights, digits),
                                         ('legacy wrist', legacy, weights, digits),
                                         ('disabled pose', measured, [0.]*192, digits),
                                         ('sliding boot', slide, weights, digits),
                                         ('double curl', measured, weights, doubled)]:
        try:
            compare(frames, poses, points, alpha, tips, False)
            check_digits(frames, poses, bends, False)
        except ValueError:
            print('Rejected fixture:', defect)
        else:
            raise ValueError(f'Accepted {defect} fixture')
    loop = [face['Look'](min(288., 97.+.4*(i%480)), 1., *([0.]*11)) for i in range(720)]
    face['opening_weights'](loop, range(480))
    release = loop.copy()
    release[478] = release[478]._replace(weight=.38000306)
    try:
        face['opening_weights'](release, range(480))
    except ValueError:
        print('Rejected fixture: early release on the last paired frame')
    else:
        raise ValueError('Accepted early release on the last paired frame')
    try:
        check_live(loop)
    except ValueError:
        print('Rejected fixture: hard replay')
    else:
        raise ValueError('Accepted hard replay fixture')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--walk', action='store_true')
    parser.add_argument('log', type=Path, nargs='?')
    args = parser.parse_args()
    try:
        take = source()
        if args.self_test:
            fixtures(take)
        else:
            name = 'Walk' if args.walk else 'Listening'
            verify(take, args.log or ROOT/f'Saved/NellYard{name}.log', args.walk)
    except (ValueError, OSError, IndexError) as exc:
        sys.exit(f'Idle check failed: {exc}')
