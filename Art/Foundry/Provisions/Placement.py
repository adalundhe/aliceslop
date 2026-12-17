"""Place by material, component, side and depth. A chart does not create physical stock."""
from pathlib import Path
import json
import math
import uuid
import re

def require(ok,msg):
    if not ok: raise ValueError(msg)
def unique(items):
    d={}
    for k,v in items:
        require(k not in d,'Repeated '+str(k))
        d[k]=v
    return d
def sound(uid):
    return isinstance(uid,str) and str(uuid.UUID(uid))==uid and uuid.UUID(uid).int!=0

def check_pair(f,g):
    return (f['side']!=g['side'] and f['componentId']==g['componentId']
            and f['viewId']==g['opposite'] and f['opposite']==g['viewId'] and
            f['frame']==g['frame'] and f['seat']==g['seat'] and
            all(f[k]==g[k] for k in ('support','position','profile','scaleMm','phase','heading','family','open')))

def validation(f):
    require(set(f) == {'uvMm','scaleMm','rough','colour','optics','position',
                        'id','item','usage','anatomy','basis','heading','mark','program',
                        'feature','support','profile','componentId','layerId','viewId','opposite',
                        'frame','side','seat','family','sources','pores','open','phase'},'Row shape '+f['id'])
    require(re.fullmatch('[A-Z][a-zA-Z0-9]+',f['id']) and all(sound(f[k]) for k in (
        'viewId','componentId','layerId','frame','seat')),'Identity')
    require(f['side'] in (-1,1) and f['viewId']!=f['layerId'] and
            (f['opposite']==None or (sound(f['opposite']) and f['opposite']!=f['viewId'])),'Surface side')
    for label,n in [('uvMm',3),('scaleMm',3),('position',4),('rough',2),('optics',5)]:
        require(len(f[label])==n and all(type(p) in (int,float) and math.isfinite(p) for p in f[label]),label)
    require(min(f['uvMm'])>0 and 0<f['scaleMm'][2]<f['scaleMm'][1]<f['scaleMm'][0],'Scale')
    require(0<f['rough'][0]<f['rough'][1]<1,'Width')
    require(1<f['optics'][0]<2.6 and f['optics'][2]>0 and all(0<=f['optics'][i]<=1 for i in (1,3,4)),'Optics')
    require(len(f['colour'])==4 and all(re.fullmatch('[a-f0-9]{6}',t) for t in f['colour']),'Linear source')
    x,y,h,k=f['position']
    require(0<=x<=1 and 0<=y<=1 and 0<h<=1 and 0<k<=1,'Seat')
    require(all(type(f[v]) is str and len(f[v].strip())>1 for v in ('basis','feature','anatomy','item','heading','usage','phase','family','mark')),'Incomplete card')
    require(type(f['open']) is bool and f['pores'] in ('unresolved','absent','observed'),'Context')
    if f['support'] is not None:
        q=f['support']
        require(set(q)=={'asset','uuid','book','kind','digest'} and sound(q['uuid']) and
                q['kind'] in ('support','contact') and q['asset'] and q['book'] and
                re.fullmatch('[0-9a-f]{64}',q['digest']),'Support')
    require(type(f['profile']) is dict and f['sources'] and len(set(f['sources']))==len(f['sources']),'Citation')
    require(0<=f['profile']['warp']<.36 and 0<f['profile']['count']<220 and type(f['profile']['count']) is int,'Profile')

