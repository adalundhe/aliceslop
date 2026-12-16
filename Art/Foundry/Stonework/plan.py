"""Dry traversal of requested node names, links, scales and ramp entries.
No Maya, no evaluation of any shading or generation of any pixels.
"""
from pathlib import Path
import importlib.util
import sys
from types import SimpleNamespace
from stocks import BOOKS, cards


def names():
    built = {}
    inputs = set()
    positions = {}
    def node(kind, name, **kwargs):
        if name in built:
            raise ValueError(f'Collision on {name}, types {built[name]} and {kind}')
        built[name] = kind
        return name

    def setter(plug, *args, **kwargs):
        assert plug.split('.')[0] in built, plug
        if plug.endswith('.position'):
            positions.setdefault(plug.split('.')[0],[]).append(args[0])
        if plug.endswith('.repeatUV'):
            assert all(int(a)==a and a>=1 for a in args), (plug,args)

    def link(src,dst):
        assert src.split('.')[0] in built and dst.split('.')[0] in built,(src,dst)
        assert dst not in inputs,dst
        inputs.add(dst)

    def pigment(name, source, points):
        node('ramp',name)
        positions[name] = [x for x,y in points]
        link(source,name+'.vCoord')
        return name+'.outColor'

    def mix(name, terms):
        node('plusMinusAverage',name)
        assert abs(sum(weight for source,weight in terms)-1.)<.0001, name
        for i,(source,weight) in enumerate(terms):
            assert weight>0,(name,weight)
            link(source,node('multDL',name+str(i))+'.input1')
        return name+'.output1D'

    c = SimpleNamespace(shadingNode=node,sets=lambda name,**kw:node('sg',name),setAttr=setter,
                        addAttr=lambda *a,**kw:None)
    sys.modules['courses'] = SimpleNamespace(c=c,api=None,np=None,utility=node,pigment=pigment,
                  blend=mix,linear=lambda s:s,connect=link,sampling=None,read=None)
    sys.modules['maya'] = SimpleNamespace(standalone=None)
    spec = importlib.util.spec_from_file_location('yard',Path(__file__).with_name('yard.py'))
    yard = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(yard)
    for book in BOOKS:
        begin = len(built)
        rows = cards(book)
        for r in rows:
            yard.surface(r)
            n = 'Stone'+r['key']
            node('transform',n+'Bench')
            node('mesh',n+'BenchShape')
        print(book, len(rows), len(built)-begin, 'explicit names')
    for key, entries in positions.items():
        assert len(entries)>=3 and min(entries)>=0 and max(entries)<=1,key
        assert all(b-a>.000001 for a,b in zip(entries,entries[1:])),key
    print(len(built),'unique names',len(positions),'ordered ramps',len(inputs),'direct inputs')


if __name__=='__main__':
    names()
