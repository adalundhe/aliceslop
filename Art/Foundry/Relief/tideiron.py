"""One cast body. Dimensions in cm relative to the wet spindle, +X axis.

The cellular union leaves no interior triangles. The front strengthening
ribs stand out toward the canal. The opposite flange meets the rebate.
The outer skin, including the two hinge ears, determines mass and inertia.
"""
from itertools import product
import math

FINISH={
    'Black':(44,(.071,.064,.055),.512,0,0),
    'Scale':(44,(.099,.064,.044),.665,0,0),
    'Ribs': (44,(.095,.088,.073),.458,0,0),
    'Lip':  (44,(.131,.099,.069),.427,0,0),
    'Seat': (44,(.156,.14,.106),.35,0,0),
    'Ear':  (44,(.111,.089,.071),.512,0,0),
}
LUGS=(-30.,30.)
RIBS=(-24.,0.,24.)
def casting(lod):
    parts={}
    X=sorted({-43.,-40.,40.,43.,*(m+t for m in LUGS for t in (-3.,3.)),
              *(m+t for m in RIBS for t in (-1.5,1.5))})
    Y=(-2.,-1.,-.5,.5,1.,2.)
    Z=(-74.,-71.,-4.,-1.,2.5)
    def in_steel(x,y,z):
        if z > -1:
            return abs(y)<1 and any(abs(x-p)<3 for p in LUGS)
        return (abs(y)<.5 or abs(x)>40 or z < -71 or z > -4 or
                (y<0 and any(abs(x-p)<1.5 for p in RIBS)))
    coord=(X,Y,Z)
    cells=set()
    for i,j,k in product(*(range(len(q)-1) for q in coord)):
        p=[(q[t]+q[t+1])*.5 for q,t in zip(coord,(i,j,k))]
        if in_steel(*p):
            cells.add((i,j,k))
    for index in sorted(cells):
        for axis in range(3):
            u=(axis+1)%3
            v=(axis+2)%3
            for sense in (-1,1):
                near=list(index)
                near[axis]+=sense
                if tuple(near) in cells:
                    continue
                points=[]
                for a,b in ((0,0),(1,0),(1,1),(0,1)):
                    p=list(index)
                    p[axis]+=int(sense>0)
                    p[u]+=a
                    p[v]+=b
                    points.append(tuple(q[t] for q,t in zip(coord,p)))
                if sense<0:points.reverse()
                x,y,z=(.25*sum(q) for q in zip(*points))
                if z>-1: label='Ear'
                elif axis==1 and y>=2:label='Seat'
                elif axis==1 and y<=-2:
                    label='Lip' if abs(x)>40 or z < -71 or z>-4 else 'Ribs'
                else: label='Scale' if (z < -71 or abs(y)>.51) else 'Black'
                vertices,faces=parts.setdefault(label,([],[]))
                start=len(vertices)
                vertices.extend(points)
                faces.append(tuple(range(start,start+4)))
    return parts