def study(file,digest,space):
    require(file.suffix=='.stock','Physical surface expected')
    book=file.stem
    atlas=json.loads(file.with_suffix('.context.json').read_text(),object_pairs_hook=unique)
    require(atlas['schema_version']==1 and atlas['book']==book and atlas['space']==str(space),'Unregistered book')
    entries=json.loads(file.read_bytes(),object_pairs_hook=unique)
    allrows={q['viewId']:q for q in entries}
    require(len(entries)==len(allrows)==len({q['id'] for q in entries})>1,'Repeated chart')
    require(len({q['layerId'] for q in entries})==len(entries),'A layer reused by two charts')
    poses={}
    rows=[]
    for f in entries:
        validation(f)
        require(f['viewId']==str(uuid.uuid5(space,book+'/'+f['id'])),'Changed chart')
        require(f['layerId']==str(uuid.uuid5(space,'layer/'+book+'/'+f['id'])),'Changed physical layer')
        require(f['componentId']!=f['viewId'] and f['seat']!=f['frame'],'Aliased view')
        if f['opposite']:
            mate=allrows[f['opposite']]
            require(check_pair(f,mate) and mate['uvMm'][:2]==f['uvMm'][:2],'Detached pair')
        elif f['side']<0: raise ValueError('Undeclared back')
        prog=f['program']
        require(prog in atlas['programs'] and f['open']==atlas['cutout'],'Unsupported class')
        sources=[atlas['evidence'][k] for k in f['sources']]
        require(all(v['source'].startswith('https://') and v['scope'] for v in sources),'Missing basis')
        w,h,t=[v/10 for v in f['uvMm']]
        a,b,c=f['scaleMm']
        n,bulk,scale,grain,oil=f['optics']
        item=dict(key=f['id'],book=book,name=f['item'],composition=f['anatomy'],
                  family=f['family'],structure=f['feature'],placement=f['usage'],finish=f['mark'],
                  tones=f['colour'],widthCm=w,heightCm=h,depthCm=t,cm=[w,h,t],largeMm=a,midMm=b,fineMm=c,
                  process='study_'+prog,runs=f['profile']['count'],offset=f['position'][0],warpFraction=f['profile']['warp'],
                  ior=n,settings=dict(subsurface=bulk,subsurfaceMm=scale,anisotropy=grain,coat=oil),
                  low=f['rough'][0],high=f['rough'][1],opacity=1.,liquid=False,domain='surfaceHeight',
                  uuid=f['viewId'],componentUuid=f['componentId'],layerUuid=f['layerId'],objectUuid=f['frame'],
                  orientation=f['heading'],sources=[p['source'] for p in sources],
                  evidence=f['basis']+'. '+atlas['limit'],units=atlas['units'],
                  placementRules={k:f[k] for k in ('seat','side','position','opposite','phase','support','pores','profile')})
        if f['open']:item['coverageMode']='cutout'
        props=f['profile']
        if 'sharedSpecimen' in props:
            witness=props['sharedSpecimen']
            place=witness['frame']
            def expected(text):return str(uuid.uuid5(space,text))
            require(f['frame']==expected('frame/'+place) and
                    f['componentId']==expected('fitting/'+place+'/'+witness['piece']) and
                    f['seat']==expected('seat/'+place+'/'+witness['place']) and
                    witness['pose']==f['phase'],'Unregistered state')
            states=poses.setdefault(f['componentId'],{})
            require(f['phase'] not in states,'Repeated state')
            states[f['phase']]=f['seat']
        if 'solidTransmission' in props:
            entry=props['solidTransmission']
            require(file.suffix=='.stock' and set(entry)=={'referenceMm','amount'} and
                    .0<entry['referenceMm']<=25 and .0<entry['amount']<1. and
                    item['settings']['subsurface']+entry['amount']<=1.,'Invalid solid optical interval')
        if prog=='skin_plate':
            require('solidTransmission' in props,'Missing nail interval')
        require(not set(props).intersection(('loom','constituent','liquidOptics')),'Not a solid section')
        require(('contact' in props)==((f['support'] or {}).get('kind')=='contact'),'Contact mismatch')
        if 'contact' in props:
            import hashlib
            joint=props['contact']
            fingerprint=hashlib.sha256(json.dumps(joint,sort_keys=True,separators=(',',':')).encode()).hexdigest()
            host=f['support']
            require(host and host['kind']=='contact' and host['digest']==fingerprint and
              host['asset']==joint['key'] and host['uuid']==joint['uuid'] and host['book']==joint['frame'] and
              joint['objectUuid']==f['frame'] and joint['mate']=='outer' and joint['seat']=='plan' and
              joint['normal']=='+N' and joint['nMm'][1]==0 and joint['nMm'][0]<0 and
              joint['originMm']==[0,0,0] and joint['uvMm']==[0,0,*joint['chartMm']] and
              joint['chartMm']==f['uvMm'][:2] and joint['layerUuid']!=f['layerId'],'Broken tissue contact')
        item['digest']=digest(item)
        rows.append(item)
    for group in poses.values():
        require(len(group)>=2 and len(set(group.values()))==1,'State lost its seat')
    return rows
