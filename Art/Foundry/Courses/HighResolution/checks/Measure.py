"""Validate issued PNT2 stations against the exact selected dry-stock fields.

Use from the game root with the original plugin stage and a fresh destination.
Repeated invocations for more stocks use independent stage folders.
"""
from pathlib import Path
import argparse,hashlib,json,math,mmap,os,statistics,struct,subprocess,uuid
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'source'))
from Registry import book,require,digest,input_spec,verify

def centre(side):
    pts={((257*k+56)%side,(k*493+k*k*7+117)%side) for k in range(1357)}
    for j in range(41):
        y=int((j+.5)*side/41)
        for x in [0,1,side//2-1,side//2,side-2,side-1]:
            pts.update([(x,y),(y,x)])
    return sorted(pts)


def ramp(q,role,t):
    # Original interpolation mode 2 was probed at .25, .5 and .75.
    # It gives quadratic easing on entry independently for each interval.
    stops=q['ramps'][role]
    if role=='Scatter':t=1.-t
    v=stops[0][0]+(stops[-1][0]-stops[0][0])*t
    for (start,a),(end,b) in zip(stops,stops[1:]):
        if v<=end:
            weight=((v-start)/(end-start))**2
            return [o+(n-o)*weight for o,n in zip(a,b)]
    return stops[-1][1]


def pigment(s):
    return int(math.floor(255*(12.92*s if s<=.0031308 else 1.055*(s**(1./2.4))-.055)+.5))


def preflight(index,meta):
    key=index['key']
    q=book()[key]
    dims,seed=input_spec(q,meta['variant'])
    require(meta['process']==q['process'] and meta['physicalMm']==dims and meta['seed']==seed and
        meta['stockId']==q['stockId'] and meta['construction']==q['construction'],'Invalid stock grade')
    require(index['uuid']==meta['uuid']==q['uuid'] and index['registration']==q['sourceChart']==
        meta['sourceChart'] and meta['sourceScene']==q['sourceScene'],'Unregistered original')
    require(index['side']==meta['side'] and index['side'] in (2048,4096) and
        index['domain']=='surfaceHeight' and index['book']=='Courses' and index['maya']=='2027',
        'Wrong chart type')
    require(index['colour']==key+'Pigment.outColor' and index['detail']==key+'Reading.output' and
            len(index['cm'])==3 and all(abs(a*.1-b)<1.e-6 for a,b in zip(dims[:3],index['cm'])),
            'Changed chart or registration')
    return q


def sealed(folder,index,meta):
    q=preflight(index,meta)
    key=index['key']
    for name,want in [(key+'.pnt',index['digest']),(key+'.ma',index['scene']),
                      ('High.tif',meta['High']),('Low.tif',meta['Low'])]:
        require(digest(folder/name)==want,'Stale '+name)
    with (folder/(key+'.pnt')).open('rb') as f:
        hdr=struct.unpack('<II16sIIfff4I',f.read(60))
    require(hdr[0]==0x32544e50 and hdr[1]==1 and hdr[2]==uuid.UUID(q['uuid']).bytes and
        hdr[3]==hdr[4]==index['side'] and hdr[9]==index['checksum'] and 60+hdr[8]==index['size'] and
        all(abs(a-b)<1.e-6 for a,b in zip(hdr[5:8],index['cm'])),'Wrong native crop')
    return q


def evaluate(stage,reader,folder,raw,stock):
    index=json.loads((folder/(stock+'.receipt')).read_text())
    meta=index['stock']
    q=sealed(folder,index,meta)
    require(meta['source']==digest(stage/'Sources.json') and meta['sampler']==digest(stage/'orraSection.bundle'),
            'Foreign edition')
    side=index['side']
    require(raw.stat().st_size==side*side*7,'Unexpected crop size')
    coords=centre(side)
    payload=' '.join(map(str,[meta['stockId'],side,len(coords),meta['seed'],*meta['physicalMm']]))
    payload+='\n'+''.join('%d %d\n'%p for p in coords)
    out=subprocess.run([str(reader),'--read'],text=True,input=payload,capture_output=True,check=True)
    lines=out.stdout.splitlines()
    require(len(coords)==len(lines),'Missing chart stations')
    values=[[],[],[],[],[]]
    miss=[0]*8
    pixels,edge,gap=[],[],[]
    with raw.open('rb') as h,mmap.mmap(h.fileno(),0,access=mmap.ACCESS_READ) as buf:
        def z(x,y):
            k=7*((x%side)+(y%side)*side)
            return buf[k+3]*256+buf[k+4]
        for pt,out in zip(coords,lines):
            i,j,p,h,s=map(int,out.split())
            require((i,j)==pt,'Reordered stations')
            idx=7*(i+j*side)
            require(buf[idx+6]==255,'Matrix used as coverage')
            color=[pigment(v) for v in ramp(q,'Pigment',p/65535)]
            height=int(ramp(q,'Section',h/65535)[0]*65535+.5)
            scatter=int(ramp(q,'Scatter',s/65535)[0]*255+.5)
            actual=list(buf[idx:idx+3])+[z(i,j),buf[idx+5]]
            for v,a,b in zip(values,color+[height,scatter],actual):
                v.append(abs(a-b))
            for k,bad in enumerate([z(side-1-i,j),z(i,side-1-j),z(j,i),z(i+1,j),
                                    z(i,j+1),z(i,j)&0xff00,(z(i,j)>>8)*257,h]):
                miss[k]+=int(abs(height-bad)>1)
            pixels.append(actual)
            distances=(i,j,side-i-1,side-j-1)
            if min(distances)<2:edge.append(actual)
            dx=abs(z(i+1,j)-z(i,j))
            dy=abs(z(i,j+1)-z(i,j))
            if min(distances)>2:gap.append((dx,dy))
        border=[(abs(z(0,i)-z(side-1,i)),abs(z(i,0)-z(i,side-1))) for i in range(side)]
    worst=[max(row) for row in values]
    exact=[row.count(0) for row in values]
    mean=[round(statistics.fmean(row),3) for row in zip(*pixels)]
    std=[round(statistics.pstdev(row),3) for row in zip(*pixels)]
    seam=[round(statistics.fmean(k)/statistics.fmean(i),4) for i,k in zip(zip(*gap),zip(*border))]
    print(stock,'at',side,len(coords),'source centres, max diff',worst,'failures',miss,
          'seam ratios',seam,flush=True)
    require(max(worst)<=1,'Native code mismatch')
    require(min(miss)>len(coords)//3,'Uninformative controls')
    return dict(key=stock,side=side,slot=q['stockId'],stock=q['uuid'],centres=len(coords),maximum=worst,
                exact=exact,adverse=miss,seamRatios=seam,mean=mean,sd=std,
                digest=index['digest'],source=meta['source'],process=meta['process'])


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('stage',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('reader',type=Path)
    p.add_argument('inspect',type=Path)
    p.add_argument('dest',type=Path)
    p.add_argument('keys',nargs='+')
    p.add_argument('--variant',type=int,default=1)
    p.add_argument('--raw',type=Path)
    opt=p.parse_args()
    require(os.environ.get('ORRA_JOB_FD'),'Use common launcher')
    verify()
    opt.dest.mkdir()
    sources=json.loads((opt.stage/'Sources.json').read_text())
    require(all(digest(opt.stage/key)==want for key,want in sources.items()),'Input drift')
    for name in opt.keys:
        require(name in book(),'Missing stock')
        folder=opt.output/(name+'-'+str(opt.variant))
        index=json.loads((folder/(name+'.receipt')).read_text())
        full=(opt.raw or opt.dest)/(name+'.raw')
        if opt.raw is None:
            subprocess.run([str(opt.inspect.resolve()),str(folder/(name+'.pnt')),
                            uuid.UUID(book()[name]['uuid']).hex,name,'1',str(full),'0','0',str(index['side'])],check=True)
        proof=evaluate(opt.stage,opt.reader.resolve(),folder,full,name)
        with (opt.dest/(name+'.json')).open('x') as f:json.dump(proof,f,indent=2,allow_nan=False)
