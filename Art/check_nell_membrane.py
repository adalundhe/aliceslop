"""Blender -b Art/Nell-Night-Listening.blend --disable-autoexec -t 2 --python-exit-code 1 -P Art/check_nell_membrane.py

Independent array implementation of the NM01 solve checked against evaluated
Geometry Nodes. This checks the equations and exported correspondence, not UE.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_performance import SCENE, ROOT, FACE, SCULPT, values
from export_yard_groom import AXES


def read(path):
    blob = (ROOT/path).read_bytes()
    raw = zlib.decompress(blob[4:])
    assert len(raw) == struct.unpack_from('<i',blob)[0]
    return raw


class Mesh:
    def __init__(self, raw, start, end, obj):
        self.obj = obj
        count,n,m,e = struct.unpack_from('<4i',raw,start)
        assert count == len(obj.data.vertices) and end == start+16+76*n+16*m+8*e
        data = np.frombuffer(raw,'<f4',19*n,start+16).reshape(n,19)
        triangles = np.frombuffer(raw,'<f4',4*m,start+16+76*n).reshape(m,4)
        edge = np.frombuffer(raw,'<i4',2*e,end-8*e).reshape(e,2)
        self.ids = data.view('i')[:,0]
        self.bind, self.anchor = data[:,1:4], data[:,4:7]
        self.pair, self.length = data.view('i')[:,7:11], data[:,11:15]
        self.mobile, self.thick, self.lip = data[:,15:18].T
        self.seam = data.view('i')[:,18]
        self.faces = triangles.view('i')[:,:3]
        self.area = triangles[:,3]
        self.to, self.fr = np.concatenate([edge,edge[:,::-1]]).T
        self.denom = 1+np.bincount(self.to,minlength=n)
        self.degree = np.maximum(np.bincount(self.faces.ravel(),minlength=n),1)
        assert (np.diff(self.ids)>0).all() and self.pair.min()>=0 and self.pair.max()<n
        assert not np.any(self.length[self.mobile == 0])

    def blur(self, a):
        if a.ndim == 1:
            return (a+np.bincount(self.to,a[self.fr],len(a)))/self.denom
        return np.stack([self.blur(v) for v in a.T],axis=1)

    def measure(self,p):
        a,b,c = p[self.faces.T]
        cross = np.cross(b-a,c-a)
        mag = np.linalg.norm(cross,axis=1)
        norm = cross/np.maximum(mag,1.e-12)[:,None]
        def corner(v,w):
            return np.arctan2(mag,(v*w).sum(1))
        angles = np.stack([corner(b-a,c-a),corner(c-b,a-b),corner(a-c,b-c)],axis=1)
        def total(f):
            return np.bincount(self.faces.ravel(),f.ravel(),len(p))
        normals = np.stack([total(angles*d[:,None]) for d in norm.T],axis=1)
        normals /= np.maximum(1.e-12,np.linalg.norm(normals,axis=1)[:,None])
        area = .5*mag
        inv = np.where(self.area>1.e-5,np.clip(self.area/np.maximum(area,1.e-20)-1,-.25,.29),0)
        strain = np.clip((1.-area/np.maximum(self.area,1.e-20))/.24,-1,1)
        def mean(x):
            return total(np.repeat(x,3))/self.degree
        return normals,mean(inv),mean(strain)

    def solve(self,p):
        normal,expand,_ = self.measure(p)
        bulk = self.blur(self.blur(normal))*(expand*self.thick)[:,None]
        target = p+self.blur(self.blur(bulk))*self.mobile[:,None]
        p = target.copy()
        for _ in range(5):
            d = p[:,None,:]-p[self.pair]
            rate = self.length/np.maximum(np.linalg.norm(d,axis=2),1.e-12)-1
            forces = (np.clip(rate,-.38,.38)[:,:,None]*d).sum(1)
            p += self.blur(.192*forces + .205*(target-p))*self.mobile[:,None]
        if self.lip.any():
            normal,_,strain = self.measure(p)
            p += normal*(self.lip*(1+.64*self.blur(self.blur(self.blur(strain)))))[:,None]
        return p

    def points(self,graph):
        src = self.obj.evaluated_get(graph)
        frame = np.array(FACE.matrix_world.inverted() @ src.matrix_world)
        co = values(src.data.vertices,'co',3)
        return (co@frame[:3,:3].T+frame[:3,3])*AXES+[0.,0.,151.8]


def check():
    assert Path(bpy.data.filepath).name == 'Nell-Night-Listening.blend'
    raw = read('nell_membrane.orra')
    tag,a,b,c = struct.unpack_from('<4siii',raw)
    assert tag == b'NM01' and a == 16 and c == len(raw)
    meshes = [Mesh(raw,a,b,SCENE.objects['head · Complexion']),Mesh(raw,b,c,SCENE.objects['head · Vermilion'])]
    base = read('nell_neutral.orra')
    offset = 16
    for s in meshes:
        n,m,k = struct.unpack_from('<3i',base,offset)
        assert n == k and not m
        row = np.frombuffer(base,'<i4',n,offset+12)
        rest = np.frombuffer(base,'<f4',3*n,offset+12+4*n).reshape(n,3)
        assert np.array_equal(s.bind,rest[np.argsort(row)[s.ids]])
        offset += 12+22*n
    mods = [(m,m.show_viewport) for s in meshes for m in s.obj.modifiers]
    keys = [(k,k.mute) for s in meshes for k in s.obj.data.shape_keys.key_blocks[1:] if k.name not in SCULPT]
    frame = SCENE.frame_current
    try:
        for f in (0,157,217):
            for m,_ in mods:
                m.show_viewport = bool(f and m.name == 'Expression offsets')
            for k,mute in keys:
                k.mute = mute if f else True
            SCENE.frame_set(f or 97)
            graph = bpy.context.evaluated_depsgraph_get()
            before = [s.points(graph)[s.ids] for s in meshes]
            for m,active in mods:
                if m.type == 'NODES':
                    m.show_viewport = active
            bpy.context.view_layer.update()
            graph = bpy.context.evaluated_depsgraph_get()
            after = [s.points(graph) for s in meshes]
            for s,p,source in zip(meshes,before,after):
                out = s.solve(p)
                border = s.seam>=0
                out[border] = after[0][s.seam[border]]
                if not f:
                    assert np.max(abs(p-s.anchor))<.00002
                    s.base = out-source[s.ids]
                    s.before = p
                    s.after = source[s.ids]
                err = 10*np.linalg.norm(out-source[s.ids]-s.base,axis=1)
                movement = 10*np.linalg.norm(out-p,axis=1)
                # Control for a replay of neutral displacement with no strain response.
                free = (s.mobile>.05) & ~border
                frozen = 10*np.linalg.norm((source[s.ids]-s.after)-(p-s.before),axis=1)
                if f:
                    assert np.linalg.norm(err[free]) < .25*np.linalg.norm(frozen[free])
                print(s.obj.name,f,'max shift mm',movement.max(),'error mm p95/max',
                      np.percentile(err,[95,100]),'frozen max mm',frozen[free].max(),flush=True)
                assert movement.max()>.005 and np.percentile(err,95)<.002 and err.max()<.025
    finally:
        for k,v in keys:
            k.mute=v
        for m,v in mods:
            m.show_viewport=v
        SCENE.frame_set(frame)


if __name__ == '__main__':
    check()
