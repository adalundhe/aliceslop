#!/usr/bin/env python3
"""Compare the final Strands attachment points to the independent Blender stage export."""
import argparse
import math
from pathlib import Path
import re

GAME = Path(__file__).resolve().parents[1] / 'AliceSlop'
BONES = ('skull', 'upper thorax', 'left sleeve', 'right sleeve', 'ribs')
N = 300


def stage():
    source = (GAME / 'Source/AliceSlop/OrraTurnStage.inl').read_text()
    keys = []
    for line in source.splitlines():
        row = re.findall(r'FVector\(([^)]+)\)', line)
        if row:
            if len(row) != 6:
                raise ValueError('Expected five anchors and one camera')
            keys.append(tuple(float(v) for p in row[:5] for v in p.split(',')))
    if len(keys) != 108:
        raise ValueError('Incomplete Turn source')
    for frame in range(N):
        t = min(107, frame*24./60.)
        i = min(106, int(t))
        yield (frame, 129+t, *(x+(y-x)*(t-i) for x,y in zip(keys[i], keys[i+1])))


def measured(log, name):
    return [tuple(map(float, row.split())) for row in re.findall(r'\bYARD_'+name+' (.*)', log)]


def compare(targets, samples, joints):
    if len(samples) != N or len(joints) != N:
        raise ValueError(f'Incomplete recording, pins {len(samples)}, components {len(joints)}')
    errors = [0.] * len(BONES)
    for f, (a,b,j) in enumerate(zip(targets,samples,joints)):
        if len(b)!=17 or len(j)!=38 or not all(map(math.isfinite, (*b,*j))):
            raise ValueError(f'Invalid output at frame {f}')
        if b[0] != f or j[0] != f or abs(a[1]-b[1])>.0001 or j[1]<.99999:
            raise ValueError(f'Wrong source clock or incomplete rig weight at frame {f}')
        for k, bone in enumerate(BONES):
            pos = slice(2+3*k,5+3*k)
            gap = math.dist(a[pos], b[pos])
            errors[k] = max(gap, errors[k])
            if gap > .01:
                raise ValueError(f'{bone} moved {gap*10:.4f} mm off the Turn track at frame {f}')
        for i in range(2):
            # The global sole correction can move the whole body vertically.
            # Test XY directly and relative height between the two sleeves.
            if math.dist(b[8+3*i:10+3*i], j[2+9*i:4+9*i])>.002:
                raise ValueError(f'Late shoulder override at frame {f}')
        if abs((b[10]-b[13])-(j[4]-j[13]))>.002:
            raise ValueError(f'Late shoulder tilt override at frame {f}')
    return errors


def test(targets):
    joints = []
    for row in targets:
        j = [row[0], 1.]+[0.]*36
        j[2:5], j[11:14] = row[8:11],row[11:14]
        joints.append(j)
    compare(targets,targets,joints)
    for index in (1,8,11):
        bad = [list(r) for r in targets]
        bad[291][index] += .7
        try:
            compare(targets,bad,joints)
        except ValueError as error:
            print('Rejected', error)
        else:
            raise AssertionError('A stale clock or shifted shoulder passed')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--self-test',action='store_true')
    p.add_argument('log', nargs='?', type=Path, default=GAME/'Saved/NellYardStrands.log')
    args=p.parse_args()
    expected=list(stage())
    if args.self_test:
        test(expected)
    else:
        text=args.log.read_text(errors='replace')
        values=compare(expected, measured(text,'ATTACH'), measured(text,'REST'))
        print(f'All {N} frames including the final hold. Maximum error in mm')
        for bone,error in zip(BONES,values):
            print(f'{bone} {error*10:.6f}')
