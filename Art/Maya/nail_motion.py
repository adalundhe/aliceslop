"""Transport a Maya bind edit through the existing NP01 mechanical hand basis.

The active Maya surface is authoritative for the new bind. Only the terminal
return and its normal one-ring can change. NP01 absolute directions preserve
the original shading field and do not become face normals. Shape channels,
wear, cloth, skin and pressure stay byte-identical.
"""
from contextlib import contextmanager
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import struct
import zlib

import numpy as np

import hand_source as src
from nail_fit import PLATES, SKIN, fit, length, panels, require, unit, verify


HEADER = struct.pack('<4sIII', b'NP01', 0, 169, 4)
COUNT = 169
STEP = .0005
FILENAME = 'nell_glove_surface.orra'


@dataclass(frozen=True)
class Change:
    old: object
    new: object
    moved: np.ndarray
    affected: np.ndarray

    def indices(self, directions):
        return self.affected if directions else self.moved


def checked_pair(old, new):
    require(old.side == new.side, 'Unknown side')
    for key in ('tag', 'tri', 'binding', 'delta', 'rgb', 'chart', 'leather', 'weather', 'folds'):
        require(np.array_equal(getattr(old, key), getattr(new, key)), 'Unexpected change to ' + key)
    for i, plate in enumerate(PLATES):
        expected = [(i*4+3)*257, 0, 65535, 0]
        require((old.binding[plate] == expected).all(), 'Nail is not on a single terminal')
        faces = old.tri[old.tag == (10+i)*256+9]
        require(len(faces) == 576 and np.array_equal(np.unique(faces), plate), 'Lost nail material')
    require(old.p.shape == new.p.shape, 'Unexpected new topology')
    original = src.axes(old.p[:SKIN])
    f = fit(old.side, original, src.axes(old.n[:SKIN]/32767.), old.tri[:40060])
    for key, ids in (('p', f.moved), ('n', f.affected)):
        fixed = np.ones(len(old.p), bool)
        fixed[ids] = False
        require(np.array_equal(getattr(old, key)[fixed], getattr(new, key)[fixed]),
                'Unrelated bind field changed ' + key)
    require(length(new.p[:SKIN]-src.axes(f.points)).max() < 2.e-5, 'Maya return did not reach NH01')
    require(length(new.n[:SKIN]/32767.-src.axes(f.normals)).max() < .0001, 'Unexpected bind normal')
    for skin, plate in panels(new.p[:SKIN].astype(float)*10.):
        verify(skin, plate)
    return Change(old, new, f.moved, f.affected)


def inputs(original, candidate):
    hands, sources = src.load(original)
    # Read the candidate against immutable baseline charts, never temporary
    # topology inferred from candidate bind positions.
    streams = {tag: src.Stream(candidate if tag in ('NH01', 'NG01') else original, tag)
               for tag in src.PACKS}
    pairs = [checked_pair(h, src.hand(h.side, *streams.values())) for h in hands]
    for tag, s in streams.items():
        require(s.pos == len(s.data), 'Unexpected trailing data in ' + tag)
        if tag not in ('NH01', 'NG01') and (candidate/s.file.name).exists():
            require(src.digest((candidate/s.file.name).read_bytes()) == s.sha, 'Changed ' + tag)
    return pairs, sources, streams


def rotations(plate, posed):
    """Fit five moving frames on every unedited dorsal row, excluding the lip."""
    def centre(x):
        x = x[:, :-34]
        return x-x.mean(axis=1, keepdims=True)

    a, b = centre(plate), centre(posed)
    u, values, vt = np.linalg.svd(a.transpose(0, 2, 1) @ b)
    r = u @ vt
    require(values[:, 1].min() > 1.e-6 and np.linalg.det(r).min() > .9999, 'Degenerate terminal frame')
    error = (posed-posed.mean(1, keepdims=True)) - (plate-plate.mean(1, keepdims=True)) @ r
    require(length(error).max() < .0025, 'Non-rigid terminal motion')
    return r


def carry_normal(normal, old, new):
    # Shortest arc from old to new bind normals. Keep the tangential
    # component of the original evaluated shading field.
    axis = np.cross(old, new)
    cosine = (old*new).sum(-1, keepdims=True)
    require(cosine.min() > .94, 'Unexpected fold normal')
    bend = np.cross(axis, normal)
    return unit(normal+bend+np.cross(axis, bend)/(1.+cosine))


