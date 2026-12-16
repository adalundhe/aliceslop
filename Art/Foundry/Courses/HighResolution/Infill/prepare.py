"""Issue one dry joint plate from the original stock. A scene retains its own layers."""
from pathlib import Path
import argparse,json,sys
HERE=Path(__file__).resolve().parent
PARENT=HERE.parent
sys.path.insert(0,str(PARENT))
import Source as original
def amend(s,x,y):
    original.require(s.count(x)==1,'Changed seam '+x)
    return s.replace(x,y)
def issue():
    blob=original.source()
    profiles=original.verifyMaterials(blob)
    original.guard(blob,profiles)
    prior=json.loads(blob.pop('Sources.json'))
    row=profiles['JointSand']
    original.require(row['stockId']==17 and row['uuid']=='0c90e1b9-7c42-5f1d-a28c-ec2209543f8c' and
        row['kind']=='joint' and row['construction']=='Granular','Joint profile mismatch')
    original.require([(profiles[n]['stockId'], profiles[n]['uuid']) for n in ('WheelClay','DockSilt')]==[
        (14,'968d1a89-ce6c-5971-a89c-77f60e85fe16'),(19,'519317dd-34aa-5d42-8bfe-2ce959ba22ca')],'Changed fines')
    s=blob['Stone.hpp'].decode()
    s=amend(s,'#include <string>','#include <string>\n#include <optional>')
    s=amend(s,'} // namespace street\n\nclass Stone','#include "Infill.inl"\n} // namespace street\n\nclass Stone')
    s=amend(s,'    bench::Bed marks;','    bench::Bed marks;\n    std::optional<street::Infill> packing;')
    s=amend(s,'        street::dressing(marks,s,r);','''        if( r.slot==17u ) packing.emplace(s,r);
        else street::dressing(marks,s,r);''')
    s=amend(s,'        const float slab=rock(x,y);','''        if (packing) return packing->sample(x,y);
        const float slab=rock(x,y);''')
    blob['Stone.hpp']=s.encode()
    blob['Infill.inl']=(HERE/'Infill.inl').read_bytes()
    hashes={k:original.sha(v)for k,v in blob.items()}
    original.require({k for k in hashes if hashes[k]!=prior.get(k)}=={'Infill.inl','Stone.hpp'},'Wrong scope')
    blob['Sources.json']=json.dumps(hashes,indent=2,sort_keys=True).encode()
    print('Infill',len(hashes),original.sha(blob['Sources.json']))
    return blob
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--stage',type=Path);p.add_argument('--expect')
    a=p.parse_args()
    blob=issue()
    if a.expect:original.require(original.sha(blob['Sources.json'])==a.expect,'Changed recipe')
    if a.stage:
        a.stage.mkdir()
        for n,b in blob.items():
            with (a.stage/n).open('xb')as f:f.write(b)
