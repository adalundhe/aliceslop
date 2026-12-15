"""One half of an interleaved, caulked dock crossing in cm, +Z up.

The matching half is the same assembly turned through 180 degrees.
The top arrises of the walking planks and counterbored heads meet Z zero.
Relief is cut *down* into the 3 inch planking. The caulking closes the
seams, so the crossing still sheds rain and excludes free bodies.
"""
from math import sin, cos, pi

FINISH = {
    'Deal':    (47,(.113,.081,.054), .65,0,0),
    'Pale':    (47,(.143,.11,.077), .68,0,0),
    'Silver':  (47,(.093,.083,.068), .63,0,0),
    'Heart':   (47,(.107,.068,.038), .69,0,0),
    'Turned':  (47,(.088,.065,.039), .64,0,0),
    'Dressed': (47,(.146,.106,.067), .57,0,0),
    'Stock':   (47,(.061,.044,.030), .83,0,0),
    'Caulk':   (47,(.020,.015,.011), .88,0,0),
    'Oxide':   (44,(.057,.033,.020), .74,0,0),
    'Iron':    (44,(.129,.115,.098), .46,0,0),
    'Peen':    (44,(.225,.172,.108), .31,0,0)
}

# Centre joints sit on the iron cross bearers at 78.5 cm centres.
OFFSETS = (1,-2,0,2,-1,2,0,-1,1)
WIDTHS = (23,21,24,22.5,23,21.5,22,23.5,22)
FINISHES = ('Silver','Heart','Deal','Pale','Deal','Turned','Silver','Deal','Pale',
            'Heart','Silver','Deal','Turned','Dressed','Silver','Pale','Deal','Silver')
assert sum(WIDTHS) == 202.5

def casting(lod):
    meshes = {}
    def face(label,points):
        v, polygons = meshes.setdefault(label,([],[]))
        start=len(v)
        v.extend(points)
        polygons.append(tuple(range(start,len(v))))
    def quad(label,a,b,c,d):
        face(label,(a,b,c,d))
    def skirt(label,low,high):
        for j in range(len(low)):
            quad(label,low[j-1],low[j],high[j],high[j-1])
    def rect(x0,x1,y0,y1,z):
        return ((x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z))
    def socket(label,x0,x1,y0,y1,cx,cy,r,grain):
        # Every annulus has its own mortise in the plank. No cap lies
        # coplanar with the wood or stands proud of the running level.
        def ring(rad,z):
            return [(cx+rad*cos(k*pi/4),cy+rad*sin(k*pi/4),z) for k in range(8)]
        outer=[(x1,cy,0),(x1,y1,0),(cx,y1,0),(x0,y1,0),
               (x0,cy,0),(x0,y0,0),(cx,y0,0),(x1,y0,0)]
        bore=ring(r,0.)
        head=ring(r*.79,-.087)
        crown=ring(r*.62,-.014)
        # The positive winding on each upward face runs outside first.
        skirt(label,outer,bore)
        skirt('Oxide',bore,head)
        skirt('Peen' if grain%7==0 else 'Iron',head,crown)
        face('Iron',crown)
    # Lower wood is continuous under the caulk. Keep the support datum
    # exactly 30 cm below the crest, including both visible fascias.
    bottom=rect(-202.5,202.5,-392.5,392.5,-30)
    below=rect(-202.5,202.5,-392.5,392.5,-7.62)
    face('Stock',bottom[::-1])
    for j in (0,1,3):
        quad('Stock',bottom[j],bottom[(j+1)%4],below[(j+1)%4],below[j])
    offset=OFFSETS+tuple(-v for v in reversed(OFFSETS))
    left=-202.5
    for i,(w,shift,finish) in enumerate(zip(WIDTHS+WIDTHS[::-1],offset,FINISHES)):
        right=left+w
        y0,y1=-392.5,392.5+78.5*shift
        # The bottom course is cut square. The staggered wearing course
        # has a caulked joint on each of the two meeting shoulders.
        edge=.166+(i*7%9)*.018
        if lod:
            edge=.18
        x0=left+(edge if i else .085)
        x1=right-(edge if i!=17 else .085)
        a,b=y0+.128,y1-.154
        deep=rect(left,right,y0,y1,-7.62)
        base=rect(left,right,y0,y1,-.265)
        if i in (0,17):
            j=3 if i==0 else 1
            quad('Stock',deep[j],deep[(j+1)%4],base[(j+1)%4],base[j])
        quad('Stock',deep[0],deep[1],base[1],base[0])
        lip=rect(x0,x1,a,b,0.)
        skirt('Caulk' if lod else 'Turned',base,lip)
        if lod:
            face(finish,lip)
        else:
            # The peened heads sit beside one board end and the scarf.
            # Alternate sides, retain an unbroken central wearing area.
            ends=[a+6.+(i*11%7)*.19,b-5.72-(i*13%5)*.32]
            if (i+1)%4==0:
                ends.insert(1,a+313.7)
            at=a
            for m,cy in enumerate(ends):
                l,r=(cy-2.7,cy+2.7)
                cx=x0+w*(.265 if (i+m)%2 else .728)
                radius=1.02+.044*((i+2*m)%4)
                face(finish,rect(x0,x1,at,l,0.))
                socket(finish,x0,x1,l,r,cx,cy,radius,i+13*m)
                at=r
            face(finish,rect(x0,x1,at,b,0.))
        left=right
    assert left==202.5
    return meshes

