"""Material build specifications. Centimetres on the chart and mm in the cut.

An entry is an independently authored surface on a particular component.
Colour, finish and geometry values are art direction, not a material assay.
"""
from pathlib import Path
from hashlib import sha256
import json, uuid

here = Path(__file__).resolve().parent
space = uuid.UUID('4f5baa34-0254-4fe8-ad63-d9b9d0635b0b')
library = {
    'house': 'https://www.gutenberg.org/cache/epub/10136/pg10136-images.html',
    'orchard': 'https://academic.oup.com/aobpla/article/doi/10.1093/aobpla/pls048/158986',
    'currants': 'https://www.rhs.org.uk/fruit/gooseberries/grow-your-own',
    'costers': 'https://www.victorianlondon.org/publications/mayhew1-3.htm',
    'fish': 'https://www.victorianlondon.org/publications/mayhew1-2.htm',
    'greens': 'https://www.victorianlondon.org/publications/mayhew1-8.htm',
    'plant': 'https://personal.ems.psu.edu/~pwilf/Manual_of_Leaf_Architecture_small.pdf',
    'blade': 'https://www.anbg.gov.au/cpbr/cd-keys/peakey/key/The%20Pea%20Key/Media/Html/63_leaf_venation.html',
}
def digest(r):
    return sha256(json.dumps(r,sort_keys=True,separators=(',',':')).encode()).hexdigest()

def stock(file):
    book=file.stem
    bykey={}
    for ln,line in enumerate(file.read_text().splitlines(),1):
        if not line or line.startswith('#'): continue
        if line.startswith('@'):
            _,family,refs=line.split('|')
            sources=[library[k] for k in refs.split()]
            continue
        try:
            key,name,body,structure,finish,method,span,lens,direction,finishdata,tones,place=line.split('|')
            w,h,depth=map(float,span.split())
            wide,mid,fine=map(float,lens.split())
            count,bank,distortion,rib=map(float,direction.split())
            low,high,ior,sss,radius,aniso,coat=map(float,finishdata.split())
            tones=tones.split()
            for t in tones: assert len(t)==6 and int(t,16)>=0
            assert len(tones)==4 and 0<low<high<1 and 1<ior<2.5
            assert min(w,h,depth,wide,mid,fine)>0 and wide>mid>fine
            assert 0<rib<1 and count.is_integer() and 0<count<75 and 0<distortion<1
            assert key.isascii() and key.isalnum() and key not in bykey
            assert all(0<=x<=1 for x in (aniso,coat,sss))
            item=dict(name=name,key=key,book=book,family=family,composition=body,
                      structure=structure,finish=finish,process=method,placement=place,
                      uuid=str(uuid.uuid5(space,book+'/'+key)),liquid=False,domain='surfaceHeight',
                      widthCm=w,heightCm=h,depthCm=depth*.1,cm=[w,h,depth*.1],opacity=1.,
                      largeMm=wide,midMm=mid,fineMm=fine,runs=int(count),offset=bank,
                      warpFraction=distortion,veinSpan=rib,low=low,high=high,ior=ior,
                      settings=dict(subsurface=sss,subsurfaceMm=radius,anisotropy=aniso,coat=coat),
                      tones=tones,sources=sources,
                      evidence='Source context and structure. Chart, finish, dimensions and optical model are art direction.',
                      units='Width and height in cm. Positive relief span in cm. Vein, grain and cut scales in mm.')
            item['digest']=digest(item)
            bykey[key]=item
        except Exception as e: raise ValueError((str(file),ln,key)) from e
    return list(bykey.values())

if __name__=='__main__':
    rows=[r for p in sorted(here.glob('*.stock')) for r in stock(p)]
    assert len(set(r['uuid'] for r in rows))==len(rows)
    assert len(set(r['key'] for r in rows))==len(rows)
    (here/'Cards.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
    print(len(rows),'cards')
