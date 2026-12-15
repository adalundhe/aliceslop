"""The Petrel water post. Editable centimetre geometry in Maya and Blender.

This is an open, disused public standpipe. Water arriving in the bowl
escapes through the central grate. The open crown must never act as a roof.
"""
from math import cos, sin, pi, tau, sqrt, hypot
from collections import defaultdict

# Linear pigmentation. Raised lips have the same alloy as the cast
# inscription. The sides retain a much duller baked enamel.
FINISH = {
    "Blue": (44, (.020, .049, .073), .42, 0.),
    "Ink": (44, (.017, .024, .027), .54, 0.),
    "Enamel": (44, (.037, .096, .132), .29, 0.),
    "Edges": (44, (.274, .158, .054), .29, 0.),
    "Rubbed": (44, (.581, .359, .122), .20, 0.),
    "Scaling": (44, (.122, .161, .115), .77, 0.),
    "Patina": (44, (.041, .132, .107), .67, 0.),
    "Trough": (43, (.208, .186, .148), .61, 0.),
    "Apron": (43, (.093, .072, .069), .86, 0.),
    "Rust": (40, (.106, .038, .014), .89, 0.),
}
PART = {"Wing%d"%i:i+1 for i in range(4)}
PART.update({"Key":5, "Cup":6, "Crest":7, "Pin":8})
for k in PART:
    FINISH[k] = FINISH["Rubbed" if k in ("Crest","Pin") else "Edges"]

