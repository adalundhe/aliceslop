"""Independent BLT1/scene validator. Uses only the Python standard library."""
from pathlib import Path
from hashlib import sha256
import json
import re
import struct
import sys
import zlib

from stocks import BOOKS, ROOT, cards, identity

PLANE = 128*128*4
STRIDE = 40+2*PLANE
EDGES = [
    ('Pigment.oc','.base_color'), ('Scatter.ocr','.specular_roughness'),
    ('Relief.o1','Strike.bv'), ('Strike.o','.n'), ('.out','SG.ss'),
    ('BenchShape.iog','SG.dsm'), ('Relief.o1','Reading.i1x'),
    ('Scatter.ocr','Reading.i1y'), ('Exposure.opr','Relief1.i1'),
]


def links(text, title):
    edges = set(re.findall(r'connectAttr\s+"([^"]+)"\s+"([^"]+)"',text))
    nodes = set(re.findall(r'createNode aiStandardSurface -n "([^"]+)"',text))
    if re.search(r'^createNode (?:file|aiImage|movie) ',text,flags=re.MULTILINE):
        raise ValueError('Unexpected bitmap input '+title)
    for r in cards(title):
        n = 'Stone'+r['key']
        if n not in nodes:
            raise ValueError('Unassigned chart '+n)
        for a,b in EDGES:
            if (n+a,n+b) not in edges:
                raise ValueError('Missing '+n+a+' -> '+n+b)
        nodes.remove(n)
    if nodes:
        raise ValueError('Unregistered surface '+str(nodes))


def unpack(title,raw,rows):
    expected = cards(title)
    if len(rows)!=len(expected) or len(raw)!=24+STRIDE*len(expected):
        raise ValueError('Extent mismatch '+title)
    magic,kind,n,count,stride,crc = struct.unpack_from('<4s5I',raw)
    if (magic,kind,n,count,stride)!=(b'BLT1',1,128,len(rows),STRIDE) or zlib.crc32(raw[24:])!=crc:
        raise ValueError('Invalid book '+title)
    prints = []
    for i,(row,card) in enumerate(zip(rows,expected)):
        key = card['key']
        u = identity(title,key)
        if {k:row.get(k) for k in card}!=card or row['uuid']!=str(u):
            raise ValueError('Wrong card '+key)
        start = 24+i*STRIDE
        uid,w,h,d,f,a,code = struct.unpack_from('<16s5fI',raw,start)
        md = row['maya']
        pr = card['profile']
        if (uid!=u.bytes or not 0<f<1 or a!=1. or
                not abs(w-pr['widthCm'])+abs(h-pr['heightCm'])+abs(10*d-pr['reliefMm'])<.0001 or
                not abs(row['roughness']-f)+abs(row['opacity']-a)<.0001 or
                len(row['cm'])!=3 or not sum(abs(i-j) for i,j in zip((w,h,d),row['cm']))<.0001 or
                not abs(md['depthCm']-d)<.0001 or any(not abs(md[k]-v)<.0001 for k,v in pr.items())):
            raise ValueError('Profile drift '+key)
        n = 'Stone'+key
        for field,suffix in [('shape','BenchShape'),('sg','SG'),('colourPlug','Pigment.outColor'),
                             ('detailPlug','Reading.output'),('material','')]:
            if md[field]!=n+suffix:
                raise ValueError('Output plug mismatch '+key)
        pixels = raw[start+40:start+STRIDE]
        if zlib.crc32(pixels)!=code or sha256(pixels).hexdigest()!=row['digest']:
            raise ValueError('Content drift '+key)
        colour = pixels[0:PLANE:4]
        relief = pixels[3:PLANE:4]
        rough = pixels[PLANE+2::4]
        if (pixels[PLANE+3::4]!=b'\xff'*(PLANE//4) or
                abs(sum(rough)/len(rough)/255.-f)>.5/255.+1e-6 or
                min(max(c)-min(c) for c in (colour,relief,rough))<2):
            raise ValueError('Lost field '+key)
        prints.append((row['uuid'],row['digest'],sha256(relief).digest(),sha256(pixels[PLANE:]).digest()))
    return prints


def reject(test, *args):
    try:
        test(*args)
    except ValueError:
        return
    raise AssertionError('Broken control accepted '+str(args[0])[:30])


def validate(packs,scenes):
    unique = [set() for _ in range(4)]
    for title in BOOKS:
        rows = json.loads((packs/(title+'.json')).read_text(encoding='utf-8'))
        raw = (packs/(title+'.orra')).read_bytes()
        scene = (scenes/(title+'.ma')).read_text(encoding='utf-8')
        links(scene,title)
        for identities in unpack(title,raw,rows):
            for j,x in enumerate(identities):
                if x in unique[j]:
                    raise ValueError('Duplicate UUID, print, height or detail '+str(identities))
                unique[j].add(x)
        reject(unpack,title,raw[:-1],rows)
        reject(unpack,title,raw,rows[::-1])
        forged = bytearray(raw)
        forged[66] ^= 1
        struct.pack_into('<I',forged,20,zlib.crc32(forged[24:]))
        reject(unpack,title,forged,rows)
        reject(unpack,title,raw,[dict(rows[0],cm=[1.,1.,1.])]+rows[1:])
        reject(links,scene.replace('Stone'+rows[0]['key']+'Strike.bv','ORPHAN.bv',1),title)
        print(title,len(rows),'prints and assignments, rejected five corruptions',flush=True)
    print('Unique identities, payloads, heights, and normal/finish planes',list(map(len,unique)))


if __name__=='__main__':
    target = Path(sys.argv[1]) if len(sys.argv)>1 else ROOT
    validate(target,Path(sys.argv[2]) if len(sys.argv)>2 else target)
