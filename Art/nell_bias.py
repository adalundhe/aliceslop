"""Refit the free lower bell on the actual cast without altering a Night take.

Blender -b --factory-startup -t 1 --disable-autoexec --python-exit-code 1 -P Art/nell_bias.py
Append -- --check to validate. Run before nell_couching.py and nell_seams.py.
"""
from pathlib import Path
from uuid import UUID
import struct
import sys
import zlib

import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from seam_profile import norm, require, sections

ROOT = ART.parent/'AliceSlop/Content/Orra'
OUT = ROOT/'nell_bias.orra'
IDENTITY = UUID('f36dbd2a-3391-4d5a-b070-ac8b40f56206')
HEADER = struct.Struct('<4s16sIII')
RECORD = np.dtype([('corner','<u4'),('form','<f4',6)])
LABELS = (514,515,516,1028)


class Fitting:
    def __init__(self,raw):
        require(len(raw)>4,'Missing lower cut')
        size, = struct.unpack_from('<I',raw)
        require(HEADER.size < size < 24_000_000, 'Invalid lower cut size')
        payload = zlib.decompress(raw[4:])
        require(len(payload)==size, 'Truncated lower cut')
        word, uid, self.orig, n, self.crc = HEADER.unpack_from(payload)
        require(word==b'NB02' and uid==IDENTITY.bytes and n>0 and
                size==HEADER.size+n*RECORD.itemsize, 'Wrong lower cut or topology')
        require(zlib.crc32(payload[HEADER.size:])==self.crc, 'Damaged lower cut')
        rec = np.frombuffer(payload,RECORD,n,HEADER.size)
        self.ids, self.form = rec['corner'],rec['form']
        require(np.all(self.ids[1:]>self.ids[:-1]) and np.isfinite(self.form).all() and
                np.max(abs(norm(self.form[:,3:])-1.))<.001,'Invalid lower cut order or normal')

    def fit(self,rows,tags,crc):
        require(self.orig==crc and self.ids[-1]<rows.size//10,'Changed ORR2 skirt')
        require(np.isin(tags[self.ids//3],LABELS).all(),'Wrong lower cut')
        out = rows.copy()
        corners = out.reshape((-1,10))
        delta = norm(corners[self.ids,:3]-self.form[:,:3])
        require(1 < delta.max() < 9.,'Unexpected lower cut span')
        corners[self.ids,:6] = self.form
        return out


def read():
    require(OUT.is_file(),'Missing nell_bias.orra. Run Art/nell_bias.py first')
    return Fitting(OUT.read_bytes())


def generated(form):
    import bpy
    import cast
    import nell
    import nell_atelier as atelier

    cast.parts = {}
    cast.part('skirt')
    atelier.foundation(cast,form)
    atelier.wear(cast,form)
    lower = cast.parts['skirt']
    nell.fit_figure('skirt',lower.v)
    mesh = bpy.data.meshes.new('Lower bell')
    mesh.from_pydata(lower.v,[],lower.f)
    mesh.polygons.foreach_set('use_smooth',lower.smooth)
    mesh.update()
    return mesh,lower


def contents(seq,name,n,dtype):
    data = np.empty((len(seq),n),dtype)
    seq.foreach_get(name,data.ravel())
    return data


def site(mesh,tri):
    # Blender's diagonal can change on a non-planar quad. Retain the
    # actual cast triangles and each original corner of the fitted quad.
    v = contents(mesh.vertices,'co',3,'<f4')*np.array([100.,-100.,100.],'<f4')
    ids = contents(mesh.loops,'vertex_index',1,'<i4').ravel()[tri]
    n = contents(mesh.corner_normals,'vector',3,'<f4')[tri]*np.array([1.,-1.,1.],'<f4')
    return np.concatenate((v[ids],n),axis=2)


def prepare(rows,tags,crc):
    import bpy
    import nell_atelier as atelier

    base,first = generated(atelier.dress)
    staged,second = generated(atelier.released)
    require(first.f==second.f and first.codes==second.codes and first.smooth==second.smooth and
            first.finishes==second.finishes, 'Changed original garment topology or pigment')
    base.calc_loop_triangles()
    tri = np.array([t.loops[:] for t in base.loop_triangles])
    label = np.array([first.finishes[t.polygon_index] for t in base.loop_triangles])
    selected = np.isin(tags,LABELS)
    require(np.array_equal(label,tags[selected]),'Changed original order or material')
    src = site(base,tri)
    dst = site(staged,tri)
    orig = rows[selected,:,:6]
    require(np.array_equal(src[:,:,:3],orig[:,:,:3]) and
            np.max(abs(src[:,:,3:]-orig[:,:,3:]))<2.e-5,'Changed cast shape or rest normals')
    # Copy unchanged values exactly. Keep all three components for each
    # split copy. Do not add another floating-point rounding to positions.
    changed = (src!=dst).any(axis=2)
    rec = np.zeros(changed.sum(),RECORD)
    rec['corner'] = np.nonzero(selected.repeat(3))[0][changed.ravel()]
    rec['form'] = dst[changed]
    payload = rec.tobytes()
    raw = HEADER.pack(b'NB02',IDENTITY.bytes,crc,len(rec),zlib.crc32(payload))+payload
    bpy.data.meshes.remove(base)
    bpy.data.meshes.remove(staged)
    return struct.pack('<I',len(raw))+zlib.compress(raw,6)


def test_cord():
    from garment_form import Vector,cord_rows
    path = [Vector((0.,.01*x,0.)) for x in range(4)]
    rows = list(cord_rows(path,.0006,6,.97))
    require(len(rows)==4 and all(len(r)==6 for r in rows),'Lost radial section')
    for p,row in zip(path,rows,strict=True):
        require(all(abs((q-p).length-.0006)<1.e-7 for q in row),'Shrank a straight thread')
    for bad in ([path[0],path[0]],[path[0],path[1],path[0]]):
        try:
            list(cord_rows(bad,.0005,4,.9))
        except ValueError:
            continue
        raise ValueError('Accepted degenerate thread')


def export(check):
    test_cord()
    (rows,tags,crc), = ((r,t,c) for _,part,r,t,c in sections(ROOT/'cast.orra') if part==7)
    resource = prepare(rows,tags,crc)
    bias = Fitting(resource)
    shaped = bias.fit(rows,tags,crc)
    bad = (resource[:-1],resource[:20]+bytes([resource[20]^16])+resource[21:],b'')
    for raw in bad:
        try:
            Fitting(raw).fit(rows,tags,crc)
        except (ValueError,zlib.error):
            continue
        raise ValueError('Accepted damaged cut')
    try:
        bias.fit(rows,tags,crc^1)
    except ValueError:
        pass
    else:
        raise ValueError('Accepted changed garment')
    for tag in LABELS:
        mask = tags==tag
        delta = 10*norm(shaped[mask,:,:3]-rows[mask,:,:3])
        require((delta>.1).any(),'Missing newly fitted cut '+str(tag))
        print('NB02',tag,'shift mm at 50, 95, 100 percent',np.percentile(delta,[50,95,100]))
    if check:
        require(OUT.read_bytes()==resource,'Stale bias fit')
    else:
        OUT.write_bytes(resource)
    print('NB02',f'{crc:08x}',f'{bias.crc:08x}',len(bias.ids),'original corners',len(resource),
          'compressed bytes, bad geometry and four damage controls rejected')


if __name__=='__main__':
    export('--check' in sys.argv)