def casting(lod):
    result=defaultdict(lambda: ([],[]))
    def face(key,*points):
        v,p=result[key]
        start=len(v)
        v.extend(points)
        p.append(tuple(range(start,start+len(points))))
    def lathe(key,profile,n=12,centre=(0.,0.),start=-pi/4,flute=0.,smooth=False):
        x,y=centre
        rows=[]
        for j,(radius,z) in enumerate(profile):
            ring=[]
            for k in range(n):
                a=start+tau*k/n
                r=radius+flute*(k%2)*sin(pi*j/(len(profile)-1))
                ring.append((x+r*cos(a),y+r*sin(a),z))
            rows.append(ring)
        skin(key,rows,closed=True if not smooth else False)
    def skin(key,rows,closed=False):
        v,p=result[key]
        base=len(v)
        n=len(rows[0])
        for row in rows:
            assert len(row)==n
            v.extend(row)
        for i in range(len(rows)-1):
            for k in range(n):
                a=base+n*i+k
                b=base+n*i+(k+1)%n
                p.append((a,b,b+n,a+n))
        if closed:
            p.append(tuple(range(base+n-1,base-1,-1)))
            p.append(tuple(range(base+n*(len(rows)-1),base+n*len(rows))))
    def axis(angle):
        return lambda r,w,z:(r*cos(angle)-w*sin(angle), r*sin(angle)+w*cos(angle), z)
    def stem(key,at,path,girth,depth,n=4,w=0.):
        rows=[]
        for i,(r,z) in enumerate(path):
            a,h=path[min(len(path)-1,i+1)]
            b,g=path[max(i-1,0)]
            dr,dz=a-b,h-g
            f=1/hypot(dr,dz)
            ring=[]
            for k in range(n):
                t=tau*(k+.5)/n
                q=girth*cos(t)*f
                ring.append(at(r+dz*q,w+depth*sin(t),z-dr*q))
            rows.append(ring)
        skin(key,rows,True)
    def panel(key,at,r,z,width,height,depth,off=0.):
        ring=lambda h:[at(r+f*depth*.5,off+l*width*.5,h) for f,l in ((-1,-1),(1,-1),(1,1),(-1,1))]
        skin(key,[ring(z-.5*height),ring(z+.5*height)],True)
    def rivet(key,at,r,w,z,diam):
        # Raised pin with two punched faces left bright by polishing.
        ring=lambda d,t:[at(r+d,w+t*diam*.5*cos(a*tau/5),z+t*diam*.5*sin(a*tau/5)) for a in range(5)]
        skin(key,[ring(-.6,1.),ring(.56,.75)],True)

    width=10 if lod else 20
    lathe("Apron",[(54,0),(54,5),(50,8)],8,start=pi/8)
    lathe("Ink",[(37,7),(34,15),(26,18)] if lod else [(38,7),(38,11),(34,12),(34,15),(28,18)],8,start=pi/8)
    lathe("Blue",[(27,17),(23,61),(31,71)] if lod else [(28,16),(28,19),(25.6,22),(24,60),(29,64),(31,70),(29,72)],width)
    if not lod:
        lathe("Edges",[(28.4,17),(28.5,19.6),(27,20.5)],16)
        lathe("Patina",[(25.8,56.1),(25.6,59.8),(24.4,60.8)],16)
    # An annular, sloping inner well. The final cap is the low floor,
    # not a lid stretched over the rim.
    bowl=[(26,68),(46,81),(48,93),(42,93),(40,86),(14,79)] if lod else [
        (26,68),(27,71),(32,74),(39,76),(45,81),(45,85),(47,88),
        (49,89),(49,92),(47,94),(43,94),(42,91),(42,88),(39,84),(16,79)]
    lathe("Trough",bowl,width)
    lathe("Edges",[(47,89.15),(49.3,89.4),(49.5,92.3),(47,92.7)] if lod else
          [(48.5,88.8),(49.9,89.4),(50.1,91.2),(49.5,92.7),(47.2,93.1)],width,smooth=True)
    lathe("Ink",[(15,78),(14.5,79.5)],width)
    if lod:
        # Preserve the grate, pedestal silhouette and legible face of the
        # plaque. Simplify the relief before dropping any whole part.
        for i in range(-2,3):
            length=sqrt(14**2-(4.9*i)**2)
            panel("Edges",axis(0),i*4.9,79.95,2*length,1.3,1.85)
        for j in range(4):
            a=pi*.25+j*pi*.5
            centre=24*cos(a),24*sin(a)
            lathe("Enamel",[(5,18),(6,22),(3.5,55),(5,64)],4,centre)
            lathe("Patina",[(6,92),(5.5,100)],5,(44*cos(a),44*sin(a)))
        at=axis(0)
        panel("Ink",at,25.05,40,26,14.6,3.2)
        panel("Crest",at,26.9,40,8,6,.6)
        panel("Pin",at,26.9,45,1.5,1.5,.75,-10.5)
    if not lod:
        lathe("Scaling",[(42.25,89.8),(41.8,89.1),(41.8,86.8)],width,smooth=True)
        for i in range(-3,4):
            length=sqrt(14**2-(3.5*i)**2)
            panel("Edges",axis(0),i*3.5,79.95,2*length,1.3,1.6)
        # Iron runners on the pedestal, grape-shaped returns at the foot.
        for j in range(4):
            a=pi*.25+j*pi*.5
            centre=24*cos(a),24*sin(a)
            lathe("Enamel",[(5,18),(6.4,22),(4,26),(3.25,55),(5,61),(4.8,67)],
                  6,centre,flute=.86)
            lathe("Rubbed",[(4,54.3),(5.2,56),(4.8,57.2)],6,centre)
    # Four rising ribs bend together over the bowl. The asymmetric
    # scrolled terminals and pierced web continue through the street LOD.
    for j in range(4):
        a=pi*.25+j*pi*.5
        at=axis(a)
        p=[(44,91),(43,130),(25,150),(4,182)] if lod else [
            (45,91),(44,98),(43,105),(44,123),(42,131),(37,139),(24,149),(11,163),(4,182)]
        stem("Blue",at,p,4.05,4.35,4 if lod else 6)
        if not lod:
            stem("Edges",at,[(r+2.53,z+1.3) for r,z in p[2:-1]],1.4,1.96)
            x,y,_=at(44,0,0)
            lathe("Patina",[(6,92),(6.5,98),(4.85,103)],6,(x,y))
            lathe("Edges",[(6.8,97.5),(6.8,99)],6,(x,y))
            stem("Blue",at,[(39,132),(31,125),(25,124),(21,129),(23,133),(27,132)],2.6,2.0)
        else:
            stem("Blue",at,[(40,134),(29,124),(21,128),(25,133)],2.6,2.)
        # The four bronze drooping leaves are pinned independently to
        # the outside. Their dropout cannot leave loose fasteners.
        detail="Wing%d"%j
        u=at(43,0,133)
        v=at(50,0,121)
        r=at(50,0,140)
        f=at(48,4,132);g=at(48,-4,132)
        for pts in [(g,r,f),(g,f,v),(r,g,u),(f,r,u),(v,f,u),(g,v,u)]:
            face(detail,*reversed(pts))
    lathe("Enamel",[(9,175),(11,185),(6,190)] if lod else [(8,174),(13,178),(12,184),(7,187),(7,190)],10 if lod else 12)
    lathe("Edges",[(7,188),(11,201),(8,206),(1,215)] if lod else
          [(6,188),(8,190),(6,193),(9,201),(8,205),(2,212),(1,215)],8)
    if not lod:
        # Branching bud at the crown, with a dark channel between ribs.
        for j in range(4):
            at=axis(j*pi*.5)
            stem("Rubbed",at,[(4,192),(11,199),(11,205),(4,211)],1.45,2.8)
        # An old cast name plate behind an enamel drop motif. The long
        # rust tear under the seam stops at the outer brass border.
        at=axis(0)
        panel("Ink",at,25.05,40,26,14.6,3.2)
        for z in (33.3,46.7):panel("Edges",at,26.66,z,26,.75,.52)
        for w in (-12.42,12.42):panel("Edges",at,26.66,40,.84,13.6,.52,w)
        for w in (-10.5,10.5):
            for z in (35,45):
                rivet("Pin" if w<0 and z>40 else "Rubbed",at,26.7,w,z,1.65)
        # The deposit follows the centre facet of the taper. Keep a
        # tenth of a centimetre proud, even at the map extremes.
        def tear(w,z):
            r=(25.6-(z-22.)*1.6/38.)*cos(pi/20)+.10
            return at(r,w,z)
        face("Rust",tear(-3.3,56.2),tear(-2.54,47.3),tear(-1.75,56.2))
        face("Rust",tear(-1.59,56.2),tear(-1.65,53.4),tear(-.83,56.2))
        for side in (-1,1):
            q=at(27.06,0,44.5);r=at(27.06,5.6*side,40)
            t=at(27.06,0,35.5);s=at(28.65,0,40)
            face("Crest",q,r,s) if side<0 else face("Crest",q,s,r)
            face("Crest",s,r,t) if side<0 else face("Crest",s,t,r)
    # Former water return held under the central post, with its loose
    # bronzeware physically separate from the permanent stem.
    lathe("Ink",[(3,131),(5,146),(3.4,176)],6)
    lathe("Rubbed",[(5,133),(6,135),(5,137)],6)
    stem("Key",axis(0),[(1,145),(11,145),(12,149)],1.72,2.1)
    # One removable handled cup. The fastening hook remains on the rib.
    at=axis(pi*.25)
    stem("Ink",at,[(43,112),(37,112),(36,110)],1.33,1.19)
    x,y,_=at(35.2,0,0)
    lathe("Cup",[(3,99),(4,106),(3,106),(2,100)] if lod else
          [(2.63,99),(3.3,99.5),(4,105),(4.55,105.4),(4.5,106.2),(3.7,106.2),(3.3,101),(2,99.9)],8,(x,y))
    stem("Cup",at,[(36,111),(31,109),(30.3,105),(32.1,103)],.54,.73)
    if not lod:
        # Bent ferrule passes behind the hook. The upper loop sits
        # off axis so the strap crosses the return.
        stem("Cup",at,[(31.6,109.1),(35.6,109.1),(38.1,112),(35.8,114.2),(33.5,112),(34.1,110)],
             .48,.64,w=.62)
    return result


def make(lod):
    from cast_metal import build
    build(lod, "Petrel", FINISH, PART, casting, 42)


def author(directory):
    from cast_metal import save
    save(directory, "Petrel", "Petrel", FINISH, PART, casting, (3900, 1270), 42)


if __name__ == "__main__":
    import sys
    from pathlib import Path
    if len(sys.argv) != 2:
        raise SystemExit("mayapy well.py SCRATCH_DIRECTORY")
    author(Path(sys.argv[1]).resolve())
