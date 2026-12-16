"""Build the canonical STK1 surface table and validate the separate volume library."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import sys
from uuid import UUID

import index
import package

def registered(root):
    stock=index.read(root)
    ids={UUID(r['uuid']) for r in stock['stock']}
    liquids=index.document(root/'OrraMetal/Resources/LiquidMaterial.json')['resources']
    components={r['uuid'] for r in liquids}
    for row in stock['stock']:
        if row.get('carrierComponentUuids'):
            index.require(set(row['carrierComponentUuids'])<=components and row['domain']=='opticalThickness'
                          and row.get('hydraulics')=='unresolvedMixture','Invalid liquid carrier '+row['key'])
    location=root/'Art/Foundry/Air'
    sys.path.insert(0,str(location))
    import Airborne
    aerosols=[]
    for source in sorted(location.glob('*.plume')):
        recipes=Airborne.read(root,source.stem)
        issue=index.document(source.with_suffix('.json'))
        scene=source.with_suffix('.ma').read_bytes()
        rows=issue['records']
        index.require(len(rows)==len(recipes)>0 and sha256(scene).hexdigest()==issue['scene'],
                      'Mismatched aerosol graph')
        index.require(scene.count(b'createNode aiStandardVolume ')==len(rows),'Detached aerosol volume')
        for row,authored in zip(rows,recipes):
            name='Orra'+row['key']
            index.require(all(row[k]==v for k,v in authored.items()) and
                          row['shader']==name and row['densityPin']==name+'Extinction.output' and
                          row['shape']==name+'EnvelopeShape' and row['domain']=='volumeExtinction' and
                          row['n']>0 and 0<row['depthAxisTransmission']<=1 and 0<=row['minTau']<row['maxTau']
                          and len(bytes.fromhex(row['densityDigest']))==32,
                          'Missing extinction data '+name)
            ident=UUID(row['uuid'])
            index.require(ident not in ids and ident.int>0,'Reused identity '+name)
            ids.add(ident)
            aerosols.append(row)
    index.require(aerosols,'No registered atmospheric volumes')
    index.unique((row['densityDigest'],row) for row in aerosols)
    return stock,aerosols

def main():
    p=ArgumentParser()
    p.add_argument('--root',type=Path,default=Path.cwd())
    p.add_argument('output',type=Path)
    args=p.parse_args()
    out=args.output
    out.mkdir()
    stock,air=registered(args.root.resolve())
    surfaces=stock['stock']
    body=package.bind(surfaces)
    index.require(body==package.bind(surfaces[::-1]),'Order changes stock')
    (out/'Collection.stk').write_bytes(body)
    data=dict(scenes=stock['scenes'],surfaces=surfaces,volumes=air,stockSha256=sha256(body).hexdigest())
    (out/'Collection.json').write_text(json.dumps(data,sort_keys=True,indent=2,allow_nan=False)+'\n')
    print(len(surfaces),'surface charts in',len(stock['scenes']),'books and',len(air),'volumes')

if __name__=='__main__':
    main()
