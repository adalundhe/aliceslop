"""Read-only lineage of unedited Maya 2027 textile pilots. No Maya or renderer imports."""
from pathlib import Path
import argparse
import collections
import json
import math
import struct
import uuid
import zlib
import articles
import drawing
import wire
from probe import functions, BOOKS, FAMILY
from controls import geometry, require, specification, stamp, verify
from check import same_geometry

def stock_recipes(source):
    recipes={}
    for book in BOOKS:
        rows=json.loads((source/(book+'.json')).read_text())
        scene=(source/(book+'.ma')).read_text()
        lines=[text.split('|') for text in (source/(book+'.loom')).read_text().splitlines()
               if text and not text.startswith('#')]
        require(scene.startswith('//Maya ASCII 2027') and len(rows)==len(lines),'Book mismatch '+book)
        for row,line in zip(rows,lines):
            key=row['key']
            require(row['uuid']==str(uuid.uuid5(FAMILY,book+'/'+key)) and row['uuid'] not in recipes,
                    'Duplicate or misplaced UUID '+key)
            require('createNode aiStandardSurface -n "Yarn'+key+'";' in scene,'Missing stock material '+key)
            values=[row[k] for k in ('name','warp','weft','draft')]
            fields=[row[k] for k in ('ends','picks','warpTex','weftTex','napMm')]
            finish=[row[k] for k in ('warpDye','weftDye','finish','mark')]
            require(values==line[:4] and fields==list(map(float,' '.join(line[4:7]).split()))
                    and finish==line[7:],'Recipe drift '+key)
            recipes[row['uuid']]=book,row
    return recipes

def expected_guides(recipe,rules):
    pick,repeat=rules
    d=repeat(recipe['draft'])
    draw=[[int(pick(recipe['draft'],i,j)) for i in range(d)] for j in range(d)]
    lines=[drawing.measure(g) for g in drawing.guides(recipe,draw)]
    return draw,lines

def verify_reopen(recipe,rules,receipt,payload):
    draw,guides=expected_guides(recipe,rules)
    require(receipt['drawdown']==draw,'Registered lift order changed')
    oracle=wire.packet(recipe,draw,guides,receipt['dyed'],receipt['scatter'])
    size=wire.HEADER.size
    require(payload[:size]==oracle[:size] and len(payload)==len(oracle),'Reopened header or extent')
    residual=0.
    at=size
    for guide in guides:
        require(payload[at:at+20]==oracle[at:at+20],'Transplanted or missing lay '+guide['key'])
        at+=20
        for fmt in [struct.Struct('<5f')]+[wire.STATION]*len(guide['knots']):
            got=fmt.unpack_from(payload,at)
            want=fmt.unpack_from(oracle,at)
            require(all(map(math.isfinite,got)),'Nonfinite sample')
            residual=max(residual,max(abs(x-y) for x,y in zip(got,want)))
            at+=fmt.size
    require(at==len(payload)-4 and residual<1.e-5,'Unexpected digitized shape or lay change')
    return residual

def verify_item(path,source,recipes,rules):
    rec=json.loads(path.read_text())
    article=rec['key']
    book=rec['book']
    stamp_uid=rec.get('stockID',rec['uuid'])
    stock,row=recipes[stamp_uid]
    work=path.parents[1]/'.weaver'/book/article
    journal=json.loads((work/'Drawing.json').read_text())
    expected=json.loads((work/'Source.json').read_text())
    require(path.stem==article and path.parent.name==book and not rec['externalDrawing'],'Unexpected path or external drawing')
    require(rec['maya']=='2027' and rec['rejections'] is True,'Missing Maya or negative controls')
    require(all(journal.get(k)==v for k,v in expected.items()),'Registration changed')
    require(rec['registration']==row['digest'] and rec['construction']==specification(row),'Unbound construction')
    require(rec['sampler']==stamp(path.parents[2]/'bin'/'orraWeave.bundle'),'Mismatched build')
    for key,suffix in (('sourceScene','.ma'),('recipe','.loom'),('stock','.json')):
        require(rec[key]==stamp(source/(stock+suffix)),'Changed source '+key)
    for script,digest in rec['driver'].items():
        require(script==Path(script).name and stamp(Path(__file__).with_name(script))==digest,'Driver drift '+script)
    require(rec['loom']==stamp(source/'loom.py') and rec['courses']==stamp(source.parent/'Courses/courses.py'),'Loom drift')
    require(rec['scene']==stamp(work/'Drawing.ma') and not (work/'Rows.wsp').exists(),'Unfinished scene')
    payload=(work/'Drawing.yrn').read_bytes()
    require(wire.inspect(payload,stamp_uid)==rec['drawing'],'Untracked yarn change')
    require(same_geometry(geometry(payload,stamp_uid),rec['geometry']),'Changed guide registration')
    residual=verify_reopen(row,rules,rec,payload)
    if book=='Outdoor':
        actual=rec['panel']
        expected=next(a for a in articles.catalogue(source,rec['condition']).values() if a['key']==article)
        require(rec['tilePolicy']=='singlePanelClamp' and actual['uuid']==rec['uuid']==expected['uuid']
                and rec['stockID']==expected['stockID']==actual['stockID'],'Wrong service chart')
        require(articles.wire(actual)==(work/'Service.txt').read_bytes()
                and rec['service']==stamp(work/'Service.txt'),'Changed service path')
        require(same_paths(actual,expected),'Changed service timing, stick count or points')
    else:
        require((stock,row['key'],row['cm'])==(book,article,rec['cm']),'Wrong book')
    verify(path.with_suffix('.pnt'),rec,journal)
    print(article,'guides',rec['strands'],'largest packed control discrepancy',format(residual,'.6g'),
          'coverage',format(rec['coverage'],'.6f'),'relief SD mm',format(rec['heightSDmm'],'.6g'),
          'roughness SD',format(rec['roughnessSD'],'.6g'),'edge / internal U,V mm',
          rec['borderStepMm'],rec['interiorStepMm'])
    return stamp_uid,rec

