"""Cook small-scale vermilion relief from Nell's original signed NM01 fold field.

Read-only with --check. No DCC, animation, cached motion or frame inputs.
The ordinary NP01 take already contains the primary displacement. Only the
residual about a local surface average is transferred to the fitted shape.
Requires Python 3 and NumPy. All calculations are in mm until serialization.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import uuid
import zlib
import numpy as np

ROOT = Path(__file__).resolve().parents[4]
ART = ROOT / 'AliceSlop/Content/Orra'
RESOURCES = ROOT / 'OrraMetal/Resources'
PROFILE = RESOURCES / 'LipStriae.json'
OUTPUT = ART / 'nell_labial.orra'
ROW = np.dtype([('site','<u4'), ('point','<f4',3), ('change','<i2',3), ('support','<u4',4), ('weight','<u2')])
HEADER = struct.Struct('<4s16s32s32s32sI')
QUANTA_PER_MM = 4000.


def check(test, reason):
    if not test:
        raise ValueError(reason)


def ramp(a, b, x):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


def source(path, expected):
    check(path.is_file() and not path.is_symlink() and path.stat().st_size < 1 << 24,
          f'{path} requires the resolved NM01 source')
    b = path.read_bytes()
    check(len(b) > 8 and struct.unpack_from('<I', b)[0] == 14891752, f'{path} wrong extent')
    stream = zlib.decompressobj()
    data = stream.decompress(b[4:], 14891753)
    check(stream.eof and not stream.unused_data and len(data) == 14891752 and
          zlib.crc32(data) == expected, f'{path} stale or truncated NM01 tissue')
    tag, first, start, stop = struct.unpack_from('<4siii', data)
    check((tag,first,start,stop) == (b'NM01',16,9017168,len(data)), 'NM01 layer order')
    total, count, nfaces, nedges = struct.unpack_from('<4i', data, start)
    check((total,count,nfaces,nedges) == (68793,45172,86673,131841), 'NM01 vermilion topology')
    field = np.frombuffer(data,'<f4',19*count,start+16).reshape(count,19)
    ids = field.view('<i4')[:,0]
    border = field.view('<i4')[:,18]
    check((np.diff(ids) > 0).all() and ids[0] >= 0 and ids[-1] < total and
          np.count_nonzero(border >= 0) == 1554 and not field[border >= 0,17].any() and
          np.count_nonzero(field[:,17]) == 27919, 'NM01 source, lip seam or missing primary folds')
    base = start + 16 + 76*count
    faces = np.frombuffer(data,'<i4',4*nfaces,base).reshape(nfaces,4)[:,:3]
    edges = np.frombuffer(data,'<i4',2*nedges,base+nfaces*16).reshape(nedges,2)
    for table in (faces,edges):
        check(table.min() >= 0 and table.max() < count, 'NM01 connectivity')
    return field, faces, edges, hashlib.sha256(b).digest()


def unit(v):
    return v/np.maximum(1.e-14,np.linalg.norm(v,axis=1))[:,None]


def nearest_gauge(p, side, normal, roots, direction, radius):
    """One real sample on this sheet. The bins bound the search, not the result."""
    pitch = radius
    target = p[roots]+radius*direction
    def cell(v):
        q = np.floor(v/pitch).astype(np.int64)
        check((abs(q) < 8190).all(), 'Tissue chart outside binding space')
        return q[:,0]+(q[:,1]<<15)+(q[:,2]<<30)
    labels = cell(p)
    order = np.argsort(labels,kind='stable')
    labels = labels[order]
    boxes = cell(target)
    best = np.full(len(boxes),1.e10)
    vertex = np.full(len(boxes),-1,dtype=int)
    for i in (-1,0,1):
        for j in (-1,0,1):
            for k in (-1,0,1):
                address = boxes + i + (j<<15) + (k<<30)
                a,b = np.searchsorted(labels,address),np.searchsorted(labels,address,side='right')
                hits = np.flatnonzero(a!=b)
                if not len(hits):
                    continue
                length = (b-a)[hits]
                first = length.cumsum()-length
                where = np.repeat(hits,length)
                start = np.repeat(a[hits]-first,length)
                other = order[start+np.arange(len(start))]
                here = roots[where]
                v = p[other]-p[here]
                u = np.sum(v*direction[where],axis=1)
                length2 = np.sum(v*v,axis=1)
                eligible = ((u>.42*radius)&(u<1.65*radius)&(u*u>.68*length2)&
                            (side[other]==side[here])&
                            (np.sum(normal[here]*normal[other],axis=1)>.32))
                # Prefer a slightly longer/shorter sample to skewing the direction.
                err = np.where(eligible, (u-radius)**2+1.8*(length2-u*u),1.e11)
                low = np.minimum.reduceat(err,first)
                same = np.where(err==np.repeat(low,length),other,len(p))
                use = low < best[hits]
                vertex[hits[use]] = np.minimum.reduceat(same,first)[use]
                best[hits[use]] = low[use]
    return vertex


def directions(p, faces, normal, primary, diffuse):
    # Average the gradient *dyad*. Directly averaging slopes erases a
    # furrow at its very bottom, where its two flanks oppose each other.
    p0,p1,p2 = p[faces].transpose(1,0,2)
    normals = unit(np.cross(p1-p0,p2-p0))
    f0,f1,f2 = primary[faces].T
    twice = np.cross(normals, (f1-f0)[:,None]*(p0-p2)+(f2-f0)[:,None]*(p1-p0))
    axes = unit(np.cross(normal, np.array([0.,0.,1.])))
    other = np.cross(normal,axes)
    magnitude = np.linalg.norm(np.cross(p1-p0,p2-p0),axis=1)
    grad = np.zeros_like(p)
    weight = np.zeros(len(p))
    for k in faces.T:
        np.add.at(grad,k,twice)
        np.add.at(weight,k,magnitude)
    grad /= np.maximum(weight,1.e-12)[:,None]
    x,y = (np.sum(grad*v,axis=1) for v in (axes,other))
    a,b,c = x*x,x*y,y*y
    for _ in range(5):
        a,b,c = diffuse(a),diffuse(b),diffuse(c)
    theta = .5*np.arctan2(2.*b,a-c)
    coherence = np.clip(np.hypot(a-c,2.*b)/np.maximum(a+c,1.e-9),0.,1.)
    axis = unit(axes*np.cos(theta)[:,None]+other*np.sin(theta)[:,None])
    return axis,coherence


def bind_gauges(p, normal, axis, coherence, side, roots, radius):
    check(.40 <= radius <= .90, 'Invalid transverse gauge distance')
    row_axis = axis[roots]
    along = np.cross(normal[roots],row_axis)
    # Incomplete or collapsed charts cannot silently keep static relief.
    anchors = np.column_stack([nearest_gauge(p,side,normal,roots,d,radius)
                               for d in (-row_axis,row_axis,-along,along)])
    valid = (anchors>=0).all(axis=1)
    axes = p[anchors]
    u = axes[:,1]-axes[:,0]
    v = axes[:,3]-axes[:,2]
    signed = np.sum(np.cross(unit(u),unit(v))*normal[roots],axis=1)
    confidence = coherence[roots]*ramp(.47,.85,signed)*valid
    print('Gauge coverage',np.count_nonzero(confidence),len(roots),
          'missing',(~valid).sum(),'direction',np.percentile(coherence[roots],[1,50,99]),
          'normal',np.percentile(signed[valid],[0,1,50]))
    check(valid.all() and np.isfinite(confidence).all() and (confidence*65535.>.5).all(),
          'Detached or unmeasurable lip furrow')
    return anchors,confidence


def solve(field, faces, edges, profile, stations, turn):
    position = field[:,1:4].astype(float)*10.
    mobile = field[:,15].astype(float)
    thick = field[:,16].astype(float)*10.
    primary = field[:,17].astype(float)*10.
    border = field.view('<i4')[:,18]
    x,y,z = position.T
    lateral = abs(y)
    sites = [row['values'] for row in stations['resources']]

    def section(key):
        return np.interp(lateral, [row['stationMm'] for row in sites], [row[key] for row in sites])

    depth = x-.5*(section('lowerDepthMm')+section('upperDepthMm'))
    h = z-1488.-.5*(section('sillMm')+section('roofMm'))
    # Fitted neutral area and orientation. No triangle, UV, weight or shape
    # of the primary sculpture is replaced or re-indexed.
    fan = np.zeros_like(position)
    a,b,c = position[faces].transpose(1,0,2)
    v = np.cross(b-a,c-a)
    for k in faces.T:
        np.add.at(fan, k, v)
    mass = np.linalg.norm(fan, axis=1)/6.
    normal = fan/np.maximum(6.*mass[:,None], 1.e-20)
    # Across the groove, not along it. The transverse edge component lets
    # the two sides of a fork keep their different lengths and directions.
    left,right = edges.T
    chord = position[left]-position[right]
    length2 = np.maximum((chord*chord).sum(1), .016)
    conductance = (.079+chord[:,1]**2/length2)/(length2+.045)
    count = len(position)
    norm = np.bincount(left,conductance,count)+np.bincount(right,conductance,count)

    def diffuse(v):
        a = np.bincount(left,conductance*v[right],count)
        b = np.bincount(right,conductance*v[left],count)
        return .28*v+.72*(a+b)/np.maximum(norm,1.e-10)

    check(1 <= profile['passes'] <= 10 and 0 < profile['responseScale'] <= .15 and
          .01 < profile['residualMm'] < .10 and 0 < profile['taperMm'] < turn,
          'LipStriae scale or transverse width outside the fitted tissue')
    broad = primary
    for _ in range(profile['passes']):
        normal = np.column_stack([diffuse(n) for n in normal.T])
        broad = diffuse(broad)
    normal /= np.maximum(np.linalg.norm(normal,axis=1)[:,None],1.e-20)
    residual = .82*(primary-broad)+.18*(primary-diffuse(primary))
    # Pin attached skin, the wet return, the contact edge and both turns.
    gate = (border < 0)*ramp(.13,.7,mobile)
    gate *= ramp(profile['outwardMm'],profile['fullMm'],depth)
    gate *= ramp(profile['firstMarginMm'],profile['fullMarginMm'],abs(h))
    gate *= 1.-ramp(turn-profile['taperMm'],turn,lateral)
    # The fitted upper lip has roughly half the transverse edge length.
    # Keep its own partial and branching NM01 furrows. Estimate the local
    # sheet on a wider stencil rather than accentuating individual facets.
    check(profile['passes'] < profile['upperPasses'] <= 24 and
          0. < profile['upperResponseScale'] <= .15 and
          .001 < profile['upperResidualMm'] < .02 and
          .00005 < profile['upperThresholdMm'] < .004, 'Upper lip profile')
    upper = h > 0.
    upperBase = broad
    for _ in range(profile['upperPasses']-profile['passes']):
        upperBase = diffuse(upperBase)
    relief = .68*diffuse(primary)+.32*primary-upperBase
    # The source sculpt fades near the peaks and lip edge. Use the local
    # absolute envelope through a zero crossing, preserving true omissions.
    envelope = diffuse(diffuse(abs(primary)))
    full = profile['upperThresholdMm']
    support = ramp(.18*full,full,envelope)*ramp(0.,.025*full,abs(primary))
    gate *= np.where(upper,support,ramp(.0007,.006,abs(primary)))
    # Preserve net first-order volume for each lip independently.
    extra = thick*profile['responseScale']*np.tanh(residual/profile['residualMm'])*gate
    lobes = np.tanh(relief/profile['upperResidualMm'])
    contour = .32*lobes+.68*diffuse(lobes)
    extra[upper] = (thick*profile['upperResponseScale']*contour*gate)[upper]
    weight = mass*(normal*fan).sum(1)/np.maximum(mass*6.,1.e-20)
    for side in (-1,1):
        use = (side*h > 0) & (gate > 0)
        den = np.sum(weight[use]*gate[use])
        check(den > 0, 'No usable area on one lip')
        extra[use] -= gate[use]*(np.sum(weight[use]*extra[use])/den)
        check(abs(np.sum(weight[use]*extra[use])) < 1.e-8, 'Unbalanced relief')
    change = normal*extra[:,None]
    check(np.isfinite(change).all() and np.max(np.linalg.norm(change,axis=1)) < .10 and
          not change[border >= 0].any(), 'Nonfinite, detached or excessive tissue relief')
    axis,sense = directions(position,faces,normal,primary,diffuse)
    return change, position, normal, axis, sense, h>0


def cook(path, settings, root=RESOURCES):
    style = settings['resources'][0]
    p = style['values']
    data, faces, edges, stamp = source(path, p['sourceCrc'])
    station = (root/'PadProfile.json').read_bytes()
    turn = (root/'LipRelief.json').read_bytes()
    limit = json.loads(turn)['resources'][0]['values']['startMm']
    change, pos, normal, axis, sense, side = solve(data, faces, edges, p, json.loads(station), limit)
    units = np.rint(change*QUANTA_PER_MM).astype('<i2')
    active = np.any(units,axis=1)
    rows = np.empty(active.sum(), dtype=ROW)
    rows['site'] = data.view('<i4')[active,0]
    rows['point'] = data[active,1:4]
    rows['change'] = units[active]
    anchor,confidence = bind_gauges(pos,normal,axis,sense,side,np.flatnonzero(active),p['gaugeRadiusMm'])
    rows['support'] = data.view('<i4')[anchor,0]
    rows['weight'] = np.rint(confidence*65535.).astype('<u2')
    used = {k:v for k,v in p.items() if k not in ('assetCrc','points')}
    options = json.dumps(used,sort_keys=True,separators=(',',':')).encode()
    header = HEADER.pack(b'NLF2', uuid.UUID(style['uuid']).bytes, stamp,
                         hashlib.sha256(station+turn).digest(), hashlib.sha256(options).digest(), len(rows))
    return header+rows.tobytes(), len(rows)


def run(args):
    cfg = json.loads(PROFILE.read_bytes())
    packed, count = cook(args.source,cfg)
    spec = cfg['resources'][0]['values']
    crc = zlib.crc32(packed)
    print(f'NLF2 {count} sites, {len(packed)} bytes, CRC {crc}, SHA-256 {hashlib.sha256(packed).hexdigest()}')
    check((count,crc) == (spec['points'],spec['assetCrc']),
          'LipStriae resource differs from the derived field. Review the new count and CRC.')
    check(not OUTPUT.is_symlink(), 'Refusing redirected relief asset')
    if args.check:
        check(OUTPUT.is_file() and OUTPUT.read_bytes() == packed, f'{OUTPUT} missing or stale')
    else:
        OUTPUT.write_bytes(packed)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,default=ART/'nell_membrane.orra')
    parser.add_argument('--check',action='store_true')
    try:
        run(parser.parse_args())
    except (OSError, ValueError, zlib.error) as e:
        raise SystemExit(str(e)) from e
