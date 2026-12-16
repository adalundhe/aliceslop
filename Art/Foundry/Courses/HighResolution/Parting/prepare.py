"""Press the registered GreySett from its original granite parent."""
from pathlib import Path
import argparse, json, sys
HOME = Path(__file__).resolve().parent
BASE = Path.cwd()/'Art/Foundry/Courses/HighResolution'
sys.path.insert(0,str(BASE))
import Source as master

need, digest = master.require, master.sha
MASTER='9bec3e0ed055c2d8b1aa55237dd93b45b4cf949f3efb22f5a85a8b02a430d351'
ISSUE='99f5b65ccaf33a9066b61ab36a9acd72975c46e623a80be57938fd352c94f9bd'
EDITION='7afe4ee1507e26876fbcec72d2e4b0ea9b9d14a76785547cc8c661745454307f'
STOCK='a8469929-a4fd-5c0e-9001-2a5f164a3a16'
PRINT='817a8f34c469b12c8d2f7230db8f9a834935cd216f049318170e11b6be7ae07c'
CHANGED={'Dispatch.hpp','Scarp.hpp','Mill.cpp'}


def identical(root,blob):
    for n,b in blob.items():
        p=root/n
        need(p.is_file() and not p.is_symlink() and p.read_bytes()==b,'Wrong source '+n)
    need(('Scarp.hpp' in blob)==(root/'Scarp.hpp').exists(),'Mixed amendment')


def audit(source,rows):
    master.guard(source,rows)
    row=rows['GreySett']
    need((row['stockId'],row['uuid'],row['construction'],row['process'],row['kind'])==
         (2,STOCK,'Granite','street-2','face') and
         row['physicalMm']==[320.,320.,1.2800000607967377,36,3.17,1.2],'Wrong GreySett registration')


def baseline(root,native):
    raw=(root/'Proof.json').read_bytes()
    need(digest(raw)==ISSUE,'Other installed comparison')
    proof=json.loads(raw)['proof']
    need(len(proof)==23,'Wrong issue length')
    for slot,key in enumerate(('BlueWhin','Cornish','GreySett')):
        [row]=[q for q in proof if q['receipt']['key']==key]
        r=row['receipt']
        need(row['owner']=='original' and r['source']==MASTER and
             r['side']==2048 and r['variant']==1 and r['coverage']==255 and
             r['cm'][:2]==[32.,32.],'Unissued comparison')
        if slot==2:
            need(r['original']==PRINT and r['uuid']==STOCK,'Wrong installed face')
        if native:
            receipt=native/'Output'/(key+'-1')/(key+'.receipt')
            record=json.loads(receipt.read_text())
            sample=json.loads((native/'NativeRead'/(key+'.json')).read_text())
            need(digest(receipt.read_bytes())==r['receipt'] and
                 record['digest']==sample['digest']==r['original'] and
                 sample['source']==MASTER and sample['slot']==slot and
                 sample['stock']==record['uuid']==r['uuid'],'Mismatched NativeC '+key)
    print('Three original comparisons match Range138C registration and receipts')


def change(raw,a,b):
    need(raw.count(a)==1,'Missing or duplicate insertion '+a)
    return raw.replace(a,b)


def amend(original):
    before=original.copy()
    ledger=before.pop('Sources.json')
    need(digest(ledger)==MASTER,'Unexpected source or duplicate installation')
    known=json.loads(ledger)
    need({k:digest(v) for k,v in before.items()}==known,'Changed parent body')
    # Keep the other 22 selections and the original stone for a removable control.
    # The Maya command and the independent reader choose the same descriptor.
    d=change(before['Dispatch.hpp'].decode(),'#include "Organic.hpp"',
             '#include "Organic.hpp"\n#include "Scarp.hpp"')
    d=change(d,'std::variant<Stone,Organic>', 'std::variant<Stone,Organic,Scarp>')
    d=change(d,': plate( street::organic(slot) ?', ''': plate( Scarp::owns(slot) ? Source(std::in_place_type<Scarp>,spec,slot)
                  : street::organic(slot) ?''')
    m=change(before['Mill.cpp'].decode(),'                if (street::organic(slot)) plate.fill<Organic>(slot);',
             '''                if (Scarp::owns(slot)) plate.fill<Scarp>(slot);
                else if (street::organic(slot)) plate.fill<Organic>(slot);''')
    before.update({'Scarp.hpp':(HOME/'Scarp.hpp').read_bytes(),'Dispatch.hpp':d.encode(),'Mill.cpp':m.encode()})
    after={k:digest(v) for k,v in before.items()}
    need({n for n,h in after.items() if known.get(n)!=h}==CHANGED,'Wrong scope')
    before['Sources.json']=json.dumps(after,sort_keys=True,indent=2).encode()
    return before


def reject(fn):
    try:fn()
    except ValueError:return
    raise ValueError('Accepted altered source')


def main(a):
    original=master.source()
    rows=master.verifyMaterials(original)
    audit(original,rows)
    if a.native:identical(a.native,original)
    if a.stock:baseline(a.stock,a.native)
    proposed=amend(original)
    print('Scarp143 Parting',digest(proposed['Sources.json']))
    need(digest(proposed['Sources.json'])==EDITION,'Recipe or stage changed')
    reject(lambda:amend(proposed))
    for n,b in original.items():
        reject(lambda:amend({**original,n:b+b'!'}))
    print('Refused 21 mutations and an overlay on an overlay')
    out=original if a.restore else proposed
    if a.verify:identical(a.verify,out)
    if a.stage:
        a.stage.mkdir()
        for n,b in out.items():
            with (a.stage/n).open('xb') as f:f.write(b)
        identical(a.stage,out)
        print('New stage',a.stage,digest(out['Sources.json']))


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--native',type=Path)
    p.add_argument('--stock',type=Path)
    p.add_argument('--restore',action='store_true')
    dst=p.add_mutually_exclusive_group()
    dst.add_argument('--stage',type=Path)
    dst.add_argument('--verify',type=Path)
    main(p.parse_args())
