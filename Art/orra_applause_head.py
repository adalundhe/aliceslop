#!/usr/bin/env python3
"""Author the silent upper head of Last Applause from Blender Studio's
Human Base Meshes v1.4.1, animation head and ocular cages, CC0.

Input uses the Studio point order, in centimetres, X forward and Z up.
Keep every sculpt operation in those units until packing the actor.
Usage: python3 orra_applause_head.py /path/to/cages /path/to/head.bin
"""
from collections import defaultdict
import json
from math import atan2, cos, exp, hypot, pi, sin, sqrt, tau
from pathlib import Path
from struct import Struct
import sys


SCALE = 3.72
EYE_Z = 198.0
AGE = 1.0


def add(a, b):
    return (a[0]+b[0], a[1]+b[1], a[2]+b[2])


def sub(a, b):
    return (a[0]-b[0], a[1]-b[1], a[2]-b[2])


def mul(a, w):
    return (a[0]*w, a[1]*w, a[2]*w)


def lerp(a, b, w):
    return add(a, mul(sub(b, a), w))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def norm(a):
    return sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2])


def unit(a):
    return mul(a, 1.0/norm(a))


def sat(x):
    return min(1., max(0., x))


def ease(x):
    t = sat(x)
    return t*t*(3.-2.*t)


def bump(x):
    return exp(-x*x)


def spot(x, y):
    return exp(-x*x-y*y)


def actor(p):
    x, y, z = p
    return 8.3 + SCALE*(x-12.878), SCALE*y, EYE_Z + SCALE*(z-31.)


def read_cage(directory, name):
    raw = json.loads((directory/(name+".json")).read_text())
    return raw["vertices"], raw["faces"]


def mean(points):
    inv = 1./len(points)
    return tuple(sum(q)*inv for q in zip(*points))


def edge(a, b):
    return (a, b) if a < b else (b, a)


def refine(points, faces, target=None):
    """Catmull-Clark stencils applied to positions and tissue masks.
    On the final pass, promote only the coarse spans. Each edge belongs
    to both neighbours. Mixed faces use the same edge and face samples.
    """
    n = len(points)
    stars = [[] for _ in points]
    nearby = [[] for _ in points]
    adj = defaultdict(list)
    centres = []
    fine = [False]*len(faces)
    for i, f in enumerate(faces):
        centres.append(mean([points[k] for k in f]))
        a = f[-1]
        large = 0.
        for b in f:
            stars[b].append(i)
            adj[edge(a, b)].append(i)
            nearby[a].append(b)
            if target is not None:
                large = max(large, norm(sub(points[a], points[b])))
            a = b
        if target is None or large > target(centres[-1]):
            fine[i] = True

    # Each cage supplied for this character is closed.
    out = []
    for i in range(n):
        q = mean([centres[k] for k in stars[i]])
        r = mean([points[k] for k in nearby[i]])
        degree = len(stars[i])
        out.append(tuple((a+b+(degree-2)*c)/degree for a,b,c in zip(q,r,points[i])))
    mid = {}
    for (a,b), incident in adj.items():
        u,v = incident
        if fine[u] or fine[v]:
            mid[a,b] = len(out)
            out.append(mean([points[a],points[b],centres[u],centres[v]]))
    polygons = []
    for i,f in enumerate(faces):
        m = [mid.get(edge(f[k-1], v)) for k,v in enumerate(f)]
        if all(x is None for x in m):
            polygons.append(f)
            continue
        h = len(out)
        out.append(centres[i])
        for k,v in enumerate(f):
            left, right = m[k],m[(k+1)%len(f)]
            if left is not None and right is not None:
                polygons.append((v,right,h,left))
            else:
                if left is not None:
                    polygons.append((left,v,h))
                if right is not None:
                    polygons.append((v,right,h))
            if right is None:
                polygons.append((v,f[(k+1)%len(f)],h))
    return out, polygons


# These are complete loops on the Studio animation cage. Following the
# topology distinguishes the inside of a socket from externally visible
# skin at the same position, even after moving the lids.
PALATE = (3102,2030,2065,1886,1885,1906,1919,2693,2694,2182,1893,1916,2132,
          2312,2133,2134,2135,2136,2137,3082,595,594,593,592,591,770,590,374,
          351,640,1153,1152,377,364,343,344,523,488)
LIDS = (
    (276,272,273,274,1205,278,1484,305,1463,270,866,269,268,864,267,960,279,275,1514,307,963,277,271,862),
    (1818,1814,1815,1816,2746,1820,3025,1847,3004,1812,2408,1811,1810,2406,1809,2502,1821,1817,3055,1849,2505,1819,1813,2404)
)


def landmarks(raw, faces):
    if len(raw) != 3242 or len(faces) != 3234:
        raise ValueError("Expected Studio v1.4.1 anim head, in original point order")
    adj = [set() for _ in raw]
    for f in faces:
        for i,v in enumerate(f):
            adj[v].add(f[i-1])
            adj[f[i-1]].add(v)

    def bounded(seed, border, size):
        edge = set(border)
        island = {seed}
        queue = [seed]
        for current in queue:
            for n in adj[current]:
                if n not in island and n not in edge:
                    queue.append(n)
                    island.add(n)
        if len(island) != size:
            raise ValueError("Studio head has different feature topology")
        return island

    oral = bounded(3090, PALATE, 287) | set(PALATE)
    ocular = bounded(288, LIDS[0], 264) | bounded(1830, LIDS[1], 264)
    rim = set(LIDS[0]) | set(LIDS[1])
    return [tuple(p)+(float(i in oral),float(i in ocular),float(i in rim)) for i,p in enumerate(raw)]


def density(p):
    x,y,z = p[:3]
    if z < 22 or p[3] > .25:
        return 100.
    if y < -1. and 30.<z<41.7:
        return .205
    if x > 8 and z < 37.8:
        return .186
    if abs(y) > 7.2 and 25 < z < 33:
        return .34
    return .57

def wound_line(x, y):
    """The missing structure climbs into the nasal sill on the left.
    The remaining cheek is heavier on the other side of the septum."""
    r = abs(y)
    left = ease((y+1.12)/2.24)
    sill = 25.31 + .918*ease((y-.19)/1.43) - 1.50*ease((-y-.17)/2.26)
    cheek = 24.72+.231*r+.41*left-.23*(1.-left)
    cheek -= 1.14*spot((x-12.92)/1.39,(y+4.16)/1.24)
    cheek -= 2.27*spot((x-10.42)/1.59,(y-6.39)/1.87)
    cheek += .51*spot((x-11.99)/.58,(y-5.02)/1.11)
    sidewall = 26.17+.264*(7.4-x)+.74*left+.52*sin(.87*x+.4*y)
    occiput = 29.42-.323*x+.91*sin(.42*y-.94)+.27*cos(.56*x-.81*y)
    border = sill+(cheek-sill)*ease((r-2.81)/2.98)
    border += (sidewall-border)*ease((10.41-x)/5.92)
    border += (occiput-border)*ease((3.23-x)/6.83)
    return (border + .146*sin(x*3.61+y*2.46+.52*cos(6.2*y)) +
            .068*sin(7.51*x-4.14*y+.51*sin(11.5*x)) +
            .034*cos(14.3*x+12.3*y) - .18*spot((x-12.81)/.46,(y+3.13)/.47) +
            .92*spot((x-5.16)/.68,(y-6.93)/1.25) +
            .87*spot((x-8.21)/.76,(y-7.27)/.95) -
            .82*spot((x-6.31)/1.19,(y-7.42)/1.29) -
            .66*spot((x-8.62)/.92,(y+7.32)/1.1))


FLOOR = 24.71
CREST = 33.48


def aperture(z):
    """Radii on the nasal and temporal banks. The offset fracture
    threads upward in front of the lost orbital floor. At brow height
    its upper end is swept back across the edge of the temple."""
    t = sat((z-FLOOR)/(CREST-FLOOR))
    y = 3.47+.34*t+.431*bump((z-27.7)/1.04)+1.79*ease((z-31.)/2.43)
    y += .083*sin(3.04*z+.53)+.026*sin(9.17*z+.72)
    fall = ease((z-27.23)/2.74)
    wide = 1.082+.683*fall-.157*bump((z-28.12)/.46)
    wide += .102*cos(1.98*z)+.096*sin(3.49*z)
    inside = (wide+.684*fall-.341*ease((z-31.49)/1.61))*sqrt(sat((z-FLOOR)/1.96))
    outside = (wide+.789*fall+.427*bump((z-32.3)/.59))*sqrt(sat((z-FLOOR)/1.26))
    end = sqrt(sat((CREST-z)/1.79))
    return y,inside*end,outside*end


