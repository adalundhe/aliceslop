"""An airborne suspension carries a witness to a host gas and a distinct
particle. These files describe optical targets, never a source of new mass."""
from pathlib import Path
import hashlib,json,uuid
home=Path(__file__).resolve().parent
refs={
    'air':'https://www.victorianlondon.org/weather/fog.htm',
    'yard':'https://www.victorianlondon.org/publications/thomson-34.htm',
    'cloth':'https://www.scienceandindustrymuseum.org.uk/sites/default/files/2021-12/SIM_LargePrintBook_TextilesGallery_UpperLevel_Book2-compressed.pdf#page=22',
    'mist':'https://weather.metoffice.gov.uk/learn-about/weather/types-of-weather/fog',
    'base':'https://help.autodesk.com/cloudhelp/ENU/AR-Core/files/ac-shading/ac-volume-shaders/arnold_core_ac_standard_volume_html.html',
}
domain=uuid.UUID('ddcd2517-6865-4c1b-9ee5-de7601d47f11')
def stock(root,name):
    p=root/'OrraMetal/Resources'/(name+'.json')
    rows=json.loads(p.read_text())['resources']
    return {r['uuid']:r for r in rows}
coast='32222509-6fed-4527-8194-0c2a5d86468f'
# These are UUID references, not a phase-name or visual similarity lookup.
grain={
    'cloud':'54e8892d-df73-4206-a6e0-092321317b4d',
    'black':'f1bcabf9-d088-451e-8725-534bf54c5268',
    'mineral':'4da1ffa2-d14d-4ded-8f2a-6e250f5395a9',
}
def read(root,book):
    host=stock(root,'AirColumn')
    grains=stock(root,'AirGrain')
    matter=stock(root,'Matter')
    assert coast in host and set(grain.values())<=grains.keys()
    rows=[]
    for num,line in enumerate((home/(book+'.plume')).read_text().splitlines(),1):
        if not line or line.startswith('#'):continue
        if line.startswith('@'):
            _,family,sources=line.split('|')
            citations=[refs[k] for k in sources.split()]+[refs['base']]
            continue
        try:
            key,label,state,composition,kind,profile,shape,scales,optics,colour,place=line.split('|')
            w,h,d=map(float,shape.split())
            major,minor,small,heading,clump=map(float,scales.split())
            tau,albedo,phase=map(float,optics.split())
            assert key.isascii() and key.isalnum() and min(w,h,d,small)>0 and major>minor>small
            assert 0<tau<4 and 0<albedo<=1 and -1<phase<1 and 0<clump<1
            assert len(colour)==6 and int(colour,16)>0
            assert kind in ('baffle','loft','ground','sheet','plume','veil')
            particle=grain.get(state)
            physical=dict(hostUuid=coast)
            if particle:
                data=grains[particle]['values']
                assert data['matter'] in matter
                k=data['extinctionM2Kg']
                if not k>0:raise ValueError('No opacity without positive extinction '+key)
                physical.update(grainUuid=particle,matterUuid=data['matter'],areaM2PerKg=k)
            elif state!='-':raise ValueError(state)
            q=dict(book=book,key=key,name=label,family=family,composition=composition,
                 structure=profile,finish='Volume scattering and extinction only',domain='volumeExtinction',
                 uuid=str(uuid.uuid5(domain,book+'/'+key)),process=kind,widthCm=w,heightCm=h,depthCm=d,
                 largeCm=major,midCm=minor,smallCm=small,fallDeg=heading,clumping=clump,
                 extinctionPerCmAtUnitShape=tau/d,scatterAlbedo=albedo,scatterAnisotropy=phase,
                 scatterTint=colour,placement=place,sources=citations,**physical)
            q['evidence']='Authored optical coupon. Source context only. Extinction per mass if specified from existing AirGrain. No live load, dose, lifetime or emission.'
            q['digest']=hashlib.sha256(json.dumps(q,sort_keys=True,separators=(',',':')).encode()).hexdigest()
            rows.append(q)
        except Exception as e:raise ValueError((book,num,key)) from e
    assert len(set(r['key'] for r in rows))==len(rows)
    return rows
if __name__=='__main__':
    cards=[r for f in sorted(home.glob('*.plume')) for r in read(Path.cwd(),f.stem)]
    assert len(set(r['uuid'] for r in cards))==len(cards)>0
    (home/'Cards.json').write_text(json.dumps(cards,indent=1,ensure_ascii=False)+'\n')
    print(len(cards),'airborne sections')
