"""Small physical regression tests for nell_drape.cpp. Uses no .blend or render data."""
import math
from pathlib import Path
import struct
import subprocess
import tempfile


def swing(exe, *, tip=.32, slant=0., gravity=9.81, travel=0., wind=0., gauge=1., weight=1., block=False):
    n=23
    points=[(slant*i/(n-1),0.,-tip*i/(n-1)) for i in range(n)]
    frames=112
    data=[1,frames,5,1/24,.67,wind,1.,.84,gauge,weight,1.,0,0,-gravity,1,int(block)]
    if block:data.extend([0,.06,.0,-.24,.058,.06,.088])
    for i in range(frames):
        a=min(1.,max(0.,(i-8)/10))
        data.extend([1,0,0,0,1,0,0,0,1,travel*a*a*(3-2*a),0,0])
    data.extend([n,2,0,0])
    for i,p in enumerate(points):data.extend([*p,.000044*(1-.32*i/n)])
    result=subprocess.run([str(exe)],input=struct.pack('='+str(len(data))+'d',*data),
                          stdout=subprocess.PIPE,check=True)
    values=list(struct.iter_unpack('=ddd',result.stdout))
    assert len(values)==frames*n
    track=[values[i:i+n] for i in range(0,len(values),n)]
    for row in track:
        assert math.dist(row[0],points[0])<1e-7 and math.dist(row[1],points[1])<1e-7
        error=max(abs(math.dist(a,b)-math.dist(points[0],points[1])) for a,b in zip(row,row[1:]))
        assert error<5e-5, error
    return track


def check(exe):
    a=swing(exe,slant=.152)
    b=swing(exe,slant=.152,gravity=0.)
    assert abs(a[-1][-1][0])<.055
    assert abs(b[-1][-1][0]-.152)<1e-5
    c=swing(exe,travel=.094)
    x=[v[-1][0]*1000 for v in c]
    print('Trailing offset at stop, subsequent peak, final offset in mm',x[18],max(x[19:]),x[-1])
    assert x[18]<-15 and max(x[19:])>2 and abs(x[-1])<2
    d=swing(exe,travel=.094,tip=.108)
    assert abs(d[18][-1][0]*1000)<abs(x[18])
    e=swing(exe,wind=.3)
    f=swing(exe,wind=-.3)
    # Reversing the draft also changes its vertical component against gravity.
    assert e[-1][-1][1]>.002 and f[-1][-1][1]<-.002
    assert e[-1][-1][0]<-.002 and f[-1][-1][0]>.002
    g=swing(exe,wind=.3,gauge=1.4)
    assert g[-1][-1][1]<e[-1][-1][1]
    h=swing(exe,slant=.152,weight=1.8)
    assert abs(h[-1][-1][0])<abs(a[-1][-1][0])
    k=swing(exe,slant=.152,block=True)
    score=lambda p:((p[0]-.06)/.058)**2+(p[1]/.06)**2+((p[2]+.24)/.088)**2
    assert min(map(score,k[-1]))>.995
    assert min(map(score,a[-1]))<1.
    print('Gravity, root motion, length, rebound, opposing drafts, gauge, mass and contact passed')


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/'drape'
        subprocess.run(['clang++','-std=c++17','-O3',str(Path(__file__).with_name('nell_drape.cpp')),'-o',str(exe)],check=True)
        check(exe)
