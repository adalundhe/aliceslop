"""Probe the dry Listening view in fixed camera windows under the original display transform.

Use the Python included with Blender. No postprocess is applied to the sources.
--omit reads a settled exposure with one emitter disabled at a time.
--movies compares the last two dry Listening deliveries every half second.
Manual landmark offsets follow the turn approximately, without warping pixels.
"""
import argparse
import json
from pathlib import Path
import subprocess
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
SAVED=ROOT/'AliceSlop/Saved'
OUT=ROOT/'Previews'
REGIONS={
    'brow plane':(525,148,552,168),
    'lit cheek':(515,195,532,210),
    'far cheek':(560,192,576,213),
    'eyes':(515,177,573,190),
    'hair centre':(516,118,557,133),
    'hair edge':(486,139,503,164),
    'white pleats':(563,317,606,356),
    'red panel':(500,299,532,340),
    'puff sleeve':(420,309,469,382),
    'chin':(533,233,554,247),
}

def read(path):
    cmd=['ffmpeg','-v','error','-nostdin','-threads','1','-i',str(path),
         '-filter_threads','1','-frames:v','1','-vf','scale=1008:1288:flags=lanczos',
         '-f','rawvideo','-pix_fmt','rgb24','-']
    return np.frombuffer(subprocess.check_output(cmd),np.uint8).reshape(1288,1008,3)

# Pixel offsets measured on the dry Blender reference at frames 0,30,...450
# of the comparison. Use the same windows in both engines and in both takes.
# Head follows the near eye, bodice follows the centre of the blue brooch.
HEAD=((0,0),(0,0),(1,0),(1,-1),(0,-1),(1,-2),(9,-2),(12,2),
      (17,5),(17,4),(14,4),(13,3),(14,3),(14,3),(13,4),(13,4))
BROOCH=(0,0,1,1,1,1,5,10,10,11,11,11,10,10,10,9)

def stats(rgb,origin_y=0,index=0):
    values={}
    for name,(x,y,r,b) in REGIONS.items():
        dx,dy=(BROOCH[index],0) if name in ('white pleats','red panel','puff sleeve') else HEAD[index]
        patch=rgb[y+dy-origin_y:b+dy-origin_y,x+dx:r+dx].astype(float)
        if patch.shape!=(b-y,r-x,3):
            raise ValueError('Incomplete sample for '+name)
        luma=patch @ np.array([.2126,.7152,.0722])
        values[name]=np.array([luma.mean(),np.percentile(luma,95),np.percentile(luma,95)-np.percentile(luma,5),
                               (patch[...,0]-patch[...,2]).mean()])
    return values

def summary(name,a,b):
    print(name+'    mean / P95 / P95–P05 / R−B (display codes)')
    for k in REGIONS:
        print(f'{k:14}  '+' '.join(f'{i:5.1f}' for i in a[k])+'   '+' '.join(f'{i:5.1f}' for i in b[k]))
    for subset,keys in (('face',('brow plane','lit cheek','far cheek','chin')),('cloth',('white pleats','red panel','puff sleeve'))):
        print(subset, 'mean absolute regional differences',np.round(np.mean([abs(a[k]-b[k]) for k in keys],axis=0),2))

def delivery(path):
    info=json.loads(subprocess.check_output([
        'ffprobe','-v','error','-select_streams','v:0','-show_entries',
        'stream=width,height,avg_frame_rate,nb_frames:format_tags=comment','-of','json',str(path)]))
    stream=info['streams'][0]
    if (tuple(stream.get(k) for k in ('width','height','avg_frame_rate','nb_frames')) != (2016,1288,'60/1','480')
            or info['format'].get('tags',{}).get('comment')!='Dry Listening Blender RGB 24 | Yard RGB 60'):
        raise ValueError(f'Expected a dry Listening comparison at 60 Hz in {path}')
    # Decode the same rows of both sides without scaling or interpolation.
    y=min(rect[1] for rect in REGIONS.values())-8
    height=max(rect[3] for rect in REGIONS.values())+8-y
    raw=subprocess.check_output([
        'ffmpeg','-v','error','-nostdin','-threads','2','-i',str(path),'-filter_threads','1',
        '-vf',f"select='not(mod(n,30))',crop=2016:{height}:0:{y}",'-fps_mode','passthrough',
        '-f','rawvideo','-pix_fmt','rgb24','-'])
    frames=np.frombuffer(raw,np.uint8).reshape(16,height,2016,3)
    for half in np.split(frames,2,axis=2):
        samples=[stats(frame,y,i) for i,frame in enumerate(half)]
        yield {key:np.stack([frame[key] for frame in samples]) for key in REGIONS}

def movies():
    for label,folder in [('previous',OUT/'Reviews/Previous'),('current',OUT)]:
        left,right=delivery(folder/'Nell-Listening-Comparison.mp4')
        print(label,'over 16 samples. Mean brightness L/R, mean absolute gap in brightness, P95, range and R−B')
        for key in REGIONS:
            a,b=left[key],right[key]
            print(f'{key:14} {a[:,0].mean():5.1f} {b[:,0].mean():5.1f}  ',np.abs(a-b).mean(axis=0).round(2))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    source=parser.add_mutually_exclusive_group()
    source.add_argument('--omit',action='store_true')
    source.add_argument('--movies',action='store_true')
    parser.add_argument('--previous',action='store_true')
    source.add_argument('--review',action='store_true')
    args=parser.parse_args()
    if args.movies:
        return movies()
    review=SAVED/'NellReviewFrames/OrraYardListening'
    ref=stats(read(SAVED/'NellDry/Listening/take0097.png'))
    if args.omit:
        log=SAVED/'NellDryOmit.log'
        text=log.read_text(errors='replace')
        if '-YardNightRain' in text or 'NELL_OCIO_READY' not in text:
            raise ValueError('Expected dry Yard and active OCIO view')
        full=stats(read(review/'omitNone.png'))
        summary('Blender, then UE',ref,full)
        print('Mean display difference with each emitter removed. Not additive in display space.')
        names=['Sun','Bounce','Window','Sky','Edge','Floor','WarmRim','CoolRim']
        print('              '+' '.join(f'{n:>7s}' for n in names))
        changes=[]
        for n in names:
            if 'YARD_LIGHT omit '+n not in text:
                raise ValueError('missing emitter '+n)
            changes.append(stats(read(review/f'omit{n}.png')))
        for k in REGIONS:
            print(f'{k:14}'+' '.join(f'{full[k][0]-s[k][0]:7.1f}' for s in changes))
    else:
        current=(review if args.review else SAVED/'OrraYardListening')/'take0000.png'
        summary('Blender, then UE',ref,stats(read(current)))
        if args.previous:
            summary('Blender, then prior UE (decoded H.264)',ref,stats(read(OUT/'Reviews/Previous/Nell-Yard-Listening.mp4')))

if __name__=='__main__':
    main()
