"""Independent verification of the authored lower cut, corner finish and waist ornament.

All geometric indexing here uses ORR2 corners, before vertex welding. The
IDs in a split render vertex buffer are deliberately not part of the format.
"""
from hashlib import sha256
import json
import math
import struct
from uuid import UUID
import zlib


def demand(ok, reason):
    if not ok:
        raise ValueError(reason)


def expand(raw, start, limit, label):
    demand(len(raw) >= start + 5, 'truncated ' + label)
    size, = struct.unpack_from('<I', raw, start)
    demand(0 < size <= limit, 'unreasonable size in ' + label)
    reader = zlib.decompressobj()
    body = reader.decompress(memoryview(raw)[start + 4:], size + 1)
    demand(reader.eof and not reader.unused_data and len(body) == size,
           'wrong expansion or trailing bytes in ' + label)
    return body


def garment_parts(raw):
    if raw[:4] == b'ORZ1':
        raw = expand(raw, 4, 600_000_000, 'cast')
    demand(len(raw) >= 8 and raw[:4] == b'ORR2', 'missing ORR2')
    batches, = struct.unpack_from('<I', raw, 4)
    ids = {b'armL': 1, b'armR': 2, b'body': 3, b'legL': 5, b'legR': 6, b'skirt': 7}
    demand(0 < batches <= 1024, 'invalid cast inventory')
    pos, seen = 8, set()
    for _ in range(batches):
        asset, part, n, flags = struct.unpack_from('<32s16sII', raw, pos)
        base = pos + 56
        demand(0 < n <= 6_000_000 and n % 3 == 0 and flags <= 3, 'invalid cast section')
        tags = base + 40*n
        pos = tags + (2*n//3 if flags & 1 else 0) + (8*n if flags & 2 else 0)
        demand(pos <= len(raw), 'truncated cast')
        key = ids.get(part.rstrip(b'\0'))
        if not key or asset.rstrip(b'\0') != b'nell':
            continue
        demand(flags & 1 and key not in seen, 'unlabelled or repeated panel')
        seen.add(key)
        selected = []
        for i, (tag,) in enumerate(struct.iter_unpack('<H', memoryview(raw)[tags:tags + 2*n//3])):
            if tag & 255 in (2, 3, 4):
                demand(key > 2 or tag >> 8 in (8, 9), 'detached sleeve')
                selected.append((tag, base + 120*i))
        demand(selected, 'empty garment')
        yield key, zlib.crc32(memoryview(raw)[base:pos]), selected, raw
    demand(pos == len(raw) and seen == set(ids.values()), 'orphaned cast bytes or omitted panel')


def envelope(raw, magic, identity):
    label = magic.decode()
    demand(len(raw) > 32, 'empty ' + label)
    tag, uid, a, b, digest = struct.unpack_from('<4s16sIII', raw)
    demand(tag == magic and uid == UUID(identity).bytes, 'stale identity ' + label)
    payload = memoryview(raw)[32:]
    demand(zlib.crc32(payload) == digest, 'bad checksum ' + label)
    return a, b, digest, payload


def cut(raw, reference, selected, cast):
    original, count, digest, moved = envelope(
        expand(raw, 0, 24_000_000, 'bias'), b'NB02', 'f36dbd2a-3391-4d5a-b070-ac8b40f56206')
    demand(original == reference and 0 < 28*count == len(moved), 'stale lower cut')
    prior, peak = -1, 0.
    for i, x, y, z, nx, ny, nz in struct.iter_unpack('<I6f', moved):
        demand(prior < i < 3*len(selected), 'unordered or missing lower corner')
        tag, first = selected[i//3]
        gap = math.dist((x, y, z), struct.unpack_from('<3f', cast, first + (i % 3)*40))
        demand(tag in (514, 515, 516, 1028) and gap < 9 and abs(math.hypot(nx, ny, nz)-1) < .001,
               'wrong lower layer, offset or normal')
        prior, peak = i, max(peak, gap)
    demand(peak > 1., 'missing lower contour')
    return count, digest


def seat(point):
    a, b = (-6.836404, 13.528646, 101.404312), (-7.507155, 11.746895, 102.200439)
    return int(math.dist(point, a) < .001) | (int(math.dist(point, b) < .001) << 1)


def ornament(raw):
    n, triangles, _, body = envelope(raw, b'NS01', '5cc3e952-7c3e-4bc2-9b93-5d36f06b5f2e')
    demand((n, triangles) == (1704, 3360) and len(body) == 36*n + 6*triangles, 'wrong sash layout')
    rows = list(struct.iter_unpack('<9f', body[:36*n]))
    tip = (-9.01, 14.19, 102.47)
    normal = (.26, .96, .07)
    anchors, nearest, used = 0, math.inf, set()
    for row in rows:
        p = row[:3]
        d = math.dist(p, tip)
        anchors |= seat(p)
        nearest = min(nearest, d)
        demand(d < 4 and sum((x-y)*u for x, y, u in zip(p, tip, normal)) <= .02*math.hypot(*normal)
               and abs(sum(x*x for x in row[3:6])-1) < .001 and 1 > row[6] > row[7] > row[8] > 0,
               'invalid sash relief, normal or pigment')
    demand(anchors == 3 and nearest < .04 and min(r[6] for r in rows) < .12
           and max(r[6] for r in rows) > .53, 'unseated or flat sash')
    for ids in struct.iter_unpack('<3H', body[36*n:]):
        demand(max(ids) < n, 'orphaned sash face')
        used.update(ids)
        a, b, c = (rows[i] for i in ids)
        u, v = ([p[i]-a[i] for i in range(3)] for p in (c, b))
        area = sum((u[i-2]*v[i-1]-u[i-1]*v[i-2])*(a[i+3]+b[i+3]+c[i+3]) for i in range(3))
        demand(area > 1.e-8, 'inverted sash face')
    demand(len(used) == n, 'unreferenced sash relief')
    return n

def sewing_key(root, cut_crc, profile):
    # The fitted cord crowns are baked by the same offline tool that
    # supplies the projection charts. Never guess this key from SF01.
    path = root / 'Saved/OrraMetal/NightCouching.nct'
    if not path.is_file():
        raise ValueError('missing fitted NightCouching.nct, run Art/nell_couching.py before the Yard transfer')
    raw = path.read_bytes()
    body = memoryview(raw)[64:]
    demand(len(body) >= 20 and sha256(body).digest() == raw[32:64], 'corrupt embroidery bake')
    version, key, n = struct.unpack_from('<4sII', body)
    demand((version, n) == (b'NCT4', 229800), 'wrong embroidery fit')
    after = 12 + 28*n
    nr, nc = struct.unpack_from('<II', body, after)
    demand(0 < nr <= nc <= n and len(body) == after + 8 + nr*32 + nc*4, 'wrong support count')
    press, cord, loose = (profile['values'][k] for k in ('pressMm', 'cordMm', 'looseMm'))
    demand(0 < cord < loose < press < 30, 'invalid stitch dimensions')
    geometry = struct.pack('<3f', press, cord, loose)
    return zlib.crc32(struct.pack('<II', cut_crc, key), zlib.crc32(geometry + b'FittedGrain2'))


def verify(root, source):
    """Check every bind against the actual raw cut, not just header counts."""
    inventory = json.loads((root / 'OrraMetal/Resources/ClothFinish.json').read_bytes())
    profile, = inventory['resources']
    demand(profile['id'] == 'Night', 'missing Night finish')
    source_id, count, _, body = envelope(source('nell_seams'), b'SF01', profile['uuid'])
    demand(count == 6, 'wrong number of garment cuts')
    at, total, seats = 0, 0, 0
    control = bytearray()
    for key, crc, selected, cast in garment_parts(source('cast')):
        part, checksum, n = struct.unpack_from('<III', body, at)
        at += 12
        demand((part, checksum, n) == (key, crc, len(selected)), 'stale SF01 cut ' + str(key))
        end = at + 36*n
        demand(end <= len(body), 'truncated garment samples')
        rgba = body[at:at + 12*n]
        demand(max(rgba[1::4]) > 0, 'missing cord relief')
        control.extend(rgba)
        chart = body[at + 12*n:end]
        lo, hi, left, right = math.inf, -math.inf, math.inf, -math.inf
        for u, v in struct.iter_unpack('<ff', chart):
            demand(abs(u) < 64 and abs(v) < 64, 'invalid garment rest coordinate')
            lo, hi = min(lo, u), max(hi, u)
            left, right = min(left, v), max(right, v)
        demand(lo < hi and left < right, 'collapsed Rest chart')
        if part == 7:
            bias_count, cut_crc = cut(source('nell_bias'), crc, selected, cast)
            for tag, src in selected:
                if tag == 771:
                    for i in range(3):
                        seats |= seat(struct.unpack_from('<3f', cast, src + 40*i))
            demand(seats == 3, 'unbound waist ornament')
        total += 3*n
        at = end
    demand(at == len(body), 'orphaned garment samples')
    demand(source_id == sewing_key(root, cut_crc, profile), 'stale finish binding')
    for k in range(4):
        samples = control[k::4]
        mean = sum(samples) / total
        variance = sum(i*i for i in samples) / total - mean*mean
        demand(max(samples) > 96 and variance > 64, 'frozen garment channel')
    demand(min(control) == 0, 'missing open material')
    return bias_count, total, ornament(source('nell_sash'))


def audit(root):
    base = root / 'AliceSlop/Content/Orra'
    return verify(root, lambda name: (base / (name + '.orra')).read_bytes())


def reject_damage(root, rejects):
    base = root / 'AliceSlop/Content/Orra'
    seam = (base / 'nell_seams.orra').read_bytes()
    sash = (base / 'nell_sash.orra').read_bytes()
    def substitute(label, raw):
        return lambda name: raw if name == label else (base / (name + '.orra')).read_bytes()
    def replace(raw, index, change):
        altered = bytearray(raw)
        struct.pack_into('<I', altered, index, change)
        struct.pack_into('<I', altered, 28, zlib.crc32(memoryview(altered)[32:]))
        return altered
    # Repair checksums after corruption to exercise the semantic tests.
    rejects('stale identity', ornament, sash[:17] + bytes([sash[17]^1]) + sash[18:])
    rejects('invalid sash relief', ornament, replace(sash, 32, 0x7fc00000))
    rejects('orphaned sash face', ornament, replace(sash, 32 + 36*1704, 0xffffffff))
    rejects('stale SF01 cut', verify, root, substitute('nell_seams', replace(seam, 36, 0)))
    n, = struct.unpack_from('<I', seam, 40)
    rejects('invalid garment rest coordinate', verify, root,
            substitute('nell_seams', replace(seam, 44 + 12*n, 0x7fc00000)))
    rejects('bad checksum', verify, root, substitute('nell_seams', seam[:-1]))
