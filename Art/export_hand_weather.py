"""Blender -b Art/Nell-Night-Glove.blend --python-exit-code 1 -P Art/export_hand_weather.py

NW01 contains L and R rows of three float32 channels in original Skin point
order. Keep the 323 nail rows per finger so NF01 and NG01 use the same IDs.
"""
from pathlib import Path
import bpy
import numpy as np

out = Path(__file__).resolve().parents[1] / 'AliceSlop/Content/Orra/nell_hand_weather.orra'
payload = bytearray(b'NW01')
for hand in 'LR':
    mesh = bpy.context.scene.objects['arm'+hand+' · Skin'].data
    assert len(mesh.vertices) == 20215
    fields = np.empty((3, len(mesh.vertices)), '<f4')
    for dest, key in zip(fields, ('Sebum', 'Retained rain', 'Drift')):
        layer = mesh.attributes[key]
        assert layer.domain == 'POINT' and layer.data_type == 'FLOAT'
        layer.data.foreach_get('value', dest)
        assert np.isfinite(dest).all() and 0 <= dest.min() < dest.max() <= 1
        print(hand, key, len(dest), float(dest.min()), float(dest.max()), flush=True)
    payload.extend(fields.T.tobytes())
tmp = out.with_suffix('.nw01.tmp')
tmp.write_bytes(payload)
tmp.replace(out)
print('NW01', len(payload), out)
