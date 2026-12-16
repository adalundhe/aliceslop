"""Issue the revised dry cohesive fraction by itself over the immutable base graph."""
from pathlib import Path
import argparse,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import Source as base
def patch(s,x,y):
    base.require(s.count(x)==1,'Changed street source '+x)
    return s.replace(x,y)
def issue():
    blob=base.source()
    rows=base.verifyMaterials(blob)
    base.guard(blob,rows)
    original=json.loads(blob.pop('Sources.json'))
    s=blob['Stone.hpp'].decode()
    s=patch(s,'#include <string>','#include <string>\n#include <optional>')
    s=patch(s,'} // namespace street\n\nclass Stone','#include "Sediment.inl"\n} // namespace street\n\nclass Stone')
    s=patch(s,'    bench::Bed marks;','    bench::Bed marks;\n    std::optional<street::Sediment> sediment;')
    s=patch(s,'        street::dressing(marks,s,r);','''        if(r.fabric==street::Fabric::Clay) sediment.emplace(s,r);
        else street::dressing(marks,s,r);''')
    s=patch(s,'        const float slab=rock(x,y);','''        if(sediment) return sediment->sample(x,y);
        const float slab=rock(x,y);''')
    s=patch(s,'        case Fabric::Dust:\n        case Fabric::Clay: {',
            '        case Fabric::Clay: throw std::logic_error("Missing dry sediment");\n        case Fabric::Dust: {')
    s=patch(s,'            const bool clayey=r.fabric==Fabric::Clay;\n','')
    s=patch(s,'            const float drifted=.063f*score+.097f*scales+.17f*stratum;\n','')
    s=patch(s,'            const float body=clayey? .76f*drifted+.39f*heap : heap;',
            '            const float body=heap;')
    blob['Stone.hpp']=s.encode()
    blob['Sediment.inl']=(HERE/'Sediment.inl').read_bytes()
    hashes={k:base.sha(v) for k,v in blob.items()}
    base.require({n for n in hashes if hashes[n]!=original.get(n)}=={'Sediment.inl','Stone.hpp'},'Unexpected scope')
    base.require({k:v['stockId'] for k,v in rows.items() if v['construction']=='Clay'}==
                 {'WheelClay':14,'DockSilt':19},'Wrong registration')
    blob['Sources.json']=json.dumps(hashes,indent=2,sort_keys=True).encode()
    print('Sediment',len(hashes),base.sha(blob['Sources.json']))
    return blob
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--stage',type=Path);p.add_argument('--expect')
    args=p.parse_args()
    data=issue()
    if args.expect:base.require(base.sha(data['Sources.json'])==args.expect,'Changed edition')
    if args.stage:
        args.stage.mkdir()
        for key,body in data.items():
            with (args.stage/key).open('xb') as f:f.write(body)
