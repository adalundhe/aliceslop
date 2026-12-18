"""Blender -b Art/Nell-Night-Turn.blend --python-exit-code 1 -P Art/export_yard_groom.py -- --validate

Append -- --check instead to validate the saved NG03 without writing files.

Export the Night Turn cage, authored curve weights and the two independent
hair populations. Correspondence is by source vertex ID, never nearest hair.
A stable coverage tier and additional close tier share the same solver.
In the two generated sets, bytes 1 and 2 of each eight-byte path are the
little-endian UNORM16 Curves Info random coordinate. Byte 3 selects the
chestnut ramp (255) or flat flyaway (254). Free/root curves retain RGB.
"""
from pathlib import Path
import struct
import sys
import zlib
import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nell_lock_guides import _sections, _grid, _rest

ROOT = Path(__file__).resolve().parents[1] / 'AliceSlop' / 'Content' / 'Orra'
SCENE = bpy.context.scene
FACE = SCENE.objects['Nell | Face controls']
AXES = np.array([100., -100., 100.])


def head():
    raw = (ROOT / 'cast.orra').read_bytes()
    if raw[:4] == b'ORZ1':
        raw = zlib.decompress(raw[8:])
    assert raw[:4] == b'ORR2'
    offset = 8
    for _ in range(struct.unpack_from('<I', raw, 4)[0]):
        name, part, n, flags = struct.unpack_from('<32s16sII', raw, offset)
        offset += 56
        if name.rstrip(b'\0') == b'nell' and part.rstrip(b'\0') == b'head':
            assert flags == 3
            pts = np.frombuffer(raw, '<f4', n * 10, offset).reshape(n, 10)
            tags = np.frombuffer(raw, '<u2', n // 3, offset + 40*n).repeat(3)
            uv = np.frombuffer(raw, '<f4', n*2, offset + 40*n + 2*(n//3)).reshape(n, 2)
            return pts, tags, uv
        offset += 40*n + (2*(n//3) if flags & 1 else 0) + (8*n if flags & 2 else 0)
    raise ValueError('Missing Nell head')


def values(items, key, size=1, dtype='f'):
    a = np.empty(len(items)*size, dtype)
    items.foreach_get(key, a)
    return a.reshape(-1, size) if size > 1 else a


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-12)


def pack(v):
    return np.rint(np.clip(v, -1., 1.) * 32767.).astype('<i2').tobytes()


def locks(mesh, points):
    # Match the Geometry Nodes mask in nell_fibre_mask. Brow, lashes and
    # triangular loose filaments remain visible, but no solid cage renders.
    rest = values(mesh.shape_keys.key_blocks[0].data, 'co', 3)
    parts, station, u = _sections(mesh, rest)
    section = np.full(len(points), -1, 'i')
    centre = np.zeros_like(points)
    labels = []
    lengths = 0
    for ids, k, n in parts:
        if k <= 3:  # already filament geometry, including fine ends
            continue
        if k == 39:
            label = 'scalp'
        elif n == 40:
            label = 'inner' if lengths < 16 else 'outer'
            lengths += 1
        else:
            label = {(12, 33): 'tie', (16, 31): 'ear', (10, 31): 'cheek',
                     (14, 29): 'fan', (10, 34): 'comb', (12, 39): 'crown',
                     (12, 43): 'part'}[k, n]
        section[ids] = len(labels)
        labels.append(label)
        ring = _grid(ids, k, n, station, u)
        centre[ids] = points[ring].mean(1)[station[ids]]
    mask = values(mesh.attributes['Nell · Non-groom vertex'].data, 'value', dtype='?')
    assert np.array_equal(mask, section < 0)
    tris = mask[values(mesh.loops, 'vertex_index', dtype='i')].reshape(-1, 3)
    assert np.all(tris == tris[:, :1])
    print('Hidden cage triangles', np.count_nonzero(~tris[:, 0]))
    return section, centre, labels


def fitted(name, keep, source, output):
    # Blender's split sections originate from the runtime's first-use
    # vertex order. Check every repeated triangle corner against the cast.
    points, tags, uv = source
    ob = SCENE.objects['head · ' + name]
    mesh = ob.data
    idx = values(mesh.loops, 'vertex_index', dtype='i')
    _, first = np.unique(idx, return_index=True)
    assert len(first) == len(mesh.vertices) and np.all(np.diff(first) > 0)
    assert len(idx) == np.count_nonzero(keep)
    corners = points[keep]
    rest = corners[first, :3].copy()
    assert np.array_equal(rest[idx], corners[:, :3]), name
    motion = (tags[keep][first] >> 8).astype('u1')
    assert np.array_equal(motion[idx], tags[keep] >> 8)

    # Only offsets are transferable. The scene object itself already has
    # some frame-specific tilt, neck and facial offsets baked into its basis.
    transform = np.array(FACE.matrix_world.inverted() @ ob.matrix_world)[:3, :3]
    diff = np.zeros_like(rest)
    for key in mesh.shape_keys.key_blocks:
        if key.name in ('Crown and temples', 'Rounded hairline', 'Temple contact', 'Nape · Tie tension'):
            delta = values(key.data, 'co', 3) - values(key.relative_key.data, 'co', 3)
            diff += key.value * (delta @ transform.T) * AXES
    assert np.isfinite(diff).all() and np.max(np.abs(diff)) < 3.2
    guide = pos = rest + diff
    layer = None
    if name.startswith('Chestnut'):
        # The historical cast carried an old drape pose only in moving
        # groups. Use the same skull-local rest coordinates as the solver.
        # Rows shared with the facial performance keep their original fit.
        _, xyz = _rest(ob, FACE)
        tension = mesh.shape_keys.key_blocks.get('Nape · Tie tension')
        if tension:
            xyz += tension.value * (values(tension.data, 'co', 3) -
                                    values(tension.relative_key.data, 'co', 3)) @ transform.T
        guide[motion>0] = (xyz * AXES + [0., 0., 151.8])[motion>0]
        layer = locks(mesh, guide)
        diff = guide-rest
        assert np.isfinite(diff).all() and np.max(np.abs(diff)) < 3.2767
    a, b, c = idx.reshape(-1, 3).T
    def areas(p):
        change = np.cross(p[b] - p[a], p[c] - p[a])
        result = np.zeros_like(rest)
        for ids in (a, b, c):
            np.add.at(result, ids, change)
        return result

    # Transport the authored split normals with the change in triangle
    # area, retaining the soft custom normals on the lock cross sections.
    old = areas(rest)
    normal = corners[first, 3:6].copy()
    sign = np.sign(np.sum(old * normal, axis=1, keepdims=True))
    d = sign * (areas(pos) - old) / np.maximum(1.e-8, np.linalg.norm(old, axis=1, keepdims=True))
    normal = unit(normal + d / np.maximum(1., np.linalg.norm(d, axis=1, keepdims=True) / .7))
    direction = np.zeros_like(pos)
    if name.startswith('Chestnut'):
        # In the cast V increases from root to tip. Derive a real growth
        # direction, including the moment the locks turn across the crown.
        # Only motion 0 belongs to the facial performance. The pinned
        # crown is a filament section even where it has no dynamic offset.
        tex = uv[keep][first]
        for i, j in ((a, b), (b, c), (c, a)):
            dv = tex[j, 1] - tex[i, 1]
            longitudinal = (np.abs(tex[j, 0] - tex[i, 0]) < .0001) & (np.abs(dv) > 1.e-6)
            strands = longitudinal & (motion[i] != 0) & (motion[j] != 0)
            v = unit(pos[j[strands]] - pos[i[strands]]) * np.sign(dv[strands, None])
            np.add.at(direction, i[strands], v)
            np.add.at(direction, j[strands], v)
        direction = unit(direction - np.sum(direction * normal, axis=1, keepdims=True) * normal)
        # Filament ends split from the side wall for flat shading. Their
        # Rest V is constant and the shaft points out of the cap plane.
        # Use its increasing-U edge for a single coherent in-plane axis
        # rather than projecting a nearly parallel shaft onto the cap.
        legacy = (layer[0] < 0) & (motion != 0)
        triangles = idx.reshape(-1, 3)
        caps = triangles[legacy[triangles].all(axis=1) &
                         (np.ptp(tex[triangles, 1], axis=1) < 1.e-6)]
        split = caps.ravel()
        assert np.array_equal(np.sort(split), np.flatnonzero(
            legacy & (np.linalg.norm(direction, axis=1) < .99))), name
        ordered = np.take_along_axis(caps, np.argsort(tex[caps, 0], axis=1), axis=1)
        edge = unit(pos[ordered[:, -1]] - pos[ordered[:, 0]]).repeat(3, axis=0)
        n = normal[split]
        direction[split] = unit(edge - np.sum(edge*n, axis=1, keepdims=True)*n)
        assert np.all(np.linalg.norm(direction[legacy], axis=1) > .99), name
        assert np.all(np.sum(direction[split]*edge, axis=1) > .9), name
        print('Rest end cap axes', name, len(caps), 'triangles', len(split), 'vertices')
        print('Growth tangents', name, np.count_nonzero(np.linalg.norm(direction, axis=1) > .99))
    print(name, len(rest), 'vertices, max fit mm', np.max(np.linalg.norm(diff, axis=1))*10.)
    output.extend(struct.pack('<II', len(rest), len(idx)))
    output.extend(rest.astype('<f4').tobytes())
    output.extend(np.rint(diff * 10000.).astype('<i2').tobytes())
    output.extend(pack(normal))
    output.extend(pack(direction))
    return guide, motion, layer


def curve_random(count):
    """Cycles ATTR_STD_CURVE_RANDOM, indexed independently per Curves object.

    Blender intern/cycles/blender/curves.cpp hashes (curve index, 0) with
    hash_uint2_to_float in intern/cycles/util/hash.h. Do the lookup3 final
    mix in unsigned 32-bit lanes, then the same inclusive float conversion.
    """
    base = np.full(count, 0xdeadbeef + 8 + 13, dtype='<u4')
    lanes = [base+np.arange(count, dtype='<u4'), base, base]
    for i, shift in enumerate((14, 11, 25, 16, 4, 14, 24)):
        dest = (i+2) % 3
        prev = lanes[dest-1]
        lanes[dest] = (lanes[dest] ^ prev) - ((prev << shift) | (prev >> (32-shift)))
    return lanes[2].astype('f') / np.float32(0xffffffff)


def pigment(ob, loose):
    """Check the active shader, not the disconnected default Principled node."""
    actual = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mat, = actual.material_slots
    tree = mat.material.node_tree
    def origin(pin, kind, socket):
        link, = pin.links
        assert not link.is_muted and not link.from_node.mute
        assert link.from_node.type == kind and link.from_socket.name == socket, ob.name
        return link.from_node
    output = tree.get_output_node('CYCLES')
    hair = origin(output.inputs['Surface'], 'BSDF_HAIR_PRINCIPLED', 'BSDF')
    assert hair.parametrization == 'COLOR'
    color = hair.inputs['Color']
    if loose:
        assert not color.is_linked and np.allclose(color.default_value, (.045, .013, .006, 1.), atol=1e-7, rtol=0)
    else:
        ramp = origin(color, 'VALTORGB', 'Color')
        origin(ramp.inputs['Factor'], 'HAIR_INFO', 'Random')
        stops = [(e.position, *e.color) for e in ramp.color_ramp.elements]
        assert (ramp.color_ramp.interpolation, ramp.color_ramp.color_mode) == ('LINEAR', 'RGB')
        assert np.allclose(stops, [(0., .006, .002, .001, 1.), (.88, .029, .009, .005, 1.),
                                   (1., .203, .088, .042, 1.)], atol=1e-7, rtol=0), stops
    offsets = values(ob.data.curve_offset_data, 'value', dtype='i')
    assert np.array_equal(offsets, values(actual.data.curve_offset_data, 'value', dtype='i'))
    shade = curve_random(len(offsets)-1).astype('d')
    code = np.rint(shade*65535.).astype('<u2')
    assert np.max(abs(code/65535.-shade)) <= .5/65535.
    if not loose:
        # Bound the worst case on the steep copper end, before display mapping.
        pos, *rgba = np.array(stops).T
        error = max(np.max(abs(np.interp(shade, pos, ch)-np.interp(code/65535., pos, ch))) for ch in rgba)
        print(ob.name, 'unique codes', len(np.unique(code)), 'worst linear ramp error', error)
        assert error < 1.11e-5
    return np.column_stack((code & 255, code >> 8, np.full(len(code), 254 if loose else 255, 'u1'))).astype('u1')


def curves(label, source, seed):
    """Preserve every original knot, including negative lift coefficients.

    Within each lock the first tier samples volume, outline and inner fibres.
    Additional curves are a disjoint, deterministic subset of that lock.
    """
    ob = SCENE.objects['Nell · ' + label]
    data = ob.data
    offsets = values(data.curve_offset_data, 'value', dtype='i')
    lengths = np.diff(offsets)
    count = len(lengths)
    rng = np.random.default_rng(seed)
    base, motion, (section, centre, labels) = source
    loose = 'Flyaways' in label
    keys = 'ABCD' if 'D' in data.attributes else 'ABC'
    refs = np.zeros((offsets[-1], 4), '<i4')
    weights = np.zeros_like(refs, '<f4')
    x = np.zeros((len(refs), 3), 'f')
    for j, key in enumerate(keys):
        ref = refs[:,j] = values(data.attributes[key].data, 'value', dtype='i')
        weight = weights[:,j] = values(data.attributes['Weight '+key].data, 'value')
        x += base[ref] * weight[:,None]
    first = refs[:,0]
    owner = section[first[offsets[:-1]]]
    assert owner.min() >= 0 and np.array_equal(section[first], np.repeat(owner,lengths))
    assert np.allclose(weights.sum(1), 1., rtol=0, atol=3.e-7)
    assert np.all(section[refs[:,:len(keys)]] == section[first,None])
    gauge = values(data.attributes['Gauge'].data, 'value') * 100.
    assert np.isfinite(x).all() and 0. <= gauge.min() <= gauge.max() < .012
    # Use weighted random order within each lock. Never change identities
    # or resample the longitudinal curve as the camera approaches the face.
    radial = unit(x - centre[first])
    outside = unit(centre[first] - [0.,0.,155.])
    outside[:,2] = np.maximum(outside[:,2],0.)
    exposed = np.maximum(0., np.sum(unit(outside)*radial,axis=1))
    shell = 1. if loose else np.clip((2.*weights[:,:2].sum(1)-1.72)*4.5,0.,1.)
    score = np.add.reduceat(shell*(.4+exposed),offsets[:-1])/lengths
    priority = rng.exponential(size=count)/(.39+score**2)
    level = np.full(count,2,'u1')
    gauges = np.empty((count,2),'u1')
    for j, family in enumerate(labels):
        ids = np.flatnonzero(owner==j)
        if not len(ids):continue
        ids = ids[np.argsort(priority[ids])]
        if loose:
            low,high = (.18,.395) if family!='inner' else (.09,.19)
        else:
            low,high = {'scalp':(.34,.53),'inner':(.067,.125),
                        'outer':(.125,.236),'tie':(.205,.39),
                        'ear':(.155,.265),'cheek':(.215,.365),
                        'part':(.185,.315)}.get(family,(.136,.248))
        level[ids[:int(np.ceil(high*len(ids)))]]=1
        level[ids[:int(np.ceil(low*len(ids)))]]=0
        gauges[ids]=np.rint(64*np.minimum([3.05,2.32],
            np.power([low,high],-.34 if loose else -.57))).astype('u1')
    tone = pigment(ob, loose)
    assert lengths.min()>=3 and lengths.max()<256
    print(label,'authored',count,'coverage/close',np.sum(level==0),np.sum(level<=1),
          'knots',len(first),'close knots',lengths[level<=1].sum(),flush=True)
    # Retain the complete dataset so density can be audited or changed
    # without reopening Blender. Unselected knots never enter render buffers.
    headers=np.column_stack([lengths,tone,level,gauges,np.full(count,int(loose))]).astype('u1')
    knots=np.empty((len(first),9),'<f4')
    knots.view('<i4')[:,:4]=refs
    knots[:,4:8]=weights
    knots[:,8]=gauge
    return headers,knots


def free_curves():
    """Unskinned sculpt and the actual radius at every poly-spline point."""
    direct=[]
    gauges=[]
    rows=[]
    for j,label in enumerate(('Free fibres','Feathered roots')):
        data=SCENE.objects['Nell · '+label].data
        count=len(data.splines)
        if not j:
            xyz=values(data.shape_keys.key_blocks['Basis'].data,'co',3)
            assert len(xyz)==21336
        else:
            xyz=np.asarray([p.co[:3] for sp in data.splines for p in sp.points])
        direct.append(xyz*AXES+[0.,0.,151.8])
        for sp in data.splines:
            assert sp.type=='POLY'
            gauges.extend([p.radius*data.bevel_depth*100. for p in sp.points])
            shade=([11,3,2],[15,5,3],[7,2,1],[20,7,3])[sp.material_index%4]
            rows.append([len(sp.points),*shade,0,64,64,1])
        print(label,count,'curves',len(xyz),'nodes')
    pts=np.concatenate(direct).astype('<f4')
    knots=np.zeros((len(pts),9),'<f4')
    knots.view('<i4')[:,0]=np.arange(len(pts))
    knots[:,4]=1.
    knots[:,8]=gauges
    assert np.isfinite(pts).all() and np.max(gauges)<.012
    return pts,np.asarray(rows,'u1'),knots


def append(output,headers,knots):
    assert np.sum(headers[:,0])==len(knots)
    output.extend(struct.pack('<II',len(headers),len(knots)))
    output.extend(headers.tobytes())
    output.extend(knots.tobytes())


def check(raw):
    """Compare the original Geometry Nodes output at three poses against
    the serialized reconstruction using the evaluated split parent vertices."""
    assert raw[:4]==b'NG03'
    offset=8
    for slot in range(6):
        n,_=struct.unpack_from('<II',raw,offset)
        if slot in (4, 5):
            # Check the packed sidecar too. A pre-fix NG03 packet has the
            # right counts and curve colours but all-zero split cap axes.
            name = ('Chestnut', 'Chestnut.001')[slot-4]
            mesh = SCENE.objects['head · '+name].data
            rest = values(mesh.shape_keys.key_blocks[0].data, 'co', 3)
            parts, _, _ = _sections(mesh, rest)
            legacy = np.concatenate([ids for ids, sides, _ in parts if sides <= 3])
            axes = np.frombuffer(raw, '<i2', 6*n, offset+8+18*n).reshape(2, n, 3)
            normal, tangent = axes[:, legacy] / 32767.
            assert np.all(np.abs(np.linalg.norm(tangent,axis=1)-1.) < .0001), name
            assert np.all(np.abs(np.sum(normal*tangent,axis=1)) < .0001), name
            print('Legacy tangent validation', name, len(legacy), 'vertices')
        offset+=8+30*n
    offset+=180487+416322
    records={}
    for group in (('Flyaways on the drape','Hair lengths'),('Flyaways on the crown','Hair crown')):
        curves_count,points_count=struct.unpack_from('<II',raw,offset)
        offset+=8
        paths=np.frombuffer(raw,'u1',curves_count*8,offset).reshape(-1,8)
        offset+=8*curves_count
        k=0
        for label in group:
            ob=SCENE.objects['Nell · '+label]
            d=ob.data
            lengths=np.diff(values(d.curve_offset_data,'value',dtype='i'))
            assert np.array_equal(lengths,paths[k:k+len(lengths),0])
            assert np.array_equal(paths[k:k+len(lengths),1:4],pigment(ob, 'Flyaways' in label))
            assert np.all(paths[k:k+len(lengths),7] == int('Flyaways' in label))
            k+=len(lengths)
            row=np.frombuffer(raw,'<f4',len(d.points)*9,offset).reshape(-1,9)
            offset+=36*len(row)
            assert np.allclose(row[:,8],100*values(d.attributes['Gauge'].data,'value'))
            records[label]=row
        assert k==curves_count and np.sum(paths[:,0])==points_count
    pts,headers,knots=free_curves()
    expected=bytearray(struct.pack('<I',len(pts)))
    expected.extend(pts.tobytes())
    append(expected,headers,knots)
    assert raw[offset:]==expected, 'Free and feathered roots differ from Blender'
    for f in (129,157,193):
        SCENE.frame_set(f)
        graph=bpy.context.evaluated_depsgraph_get()
        for src,label in (('Chestnut','Hair lengths'),('Chestnut.001','Hair crown'),
                          ('Chestnut','Flyaways on the drape'),('Chestnut.001','Flyaways on the crown')):
            ob=SCENE.objects['Nell · '+label]
            parent=SCENE.objects['head · '+src].evaluated_get(graph)
            actual=ob.evaluated_get(graph)
            d=ob.data
            p=values(parent.data.vertices,'co',3)
            m=np.asarray(actual.matrix_world.inverted()@parent.matrix_world)
            p=p@m[:3,:3].T+m[:3,3]
            out=values(actual.data.points,'position',3)
            assert len(out)==len(d.points)
            row=records[label]
            want=np.zeros_like(out)
            for j in range(4):
                want+=p[row[:,j].view('<i4')]*row[:,4+j,None]
            err=np.max(np.linalg.norm(out-want,axis=1))*1000.
            print('Night validation',f,label,'max mm',err,flush=True)
            assert err < .005


def export():
    from nell_temples import install
    install(SCENE)
    source = head()
    _, tags, _ = source
    kind = tags & 255
    parts = {'Complexion': kind == 11, 'Skin': kind == 5, 'Patinated brass': kind == 7,
             'Moonstone': kind == 8, 'Chestnut': (kind == 14) | ((kind == 10) & (tags != 266)),
             'Chestnut.001': tags == 266}
    output = bytearray(struct.pack('<4sI', b'NG03', len(parts)))
    arrays = {name: fitted(name, mask, source, output) for name, mask in parts.items()}
    for name in ('Chestnut','Chestnut.001'):
        mask=(arrays[name][2][0] < 0)
        output.extend(mask.astype('u1').tobytes())
    for source_name, groups in [
        ('Chestnut', [('Flyaways on the drape', 19), ('Hair lengths', 263)]),
        ('Chestnut.001', [('Flyaways on the crown', 23), ('Hair crown', 209)]),
    ]:
        fields=[curves(name,arrays[source_name],seed) for name,seed in groups]
        append(output,*(np.concatenate(values) for values in zip(*fields)))
    pts,headers,knots=free_curves()
    output.extend(struct.pack('<I',len(pts)))
    output.extend(pts.tobytes())
    append(output,headers,knots)
    if '--validate' in sys.argv:
        check(output)
    print('Uncompressed',len(output),flush=True)
    packed = struct.pack('<I', len(output)) + zlib.compress(output, 4)
    (ROOT / 'nell_groom.orra').write_bytes(packed)
    print('Nell yard groom', len(packed), 'compressed bytes')


if __name__ == '__main__':
    if '--check' in sys.argv:
        from nell_temples import install
        install(SCENE)
        packet=(ROOT/'nell_groom.orra').read_bytes()
        raw=zlib.decompress(packet[4:])
        assert len(raw)==struct.unpack_from('<I',packet)[0]
        check(raw)
    else:
        export()
