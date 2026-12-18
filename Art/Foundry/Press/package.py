"""Compile only values recovered from the chart, not the changing surface state."""
from pathlib import Path
from struct import Struct
from uuid import UUID
from zlib import crc32
import argparse
from index import read, require, area_record

LANES = (
    'specularIOR', 'specularAnisotropy', 'metalness', 'coat',
    'coatIOR', 'coatRoughness', 'sheen', 'sheenRoughness',
    'thinWalled', 'transmission', 'transmissionDepth', 'thicknessCm',
    'thinFilmIOR', 'thinFilmThickness', 'subsurface', 'subsurfaceScale',
    'endsCm', 'picksCm', 'warpTex', 'weftTex', 'napMm',
)
# Byte-for-byte layout in StockBook.hpp. Sorted ID is independent of
# folder or slot. SHA-256 pairs refer to the original scene and swatch.
RECORD=Struct('<16s32s32s4I4f'+str(len(LANES))+'f3I')
HEADER=Struct('<4s7I')


def bind(stock):
    ids=set()
    buf=bytearray()
    for item in sorted(stock, key=lambda x:x['uuid']):
        u=UUID(item['uuid'])
        require(u.int and u not in ids,'duplicate identity '+str(u))
        ids.add(u)
        require(item['domain'] in ('surfaceHeight','opticalThickness'),'invalid domain')
        area_record(item)
        knobs=item['optics']
        require(not set(knobs).difference(LANES),'unread Maya input')
        mask=sum(1<<i for i,k in enumerate(LANES) if k in knobs)
        optical=int(item['domain']=='opticalThickness')
        linked=int(item['coatLink'] is not None)
        require(not linked or item['coatLink']==item['roughnessLink'],'separate coat chart required')
        require(not optical or knobs.get('transmission',0.)>0.,'transmission absent')
        require(len(item['scene'])==len(item['register'])==64,'invalid seal')
        buf.extend(RECORD.pack(u.bytes,bytes.fromhex(item['scene']),bytes.fromhex(item['register']),
                               mask,optical,linked,0,*item['cm'],item['opacity'],
                               *(float(knobs[k]) if k in knobs else 0. for k in LANES),0,0,0))
    require(ids and len(ids)<1<<20,'invalid stock count')
    header=HEADER.pack(b'STK1',1,len(ids),RECORD.size,len(LANES),len(buf),crc32(buf),0)
    return header[:-4]+crc32(header[:-4]).to_bytes(4,'little')+buf


def main():
    a=argparse.ArgumentParser()
    a.add_argument('--root',type=Path,default=Path.cwd())
    a.add_argument('output',type=Path)
    args=a.parse_args()
    index=read(args.root)
    data=bind(index['stock'])
    require(bind(index['stock'][::-1])==data,'encoding depends on authoring order')
    with args.output.open('xb') as out:
        out.write(data)
    print('Checked',len(index['stock']),'charts,',len(data),'bytes,',RECORD.size,'per record')


if __name__=='__main__':
    main()
