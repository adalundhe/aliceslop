#!/usr/bin/env python3
"""Check the final Yard jaw, head supports and every spinal link at 60 Hz.

    python3 Tools/check-nell-support.py --self-test
    python3 Tools/check-nell-support.py listening performance walk strands
    python3 Tools/check-nell-support.py --partial AliceSlop/Saved/NellYardWalk.log

The camera may orbit. These takes face +X. YARD_ATTACH and SOURCE_AXIS
precede the common foot correction, while AXIS, SKIN and REST follow it.
On the muscle rig the source column and fitted links have distinct binds.
All comparisons use cm internally and report mm. A partial check cannot
certify a complete take.
"""
import argparse
from collections import defaultdict
from functools import lru_cache
import json
import math
from pathlib import Path
import re
import runpy
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
GAME = ROOT/'AliceSlop'
interpolate = runpy.run_path(str(ROOT/'Tools/check-yard-performance.py'))['interpolate']
JAW = json.loads((ROOT/'Art/Anatomy/NellJaw.json').read_text())
LABELS = {(int(n), int(v)): label for n, labels in JAW['labels'].items() for v, label in labels.items()}
PINS = ('skull', 'upper thorax', 'left shoulder', 'right shoulder', 'ribs')
TAKES = {'Listening': 720, 'Walk': 720, 'Performance': 1200, 'Strands': 300}
FIELDS = {'LOOK': 13, 'AXIS': 79, 'ATTACH': 16, 'SKIN': 6, 'HIPS': 2, 'REST': 37}
RIG_FIELDS = {'MUSCLE': 6, 'SOURCE_AXIS': 79, 'AXIS_FIT': 6}
LEVER = (-.2, 0., 8.5)  # from the head joint to the face origin in bind space


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def add(a, b):
    return tuple(x+y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def mix(a, b, t):
    return tuple(x+(y-x)*t for x, y in zip(a, b))


def product(a, b):
    x, y, z, w = a
    i, j, k, u = b
    return (w*i+x*u+y*k-z*j, w*j+y*u+z*i-x*k, w*k+z*u+x*j-y*i, w*u-x*i-y*j-z*k)


def inverse(q):
    x, y, z, w = q
    return (-x, -y, -z, w)


def rotate(q, v):
    return product(product(q, (*v, 0.)), inverse(q))[:3]


def slerp(a, b, t):
    dot = sum(x*y for x, y in zip(a, b))
    if dot < 0:
        b, dot = tuple(-y for y in b), -dot
    if dot > .9999:
        v = mix(a, b, t)
        return tuple(x/math.hypot(*v) for x in v)
    theta = math.acos(dot)
    return tuple((x*math.sin((1-t)*theta)+y*math.sin(t*theta))/math.sin(theta) for x, y in zip(a, b))


def look_rotation(look):
    yaw, pitch, roll = (math.radians(x)*.5 for x in look[3:6])
    return product((0., 0., math.sin(yaw), math.cos(yaw)),
                   product((0., -math.sin(pitch), 0., math.cos(pitch)), (-math.sin(roll), 0., 0., math.cos(roll))))


@lru_cache(None)
def table(take, name, kind='FVector'):
    path = GAME/'Source/AliceSlop'/f'Orra{take}{name}.inl'
    rows = []
    for line in path.read_text().splitlines():
        row = [tuple(map(float, v.split(','))) for v in re.findall(kind+r'\(([^)]+)\)', line)]
        if row:
            check(len(row) == {'Stage': 6, 'Column': 26, 'Cervical': 7}[name] and
                  all(len(v) == (4 if kind == 'FQuat' else 3) and all(map(math.isfinite, v)) for v in row),
                  f'Invalid {path.name} row {len(rows)}')
            rows.append(row)
    first, count = (129, 108) if take == 'Turn' else (97, 192)
    check(len(rows) == count, f'Incomplete {path.name}')
    return dict(enumerate(rows, first))


def curve_keys(rows, frame):
    first = next(iter(rows))
    last = first + len(rows) - 1
    check(first <= frame <= last, f'Sample outside source range at {frame}')
    return [rows[min(last, max(first, int(frame)+i))] for i in (-1, 0, 1, 2)]


def sample(track, frame, weight, name, legacy=False):
    # The rig samples its authored motion in time, then blends the pose
    # back to the rest frame. Only the latter is a linear blend.
    t = frame-int(frame)
    def blend(rest, *vectors):
        at = mix(vectors[1], vectors[2], t) if legacy else tuple(interpolate(*axis, t) for axis in zip(*vectors))
        return mix(rest, at, weight)
    return list(map(blend, table('Listening', name)[97], *curve_keys(table(track, name), frame)))


def head(track, f, legacy=False):
    # Use one hemisphere for the four rotations. Convert the central
    # tangents to Bezier controls, preserving holds at either end.
    rotations = []
    for row in curve_keys(table(track, 'Stage', 'FQuat'), f):
        q = row[0]
        if rotations and sum(x*y for x,y in zip(rotations[-1], q)) < 0.:
            q = tuple(-v for v in q)
        rotations.append(q)
    p, a, b, n = rotations
    t = f-int(f)
    if legacy:
        return slerp(a, b, t)
    if not t or a == b:
        return a
    c = a if p == a else add(a, tuple(x/6. for x in sub(b, p)))
    d = b if n == b else sub(b, tuple(x/6. for x in sub(n, a)))
    u = 1.-t
    q = tuple(u**3*x + 3*u*t*(u*y+t*z) + t**3*w for x,y,z,w in zip(a,c,d,b))
    norm = math.hypot(*q)
    return tuple(v/norm for v in q)


@lru_cache(None)
def neck_weights():
    data = (GAME/'Content/Orra/nell_neck.orra').read_bytes()
    raw = zlib.decompress(data[4:])
    check(struct.unpack_from('<4s3i', raw) == (b'NC01', 95735, 8, 512), 'Invalid neck binding')
    return {v: struct.unpack_from('<8H', raw, 16+95735*12+v*16) for n, v in LABELS if n == 95735}


def cervical(track, f, vertex):
    # Recover the two rigid components of the blended dual quaternion.
    rotations = table(track, 'Cervical', 'FQuat')[f]+[(0., 0., 0., 1.)]
    shifts = table(track, 'Cervical')[f]+[(0., 0., 0.)]
    w = neck_weights()[vertex]
    def weighted(rows):
        return tuple(sum(x*y for x, y in zip(col, w)) for col in zip(*rows))
    r = weighted(rotations)
    d = weighted([product((*v, 0.), q) for v, q in zip(shifts, rotations)])
    q, dual = [tuple(x/math.hypot(*r) for x in vec) for vec in (r, d)]
    return q, product(dual, inverse(q))[:3]


def landmark(target, key, turn):
    n, v = key
    ref = JAW['frames'][str(target)]['landmarks'][str(n)][str(v)]
    if not turn:
        return ref['actor_cm']
    # Strands reuses Listening's face, but the head and neck move through
    # Turn. Undo the Listening skin rotation before applying Turn's.
    p = ref['local_cm']
    if n == 95735:
        old, a = cervical('Listening', target, v)
        new, b = cervical('Turn', target, v)
        p = add(rotate(new, rotate(inverse(old), sub(p, a))), b)
    skull = table('Turn', 'Stage')[target][0]
    return add(skull, rotate(head('Turn', target), sub(p, JAW['pivot_cm'])))


def load(path, take, partial):
    return parse(path.read_text(errors='replace'), take, partial)


def parse(text, take, partial):
    rows = defaultdict(dict)
    final_look = "YARD_THOUGHT " in text
    # The archived Walk recording predates the seated LOOK format, the
    # separate facial track and the cubic rig. Select by log schema only.
    rig = any(f'YARD_{key} ' in text for key in RIG_FIELDS)
    legacy = not rig and not final_look and 'YARD_MEMBRANE ' not in text
    widths = {**FIELDS, **RIG_FIELDS} if rig else FIELDS
    pattern = re.compile(r'\bYARD_(' + '|'.join(widths) + r'|MEMBRANE) (\d+) (.*)')
    for line in text.splitlines(keepends=True):
        if partial and not line.endswith('\n'):
            break
        match = pattern.search(line)
        if not match:
            continue
        name, f = match[1], int(match[2])
        v = tuple(map(float, match[3].split()))
        if name == 'MEMBRANE':
            check(len(v) == 3 and all(map(math.isfinite, v)) and v[0] in (95735, 68793) and 0 <= v[1] <= 1 and
                  rows[f].setdefault('FACE', v[1]) == v[1], f'Invalid or conflicting face weight at f{f}')
            continue
        check(len(v) == widths[name] and all(map(math.isfinite, v)), f'Malformed {name} at f{f}')
        if name == 'MUSCLE':
            check(0. <= v[3] <= 1. and 0. < v[4] <= v[5], f'Invalid brace or length at f{f}')
        record = rows[f]
        if final_look: record['SEATED']=True
        if legacy: record['LINEAR']=True
        if name == 'SKIN':
            name, v = v[:2], v[2:]
        check(name not in record, f'Duplicate {name} at f{f}')
        record[name] = v
    keys = (set(widths)-{'SKIN'}) | set(LABELS)
    if not legacy:
        keys.add('FACE')
    if partial and rows and keys-rows[max(rows)].keys():
        rows.pop(max(rows))
    check(rows and set(rows) == set(range(len(rows))), 'Missing capture or discontinuous frame numbers')
    for f, row in rows.items():
        missing = keys-row.keys()
        check(not missing, f'f{f} missing {sorted(map(str, missing))}. Recapture with current Yard telemetry.')
    check(len(rows) == TAKES[take] or partial and len(rows) < TAKES[take],
          f'Incomplete {take}: {len(rows)}/{TAKES[take]} frames')
    return [rows[i] for i in range(len(rows))]


def vectors(row, lift=0.):
    return [(row[i], row[i+1], row[i+2]-lift) for i in range(1, len(row), 3)]


def skin(row, key):
    return sub(row[key], (0., 0., row['HIPS'][1]))


def bound(value, limit, label, f):
    check(value <= limit, f'{label} at f{f}: {value*10:.5f} mm exceeds {limit*10:g} mm')


@lru_cache(None)
def fitted_bind():
    # Repeat FYardSpine::RestAt and FOrraCervical::Solve on the exported
    # anatomical coordinates. A bad first frame must never define the bind.
    text = (GAME/'Source/AliceSlop/OrraAxialData.h').read_text()
    def fit(name, count, end):
        match = re.search(rf'\b{name}\[{count}\]\s*=\s*\{{(.*?)\}};', text, re.S)
        check(match, f'Missing {name} bind')
        points = [tuple(map(float, v.split(','))) for v in re.findall(r'\{([^{}]+)\}', match[1])]
        check(len(points) == count and all(len(p) == 3 and all(map(math.isfinite, p)) for p in points)
              and points[-1][2] > 0, f'Invalid {name} bind')
        return [add(p, mix((0., 0., 0.), sub(end, points[-1]), p[2]/points[-1][2])) for p in points]
    spine = fit('Spine', 18, (0., 0., 36.))
    neck = fit('Neck', 9, (2.5, 0., 10.9))
    return spine + [add(spine[-1], p) for p in neck[1:]]


def fitted_lengths(axis, offsets, pins, rest, f):
    # The two fit vectors are already rotated into marker space. Remove
    # just the positional fit from the measured links, including the common
    # C7 displacement on the neck. Keep the unmodified axis for motion tests.
    def smooth(a, b, z):
        u = max(0., min(1., (z-a)/(b-a)))
        return u*u*(3.-2.*u)
    bind = fitted_bind()
    unfit = []
    for point, (_, _, height) in zip(axis, bind):
        z = 99.+height
        offset = mix(offsets[:3], offsets[3:], smooth(117.6, 134.38, z))
        unfit.append(sub(point, mix((0., 0., 0.), offset, smooth(99., 117.6, z))))
    lengths = [math.dist(a, b) for a, b in zip(unfit, unfit[1:])]
    errors = []
    for i, length in enumerate(lengths):
        reference = math.dist(bind[i], bind[i+1])
        errors.append(abs(length-reference))
        # The torso interpolates skin transforms on a 1 cm grid. The neck
        # integrates its eight rigid links directly from the fitted bind.
        bound(errors[-1], .02 if i < 17 else .001, f'fitted link {i}→{i+1} length error', f)
    # Tie both ends back to the delivered components. Link lengths alone
    # cannot reveal an entire chain translated away from the garment.
    midpoint = mix(rest[6], rest[9], .5)
    bound(abs(math.dist(axis[0], midpoint)-13.), .002, 'waist to hip midpoint error', f)
    collar = math.dist((-2.32545, .83349, 134.38424), (0., 0., 135.))
    bound(abs(math.dist(axis[17], pins[1])-collar), .02, 'C7 to upper thorax error', f)
    return sum(lengths[:17]), sum(lengths[17:]), max(errors[:17]), max(errors[17:])


def seated_motion(rows, f, axis, peaks):
    # The belt releases before the yoke. Require consecutive seated samples
    # on the part being checked and never bridge a gap in the performance.
    for order, limit in enumerate((.55, .18), start=1):
        if f < order or any(r['AXIS'][0] != 1. for r in rows[f-order:f+1]):
            break
        first = 0 if all(r['REST'][0] == 1. for r in rows[f-order:f+1]) else 7
        previous = [vectors(r['AXIS'], r['HIPS'][1]) for r in rows[f-order:f]]
        for i in range(first, 26):
            delta = sub(axis[i], previous[-1][i])
            if order == 2:
                delta = sub(delta, sub(previous[-1][i], previous[0][i]))
            size = math.hypot(*delta)
            label = 'step' if order == 1 else 'second difference'
            bound(size, limit, f'seated fitted axis {i} {label}', f)
            peaks[order-1] = max(peaks[order-1], size)


def landmarks(rows, take):
    turn = take == 'Strands'
    errors = []
    for target in map(int, JAW['frames']):
        yard = (target-(129 if turn else 97))*2.5
        a, b = math.floor(yard), math.ceil(yard)
        if a < 0 or b >= len(rows) or take == 'Walk' and b >= 30:
            continue
        check(min(rows[k].get('FACE', rows[k]['LOOK'][1]) for k in (a, b)) >= .99999,
              f'Gesture lost before Blender f{target}')
        for key, label in LABELS.items():
            # Sample the rendered take at the source time. Odd Blender
            # offsets lie midway between adjacent 60 Hz output frames.
            actual = mix(skin(rows[a], key), skin(rows[b], key), yard-a)
            err = math.dist(actual, landmark(target, key, turn))
            bound(err, .006 if a != b else .003, f'{label} id={key[1]} Blender f{target}', yard)
            errors.append(err)
    return errors


def validate(rows, take, partial=False, quiet=False):
    track = 'Turn' if take == 'Strands' else 'Listening'
    first, last = (129, 236) if track == 'Turn' else (97, 288)
    opening = {'Walk': 30, 'Strands': 300}.get(take, 480)
    axis_errors, pin_errors, joint_errors = [], [], []
    fitted = any(RIG_FIELDS.keys() & row.keys() for row in rows)
    lengths, axis_peaks = [], [0., 0.]
    traces = defaultdict(list)
    chin = []
    base = table('Listening', 'Stage')[97]
    base_link = sub(sub(base[0], base[1]), rotate(head('Listening', 97), LEVER))
    gaps = 0
    for f, row in enumerate(rows):
        look = row['LOOK']
        t, w = look[:2]
        # After the directed performance the shoulders may borrow a new
        # phrase. Only the expression weight still drives the skull link.
        face = row.get('FACE', w)
        yoke, lift = row['AXIS'][0], row['HIPS'][1]
        check(first <= t <= last and 0. <= w <= 1. and 0. <= yoke <= 1., f'Invalid clock or blend f{f}')
        check(abs(row['ATTACH'][0]-t) < .0001, f'Attachment clock mismatch f{f}')
        if f < opening:
            check(abs(t-min(last, first+.4*f)) < .01, f'Source clock drift f{f} (Blender {t})')
            check(yoke == 1. and w == 1. and face == 1., f'Lost initial pose at f{f}')
        axis, pins = vectors(row['AXIS'], lift), vectors(row['ATTACH'])
        rest = vectors(row['REST'], lift)
        for i in range(2):
            bound(math.dist(rest[3*i], pins[2+i]), .002, f'{PINS[2+i]} final component vs attachment', f)
        legacy = row.get('LINEAR', False)
        if fitted:
            missing = RIG_FIELDS.keys()-row.keys()
            check(not missing, f'f{f} missing {sorted(missing)}')
            check(row['SOURCE_AXIS'][0] == yoke, f'Source yoke blend mismatch f{f}')
            if not yoke:
                bound(math.hypot(*row['AXIS_FIT']), .001, 'unexpected free-pose column fit', f)
            lengths.append(fitted_lengths(axis, row['AXIS_FIT'], pins, rest, f))
            seated_motion(rows, f, axis, axis_peaks)
        if fitted or yoke == 1.:
            reference = sample(track, t, w, 'Column', legacy)
            measured = vectors(row['SOURCE_AXIS']) if fitted else axis
            for i, (p, expected) in enumerate(zip(measured, reference)):
                err = math.dist(p, expected)
                bound(err, .001, f'column {i} vs Blender {t}', f)
                axis_errors.append(err)
        q = head(track, t, legacy)
        final = look_rotation(look) if row.get('SEATED') else slerp(look_rotation(look), q, face*yoke)
        link = sub(pins[0], pins[1])
        traces['skull relative to thorax'].append(link)
        for key, label in LABELS.items():
            traces[label+' relative to thorax'].append(sub(skin(row, key), pins[1]))
        # Project onto the cheek-to-cheek line. A camera orbit, actor
        # translation or head turn cannot move these two points apart.
        across = sub(skin(row, (95735, 24586)), skin(row, (95735, 59922)))
        pad = sub(skin(row, (95735, 25755)), skin(row, (95735, 25185)))
        check(7. < math.hypot(*across) < 9., f'Invalid lower cheek separation f{f}')
        side = abs(sum(x*y for x, y in zip(across, pad)))/math.hypot(*across)
        chin.append((side, f))
        if yoke != 1.:
            continue  # Live motion has no corresponding absolute Blender pose.
        gaps += w < .1
        stage = sample(track, t, w, 'Stage', legacy)
        # During a live glance the skull rotates around the seated head
        # joint. Compare the joint, not the moving tip of that lever.
        source = sample(track, t, 1., 'Stage', legacy)
        current_link = sub(sub(source[0], source[1]), rotate(q, LEVER))
        expected_link = mix(base_link, current_link, face)
        if face != 1. or w != 1.:
            stage[0] = add(stage[1], add(expected_link, rotate(final, LEVER)))
        for i in range(5):
            err = math.dist(pins[i], stage[i])
            bound(err, .002, f'{PINS[i]} vs Blender {t}', f)
            pin_errors.append(err)
        err = math.dist(sub(link, rotate(final, LEVER)), expected_link)
        bound(err, .003, 'head joint pulled away from thorax', f)
        joint_errors.append(err)
    if not partial:
        check(len(joint_errors) >= (len(rows) if take in ('Listening', 'Strands') else 60),
              'Insufficient standing support samples')
        if take in ('Listening', 'Performance'):
            check(gaps >= 10 and rows[-1]['AXIS'][0] == 1., 'Missing gesture release or standing recovery')
        if take in ('Walk', 'Performance'):
            check(any(row['AXIS'][0] == 0. for row in rows) and rows[-1]['AXIS'][0] == 1.,
                  'Missing locomotion or return to standing')
        for key, label in LABELS.items():
            strain = [row[key][3] for row in rows]
            check(max(strain)-min(strain) > .00001, f'{label} ({key[1]}): frozen UV1 strain channel')
    errors = landmarks(rows, take)
    # Check every frame, including the unrecorded live motion between gestures.
    peaks = [0., 0.]
    for label, sequence in traces.items():
        for order, limit in enumerate((.55, .18)):
            sequence = [sub(b, a) for a, b in zip(sequence, sequence[1:])]
            if sequence:
                peak, pos = max((math.hypot(*d), i) for i, d in enumerate(sequence))
                bound(peak, limit, label+(' step' if not order else ' second difference'), pos+order+1)
                peaks[order] = max(peaks[order], peak)
    # The recorded Listening gestures reach ~1.71 mm. Allow 3 mm on
    # release, but catch the old 8.56 mm lateral excursion under the jaw.
    # The larger fully authored Turn has its own directly measured pose.
    if take != 'Strands':
        excursion, f = max(chin)
        bound(excursion, .30, 'chin floor sideways relative to chin front', f)
    if quiet:
        return
    column = 'source column' if fitted else 'column'
    print(f'{take} {len(rows)}/{TAKES[take]} frames, {len(joint_errors)} seated, {gaps} quiet gap frames, '
          f'{len(errors)} skin comparisons. Peak errors in mm: jaw {10*max(errors, default=0.):.5f}, '
          f'{column} {10*max(axis_errors):.5f}, pins {10*max(pin_errors):.5f}, seated joint {10*max(joint_errors):.5f}. '
          f'Thorax-relative step {10*peaks[0]:.4f}, second difference {10*peaks[1]:.4f} mm/frame². '
          f'Chin side offset {10*max(chin)[0]:.4f} mm.')
    if fitted:
        trunk, neck, trunk_error, neck_error = zip(*lengths)
        print(f'  Fitted arcs after removing garment offsets, torso {min(trunk):.4f}–{max(trunk):.4f} cm, '
              f'neck {min(neck):.4f}–{max(neck):.4f} cm. Peak link errors '
              f'{10*max(trunk_error):.4f} and {10*max(neck_error):.4f} mm. '
              f'Seated axis step {10*axis_peaks[0]:.4f} mm, second difference {10*axis_peaks[1]:.4f} mm/frame².')


def fitted_test(rows):
    # A nonzero common lift affects only final points. Use a separate
    # collar displacement so dropping AXIS_FIT changes the upper links.
    lines = []
    for f, original in enumerate(rows):
        yoke = original['AXIS'][0]
        lift = (0., 0., .123)
        collar = (.3*yoke, 0., .5*yoke)
        pin = vectors(original['ATTACH'])[1]
        waist = add(lift, sub(sub(pin, (-2.32545, .83349, 35.38424)), collar))
        axis = []
        for p in fitted_bind():
            u = min(1., max(0., (p[2]-18.6)/16.78))
            axis.append(add(add(waist, p), tuple(x*u*u*(3.-2.*u) for x in collar)))
        left, right = vectors(original['ATTACH'])[2:4]
        roots = [add(left, lift), add(right, lift), add(waist, (0., -8.8, -13.)), add(waist, (0., 8.8, -13.))]
        rest = [x for root in roots for x in (*root, 0., 0., 0., 0., 0., 0.)]
        fields = dict(LOOK=(*original['LOOK'], *([0.]*7)), MEMBRANE=(95735, original['FACE'], 0.),
                      ATTACH=original['ATTACH'], HIPS=(17.6, lift[2]), SOURCE_AXIS=original['AXIS'],
                      AXIS=(yoke, *sum(axis, ())), AXIS_FIT=(0., 0., 0., *collar),
                      MUSCLE=(0., 0., 0., .1, .9, 1.1), REST=(yoke, *rest))
        for key, values in fields.items():
            lines.append(f'YARD_{key} {f} ' + ' '.join(map(str, values)))
        for key in LABELS:
            xyz = add(original[key], lift)
            lines.append(f'YARD_SKIN {f} ' + ' '.join(map(str, (*key, *xyz, original[key][3]))))

    def verify(records):
        validate(parse('\n'.join(records)+'\n', 'Walk', True), 'Walk', True, True)

    def reject(records, label):
        try:
            verify(records)
        except ValueError as exc:
            check(label in str(exc), f'Unexpected rejection for {label}: {exc}')
            print('Rejected', exc)
        else:
            raise ValueError(f'Failed to reject {label}')

    verify(lines)
    for key in ('SOURCE_AXIS', 'AXIS_FIT', 'MUSCLE'):
        reject([s for s in lines if not s.startswith(f'YARD_{key} 12 ')], key)
    for key, frame, index, delta, label in (
            ('MUSCLE', 12, 3, 1., 'brace or length'),
            ('SOURCE_AXIS', 42, 1, .002, 'column 0'),
            ('SOURCE_AXIS', 12, 0, -.1, 'blend mismatch'),
            ('AXIS_FIT', 12, 5, .9, 'fitted link'),
            ('AXIS', 12, 12, .08, 'fitted link'),
            ('AXIS', 12, 78, .005, 'fitted link 24'),
            ('ATTACH', 12, 13, .004, 'ribs vs Blender')):
        changed = lines.copy()
        i = next(i for i, s in enumerate(lines) if s.startswith(f'YARD_{key} {frame} '))
        tokens = lines[i].split()
        tokens[index+2] = str(float(tokens[index+2])+delta)
        changed[i] = ' '.join(tokens)
        reject(changed, label)
    # Rigidly swing the neck about C7. Every link keeps its length.
    i = next(i for i, s in enumerate(lines) if s.startswith('YARD_AXIS 12 '))
    points = vectors(tuple(map(float, lines[i].split()[2:])))
    q = (0., math.sin(.016), 0., math.cos(.016))
    for j in range(18, 26):
        points[j] = add(points[17], rotate(q, sub(points[j], points[17])))
    lines[i] = 'YARD_AXIS 12 1 ' + ' '.join(map(str, sum(points, ())))
    reject(lines, 'second difference')


def self_test():
    # Positions logged at two high-curvature subframes. Substituting a
    # linear interval in either shot must fail the same runtime tolerance.
    for track, t, i, point in (('Listening', 154.2, 24, (4.59772, 6.12755, 149.38039)),
                               ('Turn', 129.39999, 19, (2.60692, 5.20611, 139.31419))):
        cubic = sample(track, t, 1., 'Column')[i]
        linear = sample(track, t, 1., 'Column', legacy=True)[i]
        check(math.dist(point, cubic) < .001 < math.dist(point, linear),
              f'{track} f{t} column {i} lost its cubic motion')
    # A short standing introduction, one live gap and a free-body phase.
    # Exercise rejection without depending on a running editor or a log.
    rows = []
    rest = table('Listening', 'Stage')[97]
    for f in range(45):
        t = min(97+.4*f, 109.)
        face = 1. if f < 30 else 0.
        w, yoke = (1. if f < 30 else .5), (1. if f < 40 else 0.)
        pins, axis = [sample('Listening', t, w, k) for k in ('Stage', 'Column')]
        # Hold the opening gaze as source participation drops to zero.
        look = (t, w, 0., -.383, -3.857, 5.095)
        if not face:
            origin = add(rest[0], sub(pins[1], rest[1]))
            pins[0] = add(sub(origin, rotate(head('Listening', 97), LEVER)), rotate(look_rotation(look), LEVER))
        row = {'LOOK': look, 'FACE': face, 'HIPS': (17.6, 0.),
               'ATTACH': (t, *sum(pins[:5], ())), 'AXIS': (yoke, *sum(axis, ())),
               'REST': (yoke, *pins[2], *([0.]*6), *pins[3])}
        for key in LABELS:
            row[key] = (*landmark(97, key, False), 0.)
        rows.append(row)
    validate(rows, 'Walk', True, True)
    fitted_test(rows)
    for f, field, index, delta, label in (
            (0, (68793, 6072), 0, .01, 'lower_center'),
            (0, (95735, 46042), 0, .01, 'jaw_minus_y'),
            (34, 'AXIS', 52, .1, 'column 17'),
            (34, 'ATTACH', 1, .5, 'skull'),
            (42, 'ATTACH', 1, .15, 'second difference')):
        old = rows[f][field]
        rows[f][field] = (*old[:index], old[index]+delta, *old[index+1:])
        try:
            validate(rows, 'Walk', True, True)
        except ValueError as exc:
            check(label in str(exc), f'Unexpected rejection for {label}: {exc}')
            print('Rejected', exc)
        else:
            raise ValueError(f'Failed to reject displaced {label}')
        rows[f][field] = old
    # A gradual sideways drift can pass all step and acceleration limits.
    # Move only the underside of the chin, leaving the face and neck seated.
    for f, row in enumerate(rows):
        old = row[95735, 25755]
        row[95735, 25755] = (old[0], old[1]-.02*f, *old[2:])
    try:
        validate(rows, 'Walk', True, True)
    except ValueError as exc:
        check('chin floor sideways' in str(exc), f'Unexpected rejection for slow chin drift: {exc}')
        print('Rejected', exc)
    else:
        raise ValueError('Failed to reject slow chin drift')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('takes', nargs='*')
    parser.add_argument('--partial', action='store_true', help='Check only the contiguous prefix of an in-progress log')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        self_test()
        if not args.takes:
            return 0
    failed = False
    for arg in args.takes or ['Listening']:
        take = next((name for name in TAKES if name.lower() in Path(arg).stem.lower()), None)
        if take is None:
            parser.error('Expected Listening, Walk, Performance, Strands or a named capture log')
        path = Path(arg) if arg.lower().endswith('.log') else GAME/'Saved'/f'NellYard{take}.log'
        try:
            rows = load(path, take, args.partial)
            validate(rows, take, args.partial)
        except (ValueError, OSError) as exc:
            print(f'{take} FAILED: {exc}', file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == '__main__':
    sys.exit(main())
