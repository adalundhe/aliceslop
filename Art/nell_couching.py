"""Prepare Night's fitted trim before baking SF01.

Use Blender's bundled Python with NumPy. This explicit offline step compiles
the native fit in a temporary directory. The game never reads the intermediate.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from seam_profile import norm, require, sections
from nell_bias import read as lower_cut

ROOT = ART.parent
METAL = ROOT / 'OrraMetal'
CAST = ROOT / 'AliceSlop/Content/Orra'
CACHE = ROOT / 'Saved/OrraMetal/NightCouching.nct'
SITE = np.dtype([('form', '<f4', 6), ('owner', '<u2'), ('tag', '<u2'), ('row', '<i4')])
MOVED = np.dtype([('index', '<u4'), ('form', '<f4', 6)])
VERSION = b'NCT4'
TIE = np.dtype([('first', '<u4'), ('count','<u2'), ('profile','<u2'), ('support','<u4',3), ('seat','<f4',3)])


def first_key(path, layout, header):
    # Only the bind key is involved. Later keys, simulation and wear
    # cannot affect the geometry or make a circular bake dependency.
    f = path.read_bytes()
    size, = struct.unpack_from('<I', f)
    start = struct.calcsize(layout)
    count = header[1] if header[0] == b'NY01' else sum(header[3:])
    require(size == start + count*(12 + 6*192), 'Wrong take length '+path.name)
    data = zlib.decompressobj().decompress(f[4:], start+18*count)
    require(struct.unpack_from(layout, data) == header, 'Changed take '+path.name)
    xyz = np.frombuffer(data, '<f4', count*3, start).reshape((-1, 3))
    values = np.frombuffer(data, '<i2', count*3, start + 12*count).reshape((-1, 3))
    return xyz, values


def select(part, tags):
    if part in (1, 2):
        return (tags == 2050) | (tags == 2051)
    if part == 7:
        return (tags == 514) | (tags == 515) | (tags == 516) | (tags == 771)
    return (tags == 3) if part == 3 else np.zeros(len(tags), dtype=bool)


def keys(points):
    return np.ascontiguousarray(points).view('V12').ravel()


def packet():
    yoke, dy = first_key(CAST/'nell_yoke.orra', '<4sIii', (b'NY01', 40653, 97, 192))
    coat, dc = first_key(METAL/'ListeningCloth.orra', '<4siiIII', (b'OF01', 97, 192, 10904, 7663, 7663))
    fitted = np.concatenate((yoke, coat))
    deltas = np.concatenate((dy, dc))
    lookup = {1: (51557, 59220), 2: (59220, 66883), 3: (0, 51557)}
    sites = {}
    for name, part, rows, tags, crc in sections(CAST/'cast.orra'):
        if part not in lookup and part != 7:
            continue
        if part == 7:
            rows = lower_cut().fit(rows,tags,crc)
        selected = select(part, tags)
        block = np.empty(3*int(selected.sum()), SITE)
        block['form'] = rows[selected, :, :6].reshape((-1, 6))
        block['owner'] = part
        block['tag'] = tags[selected].repeat(3)
        block['row'] = -1
        if part == 7:
            sites[part] = block
            continue
        low, high = lookup[part]
        positions = block['form'][:, :3]
        moving = (positions[:, 2] > 115.) | (part == 3)
        bind = keys(fitted[low:high])
        order = np.argsort(bind)
        require(np.unique(bind).size == len(bind), 'Duplicate yoke row '+name)
        indices = np.searchsorted(bind[order], keys(positions[moving]))
        require((indices < len(bind)).all(), 'Missing yoke row '+name)
        slots = low + order[indices]
        require(np.array_equal(fitted[slots], positions[moving]), 'Changed yoke position '+name)
        block['row'][moving] = slots
        sites[part] = block
    require(set(sites) == {1, 2, 3, 7}, 'Missing embroidery')
    combined = np.concatenate([sites[k] for k in (1, 2, 3, 7)])
    require(len(combined) == 754932, 'Changed embroidery topology')
    meta = struct.pack('<4sII', VERSION, len(combined), len(deltas))
    return meta+deltas.tobytes()+combined.tobytes(), combined


def signature(data):
    # Include both editable and compiled controls. The native delivery
    # separately checks its own actual fit and resource against SF01.
    digest = sha256(data)
    for path in (ART/'nell_couching.py', ART/'nell_bias.py', CAST/'nell_bias.orra', ART/'seam_profile.py', METAL/'tests/CouchingExport.cpp',
                 METAL/'CouchingKey.hpp', METAL/'NellCouching.hpp', METAL/'Couching.hpp',
                 METAL/'FacingBacking.hpp', METAL/'LayerFit.hpp', METAL/'FoldedStitch.hpp',
                 METAL/'TrimTies.hpp', METAL/'NellGilt.hpp', METAL/'Resources/Couching.json',
                 METAL/'Resources/Generated/Couching.hpp', METAL/'Resources/Generated/Couching.orr'):
        digest.update(sha256(path.read_bytes()).digest())
    return digest.digest()


class Binding:
    def __init__(self, raw, source, data):
        require(len(raw)>76 and raw[:32] == source, 'Stale NightCouching.nct inputs')
        payload = raw[64:]
        require(raw[32:64] == sha256(payload).digest(), 'Broken NightCouching.nct checksum')
        version, self.key, n = struct.unpack_from('<4sII', payload)
        require(version == VERSION and n == 229800 and len(payload) >= 20 + n*MOVED.itemsize,
                'Changed NightCouching.nct version or length')
        moved = np.frombuffer(payload, MOVED, n, 12)
        k, form = moved['index'], moved['form']
        require((k < len(data)).all() and (k[1:] > k[:-1]).all() and np.isfinite(form).all(),
                'Missing or duplicate fitted corner')
        original = data['form'][k]
        shift = 10.*norm(form[:, :3] - original[:, :3])
        require(shift.max() < 7 and np.max(abs(norm(form[:, 3:])-norm(original[:, 3:]))) < .00001,
                'Invalid fitted thread or normal')
        self.cut = lower_cut()
        self.by_part = {}
        for part in (1, 2, 3, 7):
            matches = np.flatnonzero(data['owner'] == part)
            sub = data['owner'][k] == part
            local = k[sub]-matches[0]
            require(sub.sum() == {1: 14496, 2: 14496, 3: 10824, 7: 189984}[part], 'Missing fitted cut')
            self.by_part[part] = (data[matches]['form'], local, form[sub])
        self.summary = (int(n), float(shift.max()))
        offset = 12 + n*MOVED.itemsize
        nr, nc = struct.unpack_from('<II', payload, offset)
        require(nr == 7725 and nc == 189984 and
                len(payload) == offset + 8 + nr*TIE.itemsize + 4*nc, 'Missing sewn supports')
        ties = np.frombuffer(payload, TIE, nr, offset+8)
        copies = np.frombuffer(payload, '<u4', nc, offset+8 + nr*TIE.itemsize)
        where = np.flatnonzero(data['owner'] == 7)
        require(np.array_equal(np.sort(copies), k[data['owner'][k] == 7]) and
                (ties['count'] >= 4).all() and (ties['count'] <= 108).all() and
                np.array_equal(ties['first'], np.cumsum(ties['count']) - ties['count']) and
                ties['count'].sum() == nc, 'Incomplete trim station')
        self.count = ties['count'].astype('i8')
        self.members = copies - where[0]
        self.roots = self.members[ties['first'][:,None]+np.arange(4)]
        self.support = ties['support'].astype('i8')-where[0]
        self.seat = ties['seat'].astype('d')
        label = data['tag'][where]
        host = np.flatnonzero(label == 771)[:3*33408]
        require(len(host) == 3*33408 and np.isfinite(self.seat).all() and
                ((self.support >= 0) & (self.support < len(where))).all(),
                'Missing foundation')
        upper = np.isin(self.support,host).all(axis=1)
        shell = (self.support < 3*60984).all(axis=1)
        require(upper.sum() == 2258 and shell.sum() == 5467 and (upper | shell).all() and
                np.array_equal(np.repeat(upper,self.count),label[self.members] == 771),
                'Silk and wool supports cross')
        self.pipes = np.flatnonzero(ties['profile'] == 1)
        require(np.array_equal(self.pipes, np.flatnonzero(upper)[:698]) and (ties['profile'] <= 1).all(),
                'Missing or incorrect piping profile')
        self.anchored = np.zeros(len(where),bool)
        self.anchored[self.members] = np.repeat((self.count <= 36) | upper,self.count)
        rest = data['form'][:, :3].copy()
        rest[k] = form[:, :3]
        self.rest = rest[where].astype('d')
        require(norm(self.correction(self.rest)).max() < .00005, 'Unseated tie')

    def correction(self, sample):
        a, b, c = sample[self.support].transpose((1,0,2))
        x, y = b-a, c-a
        up = np.cross(x,y)
        require((norm(up) > 1.e-9).all(), 'Collapsed foundation')
        q = self.seat
        end = a + x*q[:,0:1] + y*q[:,1:2] + up*(q[:,2:3]/norm(up)[:,None])
        return end - sample[self.roots].mean(axis=1)

    def piping(self, points):
        # The two bias-wrapped cords can bend around their moving seats.
        # Retain the diameter of each individual section through shear.
        # Closest orthonormal pair of the two deformed material axes.
        def unit(v):
            length = norm(v)
            require(np.isfinite(length).all() and (length > 1.e-9).all(), 'Collapsed silk axis')
            return v/length[:, None]
        k = self.pipes
        triangles = self.support[k]
        a, b, c = self.rest[triangles].transpose((1, 0, 2))
        p, q, r = points[triangles].astype('d').transpose((1, 0, 2))
        e = unit(b-a)
        n = unit(np.cross(b-a, c-a))
        f = np.cross(n, e)
        u = (q-p)/norm(b-a)[:, None]
        v = (r-p-u*np.sum((c-a)*e, axis=1, keepdims=True))/np.sum((c-a)*f, axis=1, keepdims=True)
        z = unit(np.cross(q-p, r-p))
        x = unit(u+np.cross(v, z))
        y = np.cross(z, x)
        rest = np.stack([e, f, n], axis=1)
        moved = np.stack([x, y, z], axis=1)
        rotate = rest.transpose((0, 2, 1))@moved
        copies = self.members[np.isin(np.repeat(np.arange(len(self.count)), self.count), k)]
        frame = np.repeat(np.arange(len(k)), self.count[k])
        center = self.rest[self.roots[k]].mean(axis=1)
        offset = self.rest[copies]-center[frame]
        target = points[self.roots[k]].astype('d').mean(axis=1)
        points[copies] = target[frame] + np.einsum('ij,ijk->ik', offset, rotate[frame])
        radius = norm(points[copies]-target[frame])
        require(abs(radius-norm(offset)).max() < .00001, 'Crushed silk piping')

    def sew(self, part, tags, sample):
        if part != 7:
            return
        ids = np.flatnonzero(select(part,tags).repeat(3))
        x = sample.reshape((-1,3))
        patch = self.correction(x[ids])
        x[ids[self.members]] += np.repeat(patch, self.count,axis=0)
        posed = x[ids]
        self.piping(posed)
        x[ids] = posed
        require(norm(self.correction(x[ids])).max() < .00001, 'Open moving trim')

    def sewn(self, tags):
        fixed = np.zeros(len(tags),bool)
        fixed[select(7,tags)] = self.anchored.reshape((-1,3)).all(axis=1)
        require(fixed.sum() == 61276, 'Changed sewn span count')
        return fixed

    def apply(self, part, rows, tags, crc):
        if part == 7:
            rows = self.cut.fit(rows,tags,crc)
        if part not in self.by_part:
            return rows
        original, local, form = self.by_part[part]
        ids = np.flatnonzero(select(part, tags).repeat(3))
        copy = rows.copy()
        flat = copy.reshape((-1, 10))
        require(np.array_equal(original, flat[ids, :6]), 'Changed ORR2 embroidery order')
        flat[ids[local], :6] = form
        return copy

    def finish(self, geometry_crc):
        return zlib.crc32(struct.pack('<II', self.cut.crc, self.key), geometry_crc)


def load():
    if not CACHE.is_file():
        raise ValueError('Missing NightCouching.nct. Run Art/nell_couching.py before SF01')
    data, sites = packet()
    return Binding(CACHE.read_bytes(), signature(data), sites)


def export(check):
    subprocess.run([sys.executable, '-B', str(METAL/'Resources/compile.py'),
                    '--check', 'Couching'], check=True)
    data, sites = packet()
    with tempfile.TemporaryDirectory(prefix='orra-couching-') as tmp:
        tool = Path(tmp)/'export'
        subprocess.run(['xcrun', 'clang++', '-std=c++20', '-O3', '-Wall', '-Wextra', '-Werror',
                        '-I'+str(METAL/'Compat'), '-I'+str(ROOT/'AliceSlop/Source/AliceSlop'),
                        '-I'+str(METAL), str(METAL/'tests/CouchingExport.cpp'), '-lz', '-o', str(tool)],
                        check=True)
        payload = subprocess.run([str(tool)], input=data, stdout=subprocess.PIPE, check=True).stdout
    source = signature(data)
    raw = source+sha256(payload).digest()+payload
    b = Binding(raw, source, sites)
    for corrupt in (raw[1:], raw[:-1], raw[:64]+bytes([raw[64]^1])+raw[65:]):
        try:
            Binding(corrupt, source, sites)
        except ValueError:
            continue
        raise AssertionError('Stale fitted garment survived')
    if check:
        require(CACHE.read_bytes() == raw, 'Stale NightCouching.nct')
    else:
        CACHE.parent.mkdir(parents=True, exist_ok=True)
        CACHE.write_bytes(raw)
    print('NCT4', f'{b.key:08x}', b.summary[0], 'corners. Largest shift mm', round(b.summary[1], 5),
          'source', source.hex(), 'cache', sha256(raw).hexdigest(), '3 corruptions rejected')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    export(parser.parse_args().check)
