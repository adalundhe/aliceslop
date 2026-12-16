"""Lightweight plain Python checks. No DCC import, no production export."""
import ast, hashlib, json, struct, sys, uuid
from pathlib import Path
import drawing, wire
from spindle import BOOKS, FAMILY

def functions(at):
    # The production import initializes Maya. These are the pure registration
    # formulae only, extracted from Weaving exactly as shipped.
    path=at/'loom.py'
    tree=ast.parse(path.read_text())
    pure=[node for node in tree.body if isinstance(node,ast.FunctionDef) and node.name in ('pick','repeat')]
    f={}
    exec(compile(ast.Module(body=pure,type_ignores=[]),str(path),'exec'),f)
    return f['pick'],f['repeat']

def rejects(fn,*args):
    try:fn(*args)
    except (ValueError,struct.error):return
    raise AssertionError('Failure control accepted')

def prove(at,folder=None):
    pick,repeat=functions(at)
    total=stations=contacts=curves=0
    seen=set()
    for b in BOOKS:
        rows=json.loads((at/(b+'.json')).read_text())
        for r in rows:
            assert str(uuid.uuid5(FAMILY,b+'/'+r['key']))==r['uuid']
            d=repeat(r['draft'])
            draw=[[int(pick(r['draft'],i,j)) for i in range(d)] for j in range(d)]
            descriptors=list(drawing.guides(r,draw))
            lines=[drawing.measure(g) for g in descriptors]
            knots=sum(len(g['sections'])for g in lines)
            total+=1;curves+=len(lines);stations+=knots
            if r['draft'] not in drawing.WOVEN_EXCEPTIONS:
                n,m=round(r['cm'][0]*r['ends']),round(r['cm'][1]*r['picks'])
                contacts+=n*m
                for i in range(n):
                    for j in range(m):
                        lane=i^1 if r['draft']=='leno' and j%2==0 else i
                        a,c=lines[i],lines[n+j]
                        p,q=a['knots'][2*j],c['knots'][2*lane]
                        assert max(abs(p[l]-q[l]) for l in (0,1))<1.e-9
                        assert abs(abs(p[2]-q[2])-.5*(a['sections'][2*j][1]+c['sections'][2*lane][1]))<1.e-9
            dyes=[x/255 for k in ('warpDye','weftDye')for x in bytes.fromhex(r[k])]
            payload=wire.packet(r,draw,lines,dyes,[.7,.65,.45])
            digest=wire.inspect(payload,r['uuid'])
            assert digest not in seen
            seen.add(digest)
            if r==rows[0]:
                rejects(wire.inspect,payload[:-1],r['uuid'])
                rejects(wire.inspect,payload[:32]+bytes([payload[32]^1])+payload[33:],r['uuid'])
                rejects(wire.inspect,payload,rows[1]['uuid'])
                first=lines[0]
                rejects(drawing.validate,r,draw,[dict(first,sections=first['sections'][:-1])]+lines[1:])
                first['knots'][-1]=(999.,)*6
                rejects(drawing.validate,r,draw,lines)
                if r['draft'] not in drawing.WOVEN_EXCEPTIONS:
                    first['knots']=drawing.stations(descriptors[0]['cv'])
                    draw[0][0]^=1
                    rejects(drawing.validate,r,draw,lines)
                assert descriptors[0]==next(iter(drawing.guides(r,[[int(pick(r['draft'],i,j)) for i in range(d)] for j in range(d)])))
        print(b,len(rows))
    print(total,'recipes',curves,'curves',stations,'stations',contacts,'contacts')
    if folder:
        count=0
        for receipt in sorted(folder.glob('*.spindle.json')):
            data=json.loads(receipt.read_text())
            book=receipt.name.split('.')[0]
            assert hashlib.sha256((folder/(book+'.ma')).read_bytes()).hexdigest()==data['sceneSHA256']
            assert hashlib.sha256((at/(book+'.ma')).read_bytes()).hexdigest()==data['stockSHA256']
            table={x['key']:x for x in json.loads((at/(book+'.json')).read_text())}
            for r in data['rows']:
                row=table[r['key']]
                assert row['uuid']==r['uuid'] and row['cm']==r['cm']
                payload=(folder/book/(r['key']+'.yrn')).read_bytes()
                assert wire.inspect(payload,r['uuid'])==r['sha256']
                # Allow for the precision of the reopened Maya ASCII CVs.
                lines=[drawing.measure(g) for g in drawing.guides(row,r['drawdown'])]
                original=wire.packet(row,r['drawdown'],lines,r['dyed'],r['scatter'])
                assert len(original)==len(payload)
                off=wire.HEADER.size
                assert original[:off]==payload[:off]
                worst=0
                for g in lines:
                    assert original[off:off+20]==payload[off:off+20]
                    off+=20
                    for fmt in [struct.Struct('<5f')]+[wire.STATION]*len(g['knots']):
                        a,c=fmt.unpack_from(original,off),fmt.unpack_from(payload,off)
                        worst=max(worst,max(abs(x-y) for x,y in zip(a,c)))
                        off+=fmt.size
                assert worst<.00001, (r['key'],worst)
                count+=1
                print(r['key'],'maximum original / reopened discrepancy',worst)
        assert count
if __name__=='__main__':
    prove(Path(sys.argv[1]),Path(sys.argv[2]) if len(sys.argv)>2 else None)
