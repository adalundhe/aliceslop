"""Read an exported flotsam stock and determine hydraulic geometry in centimetres."""
from collections import Counter,defaultdict
from pathlib import Path
from math import sqrt,fsum
import struct,sys,json,zlib,uuid
V=struct.Struct("<3f3hH4ef")

def dot(a,b):return sum(x*y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def cross(a,b):return a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]

def measure(facets):
    area=[]
    lamina=[]
    volume=[]
    edges=Counter()
    vertices=set()
    for a,b,c in facets:
        n=cross(sub(b,a),sub(c,a))
        if dot(n,n)<1.e-12:
            raise ValueError('Collapsed lamina')
        if n[2]>0:
            area.append(.5*n[2])
            lamina.append(.5*sqrt(dot(n,n)))
        volume.append(dot(a,n)/6.)
        for p,q in ((a,b),(b,c),(c,a)):
            vertices.add(p)
            edges[p,q]+=1
    if not edges or any(count!=1 or edges[b,a]!=1 for (a,b),count in edges.items()):
        raise ValueError("Broken tissue or duplicated sheet")
    if len(vertices)-len(edges)//2+len(facets)!=2 or fsum(volume)<=0:
        raise ValueError('Not a single positive tissue envelope')
    size=[max(a)-min(a) for a in zip(*vertices)]
    return dict(lengthCm=size[0],widthCm=size[1],areaCm2=fsum(area),displacedCm3=fsum(volume),
                trueAreaCm2=fsum(lamina),riseCm=size[2],triangles=len(facets))

def read(folder):
    spec=json.loads((folder/'Fittings.json').read_text())['resources']
    result={}
    with (folder/'Fittings.orra').open('rb') as f:
        tag,n=struct.unpack('<4sI',f.read(8))
        assert tag==b'ORN2' and n==len(spec)
        for entry in spec:
            table=entry['values']
            assert f.read(16)==uuid.UUID(entry['uuid']).bytes
            data=f.read(table['vertices']*V.size)
            corners=f.read(table['indices']*2)
            assert zlib.crc32(corners,zlib.crc32(data))==table['crc']
            if not entry['id'].startswith('Flotsam'):continue
            mesh=defaultdict(list)
            points=list(V.iter_unpack(data))
            for tri in struct.iter_unpack('<3H',corners):
                a,b,c=(points[i] for i in tri)
                assert a[6]==b[6]==c[6] and (a[6]&255)==40
                mesh[a[6]>>8].append((a[:3],b[:3],c[:3]))
            assert sorted(mesh)==[1,2,3]
            result[entry['id']]={k:measure(faces) for k,faces in mesh.items()}
        assert not f.read(1)
    return result

if __name__=='__main__':
    result=read(Path(sys.argv[1]))
    print(json.dumps(result,indent=2))