def breach(p):
    x,y,z = p
    centre,medial,lateral = aperture(z)
    off = -y-centre+.148*max(0.,11.54-x)**2
    return max(-off-medial,off-lateral,FLOOR-z,z-CREST,7.69-x)


def sculpt(v):
    # Use the actual orbital rims and cheek topology. Keep the slow
    # change of convexity from the zygoma through the lower fat pads.
    x,y,z,oral,inside,margin = v
    r = abs(y)
    side = -1 if y<0 else 1
    e = z-31.
    u = r-3.585
    front = ease((x-6.26)/4.72)
    outside = (1-ease(inside*1.81))*front
    temple = spot((x-6.73)/3.63,(z-32.15)/3.82)*ease((r-4.74)/2.54)
    fold = .039*sin(1.43*y+.67*z)+.016*sin(3.7*y-.93*z)
    # Broad changes first. A fuller, slightly lowered medial cheek and a
    # leaner temple displace the overlying skin. Quiet areas remain quiet.
    malar = spot((r-4.18+.16*(z-27.91))/1.96,(z-28.36+.28*side)/1.34)
    cheek = spot((r-4.54+.16*(z-26.26))/2.42,(z-26.04+.17*side)/2.29)
    bursa = spot((r-3.01-.17*side)/1.52,(z-27.09-.14*y)/2.25)
    bridge = spot((y+.082*(z-29.57))/.94,(z-28.52)/1.76)
    nose = spot((y-.09)/1.74,(z-26.59)/1.03)
    ala = spot((r-1.53)/.67,(z-26.47-.064*y)/.78)
    apex = spot((y+.35)/1.13,(z-26.96)/.95)
    brow_height = 32.31+.065*u+.39*bump((u-.54)/1.83)-.116*side
    brow = spot((r-3.41)/2.34,(z-brow_height)/.858)
    root = spot((y-.193)/1.26,(z-32.61)/1.17)
    bone = spot((r-3.93)/2.19,(z-34.32)/1.93)
    orbit = spot(u/2.09,(e+.13)/1.47)

    # Weight at the outer rim obscures the upper lid unevenly. The
    # lower lid changes direction twice on its way into the cheek.
    location = e+.051-.094*u
    lid = spot(u/1.24,(location-.42)/.56)
    lower = spot((u-.21)/1.36,(location+.71)/.35)
    hood = spot((u-.44)/1.73,(location-.88+.085*u*u+.082*side)/.386)
    hood_edge = spot((u-.36)/1.42,(location-.59+.105*u*u+.075*side)/.114)
    sac_line = location+1.22-.183*u*u+.077*side+.057*sin(y*2.66)
    sac = spot((u-.07)/1.62,sac_line/.563)
    trough = spot((u+.14)/1.61,(sac_line+.66-.079*u)/.247)
    inner = spot((r-2.47)/.79,(location+1.09+.57*(u+.93))/.42)
    hollow = spot((r-5.33)/1.36,(z-26.7-.42*(r-5.4))/.93)
    fan = spot((r-5.56)/1.21,(e-.04+.16*u)/.91)
    ear = ease((r-7.03)/1.45)*spot((x-1.98)/3.4,(z-28.48)/4.26)
    sx = outside*AGE
    xx = x + sx*(.071*bridge+.184*apex+.054*ala+.269*cheek+.243*bursa-
                   .093*malar-.167*hollow+.408*brow+.19*root-.085*bone-
                   .155*orbit+.131*lid+.269*sac-.092*trough-.087*inner+
                   .166*hood-.076*hood_edge)
    yy = y + AGE*(side*(.231*cheek+.113*malar+.076*bursa)*outside -
                  side*.286*temple + .101*side*ear + .12*nose*front)
    zz = z + sx*(-.257*nose-.146*bridge-.11*ala-.289*cheek-.143*malar-
                 .212*bursa-.17*brow-.096*root-.217*sac-.072*hood) - .226*AGE*ear

    # Change the large planes of the scalp first. A receding forehead
    # behind the superciliary arches and a shallow parietal depression
    # leave the frontal eminence continuous over the top of the vault.
    vault = ease((z-32.71)/10.74)
    recession = ease((z-33.66)/5.72)*ease((x-3.52)/7.71)
    eminence = spot((r-2.42+.21*side)/2.34,(z-36.95)/1.95)
    hollow_side = spot((x-7.62)/2.43,(z-35.28-.34*side)/2.91)
    xx += AGE*(.184*eminence*front-1.14*recession-.127*temple+.062*side*bone*front)
    yy += AGE*(-.31*side*hollow_side*ease((r-4.38)/2.67)-.164*vault)
    zz -= AGE*(1.76*vault+.227*spot((x-4.32)/5.97,(y+2.97)/4.58)*vault)

    # Warp both faces of the eyelid. Protect the corneal clearance and
    # retain the wedge at the inner canthus.
    protect = ease((x-11.36)/.98)*ease((1.77-abs(u))/.61)
    zz += protect*(-(.144+.016*side)*lid+.058*lower)
    d2 = (yy-side*3.587)**2 + (zz-31.003)**2
    if d2 < 1.54 and x > 11.51 and margin > .01:
        radius = 1.227+.095*exp(-3.68*d2)
        min_x = 11.545+sqrt(max(0.,radius**2-d2))+.032
        xx += max(0.,min_x-xx)*ease(margin*2.4)

    # A short oblique pinch and the displaced mass beside it. The
    # frontalis folds change depth and direction above each brow.
    dist = y+.457+.511*(z-32.86)+fold-.026*cos(2.73*z)
    furrow = spot(dist/.296,(z-32.78)/.586)
    gather = spot((dist-.486)/.443,(z-32.87)/.887)
    a = z-34.8-.19*y+.095*sin(1.39*y)+.337*bump((y-.46)/1.59)+fold
    b = z-35.83+.065*y-.139*sin(1.71*y)+fold
    forehead = .39*spot((y+2.83)/1.31,a/.242)+.43*spot((y-2.91)/1.67,b/.183)
    roll = .33*spot((y+2.81)/1.43,(a-.312)/.43)+.428*spot((y-2.7)/1.74,(b-.33)/.29)
    c = e-.21+.31*(r-5.19)+fold
    crow = fan*(bump(c/.101)+.57*bump((c+.36+.11*(u-2.1))/.09))
    cheekcrease = spot((r-2.01+.41*(z-26.15)+fold)/.208,(z-26.21)/1.13)
    xx += sx*(.085*roll-.126*forehead-.059*crow-.064*furrow+.079*gather-.09*cheekcrease)
    position = (xx, yy, zz)
    # The mouth is fully omitted. Its internal rear wall goes higher
    # than the skin at the corner and must be culled by topology.
    height = zz-wound_line(xx,yy)
    if yy<0. and xx>7.85:
        height = min(height,breach(position))
    if oral>.001:
        height = min(height, -.21)
    # Sparse pigmentation and occlusion down in the actual creases.
    haze = .47*sin(.73*y+1.22*z+.27*x)+.36*sin(1.58*x-.93*z+.24*y)
    dry = .079*temple+.044*bone+outside*(.154*forehead+.127*crow+.051*furrow+
                                          .121*cheekcrease+.062*hollow+.13*hood_edge)
    under = min(1.,outside*(.63*orbit+.31*inner+.37*trough+.15*sac))
    nose_fold = spot((r-1.29)/.64,(e+4.92)/.327)
    oxide = sat(.24*nose+.33*ala+.41*ear+.11*cheek+.063*haze)
    color = lerp((.439,.336,.272),(.277,.161,.143),oxide)
    color = lerp(color,(.162,.11,.111),under)
    color = lerp(color,(.091,.043,.038),front*.67*nose_fold)
    color = mul(color,1+.057*haze-dry+.043*brow*front)
    color = lerp(color,(.055,.031,.032),ease(inside*1.32))
    water = ease((margin-.15)/.65)
    color = lerp(color,(.216,.099,.082),.56*water)
    pigment = ease((.78-height+.08*haze)/.99)
    color = lerp(color,(.167,.095,.084),.74*pigment)
    rough = .518+.047*haze-.061*apex-.16*water-.042*pigment
    tag = 330.+water if orbit>.037 and x>11.1 and (inside>.012 or margin>.015) else 300.
    return (position,height,color,rough,tag)


