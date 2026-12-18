"""Authored cloth sections and their local, light-independent surface measurements."""
import struct
import zlib
from pathlib import Path

import numpy as np


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sections(path):
    """Read the original ORR2 corner records in draw order, including part-local labels."""
    block = Path(path).read_bytes()
    if block[:4] == b'ORZ1':
        size, = struct.unpack_from('<I', block, 4)
        block = zlib.decompress(block[8:])
        require(len(block) == size, 'Bad cast expansion')
    require(block[:4] == b'ORR2', 'Expected ORR2')
    names = {'armL':1, 'armR':2, 'body':3, 'legL':5, 'legR':6, 'skirt':7}
    offset = 8
    found = set()
    for _ in range(struct.unpack_from('<I', block, 4)[0]):
        name, part, n, flags = struct.unpack_from('<32s16sII', block, offset)
        offset += 56
        require(n > 0 and n % 3 == 0 and flags <= 3, 'ORR2 count or flags')
        part = part.rstrip(b'\0').decode('ascii')
        start = offset
        offset += 40*n + (2*n//3 if flags & 1 else 0) + (8*n if flags & 2 else 0)
        if name.rstrip(b'\0') != b'nell' or part not in names:
            continue
        require(part not in found and flags & 1, 'Missing or repeated textile part')
        found.add(part)
        records = np.frombuffer(block, '<f4', n*10, start).reshape((-1,3,10))
        tags = np.frombuffer(block, '<u2', n//3, start + 40*n)
        mask = np.isin(tags & 255, (2,3,4))
        require(mask.any() and (part not in ('armL','armR') or
                                np.isin(tags[mask] >> 8, (8,9)).all()),
                'Detached sleeve or empty cloth')
        key = zlib.crc32(block[start:offset])
        yield part, names[part], records[mask], tags[mask], key
        if len(found) == len(names):
            return
    raise ValueError('Omitted textile cuts')


def norm(v):
    return np.linalg.norm(v, axis=-1)


def unit(v):
    return v / np.maximum(norm(v)[...,None], 1.e-10)


def welded(rows, controls=None):
    """Coincident chart and normal splits share one physical cloth station."""
    xyz = rows[:,:,:3].reshape((-1,3)).astype('f', copy=True)
    xyz[xyz == 0] = 0.
    keys = np.ascontiguousarray(xyz).view('V12').ravel()
    if controls is not None:
        require(controls.shape==(*rows.shape[:2],4) and controls.dtype==np.uint8,
                'Expected one finish per corner')
        data = np.column_stack((xyz.view('u1').reshape((-1,12)),controls.reshape((-1,4))))
        keys = data.view('V16').ravel()
    _, first, faces = np.unique(keys, return_index=True, return_inverse=True)
    return xyz[first].astype('d'), faces.astype('i').reshape((-1,3))


def components(faces, count):
    """Connected textile patches, including closed cords and trim. No angle threshold."""
    labels = np.arange(count, dtype='i')
    for _ in range(32):
        group = labels[faces]
        if (group[:,0,None] == group[:,1:]).all():
            return np.unique(group[:,0], return_counts=True, return_inverse=True)
        np.minimum.at(labels, group, group.min(axis=1)[:,None])
        labels = labels[labels]
    raise ValueError('Open component partition')


def geometry(rows):
    points, faces = welded(rows)
    components_, common, counts = components(faces, len(points))
    del components_
    common = common.ravel()
    a,b,c = points[faces].transpose((1,0,2))
    area = norm(np.cross(b-a,c-a))*.5
    extent = np.bincount(common, weights=area)
    return points, faces, common, counts, extent


def dot(a, b):
    return np.einsum('...i,...i->...', a, b)


def ramp(x, a, b):
    u = np.clip((x-a)/(b-a), 0., 1.)
    return u*u*(3.-2.*u)


def exposures(faces, sample, source, contact, reach, label):
    """Compute visibility on evaluated triangles. Equal bind coordinates can
    lie on opposite sides of a cuff and move independently in the studio.
    A source vertex must still own exactly one station in each pose."""
    require(sample.shape==(*faces.shape,3) and source.shape==faces.shape and
            np.isfinite(sample).all() and source.min() >= 0, 'Lost evaluated triangle '+label)
    _, first, ids = np.unique(source.ravel(),return_index=True,return_inverse=True)
    pos = sample.reshape((-1,3))
    q = pos[first]
    bind = faces.ravel()[first]
    require(np.array_equal(bind[ids],faces.ravel()) and np.array_equal(q[ids],pos),
            'Open evaluated seam within a source vertex '+label)
    # Weld smooth chart copies only where both physical positions agree.
    # Distinct stations can still be in direct contact in a single pose.
    fold = np.column_stack((bind,q))
    _, at, undo = np.unique(fold,axis=0,return_index=True,return_inverse=True)
    p = q[at]
    indices = undo[ids].reshape(faces.shape)
    require(np.array_equal(p[indices],sample),'Changed occupied surface '+label)
    a,b,c = p[indices].transpose((1,0,2))
    normals = np.zeros_like(p,dtype='d')
    # ORR2 has inward winding. Preserve authored cut order on every return.
    np.add.at(normals,indices,unit(np.cross(c-a,b-a))[:,None,:])
    cover = contact(p,indices,unit(normals),reach)
    require(cover.shape==(len(p),) and np.isfinite(cover).all() and
            np.all((cover >= 0.) & (cover <= 1.)), 'Invalid local horizon '+label)
    ng = 1+int(faces.max())
    groups = bind[at]
    if len(p) != ng:
        count = np.bincount(groups,minlength=ng)
        lo, hi = np.full((ng,3),np.inf), np.full((ng,3),-np.inf)
        np.minimum.at(lo,groups,p)
        np.maximum.at(hi,groups,p)
        span = 10.*norm(hi-lo)
        k = int(np.argmax(span))
        print('SF01 split',label, 'stations',int((count>1).sum()),'added',len(p)-ng,
              'over 0.15 mm',int((span>.15).sum()),'peak box diagonal mm',round(span[k],5),
              'source IDs',source.ravel()[first][bind==k][:8],flush=True)
    return cover[indices]


def measure(rows, poses, profile, contact, source, label, paired=None):
    """A cut's physical crown, relief and exposure. One record for every split copy."""
    points, faces, pieces, counts, areas = geometry(rows)
    n = len(points)
    require(n > 2 and np.isfinite(rows).all() and not rows[:,:,9].any(),
            'Original cloth expected with no emission')
    # The long-cylinder radius estimate 2V/A is meaningful only on a closed
    # object. A bent open pleat can enclose a spurious signed volume.
    a,b,c = points[faces].transpose((1,0,2))
    edges = np.stack((faces, np.roll(faces, -1, axis=1)),axis=-1).reshape((-1,2))
    keys = (edges.min(axis=1).astype('i8') << 32) | edges.max(axis=1)
    _, at, uses = np.unique(keys, return_index=True, return_counts=True)
    seam = np.zeros(n)
    seam[edges[at[uses != 2]]] = 1.
    labels = np.empty(n, dtype='i')
    labels[faces] = pieces[:,None]
    open_piece = np.bincount(labels, weights=seam) > 0
    volume = np.abs(np.bincount(pieces, weights=dot(a, np.cross(b,c))))/6.
    radius_mm = 20.*volume / np.maximum(areas, 1.e-12)
    fine = 1.-ramp(radius_mm, profile['cordMm'],profile['looseMm'])
    fine[open_piece | (counts < 6)] = 0.
    cord = fine[labels]

    def gather(values):
        result = np.zeros((n,3))
        np.add.at(result, faces, values)
        return result

    data_normal = unit(gather(rows[:,:,3:6]))
    # Signed material curvature from each triangle fan, independent of UV
    # splits and world orientation. Positive ridges expose the top fibres.
    src, dst = edges[at].T
    line = unit(points[dst]-points[src])
    ends = np.r_[src,dst]
    directions = np.r_[dot(data_normal[src],line), -dot(data_normal[dst],line)]
    degree = np.maximum(1, np.bincount(ends, minlength=n))
    rise = np.bincount(ends, weights=np.maximum(0.,-directions), minlength=n)/degree
    tuck = np.bincount(ends, weights=np.maximum(0.,directions), minlength=n)/degree
    crimp = ramp(tuck, .012,.23)
    crown = ramp(rise, .01,.24)
    boundary = np.maximum(seam, .4*np.bincount(ends,weights=seam[np.r_[dst,src]],minlength=n)/degree)
    ridge = np.maximum(crown, .9*boundary)

    # Keep the lowest cover over the evaluated poses, exclusively inside
    # this sewn cut. This cannot freeze a crossing glove or loose neighbour.
    shortest = .1*profile['pressMm']
    require(shortest > 0 and len(poses) >= 2, 'Actual cloth poses required')
    blocked = np.ones(faces.shape)
    for frame,sample in poses:
        # A sewn neighbour may carry its own material chart. Use it
        # for the local horizon only, with the same evaluated pose.
        def paired_cover(p,index,n,reach):
            return contact(p,index,n,reach,paired[frame])
        local = exposures(faces,sample,source,contact if paired is None else paired_cover,
                          shortest,f'{label} f{frame}')
        blocked = np.minimum(blocked, local)
    ridge,cord = ridge[faces],cord[faces]
    seat = 1.-(1.-blocked)*(1.-.45*crimp[faces])
    # An exposed crown or turned selvage takes the rubbing. Keep the
    # small nubs on a worn thread independent of adjacent deep valleys.
    wear = (1.-seat)**1.4*(.25*ridge+.75*ridge**1.7)*(.92-.38*cord)
    controls = np.stack((seat,ridge,cord,wear),axis=-1)
    require(np.isfinite(controls).all() and controls.min() >= 0. and controls.max() <= 1.,
            'Invalid seam response')
    return np.rint(255.*controls).astype('u1')


def pack(identity, source_id, parts):
    """SF01 is a read-only corner resource. There is no new vertex stream."""
    chunks = []
    for part, key, sample, rest in parts:
        require(sample.dtype == np.uint8 and sample.ndim == 3 and
                sample.shape[1:] == (3,4), 'Expected triangle × corner × RGBA8')
        require(rest.dtype == np.float32 and rest.shape == sample.shape[:2]+(2,)
                and np.isfinite(rest).all(), 'Invalid Rest chart')
        chunks.append(struct.pack('<III', part, key, len(sample))+sample.tobytes()+
                      rest.astype('<f4',copy=False).tobytes())
    payload = b''.join(chunks)
    return struct.pack('<4s16sIII', b'SF01', identity.bytes, source_id, len(parts),
                       zlib.crc32(payload))+payload


def unpack(raw, identity, source_id):
    require(len(raw) > 32, 'Empty finish')
    magic, uid, source, n, crc = struct.unpack_from('<4s16sIII', raw)
    require(magic == b'SF01' and uid == identity.bytes and source == source_id,
            'Mismatched textile resource')
    require(zlib.crc32(raw[32:]) == crc and n==6, 'Damaged textile record')
    offset = 32
    result = {}
    for _ in range(n):
        part, binding, triangles = struct.unpack_from('<III', raw, offset)
        offset += 12
        require(0 < triangles < 10**6 and part not in result and offset+36*triangles <= len(raw),
                'Invalid cut header')
        sample = np.frombuffer(raw, 'u1', triangles*12, offset).reshape((-1,3,4))
        require(np.isfinite(sample).all() and sample[:,:,1].max() > 0,
                'Missing textile relief')
        offset += 12*triangles
        rest = np.frombuffer(raw, '<f4', triangles*6, offset).reshape((-1,3,2))
        require(np.isfinite(rest).all() and abs(rest).max() < 64, 'Bad Rest chart')
        result[part] = (binding,sample,rest)
        offset += 24*triangles
    require(offset==len(raw), 'Trailing finish bytes')
    return result
