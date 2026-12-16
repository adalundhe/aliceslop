"""Light geometry controls. Accepts actual Maya-exported JSON as well as plans."""
from math import isfinite
from pathlib import Path
from collections import Counter
from smith import sub,dot,cross,norm
from reserve import obstruction
from placard import catalogue, make, STOCK, PATTERNS, SITES, select
import json
import sys


def require(yes,why):
    if not yes:
        raise ValueError(why)


def hidden(x,y,clear):
    l,b,r,t = clear
    return l<x<r and b<y<t


def solid(part):
    name = part['name']
    verts = part['vertices']
    faces = part['faces']
    directed = Counter()
    volume = count = 0
    require(part['finish'] in STOCK,'Unknown finish '+name)
    for face in faces:
        require(3<=len(face)<=4 and len(set(face))==len(face),'Indent '+name)
        for i,j in zip(face,face[1:]+face[:1]):
            require(0<=i<len(verts) and all(map(isfinite,verts[i])),'Vertex '+name)
            directed[i,j]+=1
        a = verts[face[0]]
        for i in range(2,len(face)):
            b,c = verts[face[i-1]],verts[face[i]]
            require(norm(cross(sub(b,a),sub(c,a)))>1.e-7,'Collapsed '+name)
            volume += dot(a,cross(b,c))/6.
            count += 1
    require(all(n==directed[j,i]==1 for (i,j),n in directed.items()),'Open return '+name)
    require(volume>1.e-5,'Inside out '+name)
    return count


def inspect(s):
    key = s['key']
    p = s['parts']
    names = {q['name'] for q in p}
    require(len(names)==len(p),'Duplicate part '+key)
    require({c['name'] for c in s['charts']}=={q['name'] for q in p if q['role']=='blank'},'Missing chart '+key)
    mount = s['mount']
    for support in mount['supports']:
        require(abs(dot(sub(support,mount['anchor']),mount['normal']))<.001,'False contact '+key)
    for chart in s['charts']:
        require(all(not hidden(x,y,s['clear']) for x,y,r in chart['pegs']),'Face peg '+key)
        for scar in chart['cuts']:
            face = next(q for q in p if q['name']==chart['name'])
            for x,y in scar['profile']:
                require(any(abs(u-x)+abs(v-y)+abs(z)<.001 for u,v,z in face['vertices']),'Missing cut '+key)
    for q in p:
        if q['role']=='blank':
            continue
        for x,y,z in q['vertices']:
            require(z<=.0001 or not hidden(x,y,s['clear']),'Face obstruction '+key+' '+q['name']+' '+str((x,y,z)))
    crossing = obstruction(p,s['depth'],s['reverse'],s['clear'])
    require(not crossing,'Oblique face obstruction '+key+' '+str(crossing))
    n = sum(solid(q) for q in p)
    require(n<9500,'Budget '+key)
    return n


def main():
    if len(sys.argv)>1:
        for f in sys.argv[1:]:
            rows = json.loads(Path(f).read_text())
            print(f, len(rows), sum(inspect(s) for s in rows),'Maya triangles')
        return
    for k in catalogue():
        site,tools,*_ = PATTERNS[k]
        for medium in tools.split():
            for grade in ('plain','sound','fine'):
                other = select(site,medium,grade,-2)
                require(medium in make(other)['inscription'],'Wrong method')
        print(k,inspect(make(k)),[inspect(make(k,-100,*pair)) for pair in SITES[site][1:]])
    a = make('TeaBoard',-68384)
    b = make('AcidLight',8049)
    require(make('TeaBoard',-68384)==a and a['charts']!=make('TeaBoard',-68383)['charts'],'Seed')
    probes = [lambda s:s['charts'].clear(),lambda s:s['parts'][0]['faces'].pop(),
              lambda s:s['mount']['supports'].append([0.,0.,0.]),
              lambda s:s['parts'][3]['vertices'].append([0.,0.,5.]),
              lambda s:s.update(clear=[-51.,-22.5,51.,22.5])]
    for probe in probes:
        bad = make('TeaBoard')
        probe(bad)
        try:
            inspect(bad)
        except ValueError:
            continue
        raise AssertionError('Accepted damaged sign')
    require(b==make('AcidLight',8049),'Mutation leaked')
    # Prior reserves were rejected only by whole-polygon clipping. All
    # offending vertices lie outside their respective former fields.
    for stock,x,y in [('Pottery',13.265,6.292),('Slab',14.805,9.306),
                      ('Escutcheon',13.405,8.03)]:
        q = make(stock)
        require(obstruction(q['parts'],q['depth'],False,[-x,-y,x,y]),
                'Old diagonal overlap undetected '+stock)
    print('Rejected three diagonal trim intrusions')
    print('Rejected',len(probes),'broken contacts, charts, obstruction and missing return')


if __name__=='__main__':
    main()
