"""Author finite-transfer materials from exact liquid UUIDs. No physics by display name.
A key in the source recipes is resolved once at cook time. Every graph edge in
the resulting file uses a stable identity. Unrecognised stock fails the cook.
"""
from pathlib import Path
import copy
import hashlib
import json
import math
import uuid
from decimal import Decimal
from collections import Counter

BASE=Path(__file__).resolve().parent
ID=uuid.UUID("fd24e7a5-bc7b-498b-af7b-ef4d18dc5a03")
def uid(path):return str(uuid.uuid5(ID,path))
def check(ok,reason):
    if not ok:raise ValueError(reason)
def distinct(pairs):
    result={}
    for name,value in pairs:unique(result,name,value)
    return result

def read(f):
    def nonfinite(token):raise ValueError('Non-finite number '+token)
    return json.loads(Path(f).read_bytes(),object_pairs_hook=distinct,parse_constant=nonfinite)
def digest_key(line):return hashlib.sha256(line.encode()).hexdigest()
def digest(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def lines(f):
    for x in (BASE/f).read_text().splitlines():
        if x.strip() and not x.startswith('#'):yield x
def unique(d,k,v):
    if k in d:raise ValueError('Duplicate '+str(k))
    d[k]=v
def table(tag):
    a={}
    for line in lines(tag+'.tsv'):
        k,*v=line.split()
        unique(a,k,v)
    return a
def number(x,low=0.,high=1.):
    x=float(x)
    check(math.isfinite(x) and low<=x<=high, 'Range '+str(x))
    return x
def rgb(c):
    check(len(c)==6,'Colour '+c)
    def lift(y):return ((y+.055)/1.055)**2.4 if y>.04045 else y/12.92
    return [round(lift(x/255.),7) for x in bytes.fromhex(c)]
def books(root):
    liquid = root / 'Art/Foundry/Liquids'
    return {'Cellar': liquid, 'Liquors': root / 'Art/Foundry/Condensates',
            'MillVat': liquid, 'SlipHouse': liquid}


def mounted(root):
    r=root/'OrraMetal/Resources'
    stock={};assets={}
    for title,folder in books(root).items():
        f=folder/(title+'.json')
        assets[title]=digest(f)
        for q in read(f):
            check((title=='Liquors' or q['book']==title) and q['liquid'] and q['domain']=='opticalThickness','Surface mismatch in '+title)
            unique(stock,(title,q['key']),q)
    materials=read(r/'LiquidMaterial.json')['resources']
    for q in materials:unique(stock,('LiquidMaterial',q['id']),q)
    drops=read(BASE/'Drops.json')
    check(drops['schema_version']==1,'Unknown droplet registration')
    materials_by_id=read(r/'Matter.json')['resources']
    optics=read(r/'ParticleOptics.json')['resources']
    for link in drops['records']:
        a,=[q for q in materials_by_id if q['uuid']==link['matter']]
        b,=[q for q in optics if q['values']['matter']==a['uuid']]
        check(link['optical']==b['uuid'] and link['basis'],'Missing droplet credentials')
        check(link['profile'] in ('cellular','extinction'),'Unknown particle law')
        unique(stock,('Matter',a['id']),dict(a,optics=b))
    return stock,{q['id']:q for q in materials},assets

def compile_data(root):
    # A study has its own address. Do not impersonate a stock, and do
    # not round an incomplete historical analysis to fabricate the rest.
    stocks,liquids,assets=mounted(root)
    pins=read(BASE/'Specimens.json')
    for key,record in pins.items():
        check(record['basis'] in ('analogue','invented') and record.get('context'),'Missing study basis')
        unique(stocks,('Service',key),record)
    separation=table('Separation')
    response=table('Network')
    roles=table('Deposit')
    charges=table('Pigment');classes=table('Affinity');process=table('Flow')
    exposure=table('Exposure')
    terms={};mixtures={};flows={}
    for name,(family,density,viscosity,tension,crowd,wet,cut,rate) in process.items():
        flows[name]=dict(uuid=uid('process/'+name),title=name,compatibility=family,
                reference_density_kg_m3=number(density,200,4000),viscosity_pa_s=number(viscosity,.01,1e6)*.001,
                tension_n_m=number(tension,.01,1000)*.001,thickening_power=number(crowd,0,9),
                wetting=wet,locking_fraction=number(cut),exposure_scale=number(rate,0,4))
        flow=flows[name]
        flow['network']=[]
        if name in response:
            yield_pa,limit,relax,n,gel,separates,restore,trap,stress=response[name]
            check(separates in ('yes', 'no'), 'Unknown phase separation state')
            flow['network'].append(dict(yield_pa=number(yield_pa,0,1e5),min_viscosity_fraction=number(limit,1.e-6,1),
                shear_s=number(relax,0,1.e4),index=number(n,1.e-4,1),setting_rate_per_s=number(gel),
                separates=separates=='yes',rebuild_per_s=number(restore),hold_kg_kg=number(trap,0,20),
                contact_pa=number(stress,1,1.e8)))
    check(set(response)<=set(process),'Unknown rheology')
    for name,(kind,colour,old,size) in charges.items():
        phase,soluble,solvent,moves,fix,recover,age,opacity,fade=classes[kind]
        item=dict(uuid=uid('component/'+name),title=name,phase=phase,affinity=solvent,
                solubility_kg_kg=number(soluble,0,4),wet_linear=rgb(colour),aged_linear=rgb(old),
                diameter_m=number(size,0,1.e4)*1.e-6,passage=number(moves),binding_per_s=number(fix),
                removable=number(recover),aging_hours=number(age,0,1.e5),area_m2_kg=number(opacity,0,1.e4),
                fade=number(fade),reference=kind)
        stays,reds,wettable,wear,fixity,density,pore,drag=roles[kind]
        item.update(scaffold=number(stays),chemical_set=number(reds),wettable=number(wettable),
                    work_j_m2=number(wear,1.e-9,1.e6),settling=number(fixity),grain_kg_m3=number(density,0,3.e4),
                    deformable=number(pore),drag=number(drag))
        if phase=='liquid':
            flux,ages,resoluble,equilibrium=exposure[kind]
            item.update(exposure_kg_m2_s=number(flux,0,1.e4)*1.e-6,
                convertible=number(ages),unlocked=number(resoluble),affine_water=number(equilibrium))
        if name in liquids:item['liquid_uuid']=liquids[name]['uuid']
        terms[name]=item
    for book in sorted({k[0] for k in stocks}):
        for line in lines(book+'.mix'):
            key,main,extra,how=line.split('|')
            src=stocks[(book,key)]
            charge={}
            check(main in charges and terms[main]['phase']=='liquid','Carrier')
            for tag in extra.split():
                who,value=tag.split(':')
                unique(charge,who,Decimal(value))
            unique(charge,main,Decimal(1000)-sum(charge.values()))
            check(min(charge.values())>0,'Nonpositive mass')
            if book=='Liquors':check(main==src['settings']['carrier'],key+' chart carrier')
            if book in ('Cellar','MillVat','SlipHouse'):
                check(set(src['carrierComponentUuids'])=={liquids[k]['uuid'] for k in charge if k in liquids},
                    key+' carrier list')
            recipe=dict(source=src['uuid'],book=book,title=key,
                behavior=flows[how]['uuid'],component_uuid=terms[main]['uuid'],
                parts=[dict(component=terms[k]['uuid'],fraction=float(v/1000)) for k,v in charge.items()],
                basis='design')
            if book=='Service':
                check(src['recipe']==digest_key(line),'Recipe changed without evidence')
                if src.get('analogue'):recipe['reference_uuid']=src['analogue']
            # Salt is partitioned out of total fluid mass, including when the
            # thermal authority already reports a saline solution. Never dose twice.
            if main in liquids:
                recipe['carrier_liquid_uuid']=liquids[main]['uuid']
                if len(charge)==1 or (main=='Seawater' and len(charge)==2 and
                        float(charge['SeaSalt'])==liquids[main]['values']['salinityGkg']):
                    recipe['thermo_uuid']=liquids[main]['uuid']
                    recipe['basis']='engine'
            if 'optics' in src:
                recipe['optical_uuid']=src['optics']['uuid']
                recipe['optical']=src['optics']['values']
                recipe['matter_density_kg_m3']=src['values']['densityKgM3']
                check(recipe['matter_density_kg_m3']==flows[how]['reference_density_kg_m3'],'Contact density')
                check(recipe['optical']['matter']==src['uuid'],'Contact optics')
            if 'tones' in src:
                recipe['tone_linear']=[rgb(c) for c in src['tones']]
                recipe['ior']=src['ior']
            recipe['separation']=[]
            matrix=flows[how]['network']
            if matrix and matrix[0]['separates']:
                tag=book+'/'+key
                check(tag in separation, 'Uncharacterized phase separation '+tag)
                qualified,vehicle,p0,dp,k,mu,authority=separation.pop(tag)
                check(qualified==how and vehicle==main, 'Stale separation tuple '+tag)
                check(authority in ('design','analogue'), 'Unknown phase study basis')
                check((mu=='thermo')==bool(recipe.get('carrier_liquid_uuid')), 'Wrong source for solvent viscosity')
                recipe['separation'].append(dict(component=terms[vehicle]['uuid'],process=flows[how]['uuid'],
                    retention_pa=number(p0,0,1.e8),depletion_pa=number(dp,0,1.e8),
                    permeability_m2=number(k,1.e-25,1.e-5),authority=authority,
                    viscosity=[] if mu=='thermo' else [dict(pa_s=number(mu,1.e-7,1000))]))
            unique(mixtures,recipe['source'],recipe)
    check(not separation, 'Unmatched free-phase specification')
    check(set(mixtures)=={q['uuid'] for q in stocks.values()} and len(mixtures)==len(stocks),'Uncovered liquid')
    used={p['component'] for q in mixtures.values() for p in q['parts']}
    vehicles={q['behavior'] for q in mixtures.values()}
    return dict(schema_version=1,rinsing_component_uuid=terms["FreshWater"]["uuid"],mixtures=list(mixtures.values()),
            species=[q for q in terms.values() if q['uuid'] in used],
            behaviors=[q for q in flows.values() if q['uuid'] in vehicles])

def validate(doc):
    check(doc['schema_version']==1,'Unexpected revision')
    phases={};status={};mixtures={}
    for p in doc['species']:
        unique(phases,uuid.UUID(p['uuid']),p)
        check(p['phase'] in ('liquid','dissolved','suspended'),'Phase')
        check((p['phase']=='liquid')==('exposure_kg_m2_s' in p),'No exposure rule')
        if p['phase']=='suspended':check(p['diameter_m']>0,'Missing grain scale')
        for c in ('wet_linear','aged_linear'):
            check(len(p[c])==3 and all(number(v)>=0 for v in p[c]),'Colour')
        number(p['chemical_set']);number(p['deformable']);number(p['scaffold'])
        if p['settling']:check(p['phase']=='suspended' and p['grain_kg_m3']>0,'Missing grain scale')
        number(p['passage']);number(p['binding_per_s']);number(p['removable'])
    wash=phases[uuid.UUID(doc["rinsing_component_uuid"])]
    check(wash["phase"]=="liquid" and "liquid_uuid" in wash,"Unregistered solvent")
    for b in doc['behaviors']:
        unique(status,uuid.UUID(b['uuid']),b)
        check(b['reference_density_kg_m3']>0 and b['viscosity_pa_s']>0 and b['tension_n_m']>0,'Transport')
    for r in doc['mixtures']:
        unique(mixtures,uuid.UUID(r['source']),r)
        check(uuid.UUID(r['behavior']) in status,'Unknown response')
        total=0
        have=set()
        for p in r['parts']:
            c=uuid.UUID(p['component'])
            check(c not in have and c in phases,'Unknown or duplicate component')
            check(0<number(p['fraction'])<=1,'Quantity')
            have.add(c)
            total+=Decimal(str(p['fraction']))
        check(total==1 and uuid.UUID(r['component_uuid']) in have,'Mass')
        main=phases[uuid.UUID(r['component_uuid'])]
        check(main['phase']=='liquid','Nonliquid carrier')
        check(main.get('liquid_uuid')==r.get('carrier_liquid_uuid'),'Mapped fluid mismatch')
        check(not r.get('thermo_uuid') or r['thermo_uuid']==main['liquid_uuid'],'Physics UUID mismatch')
        check(r['basis'] in ('design','engine') and (r['basis']=='engine')==bool(r.get('thermo_uuid')),'Basis')
        network=status[uuid.UUID(r['behavior'])]['network']
        releases=bool(network and network[0]['separates'])
        check(len(r['separation'])==int(releases),'Missing or unexpected free phase')
        if releases:
            phase=r['separation'][0]
            check(phase['component']==r['component_uuid'] and phase['process']==r['behavior'],'Unbound free phase')
            check(len(phase['viscosity'])==int(not main.get('liquid_uuid')), 'Inconsistent carrier')
            check(any(phases[uuid.UUID(part['component'])]['scaffold']>0 for part in r['parts']),'Absent matrix')
            number(phase['retention_pa'],0,1.e8)
            number(phase['depletion_pa'],0,1.e8)
            number(phase['permeability_m2'],1.e-25,1.e-5)
            for v in phase['viscosity']:number(v['pa_s'],1.e-7,1000.)
        if r.get('optical_uuid'):check(r['optical']['matter']==r['source'],'Optical mismatch')
    check(len(set(mixtures)|set(status)|set(phases))==len(mixtures)+len(status)+len(phases),'Ambiguous identity')
    return mixtures

def prove(doc):
    before=validate(doc)
    skew=copy.deepcopy(doc)
    for coll in ('mixtures','species','behaviors'):skew[coll].reverse()
    check(before==validate(skew),'Order dependency')
    def bad(q):
        try:validate(q)
        except ValueError:return
        raise AssertionError('Invalid entry accepted')
    for k in ('source','behavior','component_uuid'):
        q=copy.deepcopy(doc);a=q['mixtures']
        a[0][k]=a[-1]['source']
        bad(q)
    for k,v in (('component',str(ID)),('fraction',.0),('fraction',1.04),('fraction',float('nan'))):
        q=copy.deepcopy(doc);q['mixtures'][0]['parts'][0][k]=v;bad(q)
    for field in ('species','behaviors'):
        q=copy.deepcopy(doc);q[field].pop();bad(q)
    for k in ('carrier_liquid_uuid','thermo_uuid'):
        q=copy.deepcopy(doc);r=next(t for t in q['mixtures'] if 'thermo_uuid' in t);r[k]=str(ID);bad(q)
    q=copy.deepcopy(doc);q['mixtures'][0]['parts'].append(q['mixtures'][0]['parts'][0]);bad(q)
    q=copy.deepcopy(doc);next(t for t in q['mixtures'] if 'optical' in t)['optical']['matter']=str(ID);bad(q)
    for k,v in (('retention_pa',-1),('depletion_pa',float('nan')),('permeability_m2',0),
                ('component',str(ID)),('process',str(ID))):
        q=copy.deepcopy(doc);next(t for t in q['mixtures'] if t['separation'])['separation'][0][k]=v;bad(q)
    for thermal in (False, True):
        q=copy.deepcopy(doc);z=next(t for t in q['mixtures'] if t['separation'] and bool(t.get('carrier_liquid_uuid'))==thermal)
        z['separation'][0]['viscosity']=[{'pa_s':.15}] if thermal else []
        bad(q)
    q=copy.deepcopy(doc);next(t for t in q['mixtures'] if t['separation'])['separation'].clear();bad(q)
    print('BOOKS',dict(Counter(q['book'] for q in before.values())))
    print('PROCESSES',len(doc['behaviors']),'SPECIES',len(doc['species']),'IDENTITIES',len(before),
          'HANDLED BY THERMO',sum(int('thermo_uuid' in t) for t in before.values()),'21 negative controls')

def runtime(doc):
    # Parsed once by Game/Runtime's existing registry. Optional references are
    # arrays of zero or one. A missing link never resolves to a default name.
    doc=copy.deepcopy(doc)
    def link(r,k):
        r[k]=[{'uuid':r[k]}] if r.get(k) else []
    for item in doc['species']:
        link(item,'liquid_uuid')
        item['exposure']=[{k:item.pop(k) for k in ('exposure_kg_m2_s','convertible','unlocked','affine_water')}] if item['phase']=='liquid' else []
    for mix in doc['mixtures']:
        for key in ('thermo_uuid','optical_uuid','carrier_liquid_uuid','reference_uuid'):link(mix,key)
        # Authority is the liquid applied at this layer, never a second copy
        # of the surveyed colour, IOR or density.
        for key in ('matter_density_kg_m3','optical','tone_linear','ior'):mix.pop(key,None)
    return doc
