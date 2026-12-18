"""Blender -b Art/Nell-Night-Glove.blend -P Art/export_hand_chart.py

Rest-space attributes on the original triangle corners. A triangle uses one
signed coordinate per crease family so interpolation crosses the valley even
when no vertex lies on its centreline. Shape and custom normals travel in NP01.
"""
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_yard_hands import fetch, ART

CORNER = np.dtype([('id','<i4'), ('uv','<f4',2), ('flush','<f4'),
                   ('arc','<f4',2), ('branch','<f4',2), ('color','u1',4)])


def chart(side):
    mesh = bpy.context.scene.objects['arm' + side + ' · Skin'].data
    mesh.calc_loop_triangles()
    tri = fetch(mesh.loop_triangles,'vertices',3,'i')
    loops = fetch(mesh.loop_triangles,'loops',3,'i')
    data = np.empty(tri.shape, CORNER)
    data['id'] = tri
    data['uv'] = fetch(mesh.uv_layers['Rest'].data,'uv',2)[loops]
    data['uv'][:,:,1] = 1. - data['uv'][:,:,1]
    pigment = fetch(mesh.color_attributes['Pigment'].data,'color',4)[tri]
    data['color'] = np.rint(np.clip(pigment,0.,1.)*255.)
    data['flush'] = fetch(mesh.attributes['Knuckle flush'].data,'value')[tri]
    for name,field,amp,widths in (
        ('arc','Knuckle arcs','Knuckle depth',[.20,.226,.184]),
        ('branch','Fold branches','Branch depth',[.13,.155,.147])):
        x = fetch(mesh.attributes[field].data,'vector',3)[tri]
        a = fetch(mesh.attributes[amp].data,'vector',3)[tri]
        # Normalize to the representative shader width for this family.
        radii = np.array(widths)
        rank = np.sum(a/(1.+(x/radii)**2),axis=1)
        choice = np.argmax(rank,axis=1)
        for col,values in enumerate((x*(widths[0]/radii),a)):
            data[name][:,:,col] = np.take_along_axis(values,choice[:,None,None],axis=2)[:,:,0]
        data[name][rank.max(axis=1)==0] = [10.,0.]
    assert CORNER.itemsize == 36 and tri.max()==20214
    assert all(np.isfinite(data[f]).all() for f in data.dtype.names)
    print(side, data.size, 'corners', 'pigment', pigment.mean(axis=(0,1)))
    return struct.pack('<i',data.size)+data.tobytes()


(ART/'nell_hand_chart.orra').write_bytes(b'HC01'+b''.join(chart(side) for side in 'LR'))

# Full cross-section for the conforming subdivision in OrraKnuckle.h.
# The shader chart on its own only has room for the strongest pair.
fields=[]
for side in 'LR':
    mesh=bpy.context.scene.objects['arm'+side+' · Skin'].data
    v=np.stack([fetch(mesh.attributes[k].data,'vector',3) for k in
        ('Knuckle arcs','Fold branches','Knuckle depth','Branch depth')],axis=1)
    assert v.shape==(20215,4,3) and np.isfinite(v).all()
    fields.append(v.astype('<f4').tobytes())
(ART/'nell_digit_folds.orra').write_bytes(b'NF01'+b''.join(fields))
