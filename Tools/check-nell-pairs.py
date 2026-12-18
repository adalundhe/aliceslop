#!/usr/bin/env python3
"""Inspect every source frame and its actual Yard sample. Requires NumPy and ffmpeg.

Run with Blender's bundled python on macOS. Never align, grade or sharpen images.
Large errors can indicate a change of lighting or framing. These scores only
prioritize visual review. They do not establish that two performances match.
"""
import argparse
import csv
import json
import re
import subprocess
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SPECS = {
    # Blender clip, Unreal clip, Blender frames, first time in Yard frames, fixed normalized inspection region
    "listening": ("Listening", "Listening", 192, 0, (.28,.08,.77,.96)),
    "hands": ("Glove", "Hands", 168, 0, (.07,.15,.76,.86)),
    "window": ("Window", "Performance", 60, 107.5, (.315,.245,.575,.65)),
    "previous": ("Window-Previous", "Performance", 60, 107.5, (.315,.245,.575,.65)),
    "strands": ("Strands", "Strands", 52, 0, (.25,.15,.71,.92)),
}
COUNTS = dict(Hands=420, Performance=1200, Strands=300, Walk=720, Listening=720)


def source(path):
    result = subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0',
        '-show_entries','stream=width,height,nb_frames,r_frame_rate','-of','json',str(path)])
    stream, = json.loads(result)['streams']
    return tuple(int(stream[k]) for k in ('width','height','nb_frames'))+(stream['r_frame_rate'],)


def sequence(path, w, h):
    cmd = ['ffmpeg','-nostdin','-v','error','-xerror','-i',str(path),'-map','0:v:0',
           '-vf',f'scale={w}:{h}:flags=area','-pix_fmt','rgb24','-f','rawvideo','-']
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as reader:
        while True:
            data=reader.stdout.read(3*w*h)
            if not data:
                break
            yield np.frombuffer(data, np.uint8).reshape(h,w,3).astype(np.float32)
        if reader.wait():
            raise RuntimeError(f"Video decode failed for {path}")


def check_log(label):
    log=(ROOT/'AliceSlop/Saved'/f'NellYard{label}.log').read_text(errors='replace')
    errors=[s for s in log.splitlines() if any(w in s for w in (
        'NaNs found on Bounds','Ensure condition failed:', 'Fatal error:', 'LogTemp: Error:',
        'Retaining cast hair', 'Retaining fitted cast hair', 'Using procedural face', 'Failed to compile Material'))]
    if errors:
        raise ValueError(errors[0])
    for tag, count in [('NIGHT fitted',1), ('HANDS: two HC01',1), ('GROOM fitted',1),
                       ('FIBRES ',1), ('HINGE ',2), ('STRAIN ',6)]:
        if log.count('ORRA '+tag)!=count:
            raise ValueError(f"{label} missing or repeated {tag}")
    frames=list(map(int,re.findall(r'YARD_VIEW (\d+) ',log)))
    if frames!=list(range(COUNTS[label])):
        raise ValueError(f'{label} frame IDs incomplete')
    return log


def shadow_report(label,log):
    # The non-Nanite queue diagnostic indicates extra work. A page pool
    # overflow actually omits parts of the shadow map. Keep these separate.
    failed=[s for s in log.splitlines() if 'virtual shadow map page pool overflow' in s.lower()]
    if failed:
        print(f'{label} lighting failed. {failed[0]}')
    settings=[]
    for key in ('AntiAliasingMethod','TemporalAACurrentFrameWeight','ScreenPercentage',
                'Tonemapper.Sharpen','Shadow.Virtual.MaxPhysicalPages',
                'Shadow.Virtual.SMRT.RayCountLocal'):
        values=re.findall(r'Set CVar \[\[r\.'+re.escape(key)+r':([^\]]+)\]\]',log)
        if values:
            settings.append(f'{key}={values[-1]}')
    print(label, 'recorded settings', *settings)
    return not failed


