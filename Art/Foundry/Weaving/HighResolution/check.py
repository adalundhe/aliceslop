"""Plain Python controls and optional read-only review of finished receipts."""
from pathlib import Path
import argparse, json, math, struct, zlib
from controls import geometry, require, stamp, verify
import wire

def suite(folder):
    """Exercise geometry only. Never export an unbound recipe as a plate."""
    import drawing
    from probe import BOOKS,functions
    pick,repeat=functions(folder)
    seen=set()
    total=distinct=0
    for name in BOOKS:
        for row in json.loads((folder/(name+'.json')).read_text()):
            d=repeat(row['draft'])
            draw=[[int(pick(row['draft'],i,j)) for i in range(d)] for j in range(d)]
            guides=[drawing.measure(g) for g in drawing.guides(row,draw)]
            packet=wire.packet(row,draw,guides,[.2]*6,[.7,.5,.3])
            result=probe(packet,row['uuid'])
            require(result['geometryDigest'] not in seen,'Duplicate recipe geometry')
            seen.add(result['geometryDigest'])
            total+=result['curves']
            distinct+=result['distinctShapes']
            if result['curves']!=result['distinctShapes']:
                print(row['key'],'within-bolt distinct shapes',result['distinctShapes'],'of',result['curves'])
    print(len(seen),'recipes',distinct,'distinct within-bolt shapes of',total)

def duplicate(data):
    # Two coincident geometries. Dye, lay phase and strand salts disagree.
    # Recompute envelope CRC so only the shape check can reject this input.
    head=bytearray(data[:wire.HEADER.size])
    struct.pack_into('<I',head,20,2)
    n=wire.STRAND.unpack_from(data,len(head))[0]
    size=wire.STRAND.size+n*wire.STATION.size
    first=data[len(head):len(head)+size]
    second=bytearray(first)
    struct.pack_into('<I',second,4,1-struct.unpack_from('<I',first,4)[0])
    second[16]^=43
    struct.pack_into('<f',second,28,.2718)
    damaged=bytes(head+first+second)
    return damaged+struct.pack('<I',zlib.crc32(damaged))

def probe(data,uid):
    base=geometry(data,uid)
    bad=duplicate(data)
    wire.inspect(bad,uid)
    try:geometry(bad,uid)
    except ValueError as e:require('One shape repeated' in str(e),'Unexpected duplicate failure')
    else:raise AssertionError('Accepted duplicate strands')
    return base

def drawings(folder):
    seen=set()
    for manifest in sorted(folder.glob('*.spindle.json')):
        name=manifest.name.split('.')[0]
        for r in json.loads(manifest.read_text())['rows']:
            data=(folder/name/(r['key']+'.yrn')).read_bytes()
            require(wire.inspect(data,r['uuid'])==r['sha256'],'Changed YRN1')
            result=probe(data,r['uuid'])
            require(result['geometryDigest'] not in seen,'Repeated geometry in another stock')
            seen.add(result['geometryDigest'])
            print('Guides',r['key'],result['distinctShapes'],'of',result['curves'])
    require(seen,'No drawing receipts')

def same_geometry(sample,expected):
    # Python versions on the Maya host and the standalone reviewer may
    # accumulate the same hundreds of chord lengths a few ulps apart.
    # Keep all identifiers, per-curve geometry hashes, counts, extrema,
    # the YRN1 SHA and PNT2 checks strict. Only this derived sum can drift.
    chord='guideChordLengthCm'
    return (sample.keys()==expected.keys() and
            all(v==expected[k] for k,v in sample.items() if k!=chord) and
            math.isclose(sample[chord],expected[chord],rel_tol=2.e-14,abs_tol=1.e-13))

def plates(folder,compare=None):
    shapes=set();textures=set()
    for receipt in sorted(folder.glob('*/*.receipt')):
        row=json.loads(receipt.read_text())
        book,key=row['book'],row['key']
        require((book,key)==(receipt.parent.name,receipt.stem),'Receipt has wrong path')
        workspace=folder/'.weaver'/book/key
        expected=json.loads((workspace/'Drawing.json').read_text())
        yarn=workspace/'Drawing.yrn'
        if not row['externalDrawing']:require(stamp(workspace/'Drawing.ma')==row['scene'],'Changed Maya drawing')
        require(stamp(yarn)==row['drawing'],'Changed geometry packet')
        sample=probe(yarn.read_bytes(),row['uuid'])
        require(same_geometry(sample,expected['geometry']),'Shape data differ')
        path=receipt.with_suffix('.pnt')
        verify(path,row,expected)
        require(sample['geometryDigest'] not in shapes,'Repeated geometry')
        require(row['checksum'] not in textures,'Repeated texture')
        shapes.add(sample['geometryDigest']);textures.add(row['checksum'])
        if compare:
            other=compare/book/receipt.name
            twin=json.loads(other.read_text())
            verify(other.with_suffix('.pnt'),twin,{k:row[k] for k in ('side','cm','uuid','checksum','drawing','geometry')})
            require(row['digest']==twin['digest'],'Resumption or worker count changed encoded bytes')
        print(key,'coverage',row['coverage'],'height SD mm',row['heightSDmm'],
              'sectors',row['distinctSectors'],'border',row['borderStepMm'],'interior',row['interiorStepMm'])
    require(textures,'No print receipts')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--draw',action='store_true')
    parser.add_argument('--suite',action='store_true')
    parser.add_argument('--compare',type=Path)
    args=parser.parse_args()
    if args.suite:suite(args.folder)
    elif args.draw:drawings(args.folder)
    else:plates(args.folder,args.compare)
