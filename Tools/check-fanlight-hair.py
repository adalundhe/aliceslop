"""Compare short unaltered and encoded windows in the dry Fanlight take.

Uses the Course patch metric on the fixed portrait framing. Higher aligned
second difference may also mean disocclusion, light change or focus pull.
Read alongside shared edge energy. This is a sample, not a flicker guarantee.
"""
import os
import runpy
import sys
from pathlib import Path

try:
    import numpy as np
except ImportError:
    binary = next(Path('/Applications/Blender.app/Contents/Resources').glob('*/python/bin/python3.*'), None)
    if not binary or binary.resolve() == Path(sys.executable).resolve():
        raise
    os.execv(str(binary), [str(binary), '-B', *sys.argv])

course = runpy.run_path(str(Path(__file__).with_name('check-nell-course-detail.py')))
night = course['night']
WINDOWS = {
    5: {'crown': (872, 257, 929, 287), 'hairline': (885, 312, 949, 350),
        'part': (937, 252, 978, 312)},
    47: {'crown': (851, 229, 914, 271), 'hairline': (859, 296, 942, 341),
         'part': (941, 233, 981, 283)},
    85: {'crown': (837, 172, 915, 228), 'hairline': (847, 275, 953, 325),
         'part': (949, 191, 983, 253)},
    284: {'crown': (786, 342, 827, 365), 'hairline': (795, 363, 853, 390),
          'fringe': (921, 418, 952, 472)},
    306: {'crown': (771, 294, 806, 311), 'hairline': (774, 307, 820, 332),
          'fringe': (904, 398, 948, 445)},
}
TRAVEL = {284: (-21,-9), 306: (-22,-36)}

def report(path):
    print(path)
    print('frames      patch         luma  aligned  flicker     edge   peak frame')
    for start, regions in WINDOWS.items():
        x0, y0 = 560, 0
        frames = list(course['decode'](path, start, (x0, y0, 800, 720)))
        # Coarse translation from the parting. Use integer pixel shifts so
        # sampling cannot artificially suppress high-frequency variation.
        dx, dy = TRAVEL.get(start,(0,0))
        frames = [tuple(np.roll(a, (-round(dy*i/7),-round(dx*i/7)), axis=(0,1))
                        for a in frame) for i,(frame,_) in enumerate(frames)]
        for name, (left, top, right, bottom) in regions.items():
            box = (left-x0, top-y0, right-x0, bottom-y0)
            rows = np.array([night.measure(frames[i-1], frames[i],
                             frames[i+1], [box], False) for i in range(1, len(frames)-1)])
            if not np.isfinite(rows).all():
                raise ValueError('Unmeasurable patch')
            peak = int(rows[:, 5].argmax())
            metrics = ''.join(f'{x:9.3f}' for x in rows.mean(axis=0)[[0, 2, 5, 6]])
            print(f'{start:03d}–{start+7:03d}    {name:8}{metrics} {rows[peak,5]:6.3f} f{start+1+peak}')

if __name__=='__main__':
    for item in sys.argv[1:] or ['AliceSlop/Saved/NellFanlightFrames/OrraYardClose', 'Previews/Nell-Fanlight.mp4']:
        report(Path(item))
