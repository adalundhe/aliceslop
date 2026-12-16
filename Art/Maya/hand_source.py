"""Saint Orra's editable hand substrate. No DCC runtime is needed for validation.

All source indices are native stable site numbers. Map (x,y,z) to Maya (x,z,y)
centimetres once. This reflection also reconciles the winding conventions.
The registered corner list is never reversed, welded or re-triangulated.
"""
import hashlib
import re
import struct
import zlib
from pathlib import Path
from types import SimpleNamespace

import numpy as np

SKIN = 20215
DIGITS = ('Thumb','Index','Middle','Ring','Little')
CHANNELS = [g + d for g in ('Press','Gather','Extensor','GlideMiddle','GlideBase') for d in DIGITS]+['Cup']
PACKS = dict(NH01='hands', NG01='glove_binding', HC01='hand_chart', GR01='glove_rest',
             NW01='hand_weather', NF01='digit_folds')
CHART = np.dtype([('id','<u4'), ('uv','<f4',2), ('flush','<f4'), ('lines','<f4',4), ('color','u1',4)])


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def digest(a):
    return hashlib.sha256(a).hexdigest()


def axes(v):
    return np.asarray(v)[..., [0,2,1]].copy()


def content(tag):
    return 'nell_' + PACKS[tag] + '.orra'


def pack(data):
    return struct.pack('<I',len(data)) + zlib.compress(data,6)


class Stream:
    def __init__(self, root, tag):
        self.file = root/content(tag)
        data = self.file.read_bytes()
        self.sha = digest(data)
        if tag in ('NG01','NH01','GR01'):
            n, = struct.unpack_from('<I',data)
            dec = zlib.decompressobj()
            data = dec.decompress(data[4:])
            require(not dec.unused_data and dec.eof and n==len(data),tag+' size mismatch')
        require(data[:4]==tag.encode(),tag+' wrong resource')
        self.data = data
        self.pos = 4

    def read(self, dtype, *size):
        values = np.frombuffer(self.data,dtype,int(np.prod(size)),self.pos).reshape(size)
        self.pos += values.nbytes
        return values

    def words(self, count):
        return self.read('<u4',count).astype('i8').tolist()


def influences(raw):
    a,b = raw[:,0]&255, raw[:,0]>>8
    require(np.max([a,b])<20,'Digit influence out of range')
    k = raw[:,2]!=65535
    require(not np.any(raw[k,:2]),'Ambiguous forearm and finger blend')
    a[k], b[k] = 20, 0
    t = np.where(k,raw[:,2],raw[:,1])/65535.
    w = np.zeros((len(raw),21))
    idx = np.arange(len(w))
    w[idx,a] = 1.-t
    w[idx,b] += t
    require(np.allclose(w.sum(1),1.),'Unnormalized weights')
    return w


def hand(side, nh, ng, hc, gr, nw, nf):
    arm,n,faces = nh.words(3)
    require(arm==(185412 if side=='L' else 197724) and SKIN < n <= 140000 and 40060 < faces <= 280000,
            side+' arm, vertex count or face count changed')
    h = SimpleNamespace(side=side,arm=arm,count=n,pos=nh.pos)
    h.p = nh.read('<f4',n,3)
    h.n = nh.read('<i2',n,3)
    h.rgb = nh.read('u1',n,3)
    h.tri = nh.read('<i4',faces,3)
    h.tag = nh.read('<u2',faces)
    require(np.isfinite(h.p).all() and np.all(abs(np.linalg.norm(h.n,axis=1)-32767)<3),side+' invalid surface')
    require(h.tri.min()==0 and h.tri.max()<n and np.unique(h.tri).size==n,'Orphan vertex')
    require(np.unique(h.p,axis=0).shape[0]==n,'Ambiguous registration point')
    require(np.array_equal((h.tag&255)==6,np.arange(faces)>=40060) and
            np.max(h.tri[:40060])<SKIN<=np.min(h.tri[40060:]),'Crossed material ranges')
    size,keys = ng.words(2)
    require(size==n and 0<keys<=8*n,'NG01 dimensions')
    h.keyPos = ng.pos
    h.bind = ng.read('<f4',n,3)
    require(np.array_equal(h.bind,h.p),'Re-register unexpected NG01 order explicitly')
    h.binding = ng.read('<u2',n,4)
    h.weights = influences(h.binding)
    h.delta = ng.read('<i2',keys,7)
    require(h.binding[:,3].sum()==keys and np.max(h.binding[:,3])<=8 and
            h.delta[:,0].min()>=0 and h.delta[:,0].max()<26,'Missing or invalid driver')
    h.site = np.repeat(np.arange(n),h.binding[:,3].astype('i4'))
    count, = hc.words(1)
    require(count==3*40060,'Unexpected HC01 corner count')
    h.chart = hc.read(CHART,count)
    require(np.array_equal(h.chart['id'], h.tri[:40060].ravel()),'HC01 ordering')
    size,key,chart = gr.words(3)
    require(size==3*faces-count and zlib.crc32(h.tri[40060:].tobytes())==key,'GR01 order mismatch')
    h.leather = gr.read('<f4',size,2)
    require(zlib.crc32(h.leather.tobytes())==chart,'GR01 UV error')
    h.weather = nw.read('<f4',SKIN,3)
    h.folds = nf.read('<f4',SKIN,12)
    for v in (h.chart['uv'],h.leather,h.weather):
        require(np.all((v>=0)&(v<=1)),'Bad chart range')
    require(np.all(h.folds[:,6:]>=0) and np.isfinite(h.folds).all(),'Bad crease weights')
    return h


