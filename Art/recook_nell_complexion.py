"""One-time ORR2 complexion update, without evaluating or replacing other assets.

Imports the same physical chart used by cast.py. The compressed extent is
variable. SHA guards cover every byte of the expanded input and output.
The old and already corrected inputs have the same triangle layout.
New exports get the source change directly, not this migration.
"""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import struct
import tempfile
import zlib
import numpy as np
from nell_surfaces import complexion_mm

HEAD_OFFSET = 52521832
CORNERS = 4000776
TAGS = '8db4d9c5c557d0af3ded3078716ac7b8c346047595c6e77cb601f4321bc9341e'
EXTENT = 338151768
PRIOR = '7e670ca54b42363c8795a0726447eae633a8b8858cf6c4c99909ee04c85e43a3'
FINAL = 'c6e940c3d816e9007140a737a3b256155cb5a58e8605981148b98f073457f649'
CHUNK = 12_000


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


class Reader:
    def __init__(self, file):
        self.file = file
        self.prefix = file.read(8)
        require(self.prefix == struct.pack('<4sI', b'ORZ1', EXTENT), 'wrong ORZ1 envelope')
        self.inflate = zlib.decompressobj()
        self.cursor = 0
        self.body = sha256()

    def read(self, count):
        require(0 <= count <= CHUNK*40 and self.cursor+count <= EXTENT, 'archive extent')
        data = bytearray()
        while len(data) < count:
            src = self.inflate.unconsumed_tail or self.file.read(32768)
            require(src and not self.inflate.eof, 'short ORZ1')
            data.extend(self.inflate.decompress(src, count-len(data)))
        self.body.update(data)
        self.cursor += count
        return data

    def until(self, end):
        require(self.cursor <= end <= EXTENT, 'wrong part order')
        while self.cursor < end:
            yield self.read(min(end-self.cursor, 262144))

    def finish(self):
        d = self.inflate
        while not d.eof:
            chunk = d.unconsumed_tail or self.file.read(32768)
            require(chunk and not d.decompress(chunk, 1), 'truncated or extended ORZ1')
        require(self.cursor == EXTENT and not d.unused_data and not self.file.read(1), 'trailing bytes')
        return self.body.hexdigest()


def identify(source):
    with source.open('rb') as f:
        r = Reader(f)
        require(r.read(8) == struct.pack('<4sI', b'ORR2', 67), 'wrong ORR2 revision')
        for _ in r.until(HEAD_OFFSET-56):
            pass
        require(r.read(56) == struct.pack('<32s16sII', b'nell', b'head', CORNERS, 3),
                'unexpected Nell part')
        start = HEAD_OFFSET+40*CORNERS
        for _ in r.until(start):
            pass
        tags = b''.join(r.until(start+2*CORNERS//3))
        require(sha256(tags).hexdigest() == TAGS, 'wrong head topology or material order')
        for _ in r.until(EXTENT):
            pass
        code = r.finish()
        require(code in (PRIOR, FINAL), 'unregistered ORR2 body '+code)
        return code, np.frombuffer(tags, '<u2')


def revise(data, tags, original):
    rows = np.frombuffer(data, '<f4').reshape(-1, 10)
    ids = tags & 255
    selected = np.repeat((ids == 11) | (ids == 13), 3)
    require(len(rows) == len(selected), 'wrong corner extent')
    x, w, z = rows[:, :3].astype(float).T*10.
    w = abs(w)
    z += 32.  # HEAD_DROP_MM, cast records the fitted surface.
    near = selected & (w > 17.3) & (w < 23.) & (abs(z-1522.) < 6.) & (x > 75.4) & (x < 82.)
    at = np.flatnonzero(near)
    if not len(at):
        return 0
    p, back = np.unique(rows[at, :3], axis=0, return_inverse=True)
    # The original authoring points were in metres before float32 cm
    # export. Their stored weight differs by at most 1.81e-6 in this archive.
    p = p.astype(float)*10.
    source = np.array([complexion_mm(a, -b, c+32., outline=True)[2] for a,b,c in p])
    derived = np.array([complexion_mm(a, -b, c+32.)[2] for a,b,c in p])
    matte = derived.astype('<f4')[back]
    edit = (derived != source)[back]
    old = rows[at, 9]
    expected = source[back] if original else np.where(edit, matte, source[back])
    require(np.max(abs(old-expected)) <= .000002, 'mismatched source weights')
    require(np.all((matte >= 0) & (matte <= 1)), 'invalid derived weight')
    if not original:
        require(np.array_equal(matte[edit], old[edit]), 'stale recook')
        return 0
    changed = edit & (matte != old)
    rows[at[changed], 9] = matte[changed]
    return np.count_nonzero(changed)


def convert(source, output=None):
    require(not source.is_symlink() and source.is_file(), 'missing cast input')
    code, tags = identify(source)
    original = code == PRIOR
    if output is not None:
        require(original and not output.is_symlink() and not output.exists(),
                'expected original cast and a fresh output path')
    edited = 0
    after = sha256()
    pending = None
    target = None
    try:
        if output is not None:
            target = tempfile.NamedTemporaryFile(dir=output.parent, delete=False)
            pending = Path(target.name)
            encoder = zlib.compressobj(5)
        def emit(data):
            after.update(data)
            if target is not None:
                target.write(encoder.compress(data))
        with source.open('rb') as f:
            r = Reader(f)
            if target is not None:
                target.write(r.prefix)
            for data in r.until(HEAD_OFFSET):
                emit(data)
            for start in range(0, CORNERS, CHUNK):
                stop = min(start+CHUNK, CORNERS)
                data = r.read(40*(stop-start))
                edited += revise(data, tags[start//3:stop//3], original)
                emit(data)
            for data in r.until(EXTENT):
                emit(data)
            require(r.finish() == code, 'source changed while cooking')
        result = after.hexdigest()
        print('ORR2', code, '→', result, 'changed corner weights', edited)
        require(result == FINAL and edited == (0 if not original else 99249), 'unexpected derived body')
        if target is not None:
            target.write(encoder.flush())
            target.close()
            require(identify(pending)[0] == FINAL, 'recook readback')
            os.link(pending, output)
        return edited
    finally:
        if target is not None:
            target.close()
        if pending is not None:
            pending.unlink(missing_ok=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--write', type=Path, help='new path, never replaces the input')
    args = parser.parse_args()
    try:
        convert(args.source, args.write)
    except (OSError, ValueError, zlib.error) as e:
        raise SystemExit(f'{args.source}: {e}') from e
