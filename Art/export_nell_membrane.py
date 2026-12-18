"""Blender -b Art/Nell-Night-Listening.blend --disable-autoexec -t 2 --python-exit-code 1 -P Art/export_nell_membrane.py

NM01 describes the input to Nell's post-skin solve. Both sections retain NP01
source indices. Distances are cm, areas cm². The .blend is never saved.
"""
from pathlib import Path
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_performance import ROOT, SCENE, FACE, Section, SCULPT, groom_fits, head, values
from nell_membrane import BIND, MOBILITY, THICK, NEIGHBORS, REFERENCE


def encode(part, graph):
    obj = part.obj
    mesh = obj.data
    n = len(mesh.vertices)
    assert np.array_equal(part.index, np.arange(n))
    assert len(mesh.loops) == 3*len(mesh.polygons)
    assert obj.modifiers['Nell · Tissue mechanics'].node_group.name == 'Nell · Attached skin'
    def attr(name, dtype='f'):
        return values(mesh.attributes[name].data, 'value', dtype=dtype)

    # Evaluate before material conservation. In particular the neutral
    # recording already has volume, slide and labial relief applied.
    src = obj.evaluated_get(graph)
    anchor = part.positions(src.data.vertices, src.matrix_world)
    rotation = np.array(FACE.matrix_world.inverted() @ src.matrix_world)[:3,:3]
    assert np.allclose(rotation.T @ rotation, np.eye(3), atol=2.e-5)
    assert np.linalg.det(rotation) > 0.
    # Y reflection to UE reverses the cross product.
    tri = values(mesh.loops, 'vertex_index', dtype='i').reshape(-1, 3)[:, [0, 2, 1]]
    area = attr(REFERENCE)*10000.
    mobile = attr(MOBILITY)
    thick = attr(THICK)*100.
    ref = values(mesh.attributes[BIND].data, 'vector', 3)
    pairs = np.stack([attr(key, 'i') for key in NEIGHBORS], axis=1)
    assert pairs.min() >= 0 and pairs.max() < n
    lengths = np.linalg.norm(ref[:,None,:] - ref[pairs], axis=2)*100.
    border = np.full(n, -1, dtype='i')
    red = np.zeros(n, dtype='f')
    if part.name == 'Vermilion':
        border = attr('Shared lip edge', 'i')
        assert (border >= 0).sum() == 1554 and border.max() < 95735
        red = attr('Red lip relief') * (100. * FACE['Lip furrows'])
    # A normal blur and a volume blur each reach two mesh edges. The
    # fifth ring supplies triangles for normals on their far boundary.
    use = (mobile > 0) | (red != 0) | (border >= 0)
    edges = values(mesh.edges, 'vertices', 2, 'i')
    for _ in range(5):
        use[edges[use[edges].any(axis=1)]] = True
    use[pairs[use]] = True
    ids = np.flatnonzero(use)
    local = np.full(n, -1, dtype='i')
    local[ids] = np.arange(len(ids))
    cut = use[tri].all(axis=1)
    edge = use[edges].all(axis=1)
    fields = np.empty((len(ids),19), dtype='<f4')
    integer = fields.view('<i4')
    integer[:,0] = ids
    fields[:,1:4] = part.bind[ids]
    fields[:,4:7] = anchor[ids]
    integer[:,7:11] = local[pairs[ids]]
    fields[:,11:15] = lengths[ids]
    fields[:,15:18] = np.column_stack((mobile,thick,red))[ids]
    integer[:,18] = border[ids]
    faces = np.empty((cut.sum(),4), dtype='<f4')
    faces.view('<i4')[:,:3] = local[tri[cut]]
    faces[:,3] = area[cut]
    assert integer[:,7:11].min() >= 0
    assert np.isfinite(fields[:,1:7]).all() and np.isfinite(fields[:,11:18]).all()
    stats = (n, len(ids), int(cut.sum()), int(edge.sum()))
    print('NM01', part.name, 'rows, selected, faces, edges', stats,
          'mobile', (mobile > 0).sum(), 'thickness mm', thick.min()*10, thick.max()*10,
          'lip range mm', red.min()*10, red.max()*10, flush=True)
    return struct.pack('<4i', *stats) + fields.tobytes() + faces.tobytes() + local[edges[edge]].astype('<i4').tobytes()


def export():
    assert Path(bpy.data.filepath).name == 'Nell-Night-Listening.blend'
    points, tags, _ = head()
    fits = groom_fits()
    parts = [Section(name, points, tags, (tags & 255) == code, fits, neutral=True)
             for name, code in [('Complexion', 11), ('Vermilion', 13)]]
    mods = [(m,m.show_viewport) for s in parts for m in s.obj.modifiers]
    keys = [(k,k.mute) for s in parts for k in s.obj.data.shape_keys.key_blocks[1:] if k.name not in SCULPT]
    frame = SCENE.frame_current
    try:
        for m,_ in mods:
            m.show_viewport = False
        for k,_ in keys:
            k.mute = True
        SCENE.frame_set(97)
        graph = bpy.context.evaluated_depsgraph_get()
        skin, lip = [encode(s,graph) for s in parts]
    finally:
        for k,v in keys:
            k.mute = v
        for m,v in mods:
            m.show_viewport = v
        SCENE.frame_set(frame)
    raw = struct.pack('<4siii', b'NM01', 16, 16+len(skin), 16+len(skin)+len(lip)) + skin + lip
    out = struct.pack('<i', len(raw)) + zlib.compress(raw, 5)
    assert zlib.decompress(out[4:]) == raw
    (ROOT/'nell_membrane.orra').write_bytes(out)
    print('NM01 encoded', len(out), 'decoded', len(raw))


if __name__ == '__main__':
    export()
