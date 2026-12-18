#!/usr/bin/env python3
"""Check Nell's exports, runtime binding, active use, and final output.

    python3 Tools/check-nell-transfer.py --self-test strands walk hands
    python3 Tools/check-nell-transfer.py --require-neck performance
    python3 Tools/check-nell-transfer.py --strict walk hands listening

--strict fails on missing evidence. Historical captures without final mesh
telemetry report their limitations. Final comparisons probe selected vertices,
not every vertex, rendered pixel or simulation step. Frame timing and visual
comparisons belong to the dedicated Yard checks.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re
import runpy
import struct
import sys
import uuid
import zlib
import nell_garment

ROOT = Path(__file__).resolve().parents[1] / 'AliceSlop'
CLIPS = ('Strands', 'Walk', 'Hands', 'Performance', 'Listening')
EXPORTS = {'bias', 'seams', 'sash', 'groom', 'lock_field', 'drape', 'performance', 'neutral', 'tissue', 'digit_folds', 'membrane',
           'hand_chart', 'hands', 'glove_rest', 'glove_binding', 'glove_surface', 'neck', 'foot', 'hand_weather','cervical','yoke','yoke_turn','yoke_glove','tongue','skirt','skirt_glove','glove_compression','labial'}
# Final mesh indices, distinct from the active/static row permutation in NP01.
LANDMARKS = {95735: 70683, 68793: 34000, 180487: 20672, 23647: 18320}


def expect(label, actual, expected):
    if actual != expected:
        raise ValueError(f'{label}: expected {expected}, got {actual}')


def coverage(files):
    if EXPORTS - files:
        raise ValueError(f'missing Blender exports: {sorted(EXPORTS-files)}')
    if files - EXPORTS:
        raise ValueError(f'untracked Blender exports: {sorted(files-EXPORTS)}')


def varying(label, values, minimum=0.):
    if not values or not all(map(math.isfinite, values)) or max(values)-min(values) <= minimum:
        raise ValueError(f'{label}: missing, frozen or non-finite')


def weather(data, side):
    for field, values in zip(('Sebum', 'Retained rain', 'Drift'), zip(*struct.iter_unpack('<3f', data))):
        varying(side+' '+field, values, .01)
        if min(values)<0 or max(values)>1 or (field=='Sebum' and min(values)==0):
            raise ValueError(f'{side} {field}: invalid range')


def extras():
    f = File('membrane', b'NM01', True)
    skin, lip, end = f.ints(3)
    for offset, layout in ((skin,(95735,68784,134970,203754)), (lip,(68793,45172,86673,131841))):
        expect('membrane section', f.pos, offset)
        expect('membrane topology', f.ints(4), layout)
        total, n, triangles, edges = layout
        sites = list(struct.iter_unpack('<I68xi', f.take(76*n)))
        expect('unique membrane sites',len({v for v,_ in sites if v<total}), n)
        expect('shared lip edge',sum(b>=0 for _,b in sites),1554 if offset==lip else 0)
        f.skip(16*triangles+8*edges)
    expect('membrane length', f.pos, end)
    f.done()
    f = File('hand_weather', b'NW01')
    for side in 'LR':
        weather(f.take(20215*12), side)
    f.done()
    f = File('foot', b'NV01')
    for side in 'LR':
        f.skip(25*12)
        expect(side+' foot points', f.ints(1), (9664,))
        masks = list(struct.iter_unpack('<12f', f.take(9664*48)))
        for p in masks:
            if not all(map(math.isfinite, p)) or min(p[3:]) < 0 or max(p[3:]) > 1 or abs(sum(p[7:])-1.)>1.e-5:
                raise ValueError(f'{side} invalid plantar weights')
        for field, values in enumerate(list(zip(*masks))[3:]):
            varying(f'{side} foot mask {field}', values, .1)
    drives = list(struct.iter_unpack('<4f', f.take(80)))
    varying('toe extension gains', [v[0] for v in drives], .1)
    f.done()
    f = File('neck', b'NC01', True)
    expect('neck layout', f.ints(3), (95735, 8, 512))
    bind = f.take(12*95735)
    weights = list(struct.iter_unpack('<8H', f.take(16*95735)))
    f.done()
    if any(sum(row)!=512 for row in weights):
        raise ValueError('NC01 cervical and head weights do not sum to 1')
    support = [sum(w>0 for w in column) for column in zip(*weights)]
    expect('NC01 individual supports', support, [11606,14370,16099,17308,14395,8443,5225,83618])
    expect('NC01 flexible rows', sum(row[-1]<512 for row in weights), 18817)
    expect('complexion probe free from neck warp', weights[LANDMARKS[95735]][-1], 512)
    f=File('cervical',b'NC02',True)
    expect('NC02 offsets',f.ints(1),(95735,))
    offsets=list(struct.iter_unpack('<fff',f.take(95735*12)))
    f.done()
    if any(not math.isfinite(math.dist(x,(0,0,0))) or
           (max(map(abs,x))>1.e-5 and w[-1]==512) for x,w in zip(offsets,weights)):
        raise ValueError('NC02 offsets are invalid or touch rigid skull rows')
    if max(map(lambda x:math.dist(x,(0,0,0)),offsets))<1:
        raise ValueError('Missing cervical bind correction')
    for label,start,n in [('yoke',97,192),('yoke_turn',129,108),('yoke_glove',1,168)]:
        count=51557 if label=='yoke_glove' else 40653
        f=File(label,b'NY01',True)
        expect(label+' layout',f.ints(3),(count,start,n))
        cloth=f.take(count*12)
        if start==97:first=cloth
        elif first!=cloth[:len(first)]:raise ValueError('Incompatible bind for '+label)
        if len({hash(bytes(f.take(count*6))) for _ in range(n)})<n//2:
            raise ValueError('Frozen '+label+' shapes')
        f.done()
    return bind


class File:
    """Read one .orra at a time and check every count before skipping data."""
    def __init__(self, name, tag, compressed=False):
        self.name = name
        data = (ROOT / 'Content/Orra' / f'nell_{name}.orra').read_bytes()
        if compressed:
            size, = struct.unpack_from('<I', data)
            data = zlib.decompress(memoryview(data)[4:])
            expect(name + ' unpacked bytes', len(data), size)
        self.data = data
        self.pos = 0
        expect(name, self.take(4), tag)

    def take(self, size):
        start = self.pos
        self.skip(size)
        return self.data[start:self.pos]

    def skip(self, size):
        self.pos += size
        if size < 0 or self.pos > len(self.data):
            raise ValueError(f'{self.name}: invalid length near byte {self.pos}')

    def ints(self, n):
        return struct.unpack(f'<{n}I', self.take(n*4))

    def done(self):
        expect(self.name + ' trailing bytes', len(self.data) - self.pos, 0)
        self.data = None


def curve_codes(count):
    """Independent scalar lookup3 finalizer for Cycles hash_uint2_to_float(i, 0)."""
    def mix(x, y, k):
        return ((x ^ y) - ((y << k) | (y >> (32-k)))) & 0xffffffff
    for i in range(count):
        b = c = 0xdeadbeef + 21
        a = b+i
        c = mix(c, b, 14)
        a = mix(a, c, 11)
        b = mix(b, a, 25)
        c = mix(c, b, 16)
        a = mix(a, c, 4)
        b = mix(b, a, 14)
        c = mix(c, b, 24)
        # Cycles rounds to binary32 before normalizing by 2^32.
        single, = struct.unpack('<f', struct.pack('<f', c))
        yield round(single*65535./2**32)


def groom():
    f = File('groom', b'NG03', True)
    expect('groom sections', f.ints(1), (6,))
    for count in (95735, 4242, 4021, 2201, 180487, 416322):
        n, _ = f.ints(2)
        expect('groom vertices', n, count)
        f.skip(30*n)
    f.skip(180487+416322)  # cage visibility
    total = inner = 0
    codes = list(curve_codes(44640))
    for layer, size in [('drape', (41898, 1573050)), ('crown', (50744, 1913092)),
                        ('loose', (1928, 31830))]:
        if layer == 'loose':
            expect('loose points', f.ints(1), (31830,))
            f.skip(12*31830)
        n, knots = f.ints(2)
        expect(layer, (n, knots), size)
        paths = f.take(8*n)
        expect(layer + ' knot count', sum(paths[::8]), knots)
        if layer=='loose':
            expect('free / rooted strand lengths', paths[::8], bytes([28])*762+bytes([9])*(526+2*320))
            expect('root coverage', set(paths[4::8]), {0})
            expect('free / rooted explicit RGB', set(zip(paths[1::8],paths[2::8],paths[3::8])),
                   {(11,3,2),(15,5,3),(7,2,1),(20,7,3)})
        else:
            # The flyaways and the body of the hair are separate Curves
            # objects, so each restarts at index zero, before LOD selection.
            split = 5123 if layer == 'drape' else 6104
            for j, (code, shader, loose) in enumerate(struct.iter_unpack('<xHB3xB', paths)):
                flyaway = j < split
                expected = (codes[j if flyaway else j-split], 254 if flyaway else 255, int(flyaway))
                expect(f'{layer} shaft {j}', (code, shader, loose), expected)
        tiers = Counter(paths[4::8])
        expect(layer + ' valid tiers', sum(tiers[k] for k in range(3)), n)
        inner += tiers[2]
        total += n
        f.skip(36*knots)
    f.done()
    expect('groom (total, inner)', (total, inner), (94570, 68791))

    f = File('drape', b'ND01')
    expect('guides, stations, bones, colliders', f.ints(4), (1103, 31640, 5, 15))
    gravity = struct.unpack('<9f', f.take(36))[-3:]
    expect('drape gravity', tuple(round(x,3) for x in gravity), (0., 0., -9.81))
    f.skip(5*12 + 15*28)
    points = moving = 0
    for _ in range(1103):
        n, root, tip, _ = f.ints(4)
        if not 2 <= root < n-tip <= 128:
            raise ValueError('invalid root or tip pin count')
        points += n
        moving += n-root-tip
        knots = list(struct.iter_unpack('<10f', f.take(40*n)))
        if any(p[3]<=0 or not all(map(math.isfinite, p)) for p in knots):
            raise ValueError('drape guide has invalid radius, position or velocity')
        for start, end in zip(knots, knots[1:]):
            length = math.dist(start[:3], end[:3])
            if length<=0 or abs(length-math.dist(start[4:7], end[4:7]))>.001:
                raise ValueError('drape guide collapsed or overstretched')
    expect('drape (points, moving)', (points, moving), (31640, 21929))
    for size in [(180487, 101368), (416322, 26017), (21336, 15542)]:
        expect('drape attachment rows', f.ints(2), size)
        f.skip(size[1]*20)
    f.done()
    return total, inner


def sampled(name, first, frames, sections, probes=None, neck=None, static_labels=()):
    f = File(name, b'NP01', True)
    expect(name + ' timeline', f.ints(3), (first, frames, len(sections)))
    rows = 0
    for label, count, tracked, moving in sections:
        size, active, fixed = f.ints(3)
        n = active + fixed
        expect(name + ' ' + label, (size, n, active), (count, tracked, moving))
        rows += n
        indices = struct.unpack(f'<{n}I', f.take(4*n))
        if len(set(indices))!=n or max(indices)>=count:
            raise ValueError(f'{name} {label}: duplicate or invalid mesh indices')
        bind = f.take(12*n)
        if neck is not None and label=='complexion':
            if any(bind[12*i:12*i+12]!=neck[12*v:12*v+12] for i,v in enumerate(indices)):
                raise ValueError(f'{name}: neck bind differs from complexion')
        f.skip(6*fixed)
        if active:
            # Check actual sample content independently of the moving count.
            data = memoryview(f.data)[f.pos:f.pos+6*active*frames]
            if label not in static_labels and not any(data[:6*active]!=data[t*6*active:(t+1)*6*active] for t in (frames//2,frames-1)):
                raise ValueError(f'{name} {label}: active data frozen')
            if probes is not None and count in LANDMARKS:
                row = indices.index(LANDMARKS[count])
                if row>=active:
                    raise ValueError(f'{label}: moving landmark reassigned to static')
                rest = struct.unpack_from('<3f', bind, 12*row)
                points = []
                for t in range(frames):
                    d = struct.unpack_from('<3h', data, 6*(row+t*active))
                    points.append(tuple(r+.0005*v for r,v in zip(rest,d)))
                varying(label+' source displacement', [math.dist(p,points[0]) for p in points], .001)
                probes[count] = points
            del data
        f.skip(6*frames*active)
    f.done()
    return rows


def labial(data=None):
    profile = json.loads((ROOT.parent / 'OrraMetal/Resources/LipStriae.json').read_text())['resources'][0]
    expected_uuid = uuid.UUID(profile['uuid']).bytes
    vals = profile['values']
    if data is None:
        data = (ROOT / 'Content/Orra/nell_labial.orra').read_bytes()
    if len(data) < 120 or data[:4] != b'NLF2':
        raise ValueError('labial: invalid NLF2 header')
    expect('labial CRC32', zlib.crc32(data) & 0xffffffff, int(vals['assetCrc']))
    expect('labial resource UUID', data[4:20], expected_uuid)
    points, = struct.unpack_from('<I', data, 116)
    expect('labial site count', points, int(vals['points']))
    expect('labial byte size', len(data), 120 + 40 * points)
    prior = -1
    lip_verts = 68793
    for k in range(points):
        vid, ax, ay, az, dx, dy, dz, s0, s1, s2, s3, conf = struct.unpack_from('<I3f3h4IH', data, 120 + 40 * k)
        if vid <= prior or vid >= lip_verts:
            raise ValueError(f'labial: stale or out-of-order lip vertex {vid}')
        prior = vid
        if not (math.isfinite(ax) and math.isfinite(ay) and math.isfinite(az)):
            raise ValueError(f'labial: non-finite anchor on site {k}')
        d2 = (dx / 40000.) ** 2 + (dy / 40000.) ** 2 + (dz / 40000.) ** 2
        if not (0. < d2 < .0001):
            raise ValueError(f'labial: out-of-range relief displacement on site {k}')
        if any(s >= lip_verts or s == vid for s in (s0, s1, s2, s3)):
            raise ValueError(f'labial: invalid strain support on site {k}')
        if conf <= 0:
            raise ValueError(f'labial: missing tissue direction confidence on site {k}')
    return points


def inventory():
    coverage({p.stem[5:] for p in (ROOT/'Content/Orra').glob('nell_*.orra')})
    labial_sites = labial()
    print(f'Lip striae NLF2 {labial_sites} relief sites verified against LipStriae resource')
    bias, seams, sash = nell_garment.audit(ROOT.parent)
    print(f'Night garment NB02 {bias} moved corners, SF01 {seams} seams and NS01 {sash} sites')
    f=File('tongue',b'NT01',True)
    expect('tongue header',f.ints(4),(1738,10416,97,192))
    expect('tongue index checksum',zlib.crc32(f.take(10416*4)),3011107869)
    f.skip(3*1738*12)
    jaw,tip=zip(*struct.iter_unpack('<2f',f.take(192*8)))
    varying('tongue jaw',jaw)
    f.done()
    for clip, start, count in [('skirt',97,192),('skirt_glove',1,1)]:
        f=File(clip,b'NS01',True)
        expect(clip+' header',f.ints(3),(111785,start,count))
        f.skip(111785*12)
        expect(clip+' pose count',len({zlib.crc32(f.take(111785*6)) for _ in range(count)}),count)
        f.done()
    f=File('glove_compression',b'NK01')
    expect('Glove compression layout',f.ints(3),(2,169,20215))
    for side in ('L','R'):
        poses = [f.take(20215*2) for _ in range(169)]
        expect(side+' NK01 evaluated poses',len({zlib.crc32(p) for p in poses[1:]}),166 if side=='L' else 1)
    f.done()
    neck = extras()
    probes = {}
    hair = groom()
    locks = File('lock_field', b'NL01', True)
    for n, crc in ((180487, 0x1c6f482f), (416322, 0xabc5c0a3)):
        expect('lock field rows', locks.ints(1), (n,))
        expect('lock field coordinates', zlib.crc32(locks.take(12*n)), crc)
    locks.done()
    face = [('complexion', 95735, 95735, 67187), ('lips', 68793, 68793, 68793),
            ('brows and lashes', 180487, 34234, 34202), ('skin', 4242, 4242, 0),
            ('cornea', 23647, 23647, 23647)]
    rows = sampled('performance', 97, 192, face, probes, neck)
    sampled('neutral', 0, 1, [(label, n, k, 0) for label, n, k, _ in face], neck=neck)
    expected = [f'NIGHT fitted {rows} vertices across 5 sections x 192 frames',
                'GROOM NL01 562575 lock rows, 34234 facial rows',
                'GROOM fitted six sections with Night Turn curves',
                'GROOM NG03 81415 ramp 32311 coordinates 11227 flyaways']
    f = File('tissue', b'NTF5')
    for size, offsets in [(95735, 414389), (68793, 853419), (180487, 46331)]:
        expect('tissue', f.ints(2), (size, 33))
        count = 0
        for _ in range(33):
            n, = f.ints(1)
            count += n
            f.skip(n*28)
        expect('tissue offsets', count, offsets)
        expected.append(f'TISSUE verified 33 layers on {size} vertices')
    f.done()
    f = File('digit_folds', b'NF01')
    for side in 'LR':
        fields = list(zip(*struct.iter_unpack('<12f', f.take(20215*48))))
        for i,(distance,amplitude) in enumerate(zip(fields[:6],fields[6:])):
            varying(f'{side} fold amplitude {i}', amplitude, .1)
            varying(f'{side} fold distance {i}', distance)
            if min(distance)>=0 or max(distance)<=0 or min(amplitude)<0:
                raise ValueError(f'{side} invalid fold profile {i}')
    f.done()
    f = File('hand_chart', b'HC01')
    corners = 0
    for side in 'LR':
        n, = f.ints(1)
        expect(side + ' chart corners', n, 120180)
        corners += n
        f.skip(n*36)
    f.done()
    expected.append(f'HANDS: two HC01 Rest charts, {corners} corners')
    f = File('hands', b'NH01', True)
    for size in (185412, 197724):
        expect('cast arm, hand, triangles', f.ints(3), (size, 89465, 177380))
        f.skip(89465*21 + 177380*14)
    f.done()
    expected.append('HANDS: fitted Night arms L=224681 R=236993')
    f = File('glove_rest', b'GR01', True)
    for side,indices,uv in [('L',0xb12ece12,0x7da5e6de),('R',0xcf285f13,0x7f0e3b51)]:
        expect(side+' leather seams', f.ints(3), (411960,indices,uv))
        expect(side+' leather chart', zlib.crc32(f.take(411960*8)),uv)
        expected.append(f'HANDS GR01 arm{side} 411960 corners {indices:08x} {uv:08x}')
    f.done()
    f = File('glove_binding', b'NG01', True)
    for side, deltas in [('L', 67387), ('R', 66703)]:
        expect(side + ' glove binding', f.ints(2), (89465, deltas))
        f.skip(89465*20 + deltas*14)
        expected.append(f'GLOVE: arm{side} matched 89465 Night vertices')
    f.done()
    # R hand holds one pose in the Glove study; Art/Maya/nail_motion.py promotes its 46
    # nail-return positions and 107 one-ring normals (14 + 107 = 121) into NP01 active rows.
    channels = [('L xyz', 73231), ('R xyz', 46), ('L normal', 81360), ('R normal', 121)]
    sampled('glove_surface', 0, 169, [(k, 89465, 89465, n) for k, n in channels], static_labels=('R xyz',))
    for i in range(2):
        expected.append(f'GLOVE SURFACE hand {i} fitted 89465 rows, {channels[i][1]} positions '
                        f'and {channels[i+2][1]} normals moving')
    for vertices, points, triangles in [(95735, 95169, 188586), (68793, 68458, 135346),
            (22037, 18600, 37180), (22069, 18600, 37180),
            (71255, 69250, 137320), (71255, 69250, 137320)]:
        expected.append(f'STRAIN {vertices} vertices, {points} shared points, '
                        f'{triangles} valid triangles, 0 degenerate')
    for n, added, tris in [(22037, 70096, 170414), (22069, 71435, 173064)]:
        expected.append(f'HINGE {n} base + {added} new vertices, {tris} triangles')
    return hair, expected, probes


def records(log, tag, width):
    rows = [tuple(map(float, raw.split())) for raw in re.findall(r'\bYARD_'+tag+r' (.*)', log)]
    if any(len(r)!=width or not all(map(math.isfinite,r)) for r in rows):
        raise ValueError(f'{tag} telemetry invalid')
    return rows


# The performance checker independently evaluates FOrraNightCurve's
# Steffen cubic in Bezier form.
interpolate = runpy.run_path(str(Path(__file__).with_name('check-yard-performance.py')))['interpolate']


def reference(points, frame):
    if not 97. <= frame <= 288.:
        raise ValueError(f'NP01 frame outside take: {frame}')
    i = int(frame)-97
    t = frame-97-i
    if t == 0.:
        return points[i]

    # OrraNightSurface::Pose evaluates each coordinate independently.
    # Duplicating the first/last keys gives zero end slopes on holds.
    axes = zip(points[max(0, i-1)], points[i], points[i+1], points[min(i+2, len(points)-1)])
    return tuple(interpolate(*axis, t) for axis in axes)


def verify_final(rows, probes, gaze=()):
    # Published mesh positions, after all per-section modifications. Read the
    # signed NP01 samples directly instead of reusing the engine's interpolator.
    seen = {count:[] for count in LANDMARKS}
    worst = 0.
    for frame, count, vertex, *point in rows:
        if count not in LANDMARKS or vertex!=LANDMARKS[count]:
            raise ValueError(f'unexpected final landmark {count}/{vertex}')
        error = math.dist(reference(probes[count],frame),point)
        if error>.00025:
            raise ValueError(f'final mesh override at frame {frame} section {count:g} '
                             f'point {vertex:g}: {error*10:.5f} mm from NP01')
        worst = max(worst,error)
        seen[count].append(frame)
    first = seen[95735]
    if len(set(first))<3 or any(values!=first for values in seen.values()):
        raise ValueError(f'missing or static final mesh evidence { {k:len(v) for k,v in seen.items()} }')
    # Use the same threshold as the published-section probe. The pose
    # weight is recorded to eight decimal places, including crossfades.
    if gaze:
        expected = [r[1] for r in gaze if r[2]>=.99999]
        if not expected or len(first)!=len(expected):
            raise ValueError(f'published sample count {len(first)} for {len(expected)} active poses')
        for i,(t,s) in enumerate(zip(first,expected)):
            if abs(t-s)>.00051:
                raise ValueError(f'landmark time mismatch at sample {i}: {t} vs {s}')
    return f'4 published landmarks at {len(set(first))} source times, max {worst*10:.5f} mm'


def verify_hair(rows):
    # These are the actual simulated stations, including secondary locks.
    for column,name in [(2,'contacts'), (3,'speed'), (4,'tip X'), (7,'knot'), (8,'temple tip')]:
        varying('hair '+name, [r[column] for r in rows])
    if min(r[2] for r in rows)<0 or max(r[1] for r in rows)>.1:
        raise ValueError('hair contacts/stretch outside simulation limits')
    return f'{len(rows)} guide samples'


def verify_feet(rows, tread):
    for limb in (2,3):
        trace = [r for r in rows if r[1]==limb]
        sole = [r for r in tread if r[1]==limb]
        for col,name in [(2,'heel load'), (12,'arch height'), (14,'hallux angle'),
                         (18,'fifth toe angle'), (21,'loaded tread displacement')]:
            varying(f'foot {limb} '+name, [r[col] for r in trace])
        for col in (2,3):
            varying(f'foot {limb} sole region {col}', [r[col] for r in sole], .1)
        expect('loaded and published foot times', {r[0] for r in trace}, {r[0] for r in sole})
    return f'{len(rows)} articulated boot samples'


def verify_folds(log):
    rows = re.findall(r'ORRA FOLD (\d+) triangles, peak ([\d.]+) mm, (\d+) spans '
                      r'press ([\d.]+) pull ([\d.]+)', log)
    for triangles,peak,spans,press,pull in rows:
        if min(int(triangles),int(spans))<=0 or not 0<float(peak)<1 or not 0<=min(float(press),float(pull)):
            raise ValueError('bad glove strain sample')
    varying('hand fold depth', [float(r[1]) for r in rows], .005)
    for i in (3,4):
        if max(float(r[i]) for r in rows)<=0:
            raise ValueError('missing hand compression or stretch')
    return f'{len(rows)} evaluated fold samples'


def check(label, log, source, require_neck=False, strict=False):
    (total, inner), expected, probes = source
    problem = re.search(r'^.*(?:Retaining (?:fitted )?cast hair|Using procedural face|'
                        r'retained digit rig|retaining fallback skin|Nell tissue topology changed|'
                        r'retaining analytic weights|using uniform exposure|kept original arms|'
                        r'Failed to compile Material|LogTemp: Error:|Ensure condition failed:|'
                        r'NaNs found on Bounds|Fatal error:).*$', log, re.M | re.I)
    if problem:
        raise ValueError(problem[0])
    loads = Counter(re.findall(r'LogTemp: Display: ORRA (.+)$', log, re.M))
    for token, count in Counter(expected).items():
        expect(token + ' occurrences', loads[token], count)
    batches = re.findall(r'ORRA FIBRES (\d+) fixed / (\d+) active / (\d+) close curves', log)
    expect('fibre batch records', len(batches), 1)
    base = sum(map(int, batches[0]))
    expect('base curve count', base, total-inner)
    events = re.findall(r'ORRA PORTRAIT HAIR (enabled|hidden) (\d+) inner curves, (\d+) total', log)
    for action, n, count in events:
        expect(action + ' inner / total curves', (int(n), int(count)), (inner, total))
    if label in ('Strands', 'Performance','Listening') and not any(e[0]=='enabled' for e in events):
        raise ValueError(f'missing portrait activation: {inner} inner curves absent')
    summary = f'{label}: {len(expected)} transfer records, {base} base curves, {len(events)} portrait events'
    if require_neck or strict or 'ORRA NECK fitted' in log:
        neck = re.findall(r'ORRA NECK fitted (\d+) rows, (\d+) flexible, (\d+) head-only, '
                          r'(\d+) analytic-only, (\d+) newly recruited, (\d+) segments', log)
        expect('neck transfer records', len(neck), 1)
        rows, flexible, head, analytic, recruited, segments = map(int, neck[0])
        expect('neck rows and segments', (rows, segments), (95735, 7))
        expect('neck fit vs NC01 and legacy gate', (flexible,head,analytic,recruited),
               (18817,76918,0,2730))
        summary += f', neck {flexible} flexible / {rows} rows on {segments} segments'
    else:
        summary += ', no NC01 evidence'
    for group, tokens in [
        ('NW01',[f'HAND WEATHER NW01 hand {i} fitted 20215 rows' for i in (0,1)]),
        ('NV01',[f'FOOT: leg{side} NV01 9664 points, {n} tread samples' for side,n in [('L',2618),('R',2619)]]),
        ('ORAL',['ORAL 2592 dental samples, 68793 lip vertices'])]:
        if strict or group in log:
            for token in tokens:
                expect(token+' occurrences', loads[token], 1)
            summary += ', '+group
        else:
            summary += ', no '+group+' evidence'
    hair = records(log,'HAIR',9)
    if strict or hair:
        summary += ', '+verify_hair(hair)
    else:
        summary += ', guide motion unverified'
    # The camera warmup traverses a subset of the same expressions. Only
    # compare published data after the take starts, even on a repeated run.
    start = re.search(r'\bYARD_LOOK \d+ ', log)
    if strict and not start:
        raise ValueError(f'{label}: missing captured YARD_LOOK timeline')
    capture = log[start.start():] if start else log
    final = records(capture,'FINAL',6)
    if strict:
        expect('NT01 fitted',sum(n for k,n in loads.items() if re.fullmatch(r'TONGUE 1738 vertices 10416 indices 192 poses slot [0-9]+',k)),1)
        expect('NS01 fitted',loads['SKIRT 111785 sites, %d poses, layers 57340 36694 7752 2814 3950 3235' % (1 if label=='Hands' else 192)],1)
        expect('NC02 fitted',loads['CERVICAL NC02 95735 bind offsets'],1)
        expect('NY01 fitted',loads['YOKE 51557/51557 sites, 168 poses' if label=='Hands' else 'YOKE 40653/40653 sites, %d poses' % (108 if label=='Strands' else 192)],1)
        count = dict(Walk=720, Listening=720, Strands=300, Performance=1200, Hands=420)[label]
        for tag, size in [('VIEW',8), ('REST',38), ('LOOK',14), ('HAIR',9)]:
            ids = [r[0] for r in records(capture if tag=='LOOK' else log,tag,size)]
            if len(ids)!=count or any(i!=k for k,i in enumerate(ids)):
                raise ValueError(f'{label} incomplete or reordered {tag} timeline, {len(ids)}/{count}')
    if strict or final:
        summary += ', '+verify_final(final,probes,records(capture,'LOOK',14))
    else:
        summary += ', final mesh unverified'
    if label=='Walk' and (strict or 'YARD_FOOT ' in log):
        summary += ', '+verify_feet(records(log,'FOOT',22), records(log,'TREAD',7))
    if label=='Hands':
        if strict or ' spans press ' in log:
            summary += ', '+verify_folds(log)
        else:
            summary += ', folds unverified'
    return summary


def read(label):
    return (ROOT / 'Saved' / f'NellYard{label}.log').read_text(errors='replace')


def self_test(source):
    def rejects(hint, test, *args):
        try:
            test(*args)
        except ValueError as exc:
            if hint not in str(exc):
                raise
            print('Negative control rejected:', exc)
        else:
            raise ValueError(f'negative control passed: {hint}')

    nell_garment.reject_damage(ROOT.parent, rejects)
    # Independent NP01 subframe fixtures. The axes exercise a smooth run,
    # a hold and reversal, and a large step with a bounded incoming slope.
    keys = [(0., 0., 0.), (1., 1., 1.), (3., 1., 9.)] + [(4., 0., 10.)]*189
    expect('NP01 exact key', reference(keys, 98.), keys[1])
    expect('NP01 entry slopes', reference(keys, 97.5), (.3125, .5, .25))
    expect('NP01 shared slopes', reference(keys, 98.5), (2., 1., 5.))
    expect('NP01 reversed exit', reference(keys[::-1], 287.5), (.3125, .5, .25))
    expect('NP01 end key', reference(keys, 288.), keys[-1])

    raw_log = read('Strands')
    # Build an in-memory log fixture aligned to the current asset inventory so --self-test
    # tests rejection paths independently of whether Saved/NellYardStrands.log has been recaptured.
    log = re.sub(
        r'ORRA GLOVE SURFACE hand 1 fitted 89465 rows, \d+ positions and \d+ normals moving',
        'ORRA GLOVE SURFACE hand 1 fitted 89465 rows, 46 positions and 121 normals moving',
        raw_log,
        count=1,
    )
    check('Strands', log, source)
    stale_glove = log.replace(
        'ORRA GLOVE SURFACE hand 1 fitted 89465 rows, 46 positions and 121 normals moving',
        'ORRA GLOVE SURFACE hand 1 fitted 89465 rows, 0 positions and 14 normals moving',
        1,
    )
    rejects('GLOVE SURFACE hand 1', check, 'Strands', stale_glove, source)
    # Remove the extra tier while preserving *all* successful base-load records.
    dropped = re.sub(r'^.*ORRA PORTRAIT HAIR enabled .*$', '', log, flags=re.M)
    rejects('68791 inner curves absent', check, 'Strands', dropped, source)
    rejects('untracked', coverage, EXPORTS | {'new_unwired_layer'})
    rejects('missing Blender exports', coverage, EXPORTS - {'foot'})
    labial_bad = bytearray((ROOT / 'Content/Orra/nell_labial.orra').read_bytes())
    labial_bad[-1] ^= 0x5A
    rejects('labial CRC32', labial, bytes(labial_bad))
    rejects('Retained rain', weather, struct.pack('<6f', .05,0.,.01, .1,0.,.05), 'L')
    frozen = [r[:8]+(0.,) for r in records(log,'HAIR',9)]
    rejects('hair temple tip', verify_hair, frozen)
    rejects('hand fold depth', verify_folds,
            'ORRA FOLD 63709 triangles, peak 0.24 mm, 7459 spans press 0.7 pull 0.8\n'*4)
    rejects('loaded tread displacement', verify_feet,
            [(i,2)+tuple([float(i)]*19)+(0.,) for i in range(3)], [])
    probes = source[2]
    final = [(time,key,idx,*reference(probes[key],time)) for time in (97.,158.5,288.)
             for key,idx in LANDMARKS.items()]
    verify_final(final,probes)
    # Simulate a late overwrite of just the vermilion position. All sections,
    # times and import records still exist and every other point is correct.
    lost = [r[:3]+probes[68793][0] if r[1]==68793 else r for r in final]
    rejects('final mesh override', verify_final, lost, probes)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets-only', action='store_true', help='check the complete source package before loading the Yard')
    parser.add_argument('--self-test', action='store_true', help='exercise rejection paths in memory')
    parser.add_argument('--require-neck', action='store_true', help='require the seven-segment neck fit in each selected log')
    parser.add_argument('--strict', action='store_true', help='require current bindings and runtime output evidence')
    parser.add_argument('clips', nargs='*', type=str.title, metavar='CLIP', help=', '.join(CLIPS))
    args = parser.parse_args()
    if set(args.clips) - set(CLIPS):
        parser.error('expected one or more of ' + ', '.join(CLIPS))
    try:
        source = inventory()
        print(f'Verified {len(EXPORTS)} exports including 94,570 curves, 1,103 guides, 68,793 lip rows and 2 fitted hands')
        if args.self_test:
            self_test(source)
        if args.assets_only:sys.exit(0)
        defaults = ('Walk','Hands','Listening') if args.strict else CLIPS[:-1]
        for clip in args.clips or (() if args.self_test else defaults):
            print(check(clip, read(clip), source, args.require_neck, args.strict))
    except (ValueError, OSError, zlib.error, struct.error) as exc:
        sys.exit(f'Nell transfer check failed: {exc}')
