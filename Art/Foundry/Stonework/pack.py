"""Lay out BLT1 contact prints using only reads from the reopened Maya scene."""
import json
import struct
import sys
import zlib
from hashlib import sha256
from pathlib import Path

import numpy as np
from stocks import BOOKS, cards, identity

N = 128


def rgba(*fields):
    linear = np.dstack(fields)
    return np.floor(np.clip(linear,0.,1.)*255.+.5).astype(np.uint8).tobytes()


def print_card(row, work):
    name = row['key']
    uid = identity(row['family'],name)
    with np.load(work/(name+'.npz'),allow_pickle=False) as data:
        colour, fields = data['colour'], data['parameters']
        w,h = map(float,data['size'])
        d = float(data['depth'])
    if (colour.shape!=(N,N,3) or fields.shape!=colour.shape or not np.isfinite(colour).all()
            or not np.isfinite(fields).all() or not (0.<w<=65536 and 0.<h<=65536 and 0.<d<=max(w,h))):
        raise ValueError('Invalid Maya reading '+name)
    heights, finish, coverage = fields.transpose(2,0,1)
    if min(np.ptp(heights),np.ptp(finish))<.001 or fields.min()<-.001 or fields.max()>1.001 or \
            not np.all(coverage==1.):
        raise ValueError('Invalid tooth, finish or coverage '+name)
    gy,gx = np.gradient(heights*d,h/N,w/N)
    direction = np.dstack((-gx,-gy,np.ones_like(gx)))
    direction /= np.linalg.norm(direction,axis=2)[:,:,None]
    payload = rgba(colour,heights)+rgba(direction[:,:,:2]*.5+.5,fields[:,:,1:])
    rough, opacity = float(finish.mean()),float(coverage.mean())
    header = struct.pack('<16s5fI',uid.bytes,w,h,d,rough,opacity,zlib.crc32(payload))
    card = dict(row,uuid=str(uid),cm=[w,h,d],roughness=rough,opacity=opacity,
                digest=sha256(payload).hexdigest())
    return header+payload, card


def pack(title, work, target):
    rows = json.loads((work/(title+'.json')).read_text())
    if [{k:v for k,v in row.items() if k!='maya'} for row in rows]!=cards(title):
        raise ValueError('Stale read or pilot samples supplied for '+title)
    output = []
    body = bytearray()
    for row in rows:
        record, card = print_card(row,work)
        output.append(card)
        body.extend(record)
    if len({r['digest'] for r in output})!=len(rows):
        raise ValueError('Duplicate payload '+title)
    header = struct.pack('<4s5I',b'BLT1',1,N,len(rows),40+8*N*N,zlib.crc32(body))
    target.mkdir(parents=True,exist_ok=True)
    (target/(title+'.orra')).write_bytes(header+body)
    (target/(title+'.json')).write_text(json.dumps(output,ensure_ascii=False,indent=1)+'\n')
    print(title,len(rows),sha256(header+body).hexdigest(),flush=True)


if __name__=='__main__':
    source,target = map(Path,sys.argv[1:3])
    if source.resolve()==target.resolve():
        raise ValueError('Keep exports separate from the raw Maya readings')
    for title in sys.argv[3:] or BOOKS:
        pack(title,source,target)
