"""Read-only input and production-print checks. Imports neither Maya nor Metal."""
import argparse
import csv
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import platform
import re
import shutil
from uuid import UUID

HERE = Path(__file__).resolve().parent
STOCK = Path('Art/Foundry/Weaving')
SAMPLER = ['Weaver.cpp','Spindle.hpp','Service.hpp','Measure.hpp','Scene.hpp','build.sh']
SYSTEM = ['OrraMetal/Jobs.hpp','OrraMetal/Environment/Print.hpp','Art/Foundry/Press/Encode.hpp']
COMMON = {'controls.py','spindle.py','drawing.py','wire.py'}


def require(ok, why):
    if not ok:
        raise ValueError(why)


def stamp(path):
    with path.open('rb') as stream:
        digest=sha256()
        for block in iter(lambda:stream.read(1<<20), b''):
            digest.update(block)
        return digest.hexdigest()


def manifest(path):
    result={}
    for row in path.read_text().splitlines():
        digest,name=row.split('  ',1)
        p=Path(name)
        require(re.fullmatch('[0-9a-f]{64}',digest) and p.parts and not p.is_absolute()
                and '..' not in p.parts and str(p)==name and name not in result,
                'Unsafe or duplicate member '+name)
        result[name]=digest
    require(result,'Empty manifest '+path.name)
    return result


def checked(base,name,digest):
    path=base/name
    require(path.is_file() and path.resolve()==path and stamp(path)==digest,
            'Missing, redirected or changed input '+name)


def project(root):
    source=manifest(HERE/'Source.sha256')
    for member,digest in source.items():
        checked(HERE,member,digest)
    inputs=manifest(HERE/'Inputs.sha256')
    for member,digest in inputs.items():
        checked(root,member,digest)
    require((root/'Tools/serial-unreal.py').is_file(),'Project launcher missing')
    with (HERE/'Register.csv').open() as stream:
        rows=list(csv.DictReader(stream))
    byid={r['uuid']:r for r in rows}
    require(len(byid)==len(rows) and all(UUID(uid).int for uid in byid),'Duplicate textile registration')
    books={}
    for row in rows:
        uid=row['stockUuid']
        item=byid[uid]
        require(item['condition']=='stock' and (item['book'],item['key'])==(row['stockBook'],row['stockKey']),
                'Detached article '+row['key'])
        if item['book'] not in books:
            books[item['book']]=json.loads((root/STOCK/(item['book']+'.json')).read_text())
    records={r['uuid']:r for book in books.values() for r in book}
    require(set(records)=={k for k,r in byid.items() if r['condition']=='stock'},
            'Unregistered bolt or omitted stock')
    print('Checked',len(source),'sources and',len(inputs),'dependencies,',
          len(records),'bolts and',len(byid)-len(records),'service states')
    return byid,records


def close(a,b):
    return math.isclose(float(a),float(b),rel_tol=1.e-6,abs_tol=1.e-6)


def stockroom(path,rows,records):
    cards=json.loads(path.read_text())['stock']
    lookup={c['uuid']:c for c in cards}
    require(len(lookup)==len(cards),'Duplicate stockroom identity')
    inputs=manifest(HERE/'Inputs.sha256')
    for uid,recipe in records.items():
        item=lookup[uid]
        ref=rows[uid]
        require((item['book'],item['key'])==(ref['book'],ref['key']) and item['domain']=='surfaceHeight'
                and item['register']==recipe['digest'] and item['scene']==inputs[str(STOCK/(ref['book']+'.ma'))]
                and item['material']=='Yarn'+ref['key'] and len(item['cm'])==3
                and all(close(a,b) for a,b in zip(item['cm'],recipe['cm'])), 'Wrong stockroom join '+uid)
        for knob,col in [('endsCm','endsPerCm'),('picksCm','picksPerCm'),('napMm','napMm'),
                         ('warpTex','warpTex'),('weftTex','weftTex')]:
            require(close(item['optics'][knob],ref[col]),'Stockroom changed '+knob+' on '+uid)
    print('Checked',len(records),'weave registrations against',len(cards),'stockroom rows')


