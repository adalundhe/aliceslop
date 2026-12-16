"""Pack linear reads from a reopened Maya workbench. No synthesis here."""
from pathlib import Path
import numpy as np
import json,hashlib,uuid,zlib,struct,sys,math
from hashlib import sha256
family=uuid.UUID('1af54d86-7fe2-491b-aeb9-19977e38e592')
def encode(x):
    return np.floor(np.clip(x,0.,1.)*255.+.5).astype(np.uint8)
def collect(directory,title,target,kind=1):
    rows=json.loads((directory/(title+'.json')).read_text())
    n=128
    ids=set()
    hashes=[set()for _ in range(3)]
    body=bytearray()
    mappings=[]
    for i,row in enumerate(rows):
        key=row['key']
        uid=uuid.uuid5(family,title+'/'+key)
        if uid in ids:raise ValueError('duplicate '+key)
        ids.add(uid)
        q=np.load(directory/(key+'.npz'))
        pigment=q['colour']
        detail=q['parameters']
        if pigment.shape!=(n,n,3) or detail.shape!=pigment.shape or not np.isfinite(pigment+detail).all():
            raise ValueError('bad samples '+key)
        w,h=tuple(float(s)for s in q['size'])
        depth=float(q['depth'])
        if not (0.<w<=65536 and 0.<h<=65536 and 0.<depth<=max(w,h)):raise ValueError('dimensions '+key)
        x,y=detail[:,:,0],detail[:,:,1]
        if np.ptp(x)<.001 or np.min(y)<-.001 or np.max(y)>1.001:raise ValueError('unreadable '+key)
        gy,gx=np.gradient(x*depth,h/n,w/n)
        normal=np.dstack((-gx,-gy,np.ones_like(gy)))
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        col=encode(np.dstack((pigment,x)))
        pat=encode(np.dstack((normal[:,:,:2]*.5+.5,detail[:,:,1:])))
        piece=col.tobytes()+pat.tobytes()
        for j,b in enumerate((piece,encode(x).tobytes(),pat.tobytes())):
            hashes[j].add(sha256(b).hexdigest())
        rough=float(np.mean(y))
        opacity=float(np.mean(detail[:,:,2]))
        head=struct.pack('<16s5fI',uid.bytes,w,h,depth,rough,opacity,zlib.crc32(piece))
        body.extend(head);body.extend(piece)
        mappings.append(dict(row,uuid=str(uid),cm=[w,h,depth],roughness=rough,opacity=opacity,
                            digest=sha256(piece).hexdigest()))
    count=len(rows)
    if len(hashes[0])!=count:raise ValueError('exact duplicate in '+title)
    totals=struct.pack('<4s5I',b'BLT1',kind,n,count,40+8*n*n,zlib.crc32(body))
    target.mkdir(parents=True,exist_ok=True)
    pack=target/(title+'.orra')
    pack.write_bytes(totals+body)
    (target/(title+'.json')).write_text(json.dumps(mappings,indent=1,ensure_ascii=False)+'\n')
    print(title,count,'distinct packages, heights and relief',list(map(len,hashes)),'SHA256',sha256(totals+body).hexdigest(),flush=True)
if __name__=='__main__':
    src,target=map(Path,sys.argv[1:3])
    for kind in sys.argv[4:]:collect(src,kind,target,int(sys.argv[3]))
