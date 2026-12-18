#!/usr/bin/env python3
"""Find isolated pose jumps at 60 Hz in a Yard Course capture or review log."""
import argparse
import math
import re
import statistics
import sys
from pathlib import Path


ROUTES = (8, 9, 3, 0, 1, 2, 5)
CHAPTER = 480
MODES = ('free', 'catch', 'hang', 'climb', 'descend', 'vault', 'mount', 'ladder', 'dismount')
EVASIONS = ('', 'step', 'roll', 'burst')
FACE = {95735: (25185, 25755, 46042, 10433, 59922, 24586), 68793: (68626, 68718, 6072, 28695)}
FIELDS = dict(COURSE=8, REST=37, HIPS=2, AXIS=79, VIEW=7, SOLE=5, SKIN=6, HAND=4, SUPPORT=5, OVER=2)
RAIL = ('legL', 'legR', 'skirt')
ROW = re.compile(r'\bYARD_(' + '|'.join(FIELDS) + r')\s+(\d+)\s+(.*)')


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read(lines, expected, require_hands):
    frames = {}
    hands = False
    station = None
    start_inputs = []
    dash_inputs = []
    for line in lines:
        if 'YARD_INPUT ' in line:
            start_inputs.append(int(line.split('YARD_INPUT ')[1].split()[0]))
        if 'YARD_DASH_JUMP ' in line:
            dash_inputs.append(int(line.split('YARD_DASH_JUMP ')[1].split()[0]))
        single = re.search(r'\bYARD_REVIEW_STATION (\d+) (\d+)', line)
        if single:
            require(station is None and not frames, 'duplicate or late station header')
            station, length = map(int, single.groups())
            require(3 <= station < 3+len(ROUTES) and 3 <= length <= CHAPTER,
                    'invalid station review')
            require(expected in (None, length), 'unexpected station review length')
            expected = length
        if expected is None and 'LogInit: Command Line:' in line and '-YardReview ' in line:
            review = re.search(r'-YardReviewFrames=(\d+)', line)
            if review:
                expected = int(review[1])
        match = ROW.search(line)
        if not match:
            continue
        key, number, payload = match.groups()
        frame = frames.setdefault(int(number), {})
        if key == 'OVER':
            part, payload = payload.split(None, 1)
            require(part in RAIL, f'unknown vault surface {part} at {number}')
        data = tuple(map(float, payload.split()))
        require(len(data) == FIELDS[key] and all(map(math.isfinite, data)),
                f'bad {key} at {number}')
        if key == 'OVER':
            key = 'rail ' + part
        elif key == 'SKIN':
            require(data[1] in FACE.get(data[0], ()), f'unknown face sample at {number}')
            key = f'face {int(data[1])}'
            data = data[2:5]
        elif key == 'HAND':
            require(data[0] in (0, 1), f'unknown hand at {number}')
            key = 'hand ' + 'LR'[int(data[0])]
            data = data[1:]
            hands = True
        require(key not in frame, f'duplicate {key} at {number}')
        frame[key] = data
    require(frames and 'COURSE' in frames.get(0, {}), 'missing Course frame zero')
    # The original six-shot reference predates both the new opening shot
    # and the published hand skin probe.
    earlier = not (hands or require_hands) and frames[0]['COURSE'][0] == 9
    routes = ROUTES[1:] if earlier else ROUTES
    if dash_inputs:
        require(station == 9 and start_inputs == dash_inputs == list(range(CHAPTER)),
                'incomplete or mixed dash jump review')
        routes = (11,)
    elif start_inputs:
        require(station == 5 and start_inputs == list(range(CHAPTER)), 'incomplete open-floor jump review')
        routes = (10,)
    elif station is not None:
        routes = (ROUTES[station-3],)
    count = expected if expected is not None else CHAPTER * len(routes)
    require(3 <= count <= CHAPTER * len(routes), 'invalid review length')
    require(set(frames) == set(range(count)), f'expected consecutive frames 0..{count-1}, got {len(frames)}')
    required = {'COURSE', 'REST', 'HIPS', 'AXIS', 'VIEW'}
    required.update(f'face {i}' for group in FACE.values() for i in group)
    if hands or require_hands:
        required.update(('hand L', 'hand R'))
    for i, frame in frames.items():
        missing = required - frame.keys()
        require(not missing, f'missing {sorted(missing)} at {i}')
        route, mode, ground, sneak, dodge, _, z, _ = frame['COURSE']
        require(route == routes[i//CHAPTER] and mode in range(len(MODES)) and dodge in range(4)
                and ground in (0, 1) and sneak in (0, 1), f'bad Course state at {i}')
        require(abs(frame['VIEW'][2]-z) < .006, f'root and Course disagree at {i}')
        require(('SOLE' in frame) == (ground and mode == 0), f'wrong sole coverage at {i}')
        if not earlier:
            for probe in ['SUPPORT'] + ['rail '+p for p in RAIL]:
                require((probe in frame) == (mode == 5), f'wrong {probe} coverage at {i}')
            if mode == 5:
                for p in RAIL:
                    require(abs(frame['rail '+p][0]-frame['SUPPORT'][0]) < .001,
                            f'vault phase mismatch for {p} at {i}')
        for j, label in enumerate(('wrist L', 'wrist R', 'ankle L', 'ankle R')):
            frame[label] = frame['REST'][7+9*j:10+9*j]
        frame['root'] = frame['VIEW'][:3]
        frame['floor'] = frame['HIPS'][1:]
        frame['rest'] = frame['REST'][:1]
        frame['yoke'] = frame['AXIS'][:1]
    return [frames[i] for i in range(count)]


def state(frame):
    _, mode, ground, sneak, dodge, *_ = frame['COURSE']
    if mode or dodge:
        return EVASIONS[int(dodge)] or MODES[int(mode)]
    if not ground:
        return 'air'
    return 'low' if sneak else 'ground'


def delta(a, b):
    return tuple(y-x for x, y in zip(a, b))


def knee_reversals(rows):
    """Catch a rear knee straightening, then folding again within a walk step."""
    for side, start in [('L', 19), ('R', 28)]:
        angles = []
        for row in rows:
            leg = row['REST'][start:start+9]
            upper = delta(leg[:3], leg[3:6])
            lower = delta(leg[3:6], leg[6:])
            lengths = math.hypot(*upper)*math.hypot(*lower)
            require(lengths > 0, f'collapsed leg {side} at {len(angles)}')
            cosine = sum(a*b for a, b in zip(upper, lower))/lengths
            angles.append(math.degrees(math.acos(max(-1., min(1., cosine)))))
        # The arcade is a straight walk along +X. These 133 ms windows
        # must stay on that lane. A reversal in a turn or dash can be intentional.
        for i in range(8, len(rows)-8):
            row = rows[i]
            if not 8 <= i % CHAPTER < CHAPTER-8 or row['COURSE'][0] != 8:
                continue
            if not 80 <= row['COURSE'][5] <= 125 or row['REST'][start+6]-row['REST'][start] > -20:
                continue
            bend = angles[i]
            if bend != min(angles[i-2:i+3]) or angles[i-1] == bend:
                continue
            extension = max(angles[i-8:i])-bend
            fold = max(angles[i+1:i+9])-bend
            if extension > 12 and fold > 20:
                yield i, side, extension, fold


def report(rows, top):
    # Screening thresholds at 60 Hz, in cm for geometry and unit weights for
    # blends. Large continuous movement (e.g. a roll) should remain admissible.
    limits = dict(face=4, wrist=8, hand=8, ankle=8, root=8, floor=4, rest=.4, yoke=.4)
    if 'hand L' not in rows[0]:
        print('No hand surface readback in this log. Wrist sockets only.')
        del limits['hand']
    shots = math.ceil(len(rows)/CHAPTER)
    print(f'{len(rows)} frames across {shots} shot{"s" if shots > 1 else ""}. '
          'Displacements in cm per frame, rest and yoke in blend weights.')
    hits = set()
    for group, limit in limits.items():
        keys = sorted(k for k in rows[0] if k.split()[0] == group)
        events = []
        peaks = []
        for i in range(1, len(rows)):
            if i % CHAPTER == 0:
                continue
            # Local coordinates here are world-oriented with actor translation
            # removed by OrraArt. Keep changes in the actor's facing visible.
            root = delta(rows[i-1]['root'], rows[i]['root'])
            peak = 0.
            for key in keys:
                step = delta(rows[i-1][key], rows[i][key])
                length = math.hypot(*step)
                peak = max(peak, length)
                if length <= limit:
                    continue
                # Compare each displacement vector to the mean displacement
                # immediately before and after it, without crossing a camera cut.
                neighbors = [delta(rows[j-1][key], rows[j][key]) for j in (i-1, i+1)
                             if j < len(rows) and j % CHAPTER]
                baseline = (tuple(sum(axis)/len(axis) for axis in zip(*neighbors))
                            if neighbors else (0.,)*len(step))
                residual = math.dist(step, baseline)
                if group in ('rest', 'yoke', 'floor') or residual > limit:
                    info = f'{key} step={length:.2f} residual={residual:.2f}'
                    if group in ('face', 'wrist', 'hand', 'ankle'):
                        world = math.hypot(*(v+r for v,r in zip(step, root)))
                        info += f' root={math.hypot(*root):.2f} world={world:.2f}'
                    events.append((residual, i, info))
            peaks.append(peak)
        unique = {}
        for residual, i, info in sorted(events, reverse=True):
            unique.setdefault(i, info)
        hits.update(unique)
        print(f'{group:6} median={statistics.median(peaks):.3f} max={max(peaks):.3f} '
              f'limit={limit:g} alerts={len(unique)}')
        for i, info in list(unique.items())[:top]:
            print(f'  f{i-1}->{i} route={int(rows[i]["COURSE"][0])} '
                  f'{state(rows[i-1])}->{state(rows[i])} {info}')
    # The bottom of the rendered boot is measured after IK. A grounded
    # simulation may still show both boots airborne during a fast gait or roll.
    contact = [(i, row['SOLE'][0]) for i, row in enumerate(rows)
               if 'SOLE' in row and row['COURSE'][4] == 0 and row['COURSE'][5] <= 125]
    if contact:
        missed = [(i, z) for i, z in contact if abs(z) > 1]
        print(f'Ground contact at rest and walking speed, {len(contact)} samples, '
              f'peak gap={max(abs(z) for _, z in contact):.3f} cm, alerts={len(missed)}')
        for i, z in missed[:top]:
            print(f'  f{i} {state(rows[i])} lowest sole={z:.3f} cm')
        hits.update(i for i, _ in missed)
    rail = [(i, p, row['rail '+p][1]) for i, row in enumerate(rows)
            for p in RAIL if 'rail '+p in row]
    if rail:
        missed = [(i, p, gap) for i, p, gap in rail if gap < 0]
        loaded = [(i, side, row['SUPPORT'][3+j]) for i, row in enumerate(rows)
                  for j, side in enumerate('LR') if 'SUPPORT' in row and row['SUPPORT'][1+j] >= .999]
        if not loaded and len(rows) % CHAPTER == 0:
            raise ValueError('no loaded vault hand')
        missed.extend((i, 'wrist '+side, gap) for i, side, gap in loaded if gap > .5)
        print(f'Vault clearance, {len(rail)} surface samples, {len(loaded)} full hand contacts, alerts={len(missed)}')
        for i, p, gap in missed[:top]:
            print(f'  f{i} vault {p} gap={gap:.3f} cm')
        hits.update(i for i, _, _ in missed)
    if any(row['COURSE'][0] == 8 for row in rows):
        reversals = list(knee_reversals(rows))
        print(f'Arcade trailing knee reversals, alerts={len(reversals)}')
        for i, side, extension, fold in reversals[:top]:
            print(f'  f{i} rear knee {side} extends {extension:.1f} deg then folds {fold:.1f} deg')
        hits.update(i for i, *_ in reversals)
    print(f'{len(hits)} distinct frames flagged for inspection')
    return int(bool(hits))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--frames', type=int, help='require a shorter review of exactly N frames')
    parser.add_argument('--require-hands', action='store_true', help='reject captures missing hand skin probes')
    parser.add_argument('--top', type=int, default=8, help='show N largest impulses per group')
    args = parser.parse_args()
    try:
        with args.log.open() as log:
            return report(read(log, args.frames, args.require_hands), args.top)
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    sys.exit(main())
