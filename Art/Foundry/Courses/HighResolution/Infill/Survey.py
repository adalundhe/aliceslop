"""Small physical strips on original, reopened dry material measurements. No pixels written."""
from pathlib import Path
import argparse,json,mmap,statistics,math
def require(q,why):
    if not q:raise ValueError(why)
def quant(a,p):
    return sorted(a)[int((len(a)-1)*p)]
def inspect(raw,printed,name):
    info=json.loads((raw/(name+'.json')).read_text())
    receipt=json.loads((printed/(name+'-1')/(name+'.receipt')).read_text())
    side=info['side']
    require(side in (2048,4096) and receipt['side']==side and receipt['cm'][0:2]==[32.,32.],
            'Unregistered chart')
    require(receipt['key']==name and info['key']==name and receipt['digest']==info['digest'],
            'Mismatched press')
    mm=320./side
    span=10.*receipt['cm'][2]
    bands=[]; high=[]; low=[]; stamps=[]
    with (raw/(name+'.raw')).open('rb')as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)as data:
        require(len(data)==side*side*7,'Truncated observation')
        def sample(x,y):
            p=7*((x%side)+side*(y%side))
            require(data[p+6]==255,'Unexpected cutout')
            return ((data[p]+2.*data[p+1]+data[p+2])/4.,
                (256*data[p+3]+data[p+4])*span/65535.,data[p+5]/255.)
        for i in range(24):
            # 24 orthogonal sections crossing a 63 mm window. Four straddle the fold.
            a=round((((i%6)/6.+.043)*side))
            b=round(((.73205080757*i+.07)%1.)*side)
            row=[sample(a+k,b)if i%2 else sample(b,a+k)
                 for k in range(-round(31.5/mm),round(31.5/mm))]
            bands.append(row)
            stamps.extend(row)
            for t in range(0,len(row)-1,13):
                x,y=((a+t-len(row)//2,b)if i%2 else(b,a+t-len(row)//2))
                dx=sample(x+1,y)[1]-sample(x-1,y)[1]
                dy=sample(x,y+1)[1]-sample(x,y-1)[1]
                high.append(math.hypot(dx,dy)/(2.*mm))
                # A .625 mm two-tap spacing at either issue size.
                h=round(.3125/mm)
                dx=sample(x+h,y)[1]-sample(x-h,y)[1]
                dy=sample(x,y+h)[1]-sample(x,y-h)[1]
                low.append(math.hypot(dx,dy)/(2.*h*mm))
    def passLength(f):
        out=[]
        for row in bands:
            run=0
            for pixel in row+[None]:
                if pixel and f(*pixel):run+=1
                elif run:
                    out.append(run*mm)
                    run=0
        return out
    def runs(channel,upper):
        cut=quant([p[channel]for p in stamps],.86 if upper else .14)
        a=passLength(lambda *p:p[channel]>=cut if upper else p[channel]<=cut)
        return [round(x,4)for x in (cut,len(a),quant(a,.90),quant(a,.99),max(a))]
    def regional(window):
        n=round(window/mm)
        grouped=[row[k:k+n]for row in bands for k in range(0,len(row)-n+1,n)]
        return [round(statistics.pstdev([statistics.fmean(q[k]for q in group)for group in grouped])/
                      statistics.pstdev([p[k]for p in stamps]),5)for k in range(3)]
    return dict(key=name,side=side,press=receipt['digest'],spanMm=round(span,6),
                locations=len(stamps),slopeSites=len(low),
                bright=runs(0,True),dark=runs(0,False),crest=runs(1,True),low=runs(1,False),
                relativeSD={str(width):regional(width)for width in (1.25,5.,10.,20.)},
                centralSlope=[[round(quant(a,x),5)for x in (.5,.9,.99,1.)]for a in(high,low)])
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('read',type=Path);p.add_argument('issued',type=Path)
    p.add_argument('output',type=Path);p.add_argument('names',nargs='+')
    p.add_argument('--prior',type=Path)
    opt=p.parse_args()
    result={k:inspect(opt.read,opt.issued,k)for k in opt.names}
    with opt.output.open('x')as f:json.dump(result,f,indent=2,sort_keys=True)
    for name,v in result.items():
        print(name,'run [threshold,count,p90,p99,peak mm] bright',v['bright'],'dark',v['dark'],'crest',v['crest'])
        print('spread at 5 mm',v['relativeSD']['5.0'],'slope p50/90/99/max pitches',v['centralSlope'])
    if opt.prior:
        old=json.loads(opt.prior.read_text())
        a,b=old['JointSand'],result['JointSand']
        require(a['press']!=b['press'] and a['side']==b['side'] and a['spanMm']==b['spanMm'],'Wrong comparison')
        print('5 mm relative texture variation across strips',
              a['relativeSD']['5.0'],'to',b['relativeSD']['5.0'])
        print('p99 bright dark crest lengths mm',
            [a[q][3]for q in ('bright','dark','crest')],'to',[b[q][3]for q in ('bright','dark','crest')])
        require(all(math.isfinite(x)and x>0 for row in b['centralSlope']for x in row),'Missing section')
