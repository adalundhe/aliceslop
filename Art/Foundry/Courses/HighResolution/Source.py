"""Check the compact source release. No plug-ins or operator privileges needed."""
import argparse, ast, hashlib, json, math, sys
from pathlib import Path

HOME=Path(__file__).resolve().parent
ROOT=Path.cwd()
MASTER='9bec3e0ed055c2d8b1aa55237dd93b45b4cf949f3efb22f5a85a8b02a430d351'
SHARED=('Art/Foundry/Courses/Courses.ma','Art/Foundry/Courses/courses.py',
        'OrraMetal/Resources/Fabric.json','Art/Foundry/Press/sheet.py',
        'Art/Foundry/Press/Press.cpp','Art/Foundry/Press/Encode.hpp',
        'Art/Foundry/Press/build.sh','Art/Foundry/Press/Inspect.cpp',
        'OrraMetal/Environment/Print.hpp')

def require(ok,why):
    if not ok:raise ValueError(why)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def source():
    manifest=(HOME/'source/Sources.json').read_bytes()
    require(sha(manifest)==MASTER,'Stale material pack')
    names=json.loads(manifest)
    require(len(names)==20,'Material file count')
    payload={'Sources.json':manifest}
    for name,expected in names.items():
        p=HOME/'source'/name
        require(Path(name).name==name and not p.is_symlink(),'Nonlocal source')
        body=p.read_bytes()
        require(sha(body)==expected,'Changed source '+name)
        if name.endswith('.py'):ast.parse(body)
        payload[name]=body
    return payload

def verifyMaterials(payload):
    sys.path.insert(0,str(HOME/'source'))
    from Registry import book,input_spec,verify
    verify()
    rows=book()
    require(len(rows)==23,'Missing receipt registration')
    seeds=set()
    for entry in rows.values():
        values=entry['physicalMm']
        require(values[:2]==[320.,320.] and 0<values[5]<values[4]<values[3] and 0<values[2]<=4.,
                'Inconsistent scale')
        for v in (1,2,4657,2**32+1):
            dims,key=input_spec(entry,v)
            require(dims==values and key not in seeds,'Cross-material variation')
            seeds.add(key)
    require(json.loads(payload['Profiles.json'])==json.loads((HOME/'source/Profiles.json').read_text()),
            'Changed course declaration')
    print(len(seeds),'seeds from distinct physical charts and variants')
    return rows

def dependency(name):
    # Keep the source receipt unchanged through the relocation of the engine.
    paths = [ROOT / name]
    if name == 'OrraMetal/Environment/Print.hpp':
        paths.append(ROOT / 'OrraMetal/Game/Environment/Print.hpp')
    require(all(not p.is_symlink() for p in paths),'Linked dependency '+name)
    found = [p for p in paths if p.is_file()]
    require(len(found)==1,'Missing or ambiguous dependency '+name)
    return found[0]


def guard(payload,rows):
    q=json.loads((HOME/'Manifest.json').read_text())
    require(q['release']==MASTER and q['source']==json.loads(payload['Sources.json']),'Incomplete inventory')
    require(q['common']=={n:sha(dependency(n).read_bytes()) for n in SHARED},'Common dependency drift')
    require(q['materials']=={n:x['uuid'] for n,x in rows.items()},'Stock registration changed')
    for name,h in q['checks'].items():
        p=HOME/name
        require(p.resolve().is_relative_to(HOME) and sha(p.read_bytes())==h,'Changed check '+name)
        if name.endswith('.py'):ast.parse(p.read_text())
    print('Maya sources',MASTER,len(q['common']),'existing dependencies',len(q['checks']),'release files')

def stage(payload,dst):
    require(not dst.exists(),'Fresh stage only')
    dst.mkdir()
    for fname,body in payload.items():
        with (dst/fname).open('xb') as f:f.write(body)
    require(sha((dst/'Sources.json').read_bytes())==MASTER,'Corrupt copy')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--stage',type=Path)
    opt=p.parse_args()
    blob=source()
    rows=verifyMaterials(blob)
    guard(blob,rows)
    if opt.stage:stage(blob,opt.stage)