class Head:
    def __init__(self):
        self.points = []
        self.attrs = []
        self.tris = []

    def pin(self,p,rgb,rough,mark=300.,kind=39.,drive=0.,part=3.,depth=None):
        k = len(self.points)
        self.points.append(p)
        self.attrs.append((rgb,rough,mark,kind,drive,part,depth))
        return k

    def quad(self,a,b,c,d):
        self.tris.extend(((a,b,c),(a,c,d)))

    def normals(self):
        axes = [(0.,0.,0.)]*len(self.points)
        for a,b,c in self.tris:
            p,q,r = self.points[a],self.points[b],self.points[c]
            n = cross(sub(q,p),sub(r,p))
            axes[a] = add(axes[a],n)
            axes[b] = add(axes[b],n)
            axes[c] = add(axes[c],n)
        return list(map(unit,axes))

    def save(self, path):
        fmt = Struct("<16f")
        tri = Struct("<III")
        axes = self.normals()
        with path.open("wb") as fp:
            fp.write(Struct("<4sII").pack(b"OSS1",len(self.points),3*len(self.tris)))
            for p,n,attr in zip(self.points,axes,self.attrs):
                c,rough,mark,kind,drive,part,depth = attr
                x,y,z = actor(p)
                param = .04*(y+.46*x) if depth is None else depth
                fp.write(fmt.pack(x,y,z,kind,*n,rough,*c,0.,param,mark,drive,part))
            for f in self.tris:
                fp.write(tri.pack(*f))

    def cut_loops(self):
        # Only the contiguous face and vault survive the cut. Discard
        # the disconnected remnants of the unretained inner ear folds.
        links = [[] for _ in self.points]
        for a,b,c in self.tris:
            links[a].append(b)
            links[b].append(c)
            links[c].append(a)
        start = max(range(len(self.points)),key=lambda i: self.points[i][2])
        keep = {start}
        order = [start]
        for i in order:
            for j in links[i]:
                if j not in keep:
                    order.append(j)
                    keep.add(j)
        if len(keep) < len(self.points):
            keys = sorted(keep)
            slots = {v:i for i,v in enumerate(keys)}
            self.points = [self.points[i] for i in keys]
            self.attrs = [self.attrs[i] for i in keys]
            self.tris = [(slots[a],slots[b],slots[c]) for a,b,c in self.tris if a in keep]
        edges = set()
        for a,b,c in self.tris:
            for pair in ((a,b),(b,c),(c,a)):
                rev = (pair[1],pair[0])
                if rev in edges:
                    edges.remove(rev)
                else:
                    edges.add(pair)
        next_id = dict(sorted(edges))
        if len(next_id) != len(edges):
            raise ValueError("The cut crossed an ambiguous ear or nose corner")
        loops = []
        while next_id:
            start = min(next_id)
            i = start
            ring = []
            while True:
                ring.append(i)
                i = next_id.pop(i)
                if i == start:
                    break
            loops.append(ring)
        return sorted(loops,key=len,reverse=True)


def excise(mesh, pts, faces):
    # Intersect the actual subdivided edges. A common index everywhere
    # along the cut keeps the return and the outer cheek continuous.
    def vertex(p):
        if p[2] < 21.5:
            return p[:3],-2.,(.14,.08,.06),.53,300.
        q,h,c,r,m = sculpt(p)
        h = min(h,fracture(q))
        if abs(h)<.001:
            h = .001 if h>0 else -.001
        return q,h,c,r,m
    data = list(map(vertex,pts))
    remap = {}
    seam = {}

    def retain(k):
        if k not in remap:
            p,h,c,r,m = data[k]
            remap[k] = mesh.pin(p,c,r,m)
        return remap[k]

    def trim(a,b):
        key = edge(a,b)
        if key not in seam:
            p,h,c,r,_ = data[a]
            q,g,d,s,_ = data[b]
            w = h/(h-g)
            seam[key] = mesh.pin(lerp(p,q,w),lerp(c,d,w),r+(s-r)*w)
        return seam[key]

    for face in faces:
        a = face[0]
        for j in range(1,len(face)-1):
            b,c = face[j],face[j+1]
            count = (data[a][1]>0)+(data[b][1]>0)+(data[c][1]>0)
            if count == 0:
                continue
            if count == 3:
                mesh.tris.append((retain(a),retain(b),retain(c)))
                continue
            out = []
            i = c
            for k in (a,b,c):
                if (data[i][1]>0) != (data[k][1]>0):
                    out.append(trim(i,k))
                if data[k][1]>0:
                    out.append(retain(k))
                i = k
            for k in range(2,len(out)):
                mesh.tris.append((out[0],out[k-1],out[k]))
    return mesh.cut_loops()


def upper_head(mesh, directory):
    raw,faces = read_cage(directory,"anim")
    pts = landmarks(raw,faces)
    for step in range(2):
        pts,faces = refine(pts,faces)
    pts,faces = refine(pts,faces,density)
    return excise(mesh, pts, faces)


def outline(mesh, edge_loop):
    """Keep the intricate nare, helix and skin edges at the outside.
    Arc-length stations relax toward a single inner cranial vault."""
    from bisect import bisect_right
    p = [mesh.points[i] for i in edge_loop]
    distances = [0.]
    for i in range(len(p)):
        distances.append(distances[-1]+norm(sub(p[(i+1)%len(p)],p[i])))
    length = distances[-1]

    def sample(d):
        c = d%length
        j = bisect_right(distances,c)-1
        t = (c-distances[j])/(distances[j+1]-distances[j])
        return lerp(p[j],p[(j+1)%len(p)],t)

    def station(target):
        i = min(range(len(p)),key=lambda j:norm(sub(p[j],target)))
        return distances[i]

    # Anchor the gathered inside at the nasal spine, cheeks, both
    # auricles and the occiput. A folded ear has a long outer edge
    # but consumes very little space on the inside of the cut.
    start = station((14.71,0.,25.37))
    sites = [(0.,0.)]
    for a, target in (
        (.246,(14.54,2.16,26.32)),(.796,(10.3,6.34,24.48)),
        (1.373,(4.47,7.96,28.06)),(1.836,(.92,8.85,28.54)),
        (2.413,(-4.,6.7,31.4)),(pi,(-7.08,.0,30.8)),
        (4.13,(-2.67,-7.09,30.49)),(4.45,(.83,-8.21,27.8)),
        (4.88,(5.31,-7.68,26.55)),(5.52,(11.51,-5.93,25.61)),
        (5.93,(13.39,-3.29,23.54))):
        sites.append(((station(target)-start)%length,a))
    sites.append((length,tau))
    if sites != sorted(sites):
        raise ValueError('Angular stations cross the cut out of order')
    for i,point in enumerate(p):
        d = distances[i]
        loc = (d-start)%length
        j = bisect_right(sites,(loc,100.))-1
        d0,f0 = sites[j]
        d1,f1 = sites[j+1]
        phase = f0+(f1-f0)*(loc-d0)/(d1-d0)
        fine = mean([sample(d+k*.063) for k in range(-3,4)])
        broad = mean([sample(d+k*.18) for k in range(-7,8)])
        yield point,fine,broad,phase


