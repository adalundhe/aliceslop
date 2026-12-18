#!/usr/bin/env python3
"""Measure the first 30 decoded Yard Close frames at their native pixel size.

  python3 -B Tools/check-nell-freckles.py --baseline-only
  python3 -B Tools/check-nell-freckles.py
  python3 -B Tools/check-nell-freckles.py --self-test

Display luma code values from the H.264 Y plane, never linear light or
material IDs. Only valid for this fixed 1600x1000 framing. The nose tip
is used for image registration only. No frame is denoised or sharpened.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

try:
    import numpy as np
except ImportError:
    python = next(Path('/Applications/Blender.app/Contents/Resources').glob('*/python/bin/python3.*'), None)
    if python is None or python.resolve() == Path(sys.executable).resolve():
        sys.exit("Requires NumPy, as shipped with Blender.")
    os.execv(python, [str(python), '-B', *sys.argv])

PREVIEWS = Path(__file__).resolve().parents[1]/'Previews'
NAME = 'Nell-Yard-Close.mp4'
LEFT, TOP, WIDTH, HEIGHT, COUNT = 630, 458, 322, 162, 30
# Pixel rectangles, right and bottom exclusive. Viewer-relative sides.
REGIONS = {
    'left cheek': (658, 501, 720, 537),
    'nose flank': (720, 491, 752, 536),
    'right cheek': (850, 487, 922, 530),
    'left control': (665, 554, 720, 590),
    'right control': (873, 545, 928, 584),
}
CONTROL = {'left cheek':'left control', 'nose flank':'left control', 'right cheek':'right control'}
ANCHOR = (715, 525, 860, 590)


def decode(path, frames):
    info = json.loads(subprocess.check_output([
        'ffprobe', '-v','error','-select_streams','v:0','-show_entries',
        'stream=width,height,avg_frame_rate,pix_fmt,codec_name,nb_frames','-of','json',str(path)]))['streams'][0]
    keys = ('width','height','avg_frame_rate','pix_fmt','codec_name','nb_frames')
    if tuple(info[k] for k in keys) != (1600,1000,'60/1','yuv420p','h264',str(frames)):
        raise ValueError(f'Unexpected delivery metadata for {path}: {info}')
    data = subprocess.check_output([
        'ffmpeg','-v','error','-threads','1','-filter_threads','1','-i',str(path),
        '-vf',f'crop={WIDTH}:{HEIGHT}:{LEFT}:{TOP},extractplanes=y',
        '-frames:v',str(COUNT),'-pix_fmt','gray','-threads','1','-f','rawvideo','-'])
    return np.frombuffer(data, np.uint8).reshape(COUNT,HEIGHT,WIDTH).astype(np.float64)


def box(image, radius):
    """Rolling square mean. Only interior values are sampled."""
    k = 2*radius+1
    s = np.pad(image, ((radius+1,radius),)*2, mode='edge').cumsum(axis=0).cumsum(axis=1)
    return (s[k:,k:]+s[:-k,:-k]-s[:-k,k:]-s[k:,:-k])/(k*k)


def patch(image, window, xy=(0,0)):
    """Continuous crop. For spatial measures callers supply integer positions."""
    a,b,c,d = window
    dx,dy = np.floor(xy).astype(int)
    x,y = a-LEFT+dx, b-TOP+dy
    fx,fy = xy[0]-dx,xy[1]-dy
    tile = image[y:y+d-b+1,x:x+c-a+1]
    if tile.shape != (d-b+1,c-a+1):
        raise ValueError('Tracked region left the inspected crop')
    if fx == fy == 0:
        return tile[:-1,:-1]
    row = tile[:,:-1]*(1.-fx)+tile[:,1:]*fx
    return row[:-1]*(1.-fy)+row[1:]*fy


def register(template, frame):
    # Use a smoothed nose contour independent of the texture under test.
    bounds = (12,9)
    a,b,c,d = ANCHOR
    region = patch(box(frame,3),(a-bounds[0],b-bounds[1],c+bounds[0],d+bounds[1]))
    grid = np.lib.stride_tricks.sliding_window_view(region,template.shape)[...,::3,::3]
    t = template[::3,::3]-template[::3,::3].mean()
    grid = grid-grid.mean(axis=(-1,-2),keepdims=True)
    denom = np.sqrt((t*t).sum()*np.einsum('ijkl,ijkl->ij',grid,grid))
    score = np.einsum('ijkl,kl->ij',grid,t)/np.maximum(denom,1.e-8)
    y,x = np.unravel_index(score.argmax(),score.shape)
    if min(y,x,score.shape[0]-1-y,score.shape[1]-1-x)==0 or score[y,x]<.96:
        raise ValueError(f'Unmatched framing or pose at the nose (peak correlation {score[y,x]:.3f})')

    def refine(a,b,c):
        return .5*(a-c)/(a-2*b+c) if a+c<2*b else 0.

    return np.array((x+refine(*score[y,x-1:x+2]), y+refine(*score[y-1:y+2,x])))-bounds, score[y,x]


def analyse(frames, template):
    tracks = [register(template,frame) for frame in frames]
    xy = np.stack([t[0] for t in tracks])
    # The inspected 16:33:08 take shifts 4.3 px into its second frame.
    motion = np.linalg.norm(np.diff(xy,axis=0),axis=1)
    if np.linalg.norm(xy[0])>2. or motion[0]>5.5 or motion[1:].max()>3. or motion[16:].max()>.5:
        raise ValueError('Initial pose or frame-to-frame motion differs from the inspected close-up')
    # Remove broad light gradients before taking a local slope. The finer
    # residual measures all high frequencies, including codec edges and noise.
    spots, residuals = [], []
    for f in frames:
        detail = box(f,1)
        spots.append(box(f,5)-detail)
        residuals.append(f-detail)
    results = {}
    for name,window in REGIONS.items():
        native = [patch(v,window,np.rint(p)) for v,p in zip(spots,xy)]
        edge = [np.percentile(np.hypot(*np.gradient(v)),90) for v in native]
        fine = [rms(patch(v,window,np.rint(p))) for v,p in zip(residuals,xy)]
        # Align both residuals at the midpoint, so the earlier and later
        # sample receive equal interpolation filtering, even on half pixels.
        change = []
        for i in range(1,len(xy)):
            centre = np.rint((xy[i]+xy[i-1])*.5)
            half = (xy[i]-xy[i-1])*.5
            delta = patch(residuals[i],window,centre+half)-patch(residuals[i-1],window,centre-half)
            change.append(rms(delta))
        # Only the persistent dark marks on the reference define positions.
        stable = np.median([patch(v,window,p) for v,p in zip(spots,xy)],axis=0)
        results[name] = (np.median(edge),np.median(fine),np.median(change),np.percentile(change,95),
                         np.median(change[16:]),stable)
    return results, xy, min(t[1] for t in tracks)


def rms(value):
    return np.sqrt(np.mean(value*value))


def landmarks(stable):
    # Select up to 10 separated local dark peaks once, on the old movie.
    y,x = np.indices(stable.shape)
    selected = []
    score = stable.copy()
    score[:3,:]=score[-3:,:]=score[:,:3]=score[:,-3:]=0.
    for _ in range(10):
        j,i = np.unravel_index(score.argmax(),score.shape)
        if score[j,i]<1.5:
            break
        selected.append((j,i))
        score[(x-i)**2+(y-j)**2<7**2] = 0.
    if not selected:
        raise ValueError('No stable reference marks in a measured region')
    return tuple(zip(*selected))


def report(takes):
    print('First 30 frames at 60 fps, 8-bit Y codes. Registered on the nose. Sides are screen-relative.')
    print('Edge = median P90 local slope in Y/pixel. HF = fine RMS. Shimmer = consecutive aligned HF difference RMS.')
    print('Shimmer and P95 use all 29 pairs. Settled uses the median between frames 16 and 29 (zero-based).')
    print('Marks = median local darkness at the same persistent reference spots. Ratios use the lower cheek on that side.')
    reference = takes[0][1][0]
    points = {k:landmarks(reference[k][-1]) for k in CONTROL}
    for label,(stats,xy,quality) in takes:
        print(f'{label}   minimum anchor correlation {quality:.4f}, max displacement {np.linalg.norm(xy,axis=1).max():.2f} px')
        print('region             edge     HF   shimmer   P95  settled   marks (n)    HF/skin  edge/skin')
        for name,(edge,fine,shimmer,p95,settled,stable) in stats.items():
            suffix = ''
            if name in CONTROL:
                index = points[name]
                skin = stats[CONTROL[name]]
                suffix = f'{np.median(stable[index]):8.3f} ({len(index[0]):2})   {fine/skin[1]:7.3f}    {edge/skin[0]:7.3f}'
            print(f'{name:15s} {edge:7.3f} {fine:6.3f}   {shimmer:6.3f} {p95:6.3f}  {settled:6.3f} {suffix}')
    print('Grain can raise HF and edge. Read marks together with both controls and shimmer. Motion, lighting and H.264 affect every measurement.')


def self_test():
    rng = np.random.default_rng(529)
    frame = box(rng.normal(82.,25.,(HEIGHT,WIDTH)),4)
    start = patch(box(frame,3),ANCHOR)
    clean = np.stack([np.roll(frame, min(i//4,4), axis=1) for i in range(COUNT)])
    stats,positions,_ = analyse(clean,start)
    if np.max(np.abs(positions[:,0]-np.minimum(np.arange(COUNT)//4,4)))>.15 or stats['left cheek'][2]>.01:
        raise ValueError('Tracking failed on a rigid translation')
    noisy = clean+rng.normal(0.,.6,clean.shape)
    bad,_,_ = analyse(noisy,start)
    if bad['left cheek'][1]<=stats['left cheek'][1] or bad['left cheek'][2]<=.4:
        raise ValueError('Injected grain escaped HF or shimmer measurement')
    try:
        register(start,np.roll(frame,42,axis=0))
    except ValueError:
        print('Translated detail, added noise and wrong-framing checks passed.')
        return
    raise ValueError('Accepted a mismatched shot')


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('--current',type=Path,default=PREVIEWS/NAME)
    args.add_argument('--previous',type=Path,default=PREVIEWS/'Reviews/Previous'/NAME)
    args.add_argument('--review',action='store_true',help='require two short 30-frame shader tests instead of full deliveries')
    mode = args.add_mutually_exclusive_group()
    mode.add_argument('--baseline-only',action='store_true')
    mode.add_argument('--self-test',action='store_true')
    opt = args.parse_args()
    if opt.self_test:
        self_test()
    else:
        try:
            frames = COUNT if opt.review else 480
            current = decode(opt.current,frames)
            template = patch(box(current[0],3),ANCHOR)
            if opt.baseline_only:
                report([(str(opt.current),analyse(current,template))])
            else:
                old = decode(opt.previous,frames)
                if np.array_equal(old,current):
                    raise ValueError('The two decoded sample windows are identical')
                a = analyse(old,template)
                b = analyse(current,template)
                if np.max(np.linalg.norm(a[1]-b[1],axis=1))>2.:
                    raise ValueError('The two head paths differ by over two pixels')
                report([(str(opt.previous),a),(str(opt.current),b)])
        except ValueError as error:
            sys.exit(f'Cannot compare: {error}')
