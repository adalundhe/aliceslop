"""Reject empty UE debug captures before presenting them as evidence."""
from pathlib import Path
import subprocess
import sys

def samples(path):
    # Sample away from the debug legend. Old SW/HW views were uniformly
    # black or yellow except for the legend and one level of dither.
    return subprocess.check_output([
        'ffmpeg', '-nostdin', '-v', 'error', '-i', str(path),
        '-vf', 'crop=iw-100:ih-150:50:75,scale=144:80:flags=area,format=gray',
        '-frames:v', '1', '-f', 'rawvideo', '-'])

def check(path):
    failed=[]
    frames=[]
    for code,label in [('00_00','Rendered'),('01_03','Scene'),('02_05','Cache'),
                       ('03_04','Reflections'),('04_13','Indirect'),('05_00','Restored')]:
        y=samples(path/f'light{code}.png')
        if len(y)!=144*80:
            raise ValueError('Missing frame '+label)
        frames.append(y)
        values=sorted(y)
        span=values[-116]-values[115]
        print(f'{label:<12} 1st–99th percentile span {span:3d} /255')
        if span<4:
            failed.append(label)
    if len(set(frames[1:5]))<4:
        failed.append('identical visualizations')
    if failed:
        raise SystemExit('Inspect nearly uniform or repeated passes — '+', '.join(failed))

if __name__=='__main__':
    check(Path(sys.argv[1]))