def inner_wall(station, t):
    p, close, broad, a = station
    co, si = cos(a), sin(a)
    # Close the back in deep shadow. The remaining front part turns
    # under the septum, exposing just one oblique sliver of hard palate.
    growth = ease((t-.12)/.433)
    recess = sat((t-.554)/.446)
    radial = 1.-.96*recess**1.56
    palate_x = 3.31 + (8.74*radial)*co
    palate_y = 6.27*radial*si
    palate_z = 27.24-.72*co+.48*si+3.04*max(-co,0.)**1.53
    palate_z += (35.27-palate_z)*ease(recess)
    rim = lerp(p,close,ease(t/.242))
    rim = lerp(rim,broad,ease((t-.113)/.317))
    x,y,z = lerp(rim,(palate_x,palate_y,palate_z),growth)
    # Irregular skin, the darker underside of the dermis, then small
    # lobules of exposed fat and a parted plane of fascia.
    chord = .54*sin(12.27*p[0]+2.86*p[1])+.46*cos(7.29*p[1]-5.76*p[0])
    stria = .61*sin(3.72*x+6.77*y+.43*sin(4.51*y))+.39*cos(7.77*x-2.48*y)
    bruised = .51*sin(1.96*x-1.73*y)+.49*sin(4.73*x+.72*y)
    lift = bump((t-.092)/.08)*ease(t/.082)
    crevice = bump((t-.195-.022*bruised)/.052)
    pads = bump((t-.274-.028*stria)/.097)
    fascia = bump((t-.382-.097*bruised)/.151)
    loose = (spot((p[0]-10.32)/.91,(p[1]-6.49)/.79)+
             spot((p[0]-12.48)/.79,(p[1]+4.66)/.72)+
             .56*spot((p[0]+2.39)/.88,(p[1]+7.23)/.61))
    # First descend fairly vertically, then roll inwards through an
    # irregular, rounded layer of dermis. The inward and outward lips
    # have different thicknesses at the nasal base and below the ear.
    depth = (.93+.138*bruised+.065*chord+.159*stria+.49*loose)
    fall = sin(.5*pi*sat(t/.255))*(1.-ease((t-.255)/.343))
    turn = ease(t/.302)*(1.-growth)
    radial = .068*lift-(.456+.072*bruised)*turn-.092*crevice
    x += co*radial
    y += si*radial
    z -= depth*fall
    z += .053*crevice-(.219+.127*stria+.134*bruised+.38*loose)*pads
    z += .134*fascia*stria+.079*chord*lift

    # The one mobile remnant grows out of the actual wall. Narrowing
    # the root behind the screen-left cheek leaves a split free edge.
    lobe = spot((p[0]-5.98)/.884,(p[1]-7.52)/1.41)
    span = lobe*ease(t/.197)*(1.-ease((t-.247)/.207))
    notch = bump((p[0]-6.21+.12*sin(13.*p[1]))/.142)
    x -= .354*span
    y += (.415+.22*sin(4.3*p[0]+5.2*t))*span
    z -= (1.93-.67*notch+.19*chord+.18*stria)*span

    # The palatine ledge slopes up behind the retained maxillary wall.
    # Two incomplete recesses open into the plate. Their walls taper
    # away with the bone, allowing the deeper vault to remain visible.
    shelf = spot((x-11.73+.123*y*y)/1.39,(y-.34)/2.24)
    plate = spot((x-10.43)/1.71,(y+1.16)/2.41)
    fissure = spot((y-.79+.52*(x-11.6)+.042*stria)/.244,(x-11.53)/.83)
    cleft = max(spot((x-11.81+.24*y)/.287,(y+.29)/.426),
                spot((x-11.55-.33*(y-1.12))/.36,(y-1.12)/.286))
    lost = spot((x-11.91+.17*(y+2.03))/.57,(y+2.03)/.74)
    socket = ease((cleft-.09)/.73)
    z += growth*(-2.06*shelf-.71*plate+.69*fissure+1.07*socket+.83*lost+
                 .168*stria*shelf-.135*bruised*plate)
    x -= .39*socket*growth
    under = ease((t-.448)/.291)
    curl = bump((t-.546)/.18)
    z += .36*curl*bruised*(1-shelf)
    x += .096*curl*stria*(1-shelf)

    color = lerp((.246,.158,.132),(.163,.087,.076),ease(t/.164))
    color = lerp(color,(.343,.256,.179),pads*(.66+.27*stria))
    color = lerp(color,(.232,.151,.124),fascia*(.72+.19*bruised))
    color = lerp(color,(.046,.025,.028),.751*crevice)
    color = lerp(color,(.315,.258,.196),sat(.86*shelf+.47*plate))
    color = lerp(color,(.029,.014,.018),sat(.99*socket+.51*fissure))
    color = lerp(color,(.024,.012,.018),under)
    color = mul(color,(1+.11*bruised+.14*stria)*(1-.64*ease((t-.682)/.28)))
    rough = .452-.133*crevice-.127*fascia+.061*shelf-.109*lift+.117*under
    return (x,y,z), color, rough, span


def line_cut(mesh, loops):
    rim = loops[0]
    sites = list(outline(mesh,rim))
    prev = rim
    # A dense bevel at actual skin resolution, then successively
    # coarser rings down in the cavity. The 2:1 transition shares
    # every edge on both sides, including the odd final segment.
    for j in range(1,37):
        t = j/36.
        halve = j in (6,15,27)
        if halve:
            sites = sites[::2]
        current = []
        for site in sites:
            p,c,r,span = inner_wall(site,t)
            wet = 40. if .144 < t < .428 or t>.689 or span>.001 else 39.
            mark = 340.+span if span>.001 else 300.
            current.append(mesh.pin(p,c,r,mark,wet))
        if halve:
            for i,a in enumerate(current):
                b = current[(i+1)%len(current)]
                k = 2*i
                start = prev[k]
                if k+1==len(prev):
                    mesh.quad(prev[0],start,a,b)
                    continue
                mid = prev[k+1]
                end = prev[(k+2)%len(prev)]
                mesh.tris.extend(((end,mid,b),(mid,a,b),(mid,start,a)))
        else:
            for i,b in enumerate(current):
                mesh.quad(prev[i],prev[i-1],current[i-1],b)
        prev = current
    centre = mesh.pin((3.31,0.,35.33),(.008,.005,.009),.63,kind=40.)
    for i in range(len(current)):
        mesh.tris.append((current[i],current[i-1],centre))
    # Secondary loops are local to the exposed ear or nose wall.
    for ring in loops[1:]:
        base = mean([mesh.points[k] for k in ring])
        end = mesh.pin(add(base,(0.,0.,.18)),(.067,.034,.031),.35)
        for i,k in enumerate(ring):
            mesh.tris.append((k,ring[i-1],end))


def eyes(mesh, directory):
    # The opaque actor shader samples iris pigment on its corneal
    # surface. The limbus and gaze come from the inset Studio irises.
    for side,suffix in ((1,"L"),):
        iris,_ = read_cage(directory,"anim.iris."+suffix)
        points,faces = read_cage(directory,"anim.sclera."+suffix)
        centre = mean(iris)
        iris_r = max(hypot(y-centre[1],z-centre[2]) for x,y,z in iris)
        base = len(mesh.points)
        for level in range(2):
            points,faces = refine(points,faces)
        for p in points:
            x,y,z = p
            u,v = y-centre[1],z-centre[2]-.042
            d = hypot(u,v)/iris_r
            a = atan2(v,u)
            vein = bump((v-.064-.047*sin(13.2*u)-.023*cos(18.3*u))/.037)
            iris = 1-ease((d-.803)/.19)
            iris *= ease((x-11.83)/.37)
            ray = .46*sin(21*a+.62*d)+.27*cos(39*a-2.1*d)+.27*sin(6*a+.49)
            collarette = bump((d-.55-.038*ray)/.12)
            pupil = 1-ease((d-.315-.013*ray)/.106)
            limbus = bump((d-.945)/.108)
            cloud = .036
            milk = (1-ease((d-.158-.076*ray)/.693))*(.781+.18*sin(6.7*u+4.8*v))
            worn = lerp((.331,.305,.274),(.241,.129,.124),vein*.61)
            fibre = mul((.096,.107,.085),1+.29*ray+.37*collarette)
            fibre = lerp(fibre,(.012,.012,.009),pupil)
            fibre = lerp(fibre,(.498,.499,.458),milk*cloud)
            pigment = lerp(worn,fibre,iris)
            pigment = lerp(pigment,(.039,.036,.035),limbus*.71)
            # The upper lid casts the darker part of the shadow. Keep
            # a thin dim return under the lower tear film.
            occlusion = .92-.53*ease((v+.13+.064*side*u)/.56)-.26*ease((d-1.01)/.93)
            pigment = mul(pigment,occlusion)
            wet = ease((x-11.74)/.941)
            mesh.pin(p,pigment,.162+.054*limbus,320.+wet,40.)
        for f in faces:
            mesh.quad(*(i+base for i in f))


def path(a,b,c,d,t):
    e,f,g = lerp(a,b,t),lerp(b,c,t),lerp(c,d,t)
    return lerp(lerp(e,f,t),lerp(f,g,t),t)


