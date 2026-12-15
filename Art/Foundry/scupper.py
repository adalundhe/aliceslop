"""A projecting folded copper shoot for the open goods galleries. Z up, cm.

The lowest twelve centimetres across the lip are the hydraulic cut. Neither
the turned beads nor the removable dogs can narrow or deflect that opening.
The repaired right cheek, worn bend and displaced clamp have different jobs.
"""
from math import cos, sin, tau, radians

# Kind, linear RGB, dry roughness, emission, removable fitting.
FINISH = {
    "Pan": (44, (.269, .103, .057), .381, 0, 0),
    "Spill": (44, (.403, .157, .073), .247, 0, 0),
    "Tin": (44, (.173, .143, .12), .53, 0, 0),
    "Rolled": (44, (.162, .122, .079), .39, 0, 0),
    "Verdigris": (44, (.052, .099, .086), .7, 0, 0),
    "Survey": (44, (.323, .152, .065), .24, 0, 0),
    "Cramp": (44, (.066, .061, .054), .58, 0, 0),
    "Seat": (44, (.021, .017, .013), .8, 0, 0),
}
for i in range(8):
    FINISH['Dog%d' % (i+1)] = (44, (.258, .143, .054), .29 + .06*(i%3), 0, i+1)


def casting(lod):
    # The roof gutter is 38 cm behind the datum and 5.7 above the lip.
    # Each station describes a closed sheet section with a clear traverse.
    parts = {}
    def add(label, points, facets):
        verts, faces = parts.setdefault(label, ([], []))
        first = len(verts)
        verts.extend(points)
        faces.extend(tuple(first+i for i in q) for q in facets)
    def fold(label, sections, closed=True, reverse=False, ends=False):
        points, faces = [], []
        stride = len(sections[0])
        for j, row in enumerate(sections):
            assert len(row)==stride
            points.extend(row)
            if not j:
                continue
            base = stride*(j-1)
            for k in range(stride if closed else stride-1):
                i, r = base+k, base+(k+1)%stride
                faces.append((i,r,r+stride,i+stride))
        if ends:
            faces.append(tuple(reversed(range(stride))))
            faces.append(tuple(range(len(points)-stride,len(points))))
        add(label, points, [f[::-1] for f in faces] if reverse else faces)

    def section(y):
        z = .15*y
        s = y/38
        # Width changes only above the sole. The outer roll is slightly
        # dented between its head and first restraint.
        t = 6.51+s
        a, b = 5.2+2.6*s, 5.2+2.45*s-.39*max(0.,1-abs(y-9)/6.)
        return [(x,y,z+h) for x,h in
                ((-t,a),(-t, .54),(-t+.51,0), (t-.51,0),(t,.54),(t,b),
                 (t+.21,b),(t+.21,.45),(t-.43,-.21),(-t+.43,-.21),
                 (-t-.21,.45),(-t-.21,a))]
    rows = [section(y) for y in ([0,9,38] if lod else [0,3,7,9,12,15,20,31,38])]
    fold("Pan",rows)
    for j, row in enumerate((rows[0], rows[-1])):
        # The 0.21 cm folded end stays open above the true sill.
        faces=[(k,11-k,10-k,k+1) for k in range(5)]
        add("Spill",row,[f[::-1] for f in faces] if j else faces)
    def bead(row,sign,n):
        x,y,z=row[5 if sign>0 else 0]
        return [(x+sign*.45+.46*cos(a*tau/n), y,z+.46*sin(a*tau/n)) for a in range(n)]
    def tab(label,l,r,y,d,low,high):
        # Metal strap lying in a vertical XZ plane.
        fold(label,[[(x,h,z) for x,z in ((l,low),(r,low),(r,high),(l,high))]
                    for h in (y,y+d)],reverse=True,ends=True)
    def pin(label,x,y,z,r,depth,n,outer=1):
        def ring(t,m):
            return [(x+r*m*cos(a*tau/n),y-t*depth,z+r*m*sin(a*tau/n)) for a in range(n)]
        fold(label,[ring(0,1),ring(.60,1),ring(1,outer)],ends=True)
    # Rivet cells on matching landing plates. Each seat survives the loss
    # of its retaining dog. Their asymmetric spacing keeps a legible repair.
    for hand in (-1,1):
        fold('Rolled',[bead(row,hand,5 if lod else 10) for row in rows],reverse=True,ends=True)
        a,b=sorted([7.74*hand,13.68*hand])
        tab('Cramp',a,b,35.6,1.65,-6.5,9.5)
        tab('Verdigris',a+.18,b-.24,35.32,.28,-6.2,9.25)
        for k,(j,h) in enumerate(((10.62,-4.52),(9.31,-.22),(11.87,3.42),(10.06,7.01))):
            x=hand*(j+.12*k) + (.52 if k==2 and hand>0 else 0)
            z=h+.17*(hand>0)
            which=4*(hand>0)+k+1
            if not lod:
                pin('Seat',x,35.32,z,1.082,.32,10)
            pin('Dog%d'%which,x,35.32 if lod else 35.,z,.83,.68,4 if lod else 7,.55)
        if lod:
            continue
        # Short strapping appears underneath the battered roll. No frame
        # or ornamental bar spans the actual falling water.
        for y in (3.,19.,31.):
            t=6.51+y/38
            fold("Tin", [[(hand*(t+e),f,.15*f+h) for e,h in
                         ((.20,.54),(.56,.54),(.56,4.86),(.20,4.86))]
                         for f in (y,y+1.16)],reverse=hand>0,ends=True)
        # Riveted cover pads mask the local solder seam.
        for i in range(3):
            x=hand*(7.88-.26*i)
            y=31-9*i
            n=7
            fold("Survey", [[(x+hand*t,y+.64*m*cos(a*tau/n),.15*y+2.65+.64*m*sin(a*tau/n))
                             for a in range(n)] for t,m in ((-.44,1),(.08,1),(.42,.48))],
                 reverse=hand<0,ends=True)
    # The affixed collar is below the soffit, leaving the channel open.
    tab("Cramp",-7.74,7.74,35.6,1.65,-6.5,5.0)
    if not lod:
        tab("Tin",-6.92,6.92,35.28,.32,-6.22,4.69)
        # A four point rose pressed into the repair strap. An intentional
        # negative space between the leaves separates the central stud.
        for i in range(4):
            a=tau*i/4+.071
            def xy(d,w,h=0):return (d*cos(a)-w*sin(a),35.27-h,d*sin(a)+w*cos(a)-.78)
            add('Survey',[xy(.94,0),xy(2.68,-1.01),xy(4.73,0),xy(2.68,1.01),xy(2.69,0,.72)],
                [(0,1,4),(1,2,4),(2,3,4),(3,0,4)])
        pin('Rolled',0,35.28,-.78,.84,.95,9,.54)
    return parts
