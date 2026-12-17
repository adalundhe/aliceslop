"""Seal the original reopened Maya graph for botanical and liquid materials.

The scene checksum is independent of the print resolution. A registration describes
a material, while each optional plate describes a particular printing of it.
"""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import sys
from uuid import UUID

HERE=Path(__file__).resolve().parent.parent
ROOT=Path.cwd()
sys.path[:0]=[str(HERE/'Press'),str(ROOT/'Tools'),
              str(HERE/'Provisions'),str(HERE/'Liquids')]
import index
import package
import Stall
import Bottles
from cook_assets import derive_uuid

def checked(condition, why):
    if not condition:
        raise ValueError(why)

def plain(path):
    checked(path.is_file() and not path.is_symlink(), 'Missing sealed file '+str(path))
    return path

def digest(path):
    return sha256(plain(path).read_bytes()).hexdigest()

def recipes(name):
    for folder, suffix, read in [('Provisions','.stock', Stall.stock),('Liquids','.charge',Bottles.book)]:
        path=HERE/folder/(name+suffix)
        if path.exists():
            return read(plain(path))
    raise ValueError(name)

def issued(row, view, receipt, path, side):
    for k,v in [('book',row['book']),('key',row['key']),('uuid',row['uuid']),('side',side),
                ('domain',view['domain']),('scene',view['scene']),('registration',row['digest']),
                ('colour',view['colour']),('detail',view['detail']),('maya','2027')]:
        checked(receipt[k]==v,'Different plate '+k)
    if index.coverage_mode(row)=='cutout':
        checked(receipt.get('coverageMode')=='cutout' and
                receipt.get('coveragePlug')==view['coveragePlug'],'Replaced aperture')
    checked(len(receipt['cm'])==3 and all(abs(a-b)<1.e-4 for a,b in zip(receipt['cm'],view['cm'])),
            'Changed physical extent')
    checked(digest(path)==receipt['digest'] and path.stat().st_size==receipt['size'],'Different body')
    checked(int(receipt['checksum']) in range(2**32),'Checksum')

def fail(fn):
    try:fn()
    except (KeyError,ValueError):return
    raise RuntimeError('Accepted an unbound control')

def collect(root, book, side, keys, pitch):
    folder=root/'Books'
    scene=plain(folder/(book+'.ma'))
    reg=plain(scene.with_suffix('.json'))
    sceneDigest=digest(scene)
    signed=index.document(reg)
    spec=recipes(book)
    checked([{k:v for k,v in r.items() if k!='maya'} for r in signed]==spec,'Replaced source or configuration')
    nodes,plugs=index.graph(scene.read_text())
    def verify(mode):
        seen=index.document(plain(folder/(mode+str(pitch))/'Checked.json'))
        checked(seen['book']==book and seen['scene']==sceneDigest and seen['side']==pitch and
                str(seen['versions']['maya'])=='2027' and seen['negativeChecks']==index.expected_checks(signed),
                'Missing reopen evidence')
        checked([(r['key'],r['uuid']) for r in signed]==[(v['key'],v['uuid']) for v in seen['outputs']],
                'Incomplete graph')
        for row,readback in zip(signed,seen['outputs']):
            index.check_reading(row,readback,pitch)
        return seen
    checked(verify('author')==verify('review'),'Changed reopened graph')
    slots=[]; prints=[]; rejects=0
    for row in signed:
        key=row['key']
        view=index.link(row,nodes,plugs)
        view.update(scene=sceneDigest,register=row['digest'],opacity=row['opacity'],
                    key=key,book=book,uuid=row['uuid'])
        if 'layerUuid' in row or row.get('coverageMode')=='cutout':
            view.update(index.section_identity(row))
            view.update(placementRules=row['placementRules'],orientation=row['orientation'])
        slots.append(view)
        if key not in keys:continue
        source=plain(root/('Print'+str(side))/book/(key+'.pnt'))
        receiptPath=plain(source.with_suffix('.receipt'))
        receipt=index.document(receiptPath)
        issued(row, view, receipt, source, side)
        for kind in ('book','key','uuid','side','domain','registration','scene','colour','detail','digest','cm'):
            broken=dict(receipt)
            broken[kind]=[] if kind=='cm' else None
            fail(lambda:issued(row,view,broken,source,side))
            rejects+=1
        if index.coverage_mode(row)=='cutout':
            for kind in ('coverageMode','coveragePlug'):
                fail(lambda:issued(row,view,dict(receipt,**{kind:None}),source,side))
                rejects+=1
        ident=UUID(row['uuid'])
        lot=1 # initial printing, deliberately independent from the master
        channels=[derive_uuid(f'tex:stock/{ident}/{lot}/{t}').hex() for t in ('colour-coverage','height-roughness')]
        prints.append(dict(view,lot=lot,side=side,channels=channels,scenePath=str(scene),
                          chartPath=str(source),receiptPath=str(receiptPath),registrationPath=str(reg),
                          registration=row['digest'],checksum=receipt['checksum'],digest=receipt['digest'],
                          coverageMode=index.coverage_mode(row)))
    checked(len(prints)==len(keys) and set(r['key'] for r in prints)==set(keys),'Missing selected chart')
    checked(package.bind(slots)==package.bind(slots[::-1]),'Sorted identity')
    fail(lambda:package.bind(slots+[slots[0]]))
    return slots, prints, rejects+1

def publish(output, slots, prints):
    output.mkdir()
    (output/'Book.stk').write_bytes(package.bind(slots))
    lines=[]
    for row in prints:
        path=output/'Masters'/(row['key']+'-'+str(row['side'])+'-'+str(row['lot']))
        path.mkdir(parents=True)
        plate=Path(row['chartPath'])
        (path/plate.name).symlink_to(os.path.relpath(plate,path))
        (path/'Stock.stk').write_bytes(package.bind([row]))
        (path/'Works.stk').symlink_to('Stock.stk')
        row['master']=str(path)
        (path/'Verified.json').write_text(json.dumps(row,indent=2,sort_keys=True)+'\n')
        lines.append(' '.join((row['key'],UUID(row['uuid']).hex,*row['channels'],row['scene'],row['register'],str(path))))
    (output/'Issue.txt').write_text('\n'.join(lines)+'\n')
    (output/'Issue.json').write_text(json.dumps(prints,indent=2,sort_keys=True)+'\n')

def main():
    p=argparse.ArgumentParser()
    p.add_argument('author',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('book')
    p.add_argument('keys',nargs='*')
    p.add_argument('--side',type=int,required=True)
    p.add_argument('--reopened-side',type=int,required=True)
    args=p.parse_args()
    checked(os.environ.get('ORRA_JOB_FD'),'Use project lock')
    checked(args.book.isascii() and args.book.isalnum(),'Unknown book')
    checked(args.side>0 and args.side & (args.side-1)==0,'Invalid side')
    slots,prints,bad=collect(args.author.resolve(),args.book,args.side,args.keys,args.reopened_side)
    publish(args.output.resolve(),slots,prints)
    print(args.book,len(slots),'reopened identities,',len(prints),'native receipts,',bad,'rejected controls',flush=True)

if __name__=='__main__':
    main()