def host():
    require(platform.system()=='Darwin' and platform.machine()=='arm64','Apple Silicon macOS required')
    maya=Path(os.getenv('MAYA_LOCATION','/Applications/Autodesk/maya2027')).resolve()
    python=maya/'Maya.app/Contents/bin/mayapy'
    require(shutil.which('xcrun') and shutil.which('shasum') and
            os.access(python,os.X_OK) and Path(os.getenv('MAYAPY',python)).samefile(python),
            'Check Maya SDK, mayapy, xcrun and shasum')
    headers=set()
    for file in SAMPLER:
        headers.update(re.findall(r'^#include <(maya/[^>]+)>',(HERE/file).read_text(),re.M))
    for name in sorted(headers):
        require((maya/'include'/name).is_file(),'Missing SDK header '+name)
    contents=maya/'Maya.app/Contents'
    require((contents/'MacOS/libOpenMaya.dylib').is_file(),'Missing Maya runtime')
    require(any((contents/'Frameworks/Python.framework/Versions').glob(
            '*/lib/python*/site-packages/numpy/__init__.py')),'Missing Maya numpy package')
    arnold=Path(os.getenv('MTOA_ROOT',maya.parent/'Arnold/mtoa/2027'))
    require((arnold/'plug-ins/mtoa.bundle').is_file(),'Missing MtoA plugin')
    require((maya/'plug-ins/xgen/plug-ins/xgenToolkit.bundle').is_file(),'Missing xgenToolkit plugin')
    print('Located Maya SDK,',len(headers),'headers, numpy, XGen and Arnold. No executable launched.')


def locked(root):
    fd=int(os.environ['ORRA_JOB_FD'])
    require(os.path.samestat(os.fstat(fd),(root/'AliceSlop/Saved/UnrealJob.lock').stat()),
            'Unrelated job reservation')


def build_stamp(root,proof):
    plan={name:stamp(HERE/name) for name in SAMPLER}
    plan.update({name:stamp(root/name) for name in SYSTEM})
    folder=proof/'bin'
    require(manifest(folder/'Build.sha256')==plan,'Build inputs differ from linked plug-in')
    binary=manifest(folder/'Binary.sha256')
    require(set(binary)=={'orraWeave.bundle'},'Wrong binary list')
    checked(folder,'orraWeave.bundle',binary['orraWeave.bundle'])
    return binary['orraWeave.bundle']


def receipts(root,proof,rows,expect):
    from Witness import stock_recipes,functions,verify_item
    from articles import EXPOSURE
    linked=build_stamp(root,proof)
    src=root/STOCK
    recipes=stock_recipes(src)
    rules=functions(src)
    entries=sorted(proof.glob('*/*/*.receipt'))
    require(entries,'No completed Maya prints')
    drawings={}
    names=set()
    prints=set()
    for path in entries:
        rel=path.relative_to(proof).with_suffix('').as_posix()
        require(path.resolve()==path,'Redirected receipt '+rel)
        rec=json.loads(path.read_text())
        row=rows[rec['uuid']]
        condition=row['condition']
        side=rec['side']
        expected=COMMON|({'weaver.py'} if condition=='stock' else {'panels.py','articles.py','Panels.goods'})
        require(condition in ('stock',*EXPOSURE) and side in (2048,4096) and
                rel==f"{condition}{side}/{row['book']}/{row['key']}" and
                rec.get('condition','stock')==condition and set(rec['driver'])==expected and
                rec['maya']=='2027' and rec['mtoa'] and rec['sampler']==linked and
                rec['domain']=='surfaceHeight' and rec['strands']==int(row['curves']) and
                rec['geometry']['knots']==int(row['knots']) and
                len(rec['cm'])==3 and all(close(a,row[b]) for a,b in zip(rec['cm'],('widthCm','heightCm','reliefCm'))),
                'Receipt differs from the registered job '+rel)
        require(rec['digest'] not in prints,'Repeated print '+rel)
        prints.add(rec['digest'])
        uid,record=verify_item(path,src,recipes,rules)
        require(uid==row['stockUuid'] and drawings.setdefault(uid,record['drawing'])==record['drawing'],
                'Drawing differs across service histories '+rel)
        names.add(rel)
    missing=set(expect)-names
    require(not missing,'Missing requested Maya receipts '+str(sorted(missing)))
    print('Verified',len(names),'completed receipts,',len(drawings),'actual reopened substrates.')
    return names


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--host',action='store_true')
    parser.add_argument('--locked',action='store_true')
    parser.add_argument('--output',type=Path)
    parser.add_argument('--stockroom',type=Path)
    parser.add_argument('--proof',type=Path)
    parser.add_argument('--expect',action='append',default=[])
    args=parser.parse_args()
    root=args.root.resolve(strict=True)
    if args.locked:
        locked(root)
    if args.output:
        target=args.output.resolve()
        require(target!=root and root/STOCK not in [target,*target.parents] and
                HERE not in [target,*target.parents],'Separate print destination required')
    rows,records=project(root)
    if args.host:
        host()
    if args.stockroom:
        stockroom(args.stockroom,rows,records)
    if args.proof:
        receipts(root,args.proof.resolve(strict=True),rows,args.expect)
    elif args.expect:
        parser.error('--expect requires --proof')