def transform(pair, directions, raw, rotation):
    ids = pair.indices(directions)
    r = rotation[ids//4043]
    field = raw[ids].astype(float)*STEP
    if directions:
        require(np.all(np.abs(length(field)-1.) < .002), 'Invalid source motion normal')
        old = unit(pair.old.n[ids].astype(float))
        new = unit(pair.new.n[ids].astype(float))
        local = np.einsum('ij,ikj->ik', field, r)
        result = np.einsum('ij,ijk->ik', carry_normal(local, old, new), r)
    else:
        change = pair.new.p[ids].astype(float)-pair.old.p[ids]
        result = field + np.einsum('ij,ijk->ik', change, r) - change
    quantized = np.rint(result/STEP)
    require(np.isfinite(quantized).all() and np.abs(quantized).max() <= 32767, 'NP01 overflow')
    return quantized.astype('<i2')


class Reader:
    """Inflate a bounded NP01 record at a time, including the trailer check."""
    def __init__(self, file):
        self.file = file
        self.remaining, = struct.unpack('<I', file.read(4))
        self.z = zlib.decompressobj()
        self.buffer = bytearray()
        require(self.read(len(HEADER)) == HEADER, 'Wrong NP01 sample clock')

    def read(self, count):
        require(count <= self.remaining, 'NP01 read beyond declared size')
        while len(self.buffer) < count:
            block = self.file.read(65536)
            require(block, 'Short NP01 stream')
            self.buffer.extend(self.z.decompress(block))
        out = self.buffer[:count]
        del self.buffer[:count]
        self.remaining -= count
        return out

    def array(self, dtype, *shape):
        data = self.read(int(np.prod(shape))*np.dtype(dtype).itemsize)
        return np.frombuffer(data, dtype=dtype).reshape(shape)

    def finish(self):
        while not self.z.eof:
            chunk = self.file.read(65536)
            require(chunk, 'Missing NP01 end')
            self.buffer.extend(self.z.decompress(chunk))
        require(not self.buffer and not self.z.unused_data and not self.file.read(1) and not self.remaining,
                'NP01 trailer or length changed')


@contextmanager
def writing(path):
    with path.open('xb') as f:
        f.write(bytes(4))
        z = zlib.compressobj(4)
        total = 0

        def emit(data):
            nonlocal total
            chunk = memoryview(data)
            total += chunk.nbytes
            f.write(z.compress(chunk))

        emit(HEADER)
        yield emit
        f.write(z.flush())
        f.seek(0)
        f.write(struct.pack('<I', total))


class Channel:
    def __init__(self, stream, hand):
        self.stream = stream
        count, split, fixed = struct.unpack('<III', stream.read(12))
        require(count == len(hand.p) == split+fixed, 'NP01 row count')
        order = stream.array('<u4', count)
        require(np.array_equal(np.sort(order), np.arange(count)), 'NP01 lost or duplicate site')
        rest = stream.array('<f4', count, 3)
        require(np.array_equal(rest, hand.p[order]), 'Stale NP01 bind')
        self.values = np.empty((count, 3), '<i2')
        self.dynamic, self.fixed = order[:split], order[split:]
        self.values[self.fixed] = stream.array('<i2', fixed, 3)

    def frame(self):
        self.values[self.dynamic] = self.stream.array('<i2', len(self.dynamic), 3)
        return self.values

    def emit_header(self, emit, pair, directions):
        # A fixed authored field can become time-varying as it tilts on
        # its terminal. Promote only corrected sites. Never lose samples.
        active = np.zeros(len(self.values), bool)
        active[pair.indices(directions)] = True
        mask = active[self.fixed]
        moving = np.r_[self.dynamic, self.fixed[mask]]
        stable = self.fixed[~mask]
        order = np.r_[moving, stable]
        emit(struct.pack('<3I', len(order), len(moving), len(stable)))
        emit(order)
        emit(pair.new.p[order])
        emit(self.values[stable])
        return moving


def transfer(source, output, pairs):
    frames = {}
    with source.open('rb') as f, writing(output) as emit:
        reader = Reader(f)
        for direction in (False, True):
            for pair in pairs:
                channel = Channel(reader, pair.old)
                ids = pair.indices(direction)
                dynamic = channel.emit_header(emit, pair, direction)
                bind = pair.old.p[PLATES].astype(float)
                for tick in range(COUNT):
                    field = channel.frame()
                    slot = pair.old.side, tick
                    if not direction:
                        frames[slot] = rotations(bind, bind + field[PLATES]*STEP)
                    updated = transform(pair, direction, field, frames[slot])
                    previous = field[ids]
                    field[ids] = updated
                    emit(field[dynamic])
                    field[ids] = previous
        reader.finish()


def _expect_normals(pair, raw, rotations):
    """Independent check via two reflections in the posed frame."""
    ids = pair.affected
    r = rotations[ids//4043]

    def rotated(field):
        return np.einsum('ij,ijk->ik', unit(field[ids].astype(float)), r)

    def reflect(x, n):
        return x-2.*(n*x).sum(axis=1, keepdims=True)*n

    old = rotated(pair.old.n)
    bisector = unit(old+rotated(pair.new.n))
    return reflect(reflect(unit(raw[ids].astype(float)), old), bisector)


def check_motion(source, output, pairs):
    frames = {}
    proof = []
    with source.open('rb') as f, output.open('rb') as g:
        old, new = Reader(f), Reader(g)
        for direction in (False, True):
            for pair in pairs:
                before = Channel(old, pair.old)
                after = Channel(new, pair.new)
                ids = pair.indices(direction)
                preserve = np.ones(len(pair.old.p), bool)
                preserve[ids] = False
                seated = pair.new.p[PLATES].astype(float)
                min_depth_mm = np.inf
                maximum = 0.
                for tick in range(COUNT):
                    a, b = before.frame(), after.frame()
                    slot = pair.old.side, tick
                    require(not np.any(preserve[np.any(a != b, axis=1)]), f'Changed unrelated motion {slot}')
                    if direction:
                        target = _expect_normals(pair, a, frames[slot])
                        require(np.all(np.abs(length(b[ids]*STEP)-1.) < .002), 'Bad normal lengths')
                        residual = b[ids]*STEP - target
                    else:
                        # Infer the independent terminal motion from the
                        # *candidate* unchanged crown, not the source fit.
                        frames[slot] = rotations(seated, seated + b[PLATES]*STEP)
                        change = pair.new.p[ids].astype(float)-pair.old.p[ids]
                        goal = np.einsum('ij,ijk->ik', change, frames[slot][ids//4043])
                        residual = (b[ids].astype(float)-a[ids])*STEP + change - goal
                        posed = pair.new.p[:SKIN] + b[:SKIN]*STEP
                        for skin, plate in panels(10.*posed):
                            _, gap = verify(skin, plate)
                            min_depth_mm = min(min_depth_mm, -gap)
                    peak = float(np.abs(residual).max())
                    require(peak <= STEP*.501, f'NP01 off grid {slot} residual {peak}')
                    maximum = max(maximum, peak)
                item = dict(side=pair.old.side, direction=direction,
                            ids=ids.tolist(), unchanged=int(preserve.sum()),
                            samples=COUNT, max_axis_quantum=maximum/STEP)
                if not direction:
                    item['minimum_coverage_mm'] = float(min_depth_mm)
                proof.append(item)
                print(item['side'], 'normals' if direction else 'positions', len(ids), 'sites',
                      'max residual %.4f units' % item['max_axis_quantum'], flush=True)
        old.finish()
        new.finish()
    return proof


def digest_file(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def process(original, candidate, directory, checking=False):
    original, candidate, directory = [Path(x).resolve() for x in (original, candidate, directory)]
    require(len({original, candidate, directory}) == 3, 'Select distinct directories')
    source = original/FILENAME
    source_sha = digest_file(source)
    pairs, old, new = inputs(original, candidate)
    output = directory/FILENAME
    if not checking:
        directory.mkdir()
        transfer(source, output, pairs)
    data = check_motion(source, output, pairs)
    require(source_sha == digest_file(source), 'Source changed during export')
    controls = {'NP01': source_sha}
    for name in ('glove_compression', 'yoke_glove', 'skirt_glove'):
        key = 'nell_'+name+'.orra'
        controls[key] = digest_file(original/key)
        if (candidate/key).exists():
            require(digest_file(candidate/key) == controls[key], 'Changed secondary surface ' + name)
    for group in (old, new):
        for item in group.values():
            require(digest_file(item.file) == item.sha, 'Input changed during export')
    report = dict(source={**controls, **{k: item.sha for k, item in old.items()}},
                  output={'NP01': digest_file(output), **{k: item.sha for k, item in new.items()}},
                  tracks=data)
    manifest = directory/'nail-transfer.json'
    if checking:
        require(json.loads(manifest.read_text()) == report, 'Source or result no longer matches proof')
    else:
        with manifest.open('x') as f:
            json.dump(report, f, indent=2, allow_nan=False)
            f.write('\n')
    print('Verified NP01', report['output']['NP01'])


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('original', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--check', action='store_true', help='Recheck an existing output without changing it')
    args = parser.parse_args()
    process(args.original, args.candidate, args.output, args.check)

