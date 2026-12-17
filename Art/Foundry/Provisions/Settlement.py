"""Independent typed placement metadata for attached material profiles.

Each admitted pattern is a prospective patch on a registered support. No field
here creates a physical deposit, modifies a moisture history, or assigns mass.
"""
import math,json
from pathlib import Path

models={
    'cushion': ('mossLichen', ('tuft','creep')),
    'lichen': ('mossLichen', ('lobes','crust')),
    'liverwort': ('mossLichen', ('crescent','cup')),
    'film': ('growthSupport', ('sheet','dust')),
    'shore': ('attachedMarine', ('blade','tube','tip')),
}
def need(flag,msg):
    if not flag:raise ValueError('Invalid growth descriptor '+msg)
def unique(items):
    out=dict(items)
    need(len(out)==len(items),'duplicate property')
    return out
def valid(n,lo,hi):
    return type(n) in (int,float) and math.isfinite(n) and lo<=n<=hi
def study(x):
    need(isinstance(x,dict) and set(x)=={'pattern','driver','anchor','hosts','exposure','detail','radii','wander','mid','discs','reach'},'record')
    k=x['pattern']
    need(type(k) is str and k in models,'morphology')
    source,features=models[k]
    need(x['driver']==source and x['detail'] in features,'driver and morphology')
    need(x['anchor'] in ('pocket','crevice','ledge','exterior','seep','bank','frond'),'support')
    need(x['exposure'] in ('damp','intermittent','aboveSplash','seeping','upperTide','tide'),'zone')
    need((x['exposure'] in ('upperTide','tide'))==(source=='attachedMarine'),'tidal agreement')
    hosts=x['hosts']
    need(isinstance(hosts,list) and len(hosts)>0 and all(m in ('masonry','lime','mineral','wood','earth','plant') for m in hosts)
         and len(set(hosts))==len(hosts),'unambiguous hosts')
    need(('plant' in hosts)==(x['anchor']=='frond') and (x['anchor']!='frond' or hosts==['plant']),'attachment surface')
    need(isinstance(x['radii'],list) and len(x['radii'])==2 and all(valid(q,.012,.8) for q in x['radii']),'radii')
    need(valid(x['mid'],.15,.85) and valid(x['wander'],0.,.77) and valid(x['reach'],0.,.81),'extent')
    need(type(x['discs']) is int and 0<=x['discs']<=16,'count')
    need((x['detail'] in ('cup','crescent','lobes','crust','tip','tube'))==(x['discs']>0)==(x['reach']>0),'reproductive structures')
def load(folder=Path(__file__).parent):
    spec=json.loads((folder/'Colonies.json').read_text(),object_pairs_hook=unique)
    need(type(spec) is dict and set(spec)=={'schema_version','evidence','treatments'} and
         type(spec['schema_version']) is int and spec['schema_version']==1,'schema')
    rows=spec['treatments']
    need(isinstance(rows,dict) and len(rows)>0,'empty')
    for k,x in rows.items():
        need(k.isascii() and k.isalnum(),'treatment')
        study(x)
    return rows
