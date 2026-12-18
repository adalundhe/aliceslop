#!/usr/bin/env python3
"""Measure the four posed wet lid margins in 60 Hz Yard logs.

    python3 Tools/check-nell-aperture.py
    python3 Tools/check-nell-aperture.py --quiet path/to/quiet.log --listening path/to/listening.log
    python3 Tools/check-nell-aperture.py --self-test

Each signed gap runs from the nearest front pupil vertex out to one rim.
The two gaps sum to the aperture even when the upper rim crosses the pupil.
These are head-local measurements, independent of camera and lighting.
"""
import argparse
import math
from pathlib import Path
from statistics import median
import sys


SAVED = Path(__file__).resolve().parents[1] / 'AliceSlop' / 'Saved'
# Measured on the exported Listening f97 at the two front pupil UV samples.
# Each point is the mean of six wet rim vertices, interpolated across Y.
OPEN = (6.67, 3.61, 6.77, 3.54)
SEALS = (220, 440)  # Blender 185 and 273, starting at 97


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def read(lines, name, count):
    rows = []
    for line in lines:
        if 'YARD_LIDS ' not in line:
            continue
        fields = line.split('YARD_LIDS ', 1)[1].split()
        here = f'{name} f{len(rows)}'
        check(len(fields) == 6 and int(fields[0]) == len(rows), f'{here} expected, got {fields}')
        row = tuple(map(float, fields[1:]))
        check(all(map(math.isfinite, row)) and 0 <= row[0] <= 1, f'{here} invalid sample {row}')
        rows.append(row)
    check(len(rows) == count, f'{name} has {len(rows)}/{count} YARD_LIDS samples')
    return rows


def eye(rows, side, name):
    i = 1 if side == 'L' else 3
    lower = [r[i] for r in rows]
    upper = [r[i+1] for r in rows]
    gap = [x+y for x, y in zip(lower, upper)]
    # Recorded rims intersect by up to 0.25 mm during a blink. The largest
    # source step closes 8.7 mm in 1/24 s. Allow for cubic resampling and
    # the faster live blinks, but reject a one-frame snap or an inverted rim.
    for f, width in enumerate(gap):
        here = f'{name} .{side} f{f}'
        check(-1.5 < width < 14 and 1 < lower[f] < 11, f'{here} implausible gap {width:.3f}, lower {lower[f]:.3f}')
        if not f:
            continue
        change = max(abs(a[f]-a[f-1]) for a in (lower, upper, gap))
        limit = 5.5 if min(gap[max(0, f-12):f+10]) < 3 else 1.25
        check(change < limit, f'{here} rim or aperture jumped {change:.3f} mm in one frame')

    # Detect closures in the geometry itself. A control reaching 1.0 does
    # not guarantee contact or a smooth release at the pupil.
    seals = []
    for f, width in enumerate(gap):
        if width >= 1.5 or (f and gap[f-1] < 1.5):
            continue
        end = f+1
        while end < len(rows) and gap[end] < 1.5:
            end += 1
        closed = min(range(f, end), key=gap.__getitem__)
        seals.append(closed)
        if f < 12 or end+18 > len(rows):
            continue  # partial blink at a cut
        before, after = f-12, end+17
        check(end-f <= 15 and min(gap[before], gap[after]) > 7 and
              upper[before]-upper[closed] > 4 and lower[before]-lower[closed] > .35,
              f'{name} .{side} f{closed} missing upper sweep, lower lift or recovery')
    return gap, seals


def verify(quiet, listening, report=True):
    check(max(r[0] for r in quiet) < .01, 'Quiet replayed the captured face')
    track = [r[0] for r in listening]
    check(min(track[:480]) > .98 and max(track[600:]) < .03,
          'Listening must hold all 192 source samples then release to live idle')
    for f in range(480, len(track)):
        check(-.001 <= track[f-1]-track[f] < .12, f'Listening f{f} abrupt or reversed FaceTrack handoff')
    check(max(abs(a-b) for a, b in zip(listening[0][1:], OPEN)) < .55,
          f'Listening opening pupil margins differ from Blender {OPEN}, got {listening[0][1:]}')
    def pair(name, rows):
        left, right = (eye(rows, s, name) for s in 'LR')
        for f, (a, b) in enumerate(zip(left[0], right[0])):
            check(abs(a-b) < 3, f'{name} f{f} eyes disagree by {abs(a-b):.2f} mm')
        if report:
            print(f'{name} closures L {left[1]} R {right[1]}')
        return left, right

    for side, (rest, live), (gap, seals) in zip('LR', pair('Quiet', quiet), pair('Listening', listening)):
        check(len(live) >= 2, f'Quiet .{side} lacks live blinks, closures {live}')
        captured = [f for f in seals if f < 480]
        check(len(captured) == 2 and all(abs(a-b) <= 5 for a, b in zip(captured, SEALS)),
              f'Listening .{side} expected seals near {SEALS}, got {captured}')
        for f in range(480, 601):
            if min(gap[f-12:f+10]) > 3:
                check(abs(gap[f]-gap[f-1]) < .55,
                      f'Listening .{side} f{f} step during transfer to live repose')
        early, target, late = median(gap[:60]), median(rest[:60]), median(gap[600:])
        check(.25 < early-target < 1.9 and abs(late-target) < .65,
              f'.{side} repose mismatch, opening {early:.2f}, quiet {target:.2f}, settled {late:.2f} mm')
        if report:
            print(f'.{side} opening {early:.2f}, quiet {target:.2f}, settled {late:.2f} mm')


def self_test():
    def sample(n, peaks, recorded):
        for f in range(n):
            track = min(1., max(0., (520-f)/41)) if recorded else 0.
            blink = max(max(0., 1.-abs(f-p)/7) for p in peaks)
            row = [track]
            for lower, upper in (OPEN[:2], OPEN[2:]):
                row.extend((lower-1.7*blink, upper-.9*(1-track)*(1-blink)-8.5*blink))
            yield 'LogTemp: YARD_LIDS ' + ' '.join(map(str, (f, *row)))
    q = read(sample(960, [190, 546, 858], False), 'Quiet', 960)
    l = read(sample(720, SEALS, True), 'Listening', 720)
    verify(q, l, False)
    for reason, bad_q, bad_l in (
        ('frozen', [q[0]]*960, l),
        ('missed seal', q, l[:210]+[l[0]]*20+l[230:]),
        ('one eye frozen', [(*r[:3], *q[0][3:]) for r in q], l),
        ('unsoftened', [(r[0], *OPEN) if r == q[0] else r for r in q], l),
        ('snap', q, l[:490]+[(l[490][0], *q[190][1:])]+l[491:]),
        ('takeover', q, l[:630]+[l[0]]*90)):
        try:
            verify(bad_q, bad_l, False)
        except ValueError:
            continue
        raise ValueError(f'Accepted broken fixture {reason}')
    print('Aperture self-test passed, including six negative controls')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--quiet', type=Path, default=SAVED / 'NellYardQuiet.log')
    parser.add_argument('--listening', type=Path, default=SAVED / 'NellYardListening.log')
    args = parser.parse_args()
    try:
        if args.self_test:
            self_test()
        else:
            with args.quiet.open() as q, args.listening.open() as l:
                verify(read(q, 'Quiet', 960), read(l, 'Listening', 720))
    except (OSError, ValueError) as err:
        sys.exit(f'Aperture check failed: {err}')
