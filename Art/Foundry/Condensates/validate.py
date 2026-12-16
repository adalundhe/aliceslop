"""Independently verify graph registration, dry stock and fluid limits."""
import sys, json, uuid, struct
from pathlib import Path
from hashlib import sha256
here=Path(__file__).resolve().parent
sys.path[:0]=[str(here),str(here.parent/'Weaving')]
from mixture import books, TRADES
from check import inventory

def audit(at):
    kinds=['identity','appearance','path','response']
    distinct=[set()for _ in kinds]
    closed=set()
    count=negatives=0
    for book in TRADES:
        actual=at/book
        rows=json.loads(actual.with_suffix('.json').read_text())
        designs=books(actual.with_suffix('.material'))
        scene=actual.with_suffix('.ma').read_text()
        data=actual.with_suffix('.orra').read_bytes()
        payload=inventory(data,rows,book)
        if len(payload)!=len(designs):raise ValueError(book)
        for pair,recipe in zip(payload,designs):
            r,p=pair
            if any(r[k]!=x for k,x in recipe.items()):raise ValueError('Wrong recipe '+r['key'])
            m=r['maya']
            n='Material'+r['key']
            if n!=m['surface'] or ('-n "'+n+'"')not in scene or m['pigment']!=n+'Body.outColor' or m['parameters']!=n+'Read.output':raise ValueError('Graph registration '+n)
            if r['liquid']:
                if m['transmission']<=0 or r['domain']!='opticalThickness' or ('-n "'+n+'Impression"') in scene:raise ValueError('False liquid relief '+n)
            elif m['transmission']!=0 or r['domain']!='surfaceHeight' or ('-n "'+n+'Impression"')not in scene:raise ValueError('Lost contact '+n)
            if abs(m['specularIOR']-r['ior'])>1.e-5:raise ValueError('Optical mismatch '+n)
            if n in closed:raise ValueError(n)
            closed.add(n)
            for j,value in enumerate([uuid.UUID(r['uuid']).bytes,p,p[3:65536:4],p[65536+2::4]]):
                distinct[j].add(sha256(value).digest())
            count+=1
        for trial in (data[1:],data[:-16],data[:83]+bytes([data[83]^1])+data[84:]):
            try:inventory(trial,rows,book)
            except (ValueError,struct.error):negatives+=1
            else:raise AssertionError('Unnoticed corruption')
        try:inventory(data,list(reversed(rows)),book)
        except ValueError:negatives+=1
        else:raise AssertionError('Misregistered chart')
    for q,label in zip(distinct,kinds):
        if len(q)!=count:raise ValueError((label,len(q),count))
    print(count,'Maya records, complete physical registration,',negatives,'failed input controls rejected')
if __name__=='__main__':audit(Path(sys.argv[1])if len(sys.argv)>1 else here)
