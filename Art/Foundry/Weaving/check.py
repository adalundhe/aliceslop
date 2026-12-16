"""Check Maya source assignments, registration order, CRCs and map switches."""
from pathlib import Path
from hashlib import sha256
import sys, struct, uuid, json, zlib
shelves=['Wool','Cotton','Silk','Linen','Lace','Furnishing','Cordage']
family=uuid.UUID('1af54d86-7fe2-491b-aeb9-19977e38e592')
def inventory(data,rows,label):
    magic,kind,n,count,stride,crc=struct.unpack_from('<4s5I',data)
    if (magic,kind,n,count,stride)!=(b'BLT1',1,128,len(rows),40+8*128**2) or len(data)!=24+count*stride:
        raise ValueError('Invalid extent or version '+label)
    if zlib.crc32(data[24:])!=crc:raise ValueError('Invalid table '+label)
    out=[]
    for i,r in enumerate(rows):
        start=24+i*stride
        expected=uuid.uuid5(family,label+'/'+r['key'])
        uid,w,h,depth,rough,opacity,check=struct.unpack_from('<16s5fI',data,start)
        if uid!=expected.bytes or uuid.UUID(r['uuid'])!=expected:raise ValueError('Wrong identity '+label)
        v=r['maya']
        if not (w>0 and h>0 and depth>0 and 0<=rough<=1 and 0<=opacity<=1 and
              abs(w-v['widthCm'])+abs(h-v['heightCm'])<.0001 and
              abs(depth-r['cm'][2])+abs(rough-r['roughness'])+abs(opacity-r['opacity'])<.0001):
            raise ValueError('Wrong map '+label)
        p=data[start+40:start+stride]
        if sha256(p).hexdigest()!=r['digest'] or zlib.crc32(p)!=check:raise ValueError('Corrupt tile '+label)
        out.append((r,p))
    return out
def check(at):
    names,keys,fulls,heights,normals=set(),set(),set(),set(),set()
    for sheet in shelves:
        rows=json.loads((at/(sheet+'.json')).read_text())
        drawings=(at/(sheet+'.ma')).read_text()
        entries=[x for x in (at/(sheet+'.loom')).read_text().splitlines() if x and not x.startswith('#')]
        if len(rows)!=len(entries):raise ValueError('Unbound bolts')
        raw=(at/(sheet+'.orra')).read_bytes()
        for j,(r,payload) in enumerate(inventory(raw,rows,sheet)):
            k=r['key']
            if 'createNode aiStandardSurface -n "Yarn'+k+'";'not in drawings:raise ValueError('Missing surface '+k)
            f=entries[j].split('|')
            if [r['name'],r['warp'],r['weft'],r['draft']]!=f[:4] or \
                [r['ends'],r['picks'],r['warpTex'],r['weftTex'],r['napMm']]!=[float(z)for z in ' '.join(f[4:7]).split()] or \
                [r['warpDye'],r['weftDye'],r['finish'],r['mark']]!=f[7:]:raise ValueError('Wrong construction '+k)
            if k in names or r['uuid'] in keys or r['digest'] in fulls:raise ValueError('Duplicate '+k)
            names.add(k);keys.add(r['uuid']);fulls.add(r['digest'])
            heights.add(sha256(payload[3:65536:4]).digest())
            normals.add(sha256(payload[65536:]).digest())
        for example in (raw[:-1],raw[:48]+bytes([raw[48]^1])+raw[49:],raw[:-1]+bytes([raw[-1]^1])):
            try:inventory(example,rows,sheet)
            except ValueError:continue
            raise AssertionError('damage missed')
        try:inventory(raw,rows[::-1],sheet)
        except ValueError:pass
        else:raise AssertionError('swapped records accepted')
    print(len(names),'finished surfaces',len(fulls),'complete maps',len(heights),'height records',len(normals),'relief records. Rejected',len(shelves)*4,'malformed cases')
    return len(names)
if __name__=='__main__':
    if not check(Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent):raise ValueError('empty')
