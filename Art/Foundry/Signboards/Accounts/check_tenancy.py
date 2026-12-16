"""Lightweight authoring checks against frontage.Address and frontage.design."""
from pathlib import Path
from dataclasses import replace
import argparse, copy, json, sys
p=argparse.ArgumentParser()
p.add_argument('front',type=Path,help='Folder containing frontage.py and its Boards, Accounts and Writing')
args=p.parse_args()
sys.path.insert(0,str(args.front.resolve()))
import frontage as f
import tenancy as ten

def require(ok,why):
    if not ok:
        raise ValueError(why)

def reject(fun):
    try:
        fun()
    except ValueError:
        return
    raise AssertionError('Malformed tenancy accepted')

def make(n,site,district,layouts):
    return tuple(f.Address(n,13+i,204,district,site,l,medium=m)
                 for i,(l,m) in enumerate(layouts))

dry=f.Condition(.12,.12,.04,.09,.02,.1,.63)
repairs=f.Condition(.94,.85,.94,.71,.47,.87,.28,'OLD')
def design(addresses,condition=dry):
    return tuple(f.design(a,condition)[2] for a in addresses)

def run():
    # Reproduce an incompatible collection of individually valid allocations.
    example=make(-312046,'shop','bell',(
        ('fascia','cast'),('hanging','painted'),('window','glass_gilt'),
        ('door','incised'),('label','paper')))
    unbound=design(example)
    original=[s['trade']['trade']for s in unbound]
    require(len(set(original))>1,'Reproduction needs unpinned source')
    bound=ten.assign(example)
    states=design(bound)
    base=ten.check(bound,states)
    require(len(base)==1 and (len(set(a.trade for a in bound))==1),'Split tenancy')
    require(ten.check(bound,reversed(json.loads(json.dumps(states))))==base,'Reload identity')
    same=ten.assign(example[::-1])
    require(same==bound[::-1] and ten.assign(bound)==bound,'Non-replayable choice')
    print('Raw choices',original,'bound to',bound[0].trade)

    # Include locations where a glass face, doorway or fascia is invalid.
    # Worksite and office signs use their own actual hardware.
    tested=faces=changed=0
    for i,site in enumerate(f.merchant.SITES):
        for j,(key,district) in enumerate(f.merchant.DISTRICTS.items()):
            n=(923+i*37+j*739)*(-1 if (i+j)%2 else 1)
            kinds={'stall':('hanging','label'),'upper':('window','door'),
                   'office':('fascia','door'),'domestic':('panel','window'),
                   'yard':('yard','panel'),'warehouse':('panel','label'),
                   'works':('yard','door'),'quay':('yard','panel'),
                   'hall':('fascia','window'),'shop':('hanging','window')}[site]
            group=make(n,site,key,[(a,'') for a in kinds])
            group=(group[0],replace(group[1],district=district))
            selected=ten.assign(group)
            one=design(selected)
            two=design(selected,repairs)
            dry_identity=ten.check(selected,one)
            require(ten.check(selected,two)==dry_identity,'Wear changed a proprietor')
            for a,b in zip(one,two):
                require(a['trade']==b['trade'] and a['key']==b['key'] and
                        a['text']==b['text'] and a['uuid']==b['uuid'],'Weather changed a sign')
                changed+=int(a['weather']!=b['weather'] and a['wetting']!=b['wetting'])
            require(ten.assign(group+example)==selected+bound,'Neighbour changed a property')
            require(ten.assign(selected[:1])==selected[:1],'Culled partner changed a pin')
            require(ten.assign((*group,replace(group[0],face=71)))[:2]==selected,'Added sign changed winner')
            faces+=len(group)
            tested+=1
    require(changed==faces,'Exposure did not change')
    print(tested,'site and district combinations,',faces,'faces and',changed,'independent exposure variants')

    tenant=make(210,'shop','bell',[('hanging','painted'),('label','paper')])
    tenant=(replace(tenant[0],trade='tea',owner='A. Venn',board='TeaBoard'),tenant[1])
    tea=ten.assign(tenant)
    verified=ten.check(tea,design(tea))
    require(verified[210][:2]==('tea','A. Venn'),'Pinned proprietor')
    require(ten.assign([tea[0]])==(tea[0],),'Single-face pin')
    require(f.merchant.write(f.merchant.choose(210,'shop',trade='tea'),210,
            'hanging',(3,),medium='painted').lines==('TEA',),'TEA control')
    # Wrong merchant, duplicate and omitted faces, ownership, district,
    # unavailable services, impossible attaching board and stale hours.
    reject(lambda:ten.assign([tenant[0],replace(tenant[1],trade='butcher')]))
    reject(lambda:ten.assign([tenant[0],replace(tenant[1],owner='B. Dale')]))
    reject(lambda:ten.assign([tenant[0],replace(tenant[1],district='quay')]))
    reject(lambda:ten.assign([tenant[0],tenant[0]]))
    reject(lambda:ten.assign([replace(tenant[1],site='stall',layout='window',medium='glass')]))
    reject(lambda:ten.assign([replace(tenant[0],board='Bale',medium='gilt')]))
    reject(lambda:ten.assign([replace(tenant[0],trade='wharf')]))
    reject(lambda:ten.check(bound,states[:-1]))
    reject(lambda:ten.check(bound,states+states[:1]))
    reject(lambda:ten.check(example,unbound))
    for attr in ('owner','trade','emblem','hours'):
        corrupt=copy.deepcopy(states)
        corrupt[0]['trade'][attr]='altered'
        reject(lambda:ten.check(bound,corrupt))
    print('Fourteen negative controls, named tenant and TEA control')

if __name__=='__main__':
    run()