def maxilla(mesh):
    """A short, slanting piece of the anterior alveolar wall.
    One broken-through socket starts at the underside. The other is
    interrupted by the loss of its outside wall. No teeth survive.
    """
    resolution = 96

    def sample(u,v,w,pad):
        y = .846+2.738*v
        dx = u*.743
        relief = .051*sin(7.83*y+5.73*w)+.031*cos(12.2*y-1.78*w)
        grain = .72*sin(13.17*y+1.43*dx+4.77*w)+.28*sin(22.31*y-4.28*dx-1.37*w)
        seam = bump((y-1.659+.37*(1.-w)+.031*grain)/.128)
        edge = .27*ease((y-.743)/.89)-.43*ease((y-1.92)/.47)
        bottom = 23.448+.131*y*y-.223*y+edge+.142*grain+.193*sin(3.04*y+dx)
        bottom += .418*seam+.964*ease((-y-.03)/.91)+.314*ease((y-2.22)/.74)
        floor = w*w*w
        base_x = 13.17-.153*y*y+.167*v+.22*w
        broken = spot((dx-.229+.063*y)/.313,(y-.75-.146*dx)/.394)
        lost = spot((dx-.561)/.46,(y-2.27+.29*dx)/.447)
        hole = ease((broken-.076)/.78)*floor
        worn = ease((lost-.067)/.84)*w*w
        ridge = spot((y-1.21+.109*dx)/.47,(dx-.564)/.32)
        x = base_x+dx+pad*(relief+.128*ridge-.086*seam)
        x -= .244*hole+.386*worn+.142*ease((.2-u)/.7)*floor
        z = (1.-w)*26.83+w*bottom+1.19*hole+.741*worn
        z += pad*.086*grain
        stain = sat(.68*(1.-w)+.637*seam+.147*cos(y*4.82+3.94*w))
        color = lerp((.392,.318,.229),(.174,.111,.086),stain)
        color = lerp(color,(.043,.023,.023),sat(1.43*hole+1.07*worn))
        color = mul(color,.94+.083*grain+.161*u)
        return mesh.pin((x,y,z),color,.522+.042*grain-.118*worn-.093*hole)

    top = sample(0.,0.,0.,0.)
    profile = [(.72,.035),(.917,.19),(.986,.33)]
    profile.extend((1.+.014*sin(18.*t/13.),.33+.586*t/13.) for t in range(1,14))
    profile.extend((1.-(t/17.)**1.32,.917+.083*ease(t/5.)) for t in range(1,17))
    prev = []
    for radius,w in profile:
        ring = []
        for i in range(resolution):
            a = tau*i/resolution
            ring.append(sample(radius*cos(a),radius*sin(a),w,radius))
        for i in range(resolution):
            if prev:
                mesh.quad(prev[i-1],ring[i-1],ring[i],prev[i])
            else:
                mesh.tris.append((top,ring[i-1],ring[i]))
        prev = ring
    low = sample(0.,0.,1.,0.)
    for i in range(resolution):
        mesh.tris.append((low,prev[i],prev[i-1]))


# The points are in order around the cut. They follow the lateral edge,
# the pulled temple, the inside of the orbit, the nasal bank, and the
# short split left in the cheek. The next two lists describe the free
# edge of the fold, then the basin behind it, in the same order.
LANDMARKS = (
    (10.94,-5.97,30.07),(10.43,-6.37,31.21),(9.78,-6.63,32.49),
    (10.44,-6.39,33.21),(11.82,-5.67,33.47),(13.01,-4.69,33.19),
    (13.66,-3.01,32.39),(13.28,-1.66,31.69),(12.97,-1.28,30.73),
    (13.22,-1.33,29.66),(13.37,-1.81,28.81),(13.21,-2.71,27.91),
    (13.46,-2.92,26.91),(13.68,-2.59,25.89),(13.46,-3.48,24.72),
    (13.03,-4.38,25.41),(12.96,-4.56,26.58),(12.29,-5.17,27.69),
    (11.62,-5.86,28.79),(10.95,-6.19,29.42)
)

VALVE = (
    (11.864,-4.87,30.09),(11.461,-5.29,31.16),(10.618,-5.97,32.21),
    (10.718,-5.96,32.61),(11.384,-5.62,32.84),(11.91,-4.82,32.57),
    (12.611,-3.54,32.03),(12.786,-2.64,31.59),(12.821,-2.29,30.77),
    (12.968,-2.67,30.11),(13.139,-2.94,29.26),(13.184,-3.31,28.38),
    (13.256,-3.49,27.06),(13.504,-3.24,26.15),(13.435,-3.48,25.21),
    (13.128,-3.87,25.72),(13.024,-3.96,26.78),(12.668,-4.56,27.83),
    (12.11,-4.84,28.81),(12.044,-4.73,29.48)
)

BASIN = (
    (10.114,-5.24,30.74),(9.837,-5.66,31.41),(9.594,-5.91,31.94),
    (9.588,-5.74,32.35),(9.779,-5.36,32.52),(9.928,-4.91,32.57),
    (10.17,-4.04,32.24),(10.454,-3.47,31.85),(10.791,-3.04,31.36),
    (11.134,-2.85,30.71),(11.403,-2.94,29.95),(11.486,-3.27,29.51),
    (11.611,-3.48,28.93),(11.814,-3.65,28.39),(11.722,-4.05,28.23),
    (11.438,-4.41,28.57),(11.141,-4.84,29.08),(10.972,-5.07,29.62),
    (10.734,-5.13,29.93),(10.379,-5.08,30.37)
)


def catmull(values,f):
    k = int(f)
    t = f-k
    a,b,c,d = [values[(k+i)%len(values)] for i in (-1,0,1,2)]
    return tuple(b0+.5*t*(c0-a0+t*(2*a0-5*b0+4*c0-d0+t*(3*(b0-c0)+d0-a0)))
                 for a0,b0,c0,d0 in zip(a,b,c,d))


def trace(mesh,ring):
    from bisect import bisect_right
    pts = [mesh.points[k] for k in ring]
    zero = min(range(len(pts)),key=lambda i:norm(sub(pts[i],LANDMARKS[0])))
    ring = ring[zero:]+ring[:zero]
    pts = pts[zero:]+pts[:zero]
    length = [0.]
    for a,b in zip(pts,pts[1:]+pts[:1]):
        length.append(length[-1]+norm(sub(a,b)))
    at = [length[min(range(len(pts)),key=lambda j:norm(sub(pts[j],p)))]
          for p in LANDMARKS]+[length[-1]]
    if any(a>=b for a,b in zip(at,at[1:])):
        raise ValueError("Out-of-order opening landmarks")
    stations = []
    for i,p in enumerate(pts):
        k = bisect_right(at,length[i])-1
        f = k+(length[i]-at[k])/(at[k+1]-at[k])
        avg = mean([pts[(i+j)%len(pts)] for j in range(-3,4)])
        stations.append((p,avg,f,catmull(VALVE,f),catmull(BASIN,f)))
    return ring,stations


def aperture_drive(p):
    x,y,z = p
    if y>=-.09 or z<=FLOOR or z>=CREST or x<6.3:
        return 0.
    centre,inner,outer = aperture(z)
    off = -y-centre+.148*max(0.,11.54-x)**2
    sign = 1. if off>0 else -1.
    size = outer if off>0 else inner
    bearing = ease(abs(off)/max(.257,size))
    broad = .594+.406*ease((z-25.08)/3.58)
    reach = 3.34 if sign>0 else 1.68
    drain = 1.-ease((abs(off)-size)/reach)
    hold = ease((z-FLOOR)/1.52)*ease((CREST-z)/1.54)
    strength = 1. if sign>0 else .475+.198*ease((29.7-z)/1.79)
    return (sign*strength*hold*broad*bearing*drain*
            ease((-y-.24)/1.32)*ease((x-6.3)/2.95))


