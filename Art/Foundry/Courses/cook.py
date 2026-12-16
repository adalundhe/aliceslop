"""Export Maya-evaluated RGBA and normals into the two native arrays."""
import numpy as np
import json,uuid,zlib,struct,hashlib,sys
from pathlib import Path

def encode(plane):return np.floor(np.clip(plane,0.,1.)*255.+.5).astype(np.uint8)
def build(work,fabric):
    entries=json.loads(fabric.read_text())['resources']
    count=len(entries)
    assert count==32
    # Four by four. Each island keeps a wrapped border 8 pixels deep.
    colour=np.zeros((2,1024,1024,4),np.uint8)
    profile=np.zeros_like(colour)
    plates=[]
    for entry in entries:
        i=entry['values']['stockId']
        name=entry['id']
        q=np.load(work/(name+'.npz'))
        pigment=q['colour'];detail=q['parameters']
        assert pigment.shape==(240,240,3) and pigment.shape==detail.shape
        assert np.isfinite(pigment).all() and np.isfinite(detail).all()
        size=float(q['size']);depth=float(q['depth'])
        facets=detail[:,:,0]
        gy,gx=np.gradient(facets*depth,size/240.)
        normal=np.dstack((-gx,-gy,np.ones_like(gy)))
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        u,v=(i%4)*256,((i//4)%4)*256
        rgb=encode(np.dstack((pigment,facets)))
        relief=encode(np.dstack((normal[:,:,:2]*.5+.5,detail[:,:,1:])))
        for layer,sample in [(colour,rgb),(profile,relief)]:
            layer[i//16,v:v+256,u:u+256]=np.pad(sample,((8,8),(8,8),(0,0)),mode='wrap')
        stats=[size,depth,np.std(facets),np.mean(detail[:,:,1])]
        if stats[2]<.05:raise ValueError('no relief '+name)
        print('Island',i,name,*[round(float(x),5)for x in stats])
        plates.append(uuid.UUID(entry['uuid']).bytes)
    payload=b''.join(plates)+colour.tobytes()+profile.tobytes()
    encoded=struct.pack('<4sIII',b'FAB1',1024,count,zlib.crc32(payload)&0xffffffff)+payload
    (work/'Courses.orra').write_bytes(encoded)
    (work/'Courses.sha256').write_text(hashlib.sha256(encoded).hexdigest()+'  Courses.orra\n')
    print('Maya plates',count,len(encoded),hashlib.sha256(encoded).hexdigest(),flush=True)
if __name__=='__main__':build(Path(sys.argv[1]),Path(sys.argv[2]))

