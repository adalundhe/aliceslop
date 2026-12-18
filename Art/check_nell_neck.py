"""Check Nell's shoulder taper and the portion shared with the clothed mesh.
Run from Blender in background mode with --python-exit-code 1.
"""
from pathlib import Path
import sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell
import nell_face

# The reference window sits between the underside of the jaw and the
# upper chest. Use different sample locations on a differently built actor.
levels=range(1446,1403,-2)

def section_width(tree,z):
    def span(x):
        positive,negative=(tree.ray_cast(Vector((x*.001,s*.3,z*.001)),
                           Vector((0,-s,0)),.65)[0] for s in (1,-1))
        return (positive.y-negative.y)*1000 if positive and negative else 0.
    return max(span(x) for x in range(-55,25))

def sample(covered):
    points,faces=nell_face.form(covered)
    points=[p*.001 for p in points]
    nell.fit_figure('head',points)
    tree=BVHTree.FromPolygons(points,faces)
    widths=[section_width(tree,z) for z in levels]
    for z,w,next_w in zip(levels,widths,widths[1:]):
        assert w>0 and next_w>w, (covered,z,w,next_w)
    return widths

full=sample(False)
dressed=sample(True)
difference=max(abs(a-b) for a,b in zip(full,dressed))
print('Standing Z, uncovered span, clothed mesh span in mm')
for z,a,b in zip(levels,full,dressed):
    print(f'{z:4d} {a:7.2f} {b:7.2f}')
# Check the resampled loops below the original edge while allowing for
# interpolation between rings at different spacing under the coat.
assert difference<.1,difference
print(f'{len(full)} widening sections. Maximum deviation {difference:.3f} mm')
