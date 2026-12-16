"""Compare dry native PNT2 readbacks, directly at measured physical distances."""
from pathlib import Path
import argparse,json,math,mmap,statistics

def probe(file,folder):
    packet=json.loads(file.read_text())
    name=packet['key']
    side=packet['side']
    source=folder/(name+'-1')/(name+'.receipt')
    issued=json.loads(source.read_text())
    assert side in (2048,4096) and issued['side']==side and issued['digest']==packet['digest']
    assert issued['cm'][:2]==[32.,32.]
    step=320./side
    with file.with_suffix('.raw').open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as b:
        assert len(b)==side*side*7
        def values(i,j):
            k=7*((j%side)*side+i%side)
            assert b[k+6]==255
            return ((b[k]+2*b[k+1]+b[k+2])*.25,
                    (b[k+3]*256+b[k+4])*issued['cm'][2]*10./65535.,float(b[k+5]))
        record={}
        for span in (63.,320.):
            # Three local windows, then the whole issue. Irregular positions
            # keep row phase and the underlying sampler independent.
            origins=((.17,.33),(.49,.76),(.84,.55)) if span==63. else ((.5,.5),)
            windows=[]
            for origin in origins:
                samples=[]
                for t in range(509):
                    x=int(side*origin[0]+(span/step)*(.80*((.32799613*t)%1.-.5)))
                    y=int(side*origin[1]+(span/step)*(.80*((.89415149*t)%1.-.5)))
                    samples.append((x,y,values(x,y)))
                series=[]
                for pitch in (.625,2.5,5.,12.5):
                    dx=round(.5*pitch/step)
                    power=[[0.,0.] for k in range(3)]
                    for x,y,_ in samples:
                        for axis,delta in enumerate(((dx,0),(0,dx))):
                            a=values(x-delta[0],y-delta[1])
                            c=values(x+delta[0],y+delta[1])
                            for i in range(3):power[i][axis]+=(a[i]-c[i])**2
                    ratios=[round(math.sqrt(y/x),4) for x,y in power]
                    rms=[[round(math.sqrt(q/len(samples)),5)for q in pair]for pair in power]
                    series.append(dict(pitchMm=2*dx*step,rmsAcrossOverAlong=ratios,rmsXY=rms))
                scatter=[round(statistics.pstdev(p[2][i]for p in samples),6)for i in range(3)]
                windows.append(dict(centre=origin,sd=scatter,profiles=series))
            record[str(int(span))]=windows
        return dict(key=name,digest=issued['digest'],side=side,spanMm=10*issued['cm'][2],windows=record)

def read(inputs,issued,names):
    return {name:probe(inputs/(name+'.json'),issued) for name in names}

def report(data):
    for name,q in data.items():
        for span,windows in q['windows'].items():
            ratios=[[w['profiles'][k]['rmsAcrossOverAlong'][:2]for w in windows] for k in range(4)]
            print(name,span,'mm  Y/X RMS change [pigment, height] by pitch',
                 [[round(statistics.median(x),3) for x in zip(*row)] for row in ratios])

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('read',type=Path)
    p.add_argument('issued',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('names',nargs='+')
    o=p.parse_args()
    data=read(o.read,o.issued,o.names)
    report(data)
    with o.out.open('x')as f:json.dump(data,f,sort_keys=True,indent=2)
