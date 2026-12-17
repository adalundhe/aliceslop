"""Recipes for parts and the defined portion of their rest frame.
Each side owns its own UUID. Never promote a rest-frame imprint to an event."""
import json,math

def need(v,m):
    if not v:raise ValueError(m)
def unique(rows):
    obj={}
    for k,v in rows:
        need(k not in obj,k)
        obj[k]=v
    return obj

def role(card,root):
    process=card['process']
    table=json.loads((root/'Impressions.json').read_bytes(),object_pairs_hook=unique)
    need(table['schema']==1 and set(table)=={'schema','roles'},'Impressions')
    found=[r for r in table['roles'] if process in r['members']]
    need(len(found)<2,'One placement '+process)
    if not found:return
    r=found[0]
    slot=r['id']
    def scalars(f,n,low=0.,high=1.):
        values=r[f]
        need(len(values)==n and all(type(a)in(int,float) and low<=a<=high for a in values),f)
        return values
    def ordered(f,n,gap):
        v=scalars(f,n)
        need(all(a+gap<b for a,b in zip(v,v[1:])),f)
        return v
    if slot=='worker':
        need(.005<=r['edgePitchFraction']<=.018,'reed width')
        require=ordered('teeth',13,.05)
        need(require[0]>.01 and require[-1]<.99 and 0<abs(r['slope'])<.016 and card['widthCm']==7.6
            and card['heightCm']*10==r['bladeAxialMm'],'contact registration')
    if slot=='seal':
        scalars('bough',5)
        ordered('ring',3,.01)
        need(all(len(q)==5 and all(.001<v<.999 for v in q) for q in r['leaves']) and
            len(r['leaves'])>=3 and card['widthCm']==card['heightCm'],'sprig')
    if slot=='ray':
        need(len(r['heading'])>=card['runs'] and len(r['heading'])==len(r['reach'])==len(r['spread']),'ray schedule')
        scalars('origin',2,-.3,1.)
        ordered('heading',len(r['heading']),.01)
        scalars('reach',len(r['heading']),.115,.985)
        scalars('spread',len(r['heading']),.001,.11)
    if slot=='wall':
        need(abs(sum(scalars('layerDepthUm',4,.001,990))-card['heightCm']*1.e4)<.01,'section thickness')
    for f in ('scar','breach','pressure'):
        if f in r:scalars(f,4)
    return dict(frame=slot,role=r['members'][process],side=r['parity'],source=r)
