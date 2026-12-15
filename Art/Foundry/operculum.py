"""A fitted cast iron cover for Orra. Working dimensions in centimetres.

The radial hinge pattern is original. The removable head in each of eight
dark seats is a separate casting. No facet of the field overlays the street.
Both masters terminate on the same 56 cm square of dressed granite at grade.
"""
from collections import defaultdict
from math import cos, sin, pi, tau, sqrt, hypot

# Material chips in linear RGB. Finish varies with the casting process,
# and the faces that lose scale to traffic catch the light first.
FINISH = {
    "Grit":       (43, (.171, .158, .142), .83, 0.),
    "Wash":       (43, (.107, .099, .081), .86, 0.),
    "Asphalt":    (40, (.039, .030, .022), .89, 0.),
    "Scale":      (40, (.093, .041, .021), .87, 0.),
    "Fines":      (40, (.042, .033, .027), .82, 0.),
    "Socket":     (40, (.012, .011, .009), .94, 0.),
    "Pitted":     (44, (.045, .047, .045), .76, 0.),
    "Cast":       (44, (.087, .083, .079), .62, 0.),
    "Skim":       (44, (.159, .163, .157), .49, 0.),
    "Polished":   (44, (.263, .271, .266), .34, 0.),
    "Verde":      (44, (.051, .095, .080), .68, 0.),
    "Brass":      (44, (.394, .223, .072), .38, 0.),
}
PART = {"Tenon%d"%i:i+1 for i in range(8)}
for k in PART:
    FINISH[k] = FINISH["Brass" if PART[k] % 2 else "Skim"]

