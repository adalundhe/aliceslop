"""Read pressure-free pigment, height and roughness differences from native prints."""
import json,math,statistics,sys
from pathlib import Path
a,b=[json.loads(Path(f).read_text())for f in sys.argv[1:]]
if set(b)!={'WheelClay','DockSilt'}:raise ValueError('Missing approved issue')
for key in b:
    first,second=a[key],b[key]
    if first['digest']==second['digest'] or first['side']!=second['side'] or first['spanMm']!=second['spanMm']:
        raise ValueError('Wrong edition or scale')
    for span in ('63','320'):
        def series(source):
            windows=source['windows'][span]
            return [[statistics.median(w['profiles'][j]['rmsAcrossOverAlong'][k] for w in windows)
                     for k in range(3)]for j in range(4)]
        old,new=series(first),series(second)
        for x,y in zip(old,new):
            if not all(math.isfinite(v)and v>0. for v in x+y):raise ValueError('Missing directional gradients')
        def average(rows):
            return [round(statistics.fmean(abs(math.log(x[k])) for x in rows),4) for k in range(3)]
        print(key,span,'mm mean absolute log Y/X pigment/height/roughness',average(old),'to',average(new),
              'first pitch',old[0],'to',new[0])
        if span=='63' and average(new)[0]>=average(old)[0]:
            raise ValueError('Local horizontal bias persists '+key)
