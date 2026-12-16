"""Check trade schedules, editable Maya bindings and preview BLT1 records.
Does not load Maya. The native DG is checked separately by guild.py open.
"""
from collections import defaultdict
from pathlib import Path
from hashlib import sha256
from schedules import BOOKS, MATERIAL, LOBE, OPTIC, FILM, load, mark, GRAIN
import argparse,json,math,re,struct,uuid,zlib

NAMESPACE=uuid.UUID('1af54d86-7fe2-491b-aeb9-19977e38e592')
N=128
PLANE=4*N*N
STRIDE=40+2*PLANE

def require(truth,message):
    if not truth:raise ValueError(message)

def schedules(root,books,survey=None):
    files={k:load(root/(k+'.trade')) for k in books}
    if survey:
        data={a:c.split(';') for a,b,c in
              (line.split('|') for line in survey.read_text().splitlines() if line.strip() and not line.startswith('#'))}
        for book,rows in files.items():
            require([r['source'] for r in rows if r['source']]==data[BOOKS[book]],'Survey mismatch '+book)
    keys=set()
    designs=set()
    for book,rows in files.items():
        for row in rows:
            key=row['key']
            require(key not in keys and len(key)<=79 and re.fullmatch('[A-Za-z][A-Za-z0-9]+',key),'Key '+key)
            keys.add(key)
            # No reuse under a new palette or a new name, even across trades.
            signature=tuple(row['tools'])
            require(signature not in designs,'Repeated tooling '+key)
            designs.add(signature)
    print('Schedules',len(keys),'constructions',sum(bool(r['source']) for f in files.values() for r in f),'survey entries')
    return files

def scene(path,rows):
    text=path.read_text(encoding='utf8')
    require('//Maya ASCII 2027' in text and '"mtoa"' in text and 'currentUnit -l centimeter' in text,'Maya or cm '+path.name)
    nodes=dict((name,typ) for typ,name in re.findall(r'^createNode (\w+) -n "([^"]+)"',text,re.M))
    inputs=defaultdict(set)
    links=set()
    for a,b in re.findall(r'^connectAttr "([^"]+)" "([^"]+)"',text,re.M):
        inputs[b.split('.')[0]].add(a.split('.')[0])
        links.add((a,b))
    def signal(out):
        visited=set()
        pending=[out]
        while pending:
            n=pending.pop()
            if n not in visited:
                visited.add(n)
                pending.extend(inputs[n])
        return visited
    surfaces={k for k,v in nodes.items() if v=='aiStandardSurface' and k.startswith('Trade')}
    require(surfaces=={'Trade'+r['key'] for r in rows},'Surface inventory '+path.name)
    for r in rows:
        n='Trade'+r['key']
        direct=[('Pigment.oc','.base_color'),('Strike.o','.n'),('Scatter.ocr','.specular_roughness'),
                ('.out','SG.ss'),('BenchShape.iog','SG.dsm'),('Profile.o1','Reading.i1x'),
                ('Scatter.ocr','Reading.i1y'),('Profile.o1','Strike.bv')]
        if r['transmission']:direct.append(('Pigment.oc','.transmission_color'))
        if r['subsurface']:direct.append(('Pigment.oc','.subsurface_color'))
        for a,b in direct:require((n+a,n+b) in links,'Disconnected '+n+b)
        for suffix,typ in [('BenchShape','mesh'),('SG','shadingEngine'),('Strike','bump2d'),('Pigment','ramp'),
                            ('Reading','multiplyDivide'),('Scatter','ramp'),('Profile','plusMinusAverage')]:
            require(nodes.get(n+suffix)==typ,'Wrong type '+n+suffix)
        tools=set()
        for k,token in zip(('Body','Process','Inclusion','Grain','Edge'),r['tools']):
            tex=n+k
            require(nodes.get(tex)==('fractal' if mark(token)[0] in GRAIN else 'ramp'),'Tool '+tex)
            require(any(nodes.get(q)=='place2dTexture' for q in inputs[tex]),'Missing UV frame '+tex)
            tools.add(tex)
        # Both close-scale tools must survive all the way to every output.
        for target in ('Profile','Scatter','Pigment'):
            live=signal(n+target)
            require({n+'Grain',n+'Edge'}<=live,'Missing close work '+n+target)
        require(tools<=signal(n+'Profile')|signal(n+'Pigment'),'Orphan tool '+n)

