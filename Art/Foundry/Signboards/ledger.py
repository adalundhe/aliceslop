"""Exercise construction, order, ledger, handedness and clearance independently."""
from collections import Counter
from dataclasses import replace
from pathlib import Path
import json, argparse
import frontage as f
import merchant,tenancy
from maya_signs import _validate
from signwriter import contours

def condition(number):
    value=lambda i: f.key(number,i) / 18446744073709551616
    return f.Condition(*(value(i) for i in range(7)),previous="Furriers" if value(8)<.17 else '')

def survey(number):
    # Signed lots, 11 adjacent faces share a pool of painters. Explicit
    # commissioning conditions. The account catalogue sets the eligible media.
    face=f.key(number,'face')
    zone=tuple(merchant.DISTRICTS)[f.key(number,'district')%6]
    site=merchant.SITES[f.key(number,'site')%len(merchant.SITES)]
    t=merchant.choose(number,site,zone)
    methods=[s for s in t.layouts if s!='label' or len(t.layouts)==1 or face%4==0]
    choice=methods[f.key(number,'layout')%len(methods)]
    painter=f.key(zone,number//11,'writer')
    return f.Address(number,face,painter,zone,site,choice,
                    merchant.DISTRICTS[zone],1+abs(number)%319,trade=t.key)

def main(total,detail,report):
    if total<1 or not 0<=detail<=total:raise ValueError('Expected positive number of addresses')
    book=Counter();signatures=Counter();subjects=Counter();roles=Counter()
    panels=Counter();plans=Counter();ink=Counter();metal=Counter();issues=[]
    distinct=set();legible=0;glyphs=0;idem=0
    for i in range(1,total+1):
        number=i if i%2 else -i
        try:
            a=survey(number)
            q=condition(number)
            spec,plate,s=f.design(a,q)
            sig=f.fingerprint(s)
            if i<=detail:
                marks=f.paint(plate,s)
                for layer in marks.values():
                    for _,curve in layer.paths:_validate(curve)
                legible+=1
                glyphs+=len(marks['Paint'].paths)
                if i<=12:
                    if (spec,plate,s)!=f.design(a,q):raise ValueError('Non-repeatable build')
                    if f.design(a,replace(q,windward=1.-q.windward,age=1.-q.age))[2]['trade']!=s['trade']:
                        raise ValueError('Tenant reassigned by ageing')
                    idem+=1
                if s['medium'] in ('cast','cut'):
                    ring=contours(marks['Paint'])
                    if not ring.paths:raise ValueError('Empty relief')
                    metal[s['letterMetal']]+=1
            if s['uuid'] in distinct:raise ValueError('Registered two surfaces for the same face')
            distinct.add(s['uuid'])
            panels[s['key']]+=1;roles[a.site]+=1;ink[s['medium']]+=1
            plans[s['setting']['name']]+=1
            book[s['trade']['trade']]+=1
            signatures[sig]+=1
            subjects[(sig,s['text'])]+=1
        except Exception as fault:
            if len(issues)<15:print('Failed',number,type(fault).__name__,str(fault)[:270],flush=True)
            issues.append((number,type(fault).__name__,str(fault)))
    result=dict(ordered=total,placed=len(distinct),sourceCases=legible,outlines=glyphs,controls=idem,
        constructions=len(signatures),artWithText=len(subjects),repeatedPlans=len(distinct)-len(signatures),
        common=signatures.most_common(8),nTrades=len(book),structures=panels,arrangements=plans,
        media=ink,locations=roles,reliefOutlines=metal,failures=len(issues),firstFailures=issues[:12])
    if report:
        with Path(report).open('x') as stream:json.dump(result,stream,sort_keys=True,indent=1)
    print('Registration',total,'plans',len(signatures),'plans with wording',len(subjects),
        'accounts',len(book),'checked',legible,'solids',sum(metal.values()),'failed',len(issues),flush=True)
    if issues:raise RuntimeError('Invalid designs in survey')
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--total',type=int,default=120)
    p.add_argument('--detail',type=int,default=36)
    p.add_argument('--report',type=Path)
    args=p.parse_args()
    main(args.total,args.detail,args.report)

