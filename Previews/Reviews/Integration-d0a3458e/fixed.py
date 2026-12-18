"""Stationary camera, no motion fitting. Same and adjacent jitter phases."""
from pathlib import Path as P
from statistics import mean,median
from math import sqrt
import sys,subprocess
from measure import frames,W,REGIONS
out=P(sys.argv[1])
def area(data,rect):
 x,y,r,b=rect
 return b''.join(data[i*W+x:i*W+r] for i in range(y,b))
def rms(a,b):
 return sqrt(sum((x-y)**2 for x,y in zip(a,b))/len(a))
for panel in ('vectors','vectors1'):
 data=subprocess.check_output(['ffmpeg','-nostdin','-v','error','-threads','1','-i',str(out/panel/'%04d.png'),'-vf','format=rgb24,extractplanes=r','-pix_fmt','gray','-f','rawvideo','-'])
 assert len(data)==3*1280*720
 print(panel,'median display red at rest, frames 0 to 2')
 for region,bounds in REGIONS.items():
  print(region, [median(area(data[i*W*720:],bounds)) for i in range(3)])
stack=list(frames(out/'settled'))
assert len(stack)==25
print('Held frames 16 through 24. Full-region display luma, 8-bit levels')
print('region   adjacent_RMS   median_RMS    abs_p99   vs_8_frames_ago_RMS')
for label,box in REGIONS.items():
 values=[area(frame,box) for frame in stack]
 mag=sorted(abs(x-y) for i in range(17,25) for x,y in zip(values[i-1],values[i]))
 pairs=[rms(values[i-1],values[i]) for i in range(17,25)]
 print('%-8s %12.5f %12.5f %10d %20.5f'%(label,mean(pairs),median(pairs),mag[99*len(mag)//100],mean(rms(values[i-8],values[i]) for i in range(17,25))))