def channel(station,t):
    p,smooth,f,lip,basin = station
    a = tau*f/len(VALVE)
    lateral = cos(a)
    up = sin(a)
    high = bump((f-3.11)/1.89)
    pulled = bump((f-14.18)/2.27)
    # A widening, lifted lateral valve. Medially its shorter companion
    # is set deeper, just inside the missing orbital floor.
    taper = .62+.38*ease((p[2]-25.9)/3.71)
    curl = .65*lateral+.19*sin(2.8*a)
    if t<.241:
        s = t/.241
        start = lerp(p,smooth,ease(s/.49))
        base = lerp(start,lip,.413)
        base = add(base,(.268+.11*up,-.031*curl,-.027*up))
        top = add(lip,(.264-.115*high,.102*curl,-.128*up))
        position = path(start,base,top,lip,s)
    elif t<.584:
        s = (t-.241)/.343
        base = add(lip,(-.314,.106*curl,-.116*up))
        top = add(basin,(.538,-.413*curl,.162*up))
        position = path(lip,base,top,basin,s)
    else:
        s = (t-.584)/.416
        # The deep wall turns behind the upper fold. The bend hides
        # the end of the meatus even when the outside is stretched.
        y0 = -4.661-.946*lateral+.118*up
        z0 = 31.04+1.13*up-.168*lateral
        b = add(basin,(-.595,.174*lateral,.153-.142*up))
        c = (8.077,y0+.26*up,z0+.24)
        d = (6.67,-5.31-.116*lateral,32.52+.148*up)
        position = path(basin,b,c,d,s)

    x,y,z = position
    ripple = .473*sin(4.27*f+.84*sin(6.34*t+f))+.375*cos(10.4*f-6.29*t)
    texture = .51*sin(9.3*z-4.08*x+1.87*y)+.395*cos(15.29*y+6.31*z+.83*sin(7.2*x))
    lip_line = .213+.024*sin(f*1.31)+.016*ripple
    lip_turn = bump((t-lip_line)/.102)
    # The crease bifurcates in the depth of the chamber. Its high
    # taper merges into the side of the vault, avoiding a circular rim.
    stem = .411+.096*sin(.738*f+.27)+.012*ripple
    arch = spot((t-stem)/.073,(f-7.18)/3.29)
    hollow = spot((t-stem-.086)/.067,(f-6.31)/3.61)
    fork = spot((t-.523+.081*(f-7.98))/.059,(f-7.91)/1.24)
    guard = spot((t-.273-.029*sin(2.53*f))/.132,min(f,20.-f)/1.86)
    seam = spot((t-.352-.071*sin(f))/.045,(f-12.31)/1.91)
    wax = spot((t-.252)/.142,(f-10.72)/1.97)
    trace = .053*ripple+.036*texture
    r = (.532*arch+.19*fork-.163*hollow+.34*guard-.081*seam+.092*wax)
    r += (.063+.059*up+trace)*lip_turn
    x += (.304*arch+.151*fork+.297*guard+.11*wax-.117*hollow+
          .079*lip_turn*ripple+.046*texture)*ease(t/.089)*(1-ease((t-.59)/.29))
    y += lateral*r*taper
    z -= (up*r+.059*lip_turn*texture-.035*seam)*taper
    # A short stretch of pale cartilage under the swept membrane.
    ivory = high*bump((t-.167-.039*ripple)/.133)+.539*wax
    wet = sat(.248*lip_turn+.54*guard+.427*arch+.44*seam+.214*fork)
    color = lerp((.341,.23,.181),(.234,.111,.093),ease(t/.263))
    color = lerp(color,(.439,.318,.218),sat(.84*ivory+.488*arch+.174*fork))
    color = lerp(color,(.251,.155,.133),.68*guard)
    color = lerp(color,(.069,.033,.037),sat(.66*seam+.87*hollow))
    color = lerp(color,(.025,.011,.014),ease((t-.406-.036*ripple)/.337))
    color = mul(color,(1.+.117*texture+.095*ripple)*(1.-.78*ease((t-.733)/.215)))
    rough = .468-.231*wet+.049*texture+.121*ease((t-.584)/.348)
    drive = aperture_drive(p)*(1.-ease((t-.226)/.571))
    drive *= 1.-.133*lip_turn*pulled
    return (x,y,z),color,rough,drive


def listening_cleft(mesh,opening,wall_start):
    # Surface tags include the surrounding cheek, right up to the
    # shared boundary. The free ear-side flap stays on its own tag.
    for i,p in enumerate(mesh.points):
        color,r,mark,kind,w,part,depth = mesh.attrs[i]
        if mark!=300. or p[1]>0. or p[0]<6.3:
            continue
        drive = aperture_drive(p)
        if i>=wall_start:
            drive *= ease((p[0]-9.36)/2.67)
        if abs(drive)>.0001:
            mesh.attrs[i] = color,r,350.,kind,drive,part,0.
    ring,stations = trace(mesh,opening)
    prev = ring
    for j in range(1,86):
        t = j/85.
        current = []
        for station in stations:
            p,color,r,drive = channel(station,t)
            kind = 39. if t<.204 else 40.
            current.append(mesh.pin(p,color,r,350.,kind,drive,depth=t))
        for i,k in enumerate(current):
            mesh.quad(prev[i],prev[i-1],current[i-1],k)
        prev = current
    end = mesh.pin((6.54,-5.33,32.63),(.004,.002,.003),.63,350.,40.,depth=1.)
    for i,v in enumerate(prev):
        mesh.tris.append((v,prev[i-1],end))


def fracture(p):
    """Height of the irregular break in the vault at this point."""
    x,y,z = p
    # High on the surviving eye side, split down toward the far temple.
    # Leave solid bone around the orbit and the ledge of the cheek.
    wall = 37.83 + .079*(x-1.6) + .22*y - 1.68*ease((x-6.9)/5.)
    wall -= .66*spot((x-10.)/2.86,(y-.5)/3.07)
    broken = .18*sin(3.2*x+1.28*y) + .095*sin(.75*x-5.4*y)
    groove = 2.81*spot((x-9.17)/4.41, (y+3.87)/4.32)
    notch = 1.68*spot((x+4.68)/2.24,(y+.72)/4.36)
    return max(34.08+.14*sin(x*1.26+y*3.13),wall+.651*sin(x*.622+y*.29)+.37*cos(1.27*y-.7*x)+broken-groove-notch) - z


def chamber(p):
    x,y,z = p
    shell = ease((.67-y)/5.27)
    # The temporal crest collapses into the gap. A short overhang
    # remains on the lateral margin of the empty orbit.
    recess = ease((z-32.3)/5.36)*ease((10.0-x)/9.3)
    shoulder = spot((x-4.6)/4.3,(z-34.48)/3.55)*shell
    pt = x + 1.04*recess*ease((2.1-x)/8.35)
    r = y*(1.0-.036*recess)-.23*shoulder
    h = z-.54*recess-.3*shoulder
    run = ease((10.73-x)/7.63)
    bridge = spot((x-6.44)/5.32,0.)*ease((-y-3.41)/2.86)
    middle = 32.74+.257*(10.27-x)+.337*sin(.533*x-1.09)
    dist = z-middle+.09*sin(1.47*x+.583*y)
    wide = .571+.87*run+.226*bump((x-7.36)/1.73)
    well = bridge*bump(dist/wide)
    pleat = bridge*spot((dist-.883*wide)/(.387+.27*run),(x-6.91)/4.89)
    scoop = bridge*spot((dist+.93*wide)/(.77+.34*run),(x-3.72)/4.81)
    film = bridge*spot((dist-.213*wide)/(.286+.14*run),(x-7.9)/3.68)
    pt += -.386*well+.249*pleat-.168*film
    r += .864*well-.38*pleat-.274*scoop+.173*film
    h += .219*well-.204*pleat+.112*scoop
    return (pt,r,h),well,pleat,film,shoulder