def load(root):
    streams = {tag:Stream(root,tag) for tag in PACKS}
    hands = [hand(s,*streams.values()) for s in 'LR']
    for t,stream in streams.items():
        require(stream.pos==len(stream.data),t+' unconsumed bytes')
    return hands, streams


def joint_layout(src):
    data = src.read_text()
    v = np.array([[float(x) for x in part.split(',')] for part in re.findall(r'FVector\(([-.,0-9]+)\)', data)])
    require(v.shape==(80,3),'Joint reference must include both position and dorsal arrays')
    return axes(v.reshape(2,2,5,4,3))


def export_bind(out, hands, streams, values):
    """Only the artist-selected sites and their immediate one-ring can move.

    Return a complete native pair from evaluated points. Avoid normalizing and
    rounding the other skin sites again. UVs and weights are validated before
    calling this function. No existing asset is replaced at this stage.
    """
    m, g = (bytearray(streams[k].data) for k in ('NH01','NG01'))
    for h in hands:
        xyz, normals, goal = values[h.side]
        points = axes(xyz)
        n = axes(normals)
        require(points.shape==n.shape==(SKIN,3),'Wrong evaluated shape')
        for label, actual, expected, ids, tolerance in (
            ('geometry',points,axes(goal.points),goal.moved,2e-5),
            ('normal',n,axes(goal.normals),goal.affected,.0001)):
            require(np.isfinite(actual).all() and np.max(abs(actual-expected))<tolerance,
                    h.side+' unexpected '+label+' drift')
            require(len(ids)>0 and len(set(ids))==len(ids),'Ambiguous source sites')
        bind = np.frombuffer(m,'<f4',3*h.count,h.pos).reshape(-1,3)
        twin = np.frombuffer(g,'<f4',3*h.count,h.keyPos).reshape(-1,3)
        spin = np.frombuffer(m,'<i2',3*h.count,h.pos+12*h.count).reshape(-1,3)
        bind[goal.moved] = twin[goal.moved] = points[goal.moved]
        selected = n[goal.affected]
        spin[goal.affected] = np.rint(selected * (32767./np.linalg.norm(selected,axis=1,keepdims=True))).astype('<i2')
        require(np.array_equal(twin,bind) and len(np.unique(bind,axis=0))==h.count,
                'Incorrect site registration')
        require(np.array_equal(np.flatnonzero((h.p!=bind).any(axis=1)),np.sort(goal.moved)),
                'Losing a required folded edge')
    out.mkdir(exist_ok=False,parents=True)
    for tag,data in [('NH01',m),('NG01',g)]:
        file=out/content(tag)
        packed=pack(data)
        file.write_bytes(packed)
        require(Stream(out,tag).data==data,'Did not retain the paired registration')
        print('Export',file.name,digest(packed))


if __name__=='__main__':
    import sys
    root=Path(sys.argv[1])
    hands,streams=load(root/'AliceSlop/Content/Orra')
    for h in hands:
        print(h.side,h.count,len(h.tri),h.weights.nonzero()[1].min(),np.unique(h.weights.nonzero()[1]),
              np.unique(h.delta[:,0]),np.sum(np.any(h.weights[SKIN:,1:20]>0,axis=1)))
        print('Nail joint',[(np.flatnonzero(np.max(h.weights[i*4043+3720:(i+1)*4043],axis=0)>0)).tolist() for i in range(5)])
    print(joint_layout(root/'AliceSlop/Source/AliceSlop/OrraHandData.h').shape)