def review(name,out):
    ref, label, count, start, box = SPECS[name]
    night=ROOT/'Previews'/f'Nell-Night-{ref}.mp4'
    yard=ROOT/'Previews'/f'Nell-Yard-{label}.mp4'
    log=check_log(label)
    shadow_ok=shadow_report(label,log)
    w,h,n,hz=source(night)
    yw,yh,yn,yhz=source(yard)
    if (n,hz)!=(count,'24/1') or (yn,yhz)!=(COUNTS[label],'60/1'):
        raise ValueError(f'{label} frame count or clock changed')
    # Both historical Window references share the 1600x1496 performance
    # camera. Its gate is 0.38% wider than their 114:107 film gate.
    shared_window = label=='Performance' and (yw,yh)==(1600,1496) and w*107==114*h
    if (yw*h!=w*yh and not shared_window) or yw<w or yh<h:
        raise ValueError(f'{label} needs at least {w}x{h} at the reference aspect. Got {yw}x{yh}')
    print(f'{label} source {w}x{h}, recorded {yw}x{yh}')
    frame_ids={int(start+i*2.5+.5): i for i in range(n)}
    if label=='Performance':
        samples={int(f):(float(time),float(blend)) for f,time,blend in
                 re.findall(r'YARD_LOOK (\d+) ([\d.]+) ([\d.]+)',log)}
        for k,i in frame_ids.items():
            t, blend=samples[k]
            if abs(t-140-i)>.201 or blend<.999:
                raise ValueError(f'Exposed frame {k} at {t} blend {blend}')
    # Common pixel grid for measurement only. Inspect flagged frames at native resolution.
    h=round(512*h/w); w=512
    x,y,r,b=[int(a*m) for a,m in zip(box,(w,h,w,h))]
    def region(img):
        return img[y:b,x:r]
    src=sequence(night,w,h)
    samples=[]
    prev=older=None
    rows=[]
    for k,img in enumerate(sequence(yard,w,h)):
        small=region(img)
        if k in frame_ids:
            a=region(next(src))
            samples.append((frame_ids[k], k, np.abs(a-small).mean(), a.mean(), small.mean(),
                            *np.mean(small-a,axis=(0,1))))
        delta=0. if prev is None else np.abs(small-prev).mean()
        # High local acceleration of image brightness identifies pops, but
        # also catches ordinary fast turns and occlusions. Inspect the frame.
        accel=0. if older is None else np.abs(small-2*prev+older).mean()
        rows.append((k,delta,accel))
        older,prev=prev,small
    if len(samples)!=n or len(rows)!=COUNTS[label] or next(src,None) is not None:
        raise ValueError('Incomplete decode')
    for suffix,headers,records in [('pairs','night,yard,rgb_mae,night_mean,yard_mean,dr,dg,db',samples),
                                    ('motion','yard,delta,temporal_second_difference',rows)]:
        with (out/f'{name}-{suffix}.csv').open('w',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(headers.split(','))
            writer.writerows(records)
    pairs=np.array(samples)
    print(f'{name}  {n}/{n} source frames. 8-bit RGB mean abs. diff {pairs[:,2].mean():.2f}, '
          f'region mean source {pairs[:,3].mean():.1f}, Yard {pairs[:,4].mean():.1f}')
    for title,data in [('Largest differences (source, yard)',samples),('Largest temporal changes (yard)',rows)]:
        print(' ',title,[d[0] if len(d)==3 else d[:2] for d in sorted(data,key=lambda v:-v[2])[:4]])
    return shadow_ok


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--require-shadows',action='store_true',
                        help='Fail after reporting all clips if Unreal dropped shadow pages.')
    parser.add_argument('clips',choices=tuple(SPECS),nargs='+')
    args=parser.parse_args()
    out=ROOT/'AliceSlop/Saved/NellReview'
    out.mkdir(exist_ok=True)
    results=[review(clip,out) for clip in args.clips]
    if args.require_shadows and not all(results):
        raise SystemExit('Shadow allocation failed in one or more shots')