def crown(mesh, top):
    """Cross-section of the reflected scalp, paired tables and inner dura."""
    sites = []
    n = len(top)
    points = [mesh.points[i] for i in top]
    # The boundary comes from intersecting actual skin edges. Use length
    # along that curve for the smaller irregularities of the broken bone.
    arc = 0.
    for i,p in enumerate(points):
        arc += norm(sub(p,points[i-1]))
        x,y,z = p
        axis = unit(((x-2.18)*.082, y*.101, (z-32.61)*.075))
        edge = unit((axis[0],axis[1],.0))
        color = mesh.attrs[top[i]][0]
        q = .46*sin(1.71*arc+.9)+.327*sin(4.2*arc+.3)+.115*sin(12.39*arc)
        plate = ease(.58+.75*sin(.967*arc+1.25)+.293*cos(.388*arc))
        wedge = ease(.411+1.23*sin(3.72*arc-1.3)+.417*sin(9.32*arc))
        flake = plate * (.19+.75*wedge)
        clotted = sat(.624+.35*sin(arc*.529)+.21*cos(1.41*arc)+.19*q)
        sites.append((p,axis,edge,arc,color,q,plate,flake,clotted))
    prev = top
    # True rolled skin and thin planes of subcutaneous fat, retracted
    # aponeurosis, two compact bone tables with an irregular cancellous
    # layer between, a dark subdural pocket and a partially reflected flap.
    table = [
        (.051,.093,(.31,.15,.104),.493,39.,360.,0.),
        (.138,.131,(.176,.052,.029),.296,39.,360.,0.),
        (.196,.038,(.087,.011,.012),.284,40.,361.,0.),
        (.218,-.162,(.272,.127,.066),.357,39.,361.,0.),
        (.276,-.252,(.153,.043,.021),.382,39.,361.,0.),
        (.314,-.322,(.069,.011,.012),.239,40.,361.,0.),
        (.363,-.303,(.482,.391,.278),.524,35.,362.,.06),
        (.378,.037,(.525,.414,.267),.496,35.,362.,.74),
        (.405,.113,(.624,.476,.317),.533,35.,362.,1.),
        (.481,.079,(.52,.394,.232),.571,35.,362.,1.),
        (.487,-.067,(.285,.152,.076),.56,35.,363.,.94),
        (.556,-.138,(.231,.125,.071),.61,35.,363.,.83),
        (.662,-.125,(.307,.159,.087),.59,35.,363.,.75),
        (.793,-.21,(.205,.086,.046),.574,35.,363.,.72),
        (.819,-.16,(.412,.319,.211),.462,35.,362.,.82),
        (.877,-.126,(.557,.429,.291),.482,35.,362.,.94),
        (.942,-.172,(.357,.267,.181),.53,35.,362.,.91),
        (.962,-.496,(.187,.103,.057),.42,35.,362.,.63),
        (.998,-.621,(.071,.009,.009),.252,40.,364.,.43),
        (1.068,-.557,(.173,.042,.031),.224,40.,364.,.23),
        (1.107,-.274,(.367,.256,.177),.306,39.,365.,.21),
        (1.168,-.192,(.342,.239,.184),.242,40.,365.,.11),
        (1.235,-.487,(.235,.135,.094),.235,40.,365.,.06),
        (1.301,-1.28,(.068,.008,.009),.334,40.,364.,0.),
        (1.476,-2.48,(.021,.002,.004),.483,40.,364.,0.),
    ]
    for j,(depth,h,c,r,kind,tag,split) in enumerate(table):
        row=[]
        for p,N,edge,a,orig,q,plate,flake,stain in sites:
            trabecula = sin(8.55*a+1.53*j)*sin(17.9*a+1.64*j)
            chip = .62*flake+.26*plate+.2*q
            blood = stain*stain
            galea = sat(1.-abs(j-3)*.286)
            raw = lerp(c,orig,.35 if j==0 else 0.)
            if kind==35.:
                exposed = .176*plate+.452*flake
                raw = lerp(raw, (.137,.027,.015), sat(.86*blood+.083*q-.15*exposed))
                if tag==363.:
                    raw = mul(raw, .831+.45*trabecula)
            elif tag==365.:
                raw=lerp(raw,(.113,.019,.014),.53*stain)
            else:
                raw = mul(raw,1.03+.084*q-.44*blood+.107*trabecula)
            scar = (plate*(.143+.11*trabecula) + .215*q) * galea
            flap = max(0.,cos(.676*a-.75))**6 * sat(1.-.46*abs(j-21))
            flap*=.72+.181*sin(5.78*a)
            # The outer tables and the softer returns do not separate
            # evenly. Several arcs have lost virtually all of one lip.
            loss = ease(.4+.82*sin(.659*a+1.94)+.427*cos(1.781*a))
            layer = (1.+.217*q+.116*cos(.89*a)-.286*loss)
            loss2 = ease(.42+.59*sin(1.39*a+1.7)+.51*cos(.796*a-.3))
            exposure = ease((j-5)/4.)*ease((17-j)/4.)
            buckling = sin(.98*a+1.22)+.47*sin(2.19*a+3.15)
            chip += .375*buckling+.24*trabecula
            chip -= loss*(.731+.27*loss2)
            scar += (.92*plate-.35*stain)*galea-.24*q*loss2
            flap *= loss2*(1.091+.56*sin(a*.37))
            if 18<=j<=23:
                raw=lerp(raw,(.048,.007,.009),.71*loss2)
            if j>2 and j<17:
                raw=mul(raw,1.-.456*loss2)
            displacement = depth*layer + .85*flap
            displacement += (.096*q+.075*trabecula)*exposure
            point = sub(p,mul(edge,displacement))
            point = add(point,(0.,0.,h+split*(1.17*chip-.38)+scar+1.22*flap))
            row.append(mesh.pin(point,raw,r-.035*stain,tag,kind,depth=a))
        for i in range(n):
            mesh.quad(prev[i],prev[i-1],row[i-1],row[i])
        prev = row
    # The bottom is hidden in the living cavity, behind the dura.
    end = mesh.pin((2.64,0.,32.28),(.016,.003,.003),.54,364.,40.,depth=0.)
    for i,k in enumerate(prev):
        mesh.tris.append((k,prev[i-1],end))