def inventory(data,rows,book):
    require(len(data)==24+STRIDE*len(rows),'Extent '+book)
    head=struct.unpack_from('<4s5I',data)
    require(head==(b'BLT1',1,N,len(rows),STRIDE,zlib.crc32(data[24:])),'Header '+book)
    pieces=[]
    for i,row in enumerate(rows):
        start=24+i*STRIDE
        uid,w,h,d,rough,op,crc=struct.unpack_from('<16s5fI',data,start)
        block=data[start+40:start+STRIDE]
        key=row['key']
        expected=uuid.uuid5(NAMESPACE,book+'/'+key)
        require(expected.bytes==uid and str(expected)==row['uuid'],'Identity '+key)
        require(crc==zlib.crc32(block) and sha256(block).hexdigest()==row['digest'],'Digest '+key)
        require(all(math.isfinite(v) for v in (w,h,d,rough,op)) and min(w,h,d)>0 and max(w,h)<=65536 and
                d<=max(w,h) and 0<=rough<=1 and op==1,'Header fields '+key)
        require(all(abs(a-b)<1e-5 for a,b in zip((w,h,d,rough,op),row['cm']+[row['roughness'],row['opacity']]))
                and len(row['cm'])==3,'Projection '+key)
        maya=row['maya']
        require(all(abs(maya[k]-row[k])<1.e-5 for k in MATERIAL[:3]+LOBE[2:]+OPTIC+FILM if k in row),'Arnold '+key)
        require(maya['renderer']=='Arnold' and str(maya['mayaVersion']).startswith('2027') and maya['opacity']==1
                and abs(maya['widthCm']-w)+abs(maya['heightCm']-h)<1.e-5
                and abs(maya['transmissionDepth']-row['thicknessCm'])<1.e-5,'Scene units '+key)
        base='Trade'+key
        for attr,end in (('material',''),('colour','Pigment.outColor'),('parameters','Reading.output'),
                         ('height','Strike.bumpDepth'),('shape','BenchShape')):
            require(maya[attr]==base+end,'Wrong readback '+key)
        profile=block[3:PLANE:4]
        grain=block[PLANE:]
        require(max(profile)>min(profile) and len(set(grain[2::4]))>1,'Flattened channels '+key)
        require(grain[3::4]==b'\xff'*(N*N),'Transmission in coverage '+key)
        require(abs(sum(grain[2::4])/(N*N*255)-rough)<.5/255+1e-6,'Wrong roughness '+key)
        pieces.append((uid,sha256(block).digest(),sha256(profile).digest(),sha256(grain).digest()))
    return pieces

def reject(data,rows,title):
    try:inventory(data,rows,title)
    except ValueError:return
    raise ValueError('Accepted damaged '+title)

def check(folder,art,files):
    unique=[set() for _ in range(4)]
    for book,stock in files.items():
        raw=(folder/(book+'.orra')).read_bytes()
        rows=json.loads((folder/(book+'.json')).read_text(encoding='utf8'))
        require(len(rows)==len(stock),'Omission in '+book)
        for expected,item in zip(stock,rows):
            require(all(item[k]==v for k,v in expected.items()),'Sheet '+expected['key'])
        scene(art/(book+'.ma'),rows)
        for record in inventory(raw,rows,book):
            for column,value in zip(unique,record):
                require(value not in column,'Reused registration, colour, height or parameter tile '+book)
                column.add(value)
        reject(raw[:-1],rows,book)
        reject(raw,rows[::-1],book)
        for offset in (24,24+40,24+40+PLANE):
            corrupt=bytearray(raw)
            corrupt[offset]^=1
            struct.pack_into('<I',corrupt,20,zlib.crc32(corrupt[24:]))
            reject(corrupt,rows,book)
        print('Verified',book,len(rows),'editable assignments and previews, 5 negative controls')
    print('Unique UUID, payload, height, parameter counts',*(len(v) for v in unique))

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('folder',type=Path,nargs='?',default=Path(__file__).parent)
    p.add_argument('--art',type=Path,help='Maya source folder when separate from the packed files')
    p.add_argument('--survey',type=Path)
    p.add_argument('--book',choices=BOOKS,action='append')
    p.add_argument('--schedules-only',action='store_true')
    args=p.parse_args()
    files=schedules(Path(__file__).parent,args.book or list(BOOKS),args.survey)
    if not args.schedules_only:check(args.folder,args.art or args.folder,files)