def casting(lod):
    data = defaultdict(lambda:([], []))
    def face(key, *points):
        vertices, faces = data[key]
        faces.append(tuple(range(len(vertices), len(vertices)+len(points))))
        vertices.extend(points)

    def radial(r,a,z,centre=(0.,0.)):
        return centre[0]+r*cos(a), centre[1]+r*sin(a), z
    def circle(r,z,n,phase=0,centre=(0.,0.)):
        return [radial(r, phase+tau*k/n, z, centre) for k in range(n)]
    def square(half,z,n):
        # Exact boundary in the two hosts, including the four corners.
        def unit(q):
            return (1 if q>0 else -1) if abs(q) > .9999999 else q
        out=[]
        for k in range(n):
            a=k*tau/n
            den=max(abs(cos(a)),abs(sin(a)))
            out.append((half*unit(cos(a)/den),half*unit(sin(a)/den),z))
        return out
    def join(key,inside,outside):
        for k in range(len(inside)):
            j = (k+1)%len(inside)
            face(key(k) if callable(key) else key,inside[k],outside[k],outside[j],inside[j])
    def disk(key,centre,boundary):
        for k,p in enumerate(boundary):
            face(key,centre,p,boundary[(k+1)%len(boundary)])
    def ridge(foot,crest,edges,crown):
        # Chamfered tread. The low edge penetrates the casting by .04 cm.
        join(edges,crest,foot)
        mid=tuple(sum(v[i] for v in crest)/len(crest) for i in range(3))
        disk(crown,mid,crest)

    n = 24 if lod else 48
    # A square sunken key, two levels of iron, dished run-out groove, socket
    # flange and bedding. Square walls face into the recess, seat faces out.
    collar=square(1.34,-.62,n)
    disk("Socket",(0.,0.,-.62),collar)
    def band(key,outer):
        nonlocal collar
        join(key,collar,outer)
        collar=outer
    def rubbed(k):
        return "Polished" if (k*8//n) in (0,3,4) else "Cast" if k%3==1 else "Skim"
    band("Scale",square(1.34,-.16,n))
    band("Skim",square(1.64,-.035,n))
    band("Cast",circle(3.25,-.035,n))
    band("Pitted",circle(3.55,-.28,n))
    if not lod:
        band("Fines",circle(4.,-.28,n))
        band("Cast",circle(4.32,-.18,n))
    band("Pitted",circle(15.54,-.18,n))
    if not lod:
        band("Scale",circle(15.86,-.29,n))
        band("Fines",circle(16.25,-.29,n))
    band("Cast",circle(16.57,-.055,n))
    band(rubbed,circle(17.52,-.04,n))
    band("Cast",circle(17.75,-.27,n))
    band("Socket",circle(18.17,-.33,n))
    band("Scale",circle(18.44,-.09,n))
    if not lod:
        band("Cast",circle(19.87,-.045,n))
    band(rubbed,circle(20.5,-.115,n))
    band("Asphalt",circle(21.12,-.18,n))
    band("Wash",circle(21.7,-.02,n))
    if not lod:
        # The saw cut has a crushed corner on the north-east arris.
        cracked=square(27.44,-.018,n)
        for k,shift in ((5,.7),(6,2.35),(7,.58)):
            x,y,_=cracked[k]
            cracked[k]=(x-shift,y-shift,-.13)
        band("Grit",cracked)
        band(lambda k:"Wash" if 4<=k<=7 else "Grit",square(27.68,-.24,n))
    band("Asphalt" if not lod else "Grit",square(28.,0.,n))

    # Eight split leaf vanes. Each half has its own slope. Wear sinks the
    # outward tips and leaves an uneven streak of clean iron at the crown.
    for i in range(8):
        a=i*pi/4
        def xy(x,y,z):
            return x*cos(a)-y*sin(a), x*sin(a)+y*cos(a), z
        tip=15.15 if i%2==0 else 13.32
        peak=.025+.028*cos(2*a+.61)
        # Counter-clockwise from the inner root to the outer point.
        foot=[xy(4.7,0,-.225),xy(8.2,-2.18,-.225),
              xy(tip,0,-.225),xy(8.2,2.18,-.225)]
        lip=[xy(5.38,0,-.045),xy(8.28,-1.84,-.06),
             xy(tip-.61,0,-.074),xy(8.28,1.84,-.055)]
        join("Cast",lip,foot)
        apex=xy(8.48,.17,peak+.021)
        if lod:
            for j in range(4):
                face(("Cast","Polished","Skim","Cast")[j],lip[j],lip[(j+1)%4],apex)
        else:
            # Each length of the raised lattice bridges two changes of
            # section. The ridges face obliquely across the direction of wear.
            throat=[xy(6.2,0,-.012),xy(8.32,-1.18,peak),
                    xy(tip-1.63,0,-.029),xy(8.32,1.18,peak-.018)]
            join(lambda k:("Skim","Polished","Skim","Cast")[k],throat,lip)
            for j in range(4):
                face("Pitted" if j in (2,3) else "Cast",throat[j],throat[(j+1)%4],apex)
            # Short cast ribs are cut short at each point, away from the seat.
            for side in (-1,1):
                slope=side*.234
                outer=13.84 if tip<14 else 14.46
                def rib(x,y,h):
                    return xy(x,slope*x+y,h)
                bed=[rib(9.34,-.36,-.21),rib(outer,-.42,-.21),
                     rib(outer,.42,-.21),rib(9.34,.36,-.21)]
                line=[rib(9.65,-.18,-.015),rib(outer-.26,-.18,peak-.025),
                      rib(outer-.26,.18,peak),rib(9.65,.18,-.008)]
                ridge(bed,line,"Cast","Skim" if (side*i)%3 else "Polished")

        # A circular drift recess always remains when a marker is lost.
        bearing=a+pi/8
        seat=radial(12.1,bearing,0)[:2]
        sides=6 if lod else 10
        socket=circle(1.28,-.133,sides,bearing,seat)
        disk("Socket",(*seat,-.133),socket)
        join("Scale" if i%3 else "Verde",socket,circle(1.47,-.205,sides,bearing,seat))
        tenon="Tenon%d"%i
        base=circle(1.02,-.168,sides,bearing,seat)
        top=circle(.76,-.012+.042*sin(bearing),sides,bearing,seat)
        join(tenon,top,base)
        disk(tenon,(*seat,.061),top)
        if not lod and i%2:
            # Filed index in the short gap beyond the four lesser vanes.
            foot=[xy(13.84,0,-.23),xy(14.56,-1.17,-.23),
                  xy(15.12,0,-.23),xy(14.56,1.17,-.23)]
            lip=[xy(14.17,0,-.012),xy(14.56,-.74,.003),
                 xy(14.89,0,-.043),xy(14.56,.74,.04)]
            ridge(foot,lip,"Verde","Brass")
    return data

def make(lod):
    from cast_metal import build
    build(lod, "Meridian", FINISH, PART, casting)

def author(directory):
    from cast_metal import save
    save(directory, "Meridian", "Meridian", FINISH, PART, casting, (3000,1250))

if __name__=="__main__":
    from pathlib import Path
    import sys
    if len(sys.argv)!=2:
        raise SystemExit("mayapy operculum.py OUTPUT_DIRECTORY")
    author(Path(sys.argv[1]).resolve())
