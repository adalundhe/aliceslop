"""Issue revised natural clefts from the checked parent. The original stage is read-only."""
from pathlib import Path
import argparse,hashlib,json,sys
HERE=Path(__file__).resolve().parent
RELEASE=HERE.parent
sys.path.insert(0,str(RELEASE))
import Source as base

def patch(old,token,value):
    base.require(old.count(token)==1,'Changed source seam '+token)
    return old.replace(token,value)

def issue():
    blob=base.source()
    rows=base.verifyMaterials(blob)
    base.guard(blob,rows)
    original=json.loads(blob.pop('Sources.json'))
    source=blob['Stone.hpp'].decode()
    left=source.index('        case Fabric::Bedding:')
    right=source.index('        case Fabric::Ragstone:',left)
    source=source[:left]+'''        case Fabric::Bedding:
        case Fabric::Shale: throw std::logic_error("Missing riven face");
'''+source[right:]
    source=patch(source,'#include <string>','#include <string>\n#include <optional>')
    source=patch(source,'} // namespace street\n\nclass Stone',
                '#include "Cleft.inl"\n} // namespace street\n\nclass Stone')
    source=patch(source,'    bench::Bed marks;', '    bench::Bed marks;\n    std::optional<street::Cleft> cleft;')
    source=patch(source,'        street::dressing(marks,s,r);','''        street::dressing(marks,s,r);
        if (r.fabric==street::Fabric::Bedding || r.fabric==street::Fabric::Shale)
            cleft.emplace(s,r);''')
    source=patch(source,'        const float slab=rock(x,y);','''        if (cleft) return cleft->sample(x,y,r,cover,grains,marks);
        const float slab=rock(x,y);''')
    blob['Stone.hpp']=source.encode()
    blob['Cleft.inl']=(HERE/'Cleft.inl').read_bytes()
    hashes={k:base.sha(v) for k,v in blob.items()}
    base.require({n for n in hashes if hashes[n]!=original.get(n)}=={'Cleft.inl','Stone.hpp'},
                 'Nonlocal change')
    assert all(rows[k]['stockId']==s for k,s in [('Pennant',3),('YorkFlag',4),('SplitFlag',5)])
    blob['Sources.json']=json.dumps(hashes,indent=2,sort_keys=True).encode()
    print('Cleft sources',len(hashes),base.sha(blob['Sources.json']))
    return blob

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--stage',type=Path)
    p.add_argument('--expect')
    opt=p.parse_args()
    blob=issue()
    if opt.expect:base.require(base.sha(blob['Sources.json'])==opt.expect,'Wrong Cleft edition')
    if opt.stage:
        opt.stage.mkdir()
        for name,body in blob.items():
            with (opt.stage/name).open('xb') as f:f.write(body)
