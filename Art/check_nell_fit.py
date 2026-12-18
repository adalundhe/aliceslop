"""Measure the rest garment in Blender with the same fit used by the cast."""
from pathlib import Path
from math import tau
import sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cast
import nell
import nell_tailor
import nell_atelier

cast.parts = {}
nell_tailor.m = cast
nell_tailor.bodice()
body = cast.parts['body']
nell.fit_figure('body', body.v)

def fabric(label):
    tag = cast.nell_surfaces.tag(label)
    return [f for f, finish in zip(body.f, body.finishes) if finish == tag]

# Intersect vertical and diagonal edges at the same standing heights on
# each revision. Exclude the fastenings, seam tape, sleeves and lining.
wool = fabric('wool')
points = np.asarray(body.v) * 1000
edges = {(min(i,j), max(i,j)) for f in wool for i,j in zip(f, f[1:]+f[:1])}
a, b = points[np.array(sorted(edges))].transpose(1,0,2)
def section(z):
    cross = (a[:,2] <= z) != (b[:,2] <= z)
    p = a[cross]
    v = b[cross] - p
    xy = p[:,:2] + v[:,:2] * ((z-p[:,2])/v[:,2])[:,None]
    return np.ptp(xy, axis=0)

print('Standing height in mm / coat width / coat depth')
for z in [1050, 1080, 1125, 1175, 1210, 1270, 1295, 1355, 1385]:
    depth, width = section(z)
    print(f'{z} {width:6.1f} {depth:6.1f}')
    assert 125 < depth < width < 360

# The top of the red overskirt must sit inside the outer leather of
# the belt round the whole circumference, including the centre dip.
leather = BVHTree.FromPolygons(body.v, fabric('hide'))
rim = [nell_atelier.panel(i*tau/348, 0) for i in range(348)]
nell.fit_figure('skirt', rim)
clearances = []
for p in rim:
    outward = Vector((p.x, p.y, 0)).normalized()
    hit = leather.ray_cast(p + outward*.05, -outward, .1)[0]
    assert hit is not None, tuple(p)
    clearances.append(1000*(hit-p).dot(outward))
print(f'Skirt rim at {len(rim)} angles, belt clearance {min(clearances):.2f} to {max(clearances):.2f} mm')
assert min(clearances) > 0
