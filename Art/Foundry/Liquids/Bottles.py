"""Inventory and optical measurements for translucent and loaded vessels.
The reading is a spatial sample of optical thickness. It cannot change mass,
volume, the velocity field, phase, or the elevation of a free surface.
"""
from pathlib import Path
import json, hashlib, uuid, re
here=Path(__file__).resolve().parent
namespace=uuid.UUID('55bca90e-14f7-45cb-a2e8-d103a441972b')
sources={
    'streets':'https://victorianlondon.org/publications/mayhew1-9b.htm',
    'home':'https://www.gutenberg.org/cache/epub/10136/pg10136-images.html',
    'dye':'https://blog.scienceandindustrymuseum.org.uk/manchesters-runway/',
    'dress':'https://www.ikfoundation.org/itextilis/natural-early-synthetic-dyes.html',
    'chest':'https://collection.sciencemuseumgroup.org.uk/objects/co200076/english-nineteenth-century-medicine-chest-with-contents',
    'plate':'https://blog.scienceandmediamuseum.org.uk/a-brief-guide-to-photographs-on-glass/',
    'lavender':'https://collection.sciencemuseumgroup.org.uk/objects/co197340/rectangular-clear-glass-bottle-with-printed-label-reading-spirit-of-lavender-containing-traces-of-rust-coloured-residue',
}
# Only a carrier identity. A solution never inherits the pure substance law.
bases={'W':'39c62f93-26bd-4ba6-b149-d83f7612a537',
       'E':'86bdad40-f890-4def-9265-ab58f726decb',
       'G':'fccd98d5-b503-4ee4-a84c-f60425e86bbb',
       'S':'ae280e2d-78ef-418b-83c4-378f88f978d0'}
def book(src):
    result=[]
    head_path=src.with_suffix('.heads.json')
    profiles={}
    if head_path.is_file():
        heads=json.loads(head_path.read_text())
        if heads['schema_version']!=1 or not heads['references']:raise ValueError(head_path)
        expected={'stock','headMm','brokenEdgeMm','glassCreepMm','fineCellMm','coarseCellMm',
                  'clumpMm','plumeSpacingMm','crestCover','entrainment','crown'}
        for m in heads['entries']:
            if set(m)!=expected or m['stock'] in profiles:raise ValueError(m)
            if any(not isinstance(m[k],(float,int)) or isinstance(m[k],bool) or
                   not 0.<m[k]<=1500. for k in expected-{'stock','crown'}):
                raise ValueError(m)
            if not (0.<m['fineCellMm']<m['coarseCellMm']<m['clumpMm'] and m['brokenEdgeMm']<m['headMm']
                    and m['crestCover']<=1 and m['entrainment']<=1 and len(m['crown'])==2
                    and all(re.fullmatch('[a-f0-9]{6}',s) for s in m['crown'])):
                raise ValueError(m)
            profiles[m['stock']]=m
    for li,line in enumerate(src.read_text().splitlines(),1):
        if not line or line.startswith('#'): continue
        if line.startswith('@'):
            _,family,refs=line.split('|')
            urls=[sources[k] for k in refs.split()]
            continue
        try:
            key,name,carrier,solutes,structure,method,span,scale,optics,palette,site=line.split('|')
            w,h,d=map(float,span.split())
            L,M,T,area,tall=map(float,scale.split())
            n,through,path,scatter,r0,r1,amplitude=map(float,optics.split())
            assert len(palette.split())==4 and all(re.fullmatch('[0-9a-f]{6}',p) for p in palette.split())
            assert all(0<t<=1. for t in (through,amplitude,area)) and 0.<=scatter<=1.
            assert 0<path and 0<tall<15 and 0<T<M<L and 1<n<2 and 0<r0<r1<1. and min(w,h,d)>0 and d<=max(w,h)
            assert re.fullmatch('[A-Z][a-zA-Z0-9]+',key) and '|' not in name and solutes
            carrierIds=[bases[t] for t in carrier.split()] if carrier!='-' else []
            assert len(set(carrierIds))==len(carrierIds)
            r=dict(key=key,book=src.stem,name=name,uuid=str(uuid.uuid5(namespace,src.stem+'/'+key)),family=family,
                   domain='opticalThickness',composition=solutes,structure=structure,finish='Vessel section, excluding air boundary',
                   process=method,placement=site,sources=urls,liquid=True,widthCm=w,heightCm=h,depthCm=d,
                   cm=[w,h,d],opacity=1.,largeMm=L,midMm=M,fineMm=T,loading=area,stretch=tall,
                   ior=n,low=r0,high=r1,tones=palette.split(),
                   settings=dict(contrast=amplitude,transmission=through,referenceDepthCm=path,scatter=scatter),
                   carrierComponentUuids=carrierIds,partNames=solutes.split(' + '),phase='liquid',
                   evidence='Period analogue by use. Dye and scatter targets are authored. Carrier identity alone supplies no mixture law.',
                   calibration='provisional',hydraulics='unresolvedMixture',
                   orientation='U across vessel. V increases from foot to shoulder. Thickness is a line integral, with no bump.',
                   forbidden=['freeSurfaceLift','extraWaterMass','emission','assumePureCarrierLaw'])
            if method in ('froth','foam','scum'):
                profile=profiles.pop(key)
                if profile['headMm']+profile['glassCreepMm']>=h*10 or profile['coarseCellMm']>=w*10:
                    raise ValueError('Head exceeds chart')
                r['settings']['froth']=profile
                r['sources']=urls+heads['references']
                r['evidence']+=' '+heads['scope']
            r['digest']=hashlib.sha256(json.dumps(r,sort_keys=True,separators=(',',':')).encode()).hexdigest()
            result.append(r)
        except Exception as e:raise RuntimeError((src,li,key)) from e
    if profiles:raise ValueError('Unbound head '+str(profiles.keys()))
    return result
if __name__=='__main__':
    rows=[r for f in sorted(here.glob('*.charge')) for r in book(f)]
    assert rows and len(set(r['key'] for r in rows))==len(rows) and len(set(r['uuid'] for r in rows))==len(rows)
    known={r['uuid'] for r in json.loads(Path('OrraMetal/Resources/LiquidMaterial.json').read_text())['resources']}
    assert set(bases.values())<=known
    (here/'Cards.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
    print(len(rows),'optical sections')
