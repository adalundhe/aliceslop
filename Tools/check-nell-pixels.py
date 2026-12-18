#!/usr/bin/env python3
"""Compare every left/right pair in the three published Nell reviews.

Current pairs require the dry 60 Hz label. Archived pairs can be 24 or 60 Hz.
Use Blender's Python with NumPy and ffmpeg/ffprobe on PATH. Default exits
0 for identical decoded halves, 1 for any difference and 2 for invalid input.
--report-only still reports all differences and allows publication for review.
--self-test tests exactness without reading movies or changing the report.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'AliceSlop/Saved/NellPixels.json'
# x0, y0, x1, y1 as fractions of ONE half, measured from the top left.
# These are fixed inspection windows. They can include a moving silhouette,
# garment, highlights or background and cannot isolate one material's effect.
CASES = {
    'Listening': (192, dict(face=(.47,.11,.61,.20), neck=(.45,.19,.64,.24),
                            bodice=(.42,.24,.64,.36), hand=(.49,.35,.64,.43),
                            feet=(.42,.83,.67,.95))),
    'Glove': (168, dict(fingers=(.08,.22,.36,.73), knuckles=(.30,.20,.52,.70),
                        leather=(.48,.22,.74,.63), cuff=(.71,.10,.88,.62))),
    'Strands': (52, dict(crown=(.38,.12,.66,.27), tied_hair=(.34,.26,.69,.40),
                         lengths=(.30,.40,.68,.85), ends=(.25,.85,.68,1.))),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def inspect(path, name, expected, archived):
    cmd = ['ffprobe', '-v','error', '-select_streams','v:0', '-of','json',
           '-show_entries', 'stream=width,height,nb_frames,pix_fmt,r_frame_rate,avg_frame_rate:frame=best_effort_timestamp_time:format_tags=comment',
           str(path)]
    data = json.loads(subprocess.check_output(cmd))
    return pair_timing(data, name, expected, archived)


def pair_timing(data, name, expected, archived):
    stream, = data['streams']
    w, h = stream['width'], stream['height']
    sizes = {'Listening': (2016,1288), 'Glove': (2880,1036), 'Strands': (1984,1120)}
    require((w,h)==sizes[name] and stream['pix_fmt']=='yuv420p', f'{name} unexpected split or pixel format')
    source = data.get('format', {}).get('tags', {}).get('comment', '')
    if not archived:
        require(source == f'Dry {name} Blender RGB 24 | Yard RGB 60', f'{name} missing dry pair label')
    pts = [float(f['best_effort_timestamp_time']) for f in data['frames']]
    rate={'60/1':60,'24/1':24}.get(stream['r_frame_rate'])
    require(rate in ((24,60) if archived else (60,)) and stream['r_frame_rate']==stream['avg_frame_rate'],
            f'{name} unexpected frame rate')
    require(len(pts) == int(stream['nb_frames']) == expected*rate//24, f'{name} incomplete frame sequence')
    require(all(abs(t-i/rate)<1.e-6 for i,t in enumerate(pts)),
            f'{name} timing changed')
    return w, h, pts, rate, source


def decode(path, fmt, size, count):
    cmd = ['ffmpeg','-nostdin','-v','error','-xerror','-threads','2','-i',str(path),
           '-map','0:v:0','-fps_mode','passthrough','-pix_fmt',fmt,'-f','rawvideo','-']
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as proc:
        try:
            for i in range(count):
                buf = proc.stdout.read(size)
                require(len(buf)==size, f'{path.name} truncated {fmt} frame {i}')
                yield np.frombuffer(buf, np.uint8)
            require(not proc.stdout.read(1), f'{path.name} unexpected extra {fmt} frame')
            require(proc.wait()==0, f'{path.name} {fmt} decode error')
        finally:
            if proc.poll() is None:
                proc.kill()


def delta(plane):
    left, right = np.split(plane, 2, axis=1)
    return np.subtract(right, left, dtype=np.int16)


def planes(samples, w, h):
    start = 0
    for height, width in ((h,w),(h//2,w//2),(h//2,w//2)):
        end = start+height*width
        yield samples[start:end].reshape(height, width)
        start = end


class RGB:
    def __init__(self, bounds):
        self.bounds = bounds
        self.absolute = np.zeros(3, np.int64)
        self.signed = np.zeros(3, np.int64)
        self.peak = np.zeros(3, np.int16)
        self.exact = 0
        self.frames = 0
        self.worst = None

    def add(self, d, index, pts):
        x, y, right, bottom = self.bounds
        region = d[y:bottom,x:right]
        mag = np.abs(region)
        pixels = (bottom-y)*(right-x)
        total = mag.sum(dtype=np.int64)
        exact = pixels - np.count_nonzero(mag[:,:,0] | mag[:,:,1] | mag[:,:,2])
        self.exact += int(exact)
        self.frames += int(exact == pixels)
        for k in range(3):
            self.absolute[k] += mag[:,:,k].sum()
            self.signed[k] += region[:,:,k].sum()
            self.peak[k] = max(self.peak[k], mag[:,:,k].max())
        if self.worst is None or int(total) > self.worst['absolute_sum']:
            self.worst = dict(frame=index, seconds=pts, absolute_sum=int(total),
                              mean_absolute_error=float(total)/(3*pixels))

    def result(self, count):
        x, y, right, bottom = self.bounds
        pixels = count*(bottom-y)*(right-x)
        return dict(bounds=self.bounds, pixels=pixels, exact_pixels=self.exact,
                    exact_rgb_frames=self.frames, absolute_sum_rgb=self.absolute.tolist(),
                    mean_absolute_rgb=(self.absolute/pixels).tolist(), peak_absolute_rgb=self.peak.tolist(),
                    mean_right_minus_left_rgb=(self.signed/pixels).tolist(), worst=self.worst)


def native(data, width, height):
    return [int(np.count_nonzero(delta(p))) for p in planes(data, width, height)]


def compare(name, frames, regions, archived=False):
    folder = ROOT/('Previews/Reviews/Previous' if archived else 'Previews')
    path = folder/f'Nell-{name}-Comparison.mp4'
    with path.open('rb') as handle:
        digest = hashlib.file_digest(handle,'sha256').hexdigest()
    w, h, pts, rate, source = inspect(path, name, frames, archived)
    frames = len(pts)
    tracked = {'full':RGB([0,0,w//2,h])}
    for label, rect in regions.items():
        tracked[label] = RGB([round(f*m) for f,m in zip(rect,(w//2,h,w//2,h))])
    yuv = decode(path,'yuv420p',3*w*h//2,frames)
    rgb = decode(path,'rgb24',3*w*h,frames)
    unequal = np.zeros(3,np.int64)
    exact_native = 0
    for index, time in enumerate(pts):
        diff = native(next(yuv), w, h)
        unequal += diff
        exact_native += int(not any(diff))
        d = delta(next(rgb).reshape(h,w,3))
        for tracker in tracked.values():
            tracker.add(d,index,time)
    require(next(yuv,None) is None and next(rgb,None) is None, 'Incomplete decode')
    with path.open('rb') as handle:
        require(hashlib.file_digest(handle,'sha256').hexdigest()==digest,
                f'{path.name} replaced during comparison. Run again.')
    rows = {label:item.result(frames) for label,item in tracked.items()}
    exact = exact_native == frames and rows['full']['exact_rgb_frames']==frames
    return dict(movie=path.name, sha256=digest, frames=frames, fps=rate, source=source, pixels_per_half=[w//2,h],
                unequal_yuv_samples=unequal.tolist(), exact_native_frames=exact_native,
                identical=exact, regions=rows)


def self_test():
    for name,w,h,n in (('Listening',2016,1288,480),('Glove',2880,1036,420),('Strands',1984,1120,130)):
        expected=CASES[name][0]
        for rate,count in ((24,expected),(60,n)):
            stream=dict(width=w,height=h,pix_fmt='yuv420p',nb_frames=str(count),
                        r_frame_rate=f'{rate}/1',avg_frame_rate=f'{rate}/1')
            frames=[dict(best_effort_timestamp_time=f'{i/rate:.6f}') for i in range(count)]
            info=dict(streams=[stream],frames=frames)
            def rejected(archive):
                try:
                    pair_timing(info,name,expected,archive)
                except ValueError:
                    return
                raise ValueError(f'{name} accepted stale or invalid pair')
            require(pair_timing(info,name,expected,True)[3]==rate, 'Archived timing refused')
            rejected(False)  # Old unlabelled captures cannot qualify as dry.
            info['format']=dict(tags=dict(comment=f'Dry {name} Blender RGB 24 | Yard RGB 60'))
            if rate==24:
                rejected(False)
            else:
                require(len(pair_timing(info,name,expected,False)[2])==n, 'Dry 60 Hz pair refused')
            frames[-1]=frames[-2]
            rejected(True)
            frames.pop()
            rejected(True)
    print('Dry 60 Hz pairs, archived 24/60 Hz pairs and rejection checks passed.')
    w, h = 8, 4
    rgb = np.zeros((h,w,3),np.uint8)
    rgb[:,0,0] = 255
    rgb[:,4,0] = 255
    t = RGB([0,0,4,4])
    t.add(delta(rgb),0,0.)
    require(t.result(1)['exact_rgb_frames']==1, 'Equal halves rejected')
    rgb[0,4,0] = 0
    rgb[-1,-1,1] = 1
    rgb[1,6,2] = 3
    t.add(delta(rgb),1,1/24)
    r = t.result(2)
    json.dumps(r,allow_nan=False)
    require(r['exact_pixels']==29 and r['exact_rgb_frames']==1, 'Single-pixel errors missed')
    require(r['absolute_sum_rgb']==[255,1,3] and r['worst']['frame']==1, 'Channel or frame error')
    require(r['mean_right_minus_left_rgb'][0]==-255/32, 'Inverted or unsigned difference')
    local = RGB([3,3,4,4])
    local.add(delta(rgb),1,1/24)
    require(local.result(1)['absolute_sum_rgb']==[0,1,0], 'Region bounds wrong')
    yuv = np.zeros(3*w*h//2,np.uint8)
    require(native(yuv,w,h)==[0,0,0], 'Equal native planes rejected')
    for k,p in enumerate(planes(yuv,w,h)):
        p[-1,-1] = 1
        require(native(yuv,w,h)==[int(i<=k) for i in range(3)], 'Plane error missed')
    print('Exact comparisons detect RGB, subsampled YUV, single-code, sign and boundary differences.')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--self-test',action='store_true')
    parser.add_argument('--report-only',action='store_true')
    parser.add_argument('--previous',action='store_true',help='Measure changes since the one archived comparison per take.')
    args=parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    results={}
    for name,case in CASES.items():
        r=results[name]=compare(name,*case)
        full=r['regions']['full']
        print(f"{name}  exact RGB frames {full['exact_rgb_frames']}/{r['frames']}  "
              f"exact RGB pixels {full['exact_pixels']}/{full['pixels']}  "
              f"RGB mean absolute error {np.round(full['mean_absolute_rgb'],3)}  "
              f"worst frame {full['worst']['frame']} at {full['worst']['seconds']:.3f}s",flush=True)
    exact=all(r['identical'] for r in results.values())
    report=dict(identical=exact, clips=results, notes=[
        'Native yuv420p planes and decoded 8-bit RGB compared at full resolution with no registration or grading.',
        'Frame numbers start at zero. Bounds are [left, top, exclusive right, exclusive bottom] within each half.',
        'Fixed regions include motion, occlusion and possible background. Only full frames decide equality.',
        'Largest mean absolute RGB difference selects the worst frame. Right is Unreal and left is Blender.',
        'The current Blender half holds native 24 Hz exposures on the Yard 60 Hz timeline.',
        'Changes compare whole-take means at each native rate. Older footage can differ in lighting and weather.',
        'The published videos include lossy encoding, unequal lighting and surroundings. This test describes their decoded halves.'])
    if args.previous:
        for name,case in CASES.items():
            current=results[name]
            old=compare(name,*case,archived=True)
            require(old['sha256']!=current['sha256'],f'{name} prior movie equals current output')
            changes={}
            for label,region in current['regions'].items():
                before=float(np.mean(old['regions'][label]['mean_absolute_rgb']))
                after=float(np.mean(region['mean_absolute_rgb']))
                changes[label]=dict(previous=before,current=after,change=after-before)
            current['previous_sha256']=old['sha256']
            current['previous_fps']=old['fps']
            current['previous_frames']=old['frames']
            current['previous_source']=old['source']
            current['region_errors']=changes
            print(name,'mean RGB error relative to previous', ' '.join(
                f"{label} {c['change']:+.3f}" for label,c in changes.items()),flush=True)
    for result in results.values():
        with (ROOT/'Previews'/result['movie']).open('rb') as handle:
            require(hashlib.file_digest(handle,'sha256').hexdigest()==result['sha256'],
                    f"{result['movie']} was replaced. Run again.")
    payload=json.dumps(report,indent=2,allow_nan=False)+'\n'
    OUT.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile('w',dir=OUT.parent,delete=False) as f:
        f.write(payload)
    Path(f.name).replace(OUT)
    print(('Identical decoded halves' if exact else 'Different decoded halves'),OUT)
    return 0 if args.report_only or exact else 1


if __name__=='__main__':
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.SubprocessError, KeyError) as exc:
        print(exc,file=sys.stderr)
        sys.exit(2)
