"""Measure movement-compensated flicker AND correlated detail in the published pairs.

Use Blender's Python with NumPy. Reuses the Night camera tracker and patch
estimator. Larger correlated gradients can also mean higher lighting contrast.
They do not, by themselves, demonstrate superior image quality.
"""
import argparse
from pathlib import Path
import subprocess
import sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'Art'))
import check_nell_shimmer as night

# Stay inside the hair through the turn. These are image-space patches,
# not tracking labels for particular hairs. Each patch estimates its own flow.
REAR = {'crown': [(428,155,490,199),(503,180,568,232)],
        'tie': [(351,303,406,339),(452,295,491,332)],
        'lengths': [(330,500,377,575),(410,538,472,598),(535,540,583,606)]}


def decode(path, front):
    width, height, frames = (1008,1288,192) if front else (992,1120,52)
    info = subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0',
            '-show_entries','stream=width,height,nb_frames,r_frame_rate','-of','csv=p=0',str(path)])
    # Compare the same 24 Hz instants in both generations. Take the first
    # engine sample on or after each source pose, never mix adjacent frames.
    pick = ''
    if info.strip() == f'{width*2},{height},60/1,{frames*5//2}'.encode():
        pick = "select='eq(mod(n,5),0)+eq(mod(n,5),3)',settb=1/24,setpts=N,"
    elif info.strip() != f'{width*2},{height},24/1,{frames}'.encode():
        raise ValueError(f'{path} unexpected geometry, speed or length {info}')
    x,y,r,b = night.FIELD if front else (275,90,660,660)
    w,h = r-x,b-y
    # Decode both sides at their native resolution. Crop in RGB so odd
    # offsets cannot round to the previous chroma sample.
    vf = (f'format=rgb24,split[a][b];[a]crop={w}:{h}:{x}:{y}[l];'
          f'[b]crop={w}:{h}:{x+width}:{y}[r];[l][r]hstack')
    args = ['ffmpeg','-nostdin','-v','error','-xerror','-i',str(path),
            '-filter_complex',pick+vf,'-fps_mode','passthrough','-pix_fmt','rgb24','-f','rawvideo','-']
    with subprocess.Popen(args,stdout=subprocess.PIPE) as process:
        for i in range(frames):
            data = process.stdout.read(6*w*h)
            if len(data)!=6*w*h:
                raise ValueError(f'Short decode at {path} {i}')
            raw = np.frombuffer(data,'u1').reshape(h,2,w,3).transpose(1,0,2,3) @ np.array([.2126,.7152,.0722],'f')
            smooth = raw
            for axis in (1,2):
                smooth=(np.roll(smooth,-1,axis)+np.roll(smooth,1,axis)+2*smooth)*.25
            yield tuple(zip(raw,smooth))
        if process.wait():
            raise ValueError(f'ffmpeg failed on {path}')


def assess(path,front):
    pairs=decode(path,front)
    prev=None
    cur=next(pairs)
    anchor=cur[0][1]
    regions={k:night.REGIONS[k] for k in ('hair','skin','eyes')} if front else REAR
    rows={k:[] for k in regions}
    for following in pairs:
        # A single head track, independent local motion estimates on each
        # side. No brightness matching or retiming. Measure raw luma.
        offset=night.head_location(anchor,cur[0][1]) if front else (night.FIELD[0]-275,night.FIELD[1]-90)
        for area,patches in regions.items():
            boxes=[night.local_box(box,offset) for box in patches]
            rows[area].append([night.measure(prev[k] if prev else None,cur[k],following[k],boxes,False)
                               for k in (0,1)])
        prev,cur=cur,following
    return {k:np.nanmean(v,axis=0) for k,v in rows.items()}


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--previous',action='store_true')
    args=parser.parse_args()
    print('Each group shows Blender, previous Unreal, current Unreal.' if args.previous else
          'Each group shows Blender, current Unreal.')
    for take in ('Listening','Strands'):
        root=ROOT/'Previews'
        name=f'Nell-{take}-Comparison.mp4'
        current=assess(root/name,take=='Listening')
        prior=assess(root/'Reviews'/'Previous'/name,take=='Listening') if args.previous else {}
        for patch,values in current.items():
            series=[values[0],prior[patch][1],values[1]] if prior else values
            print(f'{take} {patch}', *(label+' '+'/'.join(f'{row[i]:.3f}' for row in series)
                                      for i,label in enumerate(night.COLUMNS) if i in (0,2,5,6)))
