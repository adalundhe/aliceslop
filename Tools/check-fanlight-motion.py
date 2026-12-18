"""Verify the actual dry shot, including contact, lighting and mesh readbacks."""
from pathlib import Path
import math
import sys

def samples(text, key, indexed=False):
    rows = [list(map(float, s.split(key+' ',1)[1].split()))
            for s in text.splitlines() if key+' ' in s]
    if len(rows) < 480 or not all(math.isfinite(x) for row in rows for x in row):
        raise ValueError(f'{key} missing frames or invalid numbers')
    if indexed and [r[0] for r in rows] != list(range(480)):
        raise ValueError(f'Incomplete {key} timeline')
    return rows[-480:]

def inspect(text):
    soles=samples(text,'FANLIGHT soles',True)
    tissue=samples(text,'FANLIGHT tissue',True)
    pupil=samples(text,'YARD_PUPIL')
    poses=samples(text,'YARD_VIEW',True)
    if not all(abs(l-want)<.00003 and abs(r-want)<.00003 for _,want,l,r in pupil):
        raise ValueError('Pupil drive did not reach both eye meshes')
    light=[p[0] for p in pupil]
    aperture=[p[1] for p in pupil]
    if max(light)-min(light)<.08 or max(aperture)-min(aperture)<.02:
        raise ValueError('No measurable lighting or pupil transition')
    peak=max(r[1] for r in tissue)
    if not (0 < peak <= .471 and max(r[1] for r in tissue[:240])<.001 and tissue[-1][1]<.001):
        raise ValueError('Unexpected cheek response or incomplete settling')
    gaps=[max(r[k] for r in soles) for k in [1,2]]
    if min(gaps)<1.85 or min(r[-1] for r in soles)>=soles[0][-1]:
        raise ValueError('No bilateral relief or no change to pad geometry')
    travel=poses[-1][1]-poses[0][1]
    if travel<100. or abs(poses[-1][1]-poses[-5][1])>.5:
        raise ValueError('Missing walk or stop')
    print(f'Forward travel {travel:.1f} cm, peak cheek response {peak:.4f} mm')
    print(f'Sole clearance {gaps} cm (at most 7 cm sampled)')
    print(f'Retinal drive {min(light):.4f}–{max(light):.4f}, pupil radius scale {min(aperture):.4f}–{max(aperture):.4f}')
    print('Dry frames with scuffs',sum(bool(r[3]) for r in soles))

if __name__=='__main__':
    inspect(Path(sys.argv[1] if len(sys.argv)>1 else 'AliceSlop/Saved/NellFanlight.log').read_text())