def same_paths(a,b):
    if type(a) is dict:
        return type(b) is dict and a.keys()==b.keys() and all(same_paths(a[k],b[k]) for k in a)
    if type(a) is list:
        return type(b) is list and len(a)==len(b) and all(same_paths(i,j) for i,j in zip(a,b))
    if isinstance(a,(float,int)):
        return math.isclose(a,b,rel_tol=1.e-7,abs_tol=1.e-7)
    return a==b

def negative_controls(rows,rules):
    tested=collections.Counter()
    for name in ('BroderieAnglaise','Tweed','MourningCrape','PlainFlaxLinen','WoolFelt','BobbinLace','AwningDuck'):
        row=next(r for _,r in rows.values() if r['key']==name)
        draw,guides=expected_guides(row,rules)
        # Test-only wire values. Neither images nor scene substitutes.
        receipt=dict(drawdown=draw,dyed=[.35]*6,scatter=[.6,.5,.4])
        packet=wire.packet(row,draw,guides,receipt['dyed'],receipt['scatter'])
        require(verify_reopen(row,rules,receipt,packet)==0.,'Changed clean oracle')
        for key,pos,fmt,change in [('registered finish',24,'I',lambda x:x^16),
                                    ('print mark',28,'I',lambda x:(x+1)%16),
                                    ('yarn identity',wire.HEADER.size+16,'I',lambda x:x^32),
                                    ('filament diameter',wire.HEADER.size+32,'f',lambda x:x*1.22),
                                    ('centre',wire.HEADER.size+wire.STRAND.size+32,'f',lambda x:x+.002),
                                    ('section width',wire.HEADER.size+wire.STRAND.size+24,'f',lambda x:x*1.31)]:
            wrong=bytearray(packet)
            code='<'+fmt
            struct.pack_into(code,wrong,pos,change(struct.unpack_from(code,wrong,pos)[0]))
            struct.pack_into('<I',wrong,len(wrong)-4,zlib.crc32(wrong[:-4]))
            wire.inspect(wrong,row['uuid'])
            try:verify_reopen(row,rules,receipt,wrong)
            except ValueError:tested[key]+=1
            else:raise AssertionError('Accepted '+key+' substitution on '+name)
    print('CRC-valid registration changes rejected',sum(tested.values()),dict(tested))

def witnesses(output,source,rows,rules):
    proofs=sorted(output.glob('*/*/*.receipt'))
    require(proofs,'No completed plates')
    by_stock={}
    by_article={}
    for path in proofs:
        uid,rec=verify_item(path,source,rows,rules)
        require(by_stock.setdefault(uid,rec['drawing'])==rec['drawing'],'Untracked substrate edit')
        key=(rec['side'],uid)
        require(rec['checksum'] not in by_article.setdefault(key,set()),'Duplicate condition')
        by_article[key].add(rec['checksum'])
    print('Completed plates',len(proofs),'distinct stock drawings',len(by_stock))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('proof',type=Path,nargs='?')
    args=p.parse_args()
    src=args.root/'Art/Foundry/Weaving'
    recipes=stock_recipes(src)
    rules=functions(src)
    print(len(recipes),'registered recipes',len({r['finish'] for b,r in recipes.values()}),'finishes')
    negative_controls(recipes,rules)
    if args.proof:witnesses(args.proof,src,recipes,rules)