def cortex(mesh):
    """One continuous cortex with separate sulcal fields on either side.
    Arc lengths and depths in cage cm. Designed for this collapsed vault.
    """
    import numpy as np
    columns, rings = 324, 244
    a,b = np.meshgrid(np.linspace(-pi/2.,pi/2.,rings+2)[1:-1],
                      np.linspace(-pi,pi,columns,endpoint=False),indexing='ij')
    s,c = np.sin,np.cos
    def bell(x):
        return np.exp(-x*x)
    u = 7.94*(a+pi/2.)
    v = b*6.26
    side = np.where(v>0.,1.,-1.)
    # Inconsistent lobulation and meandering of the largest furrows.
    # Anterior is toward positive X, u increases from pole to pole.
    D = abs(v)
    U = u+.23*s(1.89*v+.41*u)+.121*c(3.37*v+.91*u)+.64*s(.81*v+.27*u)+.19*side
    V = D+.39*c(1.028*u+.4*v)+.112*s(2.47*u+v)+.12*s(3.36*u-.93*v)+.14*side
    valley = np.zeros_like(U)
    pool = np.zeros_like(U)
    def line(x,y,z,start,end,strength=1.,span=1.):
        # Finite, round-ended curved crease with shoulders that widen
        # toward its longest uninterrupted stretch.
        d = np.hypot(x-z,np.maximum(0.,np.maximum(start-y,y-end)))
        width=(.145+.058*s(.486*y+1.37*x)+.027*c(2.38*y-v))*span
        w = .67*bell(d/width)+.33*bell(d/(width+.418*span))
        np.maximum(valley,w*strength,out=valley)
        np.maximum(pool,bell(d/(width+.082))*strength,out=pool)
    # Central, pre- and postcentral sulci and the interparietal fork.
    line(U,V,11.82+.236*V+.361*c(1.341*V),-.29,8.33+.42*side,1.23,1.13)
    line(U,V,14.24+.187*V+.36*c(.94*V),.84,5.42-.82*side,1.08)
    line(U,V,14.58+.071*V+.26*c(2.12*V),5.92,8.76,.88)
    line(U,V,9.62+.206*V+.29*s(1.94*V),.66,6.74+.51*side,.91)
    line(V,U,3.84+.74*s(.694*U),3.62,10.59,1.09,1.16)
    line(V,U,6.56+.437*c(1.72*U),7.52,11.62,.93)
    line(U,V,7.32+.37*c(1.35*V),-.03,3.12,.84)
    line(U,V,5.25+.83*s(1.224*V+.7),1.54,5.19,.93,.79)
    line(U,V,3.01+.61*s(.82*V),.22,6.64,.95,.85)
    line(V,U,1.77+.281*s(1.77*U),1.58,5.47,.68,.87)
    line(V,U,8.31+.47*c(.77*U),3.22,8.27,.91)
    # Two broken frontal branches and lateral fissure. Frontal and
    # temporal lobes have different direction and spacing.
    line(V,U,2.28+.314*s(1.45*U),13.88,20.43-.73*side,1.04,.93)
    line(V,U,4.89+.48*c(1.32*U),14.81,22.98,.94)
    line(U,V,17.91+.42*s(2.*V),-.16,1.76+.43*side,.73,.84)
    line(U,V,18.68-.048*V+.23*s(2.74*V),3.19,6.1,.85)
    line(U,V,20.93+.415*c(1.58*V),1.13,4.31,.79)
    line(V,U,6.73+.33*c(1.81*U),16.34,20.03,.87)
    line(V,U,8.78+.88*s(.345*U-4.12)+.67*bell((U-16.21)/1.57),7.3,18.12,1.32,1.09)
    line(V,U,11.13+.51*c(.844*U),5.3,18.89,1.09)
    line(V,U,13.32+.42*c(1.4*U),6.7,14.61,.82)
    line(U,V,8.57+.57*s(1.13*V),4.39,7.31,.86,.77)
    line(U,V,16.07+.39*s(1.33*V),.11,2.32,.62,.64)
    # Deep longitudinal cleft. Individual lobes settle into a low
    # injured basin, with a compressed edge on the side of the orbit.
    median=abs(v-.127*s(.77*u+.5)-.121*c(.57*u))
    cleft=1.47*bell(median/.206)+.51*bell(median/.673)
    radial=c(a)
    colour=bell((D-3.78)/7.)*(.59+.41*s(.432*U-.61*V))
    wash=.543+.165*s(.58*v-.451*u)+.14*c(.323*U-.82*v)+.052*s(5.19*u+2.63*v)
    stain = bell((U-16.91)/4.28)*bell((v+5.64)/4.12)
    relief=.41+.22*wash+.11*s(1.1*v+.34*U)
    fold = (relief*valley + cleft)*radial**.6
    height = .18*s(.76*V+.67*U)+.092*c(1.96*v+.87*U)+.038*c(3.67*v-3.12*U)
    x = 2.417 + (8.20-.611*fold)*s(a)
    y = -.21+radial*s(b)*(6.199-fold+.285*height)
    z = 34.27+.069*(x-1.8) + .12*y + radial*c(b)*(5.17+height-fold)
    z -= .53*bell((x+1.21)/2.78)*bell((y+2.97)/3.68)
    z -= .578*stain
    # Subarachnoid vessels. Pulse is shared with the membrane, narrowing
    # toward the sagittal cleft. Branches die away before they reach bone.
    vein = np.zeros_like(x)
    capillary = np.zeros_like(x)
    def branch(t,horizontal,lateral,a0,a1,w):
        q = np.clip((t-a0)/(a1-a0),0.,1.)
        centre = lateral+.072*s(2.91*t+.431*a0)+.037*c(4.32*t+.78*a1)
        d = abs(horizontal-centre)
        amp = (np.sin(pi*q)**.48)
        np.maximum(vein,bell(d/(w*(1.-.52*q)))*amp,out=vein)
        np.maximum(capillary,bell(d/(w+.111))*amp,out=capillary)
    branch(v,u,10.017+.54*v+.49*c(.676*v),-9.78,.08,.128)
    branch(v,u,16.731-.38*v+.33*s(1.198*v),-2.41,-8.73,.137)
    branch(u,v,-4.19+.449*c(.872*u),8.12,14.53,.069)
    branch(v,u,15.52+.32*v+.31*s(1.5*v),8.21,.08,.104)
    branch(v,u,6.97-.27*v+.61*s(.713*v),.1,7.12,.107)
    branch(u,v,1.18+.31*c(.8*u),14.58,20.81,.082)
    branch(u,v,-2.21+.314*s(.874*u)-.158*(u-8.),6.8,14.84,.11)
    branch(u,v,-4.66+.18*s(.68*u)+.42*(u-8.),4.2,9.36,.093)
    branch(u,v,-2.15+.215*c(.869*u)+.523*(u-12.),8.91,14.43,.078)
    branch(v,u,3.81+.11*v+.45*s(2.*v),-5.61,1.79,.096)
    branch(v,u,18.76-.462*v+.214*s(1.97*v),-6.614,-.76,.123)
    branch(u,v,-1.78-.436*s(1.27*u)-.53*(u-17.77),14.24,20.8,.078)
    z+=.047*capillary+.125*vein
    fog=.5+.22*s(2.*u+3.16*v)+.17*c(.72*v-.67*u)+.094*s(7.19*v+5.42*u)
    z+=.04*fog

    # Multiply broad colour, pooling in recesses and dark branches.
    # The folds share the same material response, not painted shadows.
    D1=np.minimum(1.,np.maximum(pool,.89*bell(median/.413)))
    occlusion=(1.-.69*D1)*np.clip(.55+.65*c(b),.32,1.)
    red=(.327+.21*wash-.16*stain-.347*vein-.026*capillary+.047*fog)
    green=(.161+.104*wash-.129*stain-.231*vein-.069*capillary+.013*colour)
    blue=(.108+.076*wash-.078*stain-.104*vein-.031*capillary+.026*colour)
    rgb = np.maximum(.005,np.stack([red,green,blue],axis=-1)*occlusion[...,None])
    rough = .18+.072*wash-.083*capillary+.034*D1
    drive = radial*np.clip(.56+.65*c(b),0.,1.)*(1.-.412*D1)
    previous = []
    for P,C,R,F,H in zip(np.stack([x,y,z],axis=-1).tolist(),rgb.tolist(),
                          rough.tolist(),drive.tolist(),D1.tolist()):
        row = [mesh.pin(tuple(p),tuple(q),k,370.,40.,w,depth=h)
               for p,q,k,w,h in zip(P,C,R,F,H)]
        if previous:
            for i in range(columns):
                mesh.quad(previous[i-1],row[i-1],row[i],previous[i])
        else:
            pole=mesh.pin((-5.406,-.21,33.771),(.074,.019,.017),.34,370.,40.,depth=1.)
            for i in range(columns):
                mesh.tris.append((pole,row[i-1],row[i]))
        previous=row
    pole=mesh.pin((10.444,-.21,34.623),(.074,.019,.017),.34,370.,40.,depth=1.)
    for i in range(columns):
        mesh.tris.append((pole,previous[i],previous[i-1]))


def reshape(mesh):
    for i,p in enumerate(mesh.points):
        if p[2]<25.:
            continue
        q,well,pleat,film,shoulder = chamber(p)
        color,rough,tag,kind,drive,part,depth = mesh.attrs[i]
        cold = .171*shoulder+.116*pleat
        color = lerp(color,(.286,.252,.214),cold)
        color = lerp(color,(.104,.068,.069),sat(.456*well+.179*film))
        color = mul(color,1.+.093*pleat)
        if p[2]>31. and tag==300.:
            # Discolouration spreads from the rolled margin through
            # disrupted scalp, ending in a few narrow gravity runs.
            x,y,z=p
            d=max(0.,fracture(p))
            a=atan2(y,x-2.21)
            dark=ease(1.-d/(.85+.39*cos(7.15*a)))
            seep=sin(7.72*x+1.3*y)+sin(5.1*y+.681*z)+sin(4.31*x-.83*y+3.62*z)
            bruise=ease((2.38+.216*seep-d)/2.316)*(.64+.26*sin(2.9*a+.73))
            gash=abs(cos(8.46*a+.035*z+.063*sin(z*2.77)+.046*seep))
            trickle=ease(1.-gash/.061)*ease((3.06-d)/1.33)*ease(1.7*sin(38.73*a))
            color=lerp(color,(.136,.069,.081),sat(bruise+.05*seep*bruise))
            color=lerp(color,(.086,.013,.012),sat(.86*dark+.82*trickle))
            rough-=.147*sat(dark+trickle)
        mesh.points[i] = q
        mesh.attrs[i] = color,rough-.097*film-.051*well,tag,kind,drive,part,depth


def main(directory, output):
    head = Head()
    loops = upper_head(head,directory)
    rim = loops[0]
    top = max(loops,key=lambda ring: mean([head.points[i] for i in ring])[2])
    opening,*other = [ring for ring in loops[1:] if ring!=top]
    if len(opening)<300 or mean([head.points[i] for i in opening])[1]>-2.:
        raise ValueError("Missing the orbital cleft")
    wall_start = len(head.points)
    line_cut(head,[rim,*other])
    listening_cleft(head,opening,wall_start)
    eyes(head,directory)
    maxilla(head)
    reshape(head)
    crown(head,top)
    cortex(head)
    head.save(output)
    print(f"Last Applause. {len(head.points)} vertices, {len(head.tris)} triangles.")


if __name__ == "__main__":
    if len(sys.argv)!=3:
        raise SystemExit(__doc__)
    main(Path(sys.argv[1]),Path(sys.argv[2]))



