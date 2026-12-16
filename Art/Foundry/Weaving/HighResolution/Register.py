"""Reconstruct the stock and panel register. Never starts Maya or writes plates."""
from pathlib import Path
import argparse
import csv
import hashlib
import io
import math
import struct
import sys

import articles
import drawing
import wire
from controls import geometry, require
from Witness import stock_recipes, expected_guides, functions

def fresh_rows(root):
    source=root/'Art/Foundry/Weaving'
    recipes=stock_recipes(source)
    rules=functions(source)
    tables={}
    for uid,(book,row) in recipes.items():
        draw,lines=expected_guides(row,rules)
        body=wire.packet(row,draw,lines,[.3]*6,[.7,.45,.3])
        fact=geometry(body,uid)
        w,h,z=row['cm']
        counts=(sum(g['period']==(0,h,0) for g in lines),
                sum(g['period']==(w,0,0) for g in lines))
        require(fact['curves']==fact['distinctShapes'],'Repeated guide '+row['key'])
        classes=(drawing.GROUP[row['warp']],drawing.GROUP[row['weft']])
        fields=[uid,book,row['key'],row['warp'],row['weft'],*classes,row['draft'],row['finish'],
                row['mark'],row['ends'],row['picks'],row['warpTex'],row['weftTex'],row['napMm'],
                fact['curves'],fact['knots'],fact['geometryDigest'],*fact['filamentUm']]
        tables[uid]=fields,counts,row
        yield [book,row['key'],'stock',uid,w,h,z,*fields,'',0,0,0,0,'']
    for state in articles.EXPOSURE:
        for key,item in articles.catalogue(source,state).items():
            fields,counts,row=tables[item['stockID']]
            # The native command verifies these counts against the counts it
            # actually recovers from full-period guide translations.
            for count,span,sett in zip(counts,row['cm'],(row['ends'],row['picks'])):
                f=struct.unpack('<f',struct.pack('<f',span))[0]
                require(count and abs(count-f*sett)<1.e-4,'Wrong panel sett '+key)
            active=[p for p in item['paths'] if p['month']<=item['months']]
            chord=sum(math.dist(a,b) for p in active for a,b in zip(p['points'],p['points'][1:]))
            yield ['Outdoor',item['key'],state,item['uuid'],item['widthCm'],item['heightCm'],
                   item['spanCm'],*fields,item['months'],item['cycles'],len(item['paths']),
                   len(active),chord,hashlib.sha256(articles.wire(item)).hexdigest()]

def register(root):
    out=io.StringIO(newline='')
    writer=csv.writer(out,lineterminator='\n')
    header=('book key condition uuid widthCm heightCm reliefCm stockUuid stockBook stockKey warp weft '
            'warpClass weftClass draft finish mark endsPerCm picksPerCm warpTex weftTex napMm curves '
            'knots authoredShapeDigest minFilamentUm maxFilamentUm ageMonths cycles paths activePaths '
            'activePathCm conditionDigest step2048UmX step2048UmY step4096UmX step4096UmY').split()
    writer.writerow(header)
    seen=set()
    for row in fresh_rows(root):
        require(row[3] not in seen,'Duplicate print identity')
        seen.add(row[3])
        row.extend([a*1.e4/side for side in (2048,4096) for a in row[4:6]])
        require(len(header)==len(row),'Incomplete fields')
        writer.writerow([format(a,'.12g') if type(a)==float else a for a in row])
    return out.getvalue()

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--check',type=Path)
    args=p.parse_args()
    data=register(args.root)
    if args.check:
        require(data==args.check.read_text(),'Stale textile register')
        print('Verified',len(data.splitlines())-1,'registered print sources')
    else:
        sys.stdout.write(data)
