#!/usr/bin/env python3
"""The Third Balcony. Deterministic OSS1 sculpt from the unrigged Studio adult female.
Usage: python3 -B Art/orra_balcony.py Art/Anatomy/Balcony Art/Anatomy/Balcony/Fall.orra OrraMetal/GalleryRoots.hpp
Coordinates and attachment numbers are shared with GalleryRig.hpp.
No action, libraries, environment paths, scene state or network inputs.
"""
import hashlib, json, sys, struct
from math import sqrt, sin, cos, exp, pi, atan2, acos, isfinite
from pathlib import Path

SOURCE = {
    'female':       'f1dff5a076e6135c42ad8c6a749cfc4f173ce2927b24603118b5deb6fc029f35',
    'female.eye.L': '9ec3c809fd943caeedc64756cb2e44ee4057fc71e40a19d1007a048b38d1eb44',
    'female.eye.R': 'a4651ee5c288362a5897b254d635bb7258e232220b476ea80b3b54fa95180c11',
}
if len(sys.argv)!=4: raise SystemExit(__doc__)
CAGES, OUTPUT, ATTACHMENTS = map(Path,sys.argv[1:])
X,Y,Z=(1,0,0),(0,1,0),(0,0,1)
def add(a,b): return a[0]+b[0],a[1]+b[1],a[2]+b[2]
def sub(a,b): return a[0]-b[0],a[1]-b[1],a[2]-b[2]
def mul(a,t): return a[0]*t,a[1]*t,a[2]*t
def mix(a,b,t): return add(mul(a,1-t),mul(b,t))
def dot(a,b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):return mul(a,1/sqrt(dot(a,a)))
def sat(x):return max(0.,min(1.,x))
def ramp(a,b,x):
    k=sat((x-a)/(b-a))
    return k*k*(3.-2.*k)
def peak(x):return 1./(1+x*x)
def bell(x):return exp(-x*x)
def lerp(t,pts):
    if t<=pts[0][0]: return pts[0][1]
    for (p,a),(q,b) in zip(pts,pts[1:]):
        if t<=q:return a+(b-a)*(t-p)/(q-p)
    return pts[-1][1]
def mean(pts):
    n=len(pts)
    return tuple(sum(q)/n for q in zip(*pts))
def link(k):return k,k,0.
def blend(i,j,w):return (i,i,0.) if w<=0 else (j,j,0.) if w>=1 else (i,j,w)
def joint(z,parts):
    i=parts[0][0]
    for j,h,r in parts[1:]:
        if z<h+r:return blend(i,j,ramp(h-r,h+r,z))
        i=j
    return link(i)
def spine(z):
    return joint(z,[(0,), (1,262,15),(2,291,17),(3,335,19),(4,378,18),(5,426,10),(6,450,6)])
def arm(s,z,x,skin):
    a=7 if s>0 else 11
    i,j,w=joint(z,[(a+3,), (a+2,211,3.3),(a+1,227+4.43*ramp(-1.9,-7.2,skin),5.2),(a,324,16)])
    return (j,i,1-w) if i!=j else (i,j,w)
def leg(s,z):
    a=15 if s>0 else 18
    i,j,w=joint(z,[(a+2,), (a+1,21,7),(a,138,17),(0,250,20)])
    return (j,i,1-w) if i!=j else (i,j,w)

def fingers(s,x,z,skin):
    a,b,w=arm(s,z,x,skin)
    # The original Studio web joins before the last metacarpal.
    # Use the distal side of each web and a continuous influence there.
    if z>223 or b not in (9,10,13,14):return a,b,w
    if z>208 and x>8.9:
        d=4
        free=sat((219.7-z)/9.4)*ramp(8.9,12.2,x)
    else:
        f=ramp(208,195,z)
        traces=(-6.36-.6*f,-2.86+1.04*f,.61+4.27*f,4.98+5.8*f)
        d=min(range(4),key=lambda i: abs(traces[i]-x))
        free=sat((207.4-z)/(12.8,14.9,14.7,10.2)[d])
    if free<=0:return a,b,w
    return a,b+(2+d)*100+.25*free,w

def base(name):
    data=(CAGES/(name+'.json')).read_bytes()
    if hashlib.sha256(data).hexdigest()!=SOURCE[name]:raise ValueError('Wrong source mesh '+name)
    d=json.loads(data)
    if d['crease_edge'] or d['crease_vert']:raise ValueError('Unexpected crease')
    return d['vertices'],d['faces']

def subdivide(points,faces):
    # A single uniform Catmull-Clark pass. Preserve free boundaries.
    nf=len(faces); n=len(points)
    edge={}; adj=[[] for _ in points]; near=[[] for _ in points]
    center=[]
    def key(i,j):return (i,j) if i<j else (j,i)
    for k,f in enumerate(faces):
        center.append(mean([points[i] for i in f]))
        for j,i in enumerate(f):
            b=f[j-1]
            adj[i].append(k)
            edge.setdefault(key(i,b),[]).append(k)
    eid={}; out=[]; mid=[]
    for (i,j),ff in edge.items():
        eid[i,j]=n+nf+len(mid)
        near[i].append(j);near[j].append(i)
        mid.append(mean([points[i],points[j]]+[center[k] for k in ff]) if len(ff)==2 else mix(points[i],points[j],.5))
    for i,p in enumerate(points):
        nn=near[i]
        cuts=[j for j in nn if len(edge[key(i,j)])!=2]
        if len(cuts)==2:out.append(mix(p,mean([points[j] for j in cuts]),.25))
        elif not nn or cuts:out.append(p)
        else:
            total=add(mean([center[k] for k in adj[i]]),mean([points[j] for j in nn]))
            out.append(add(p,mul(sub(total,mul(p,2)),1./len(nn))))
    quads=[]
    for k,f in enumerate(faces):
        for j,i in enumerate(f):quads.append((i,eid[key(i,f[(j+1)%len(f)])],n+k,eid[key(i,f[j-1])]))
    return out+center+mid,quads

vertices=[]
triangles=[]
def vertex(p,c,mat,rough,skin):
    vertices.append((tuple(p),tuple(c),mat,rough,skin))
    return len(vertices)-1
def face(a,b,c,d=None):
    triangles.append((a,b,c))
    if d is not None:triangles.append((a,c,d))
def lattice(n,m,point,wrap=True,reverse=False):
    rows=[]
    for j in range(m+1):
        row=[vertex(*point(i/n,j/m)) for i in range(n if wrap else n+1)]
        if j:
            prev=rows[-1]
            for i in range(n):
                k=(i+1)%len(row)
                if reverse:face(prev[i],row[i],row[k],prev[k])
                else:face(prev[i],prev[k],row[k],row[i])
        rows.append(row)
    return rows

# Coherent accents on the garments, hair, comb, earring and settings.
# This builder is never used as a limb, hand, face or body substitute.
def cord(path,thickness,color,material,rough,skin,sides=6,squeeze=1.):
    normal=None; prev=None
    for j,p in enumerate(path):
        z=unit(sub(path[min(j+1,len(path)-1)],path[max(0,j-1)]))
        if normal is None:normal=X if abs(z[0])<.76 else Y
        y=unit(cross(z,normal)); normal=cross(y,z)
        r=thickness(j/(len(path)-1)) if callable(thickness) else thickness
        w=skin(j,p) if callable(skin) else skin
        row=[]
        for i in range(sides):
            a=2*pi*i/sides
            row.append(vertex(add(p,add(mul(normal,r*cos(a)),mul(y,r*squeeze*sin(a)))),color,material,rough,w))
        if prev:
            for i in range(sides):face(prev[i-1],prev[i],row[i],row[i-1])
        prev=row

# Linear reflectances. Light on the thread or the stones comes from the scene.
black=(.026,.032,.046)
mourning=(.041,.053,.082)
satin=(.067,.085,.127)
lace=(.186,.215,.251)
ash=(.571,.573,.554)
irisgrey=(.15,.185,.203)
platinum=(.421,.44,.46)
silver=(.493,.516,.541)
jet=(.028,.032,.037)
hair=(.106,.109,.126)
def skincolour(x,y,z):
    m=.946+.059*sin(.64*z+.73*y+.55*x)*cos(.37*z-.46*y)+.036*cos(2.13*z-1.48*y)
    d=bell((x+2+.57*sin(y+.26*z))*.49)*peak((z-105)*.094)
    return mul(mix(ash,(.296,.315,.35),d*.81),m)

def headpoint(x,y,z):
    # Preserve the fitted eye openings and the jaw line. The soft tissue
    # collapses under the zygoma and gathers against one corner of the mouth.
    a=abs(y)
    front=ramp(5.,13.,x)
    orbit=bell((a-3.18)*.65)*bell((z-153.4)*.96)
    sink=front*(1-orbit)*bell((z-148.4)*.48)*peak((a-5.8)*.57)
    x1=x-4.7-.72*sink
    cheek=peak((a-3.8+.38*(z-149))/.43)*bell((z-148)*.39)
    x1-=.39*front*cheek
    x1+=.29*front*peak((z-154.96+.14*a)/.34)
    x1-=.17*front*bell((z-150.6)*.91)*sin(6.6*z+.62*y)
    y1=y*(1.-.089*sink)
    z1=z-143-.49*front*peak((z-146.7)/1.71)*ramp(1.,5.,y)
    # Creases and soft asymmetry belong to the elderly spectator.
    x1+=.093*front*sin(7.7*z+.38*y+.12*sin(3*y))*bell((z-157.1)*.51)
    # A compressed cheek and a dragged lower lid opposite the staring
    # side. Apply the same orbital transform to the supplied globes.
    socket=front*bell((a-3.26)*.52)*bell((z-153.39)*.54)
    z1+=(.38 if y>0 else -.21)*socket*(z-153.4)
    z1+=.79*front*bell((y+4.1)/3.)*bell((z-148.7)*.41)
    x1-=.76*front*bell((y+4.6)*.72)*bell((z-149.5)*.36)
    y1+=.36*front*bell((y+1.3)*.43)*bell((z-147.2)*.76)
    return x1*1.32,y1*1.32,454+1.37*z1
def visage(x,y,z):
    a=abs(y);front=ramp(7.,13.,x)
    boundary=144+11.9*ramp(1,10,x)+1.5*ramp(6,1,a)+.61*sin(.81*y)+.84*sin(1.72*y+.62*x)+.43*sin(5.92*y-.39*x)
    if z>boundary and (x<1.7 or z>153.8):
        flow=cos(5.5*y+.81*x+1.42*z)
        return mul(hair,.78+.19*flow+.13*sin(.8*z-1.3*y)),35,.444
    lid=peak((z-152.45+.13*a)/.86)*peak((a-3.26)*.56)*front
    lip=bell((z-146.84+.087*y)/.71)*bell(a/2.85)*front
    crack=peak((y+5.23+.21*(z-149)-.22*sin(3.6*z))/.21)*bell((z-149)*.32)*front
    eye=bell((a-3.36)*.51)*bell((z-153.27)/1.12)*front
    brow=bell((z-155.41+.1*a)/.31)*peak((a-3.93)*.56)*front
    cheek=bell((a-5.44)*.67)*bell((z-148.1)*.42)*front
    c=mul((.654,.651,.612),.996+.044*sin(1.83*y+z)*sin(1.9*z))
    c=mix(c,(.176,.188,.219),.82*lid)
    c=mix(c,(.225,.231,.257),.59*cheek)
    c=mix(c,(.096,.092,.103),.87*brow)
    c=mix(c,(.238,.157,.161),lip)
    c=mix(c,(.181,.162,.18),crack)
    c=mix(c,(.169,.187,.206),eye*.58)
    c=mix(c,(.089,.114,.145),.42*ramp(0.,-4.,y)*lid)
    return c,40 if max(lip,eye)>.61 else 39,.46-.2*lip-.09*eye

def bodice_z(z):
    return lerp(z,((76,237),(81,253),(93,291),(106,335),(119,378),(131,422),(143,454)))
def seat(x,y,z):
    # x y z are the coordinates of the original Studio cage in cm.
    a=abs(y);s=1 if y>=0 else -1
    underarm=lerp(z,((65,25),(90,23),(104,16),(113,14.9),(119,14.6),(125,15.1),(132,16.9)))
    isarm=66<z<136 and a>underarm
    if isarm:
        hand=ramp(92,84,z)
        axisX=lerp(z,((67,7.4),(76,6.2),(82,5.18),(86,3.64),(92,.35),(101,-1.59),(111,-2.7),(122,-2.49),(132,-1.49)))
        axisY=lerp(z,((67,42.36),(75,40.55),(81,37.46),(86,34.15),(92,30.7),(101,26.12),(111,21.66),(122,18.25),(131,17.23)))
        h=lerp(z,((66,185),(78.5,211),(85.6,227),(105.5,324),(130,422),(138,442)))
        muscle=1.73+.51*bell((z-114)*.161)+.44*bell((z-99.7)*.215)-.13*bell((z-104.9)*.41)
        stretch=.087*cos((a-axisY)*1.71-.15*z)*bell((z-99)/8)
        qx=(x-axisX)*(muscle+stretch)
        qy=(a-axisY)*(muscle-stretch)
        # Appearances of the olecranon, soft cubital fossa, brachioradialis
        # and two offset heads on the forearm break the stiff pipe contour.
        a0=atan2(qy,qx)
        ulna=bell((z-105.8)*.57)*peak((cos(a0)+1.)*5.)
        flex=bell((z-104.7)*.59)*ramp(.16,.97,cos(a0))
        extensor=bell((z-100.5)*.22)*ramp(-.1,1.,sin(a0+.4))
        qx+=-1.46*ulna-.88*flex+.75*extensor
        qy+=.59*extensor+.28*bell((z-108)*.37)*sin(3*a0)
        if z<=86:
            # Extend the distal pads on a common plane at wrist minus 8.
            # The dorsal surfaces and anatomical webbing remain distinct.
            # The two banks at the heel of the hand meet stone either
            # side of a shallow vault. The loaded pad rolls up on entry
            # to the wrist. Preserve the rest of the transverse arch.
            pad=(a-axisY)*1.94-4.91+1.47*ramp(80,86,z)
            vault=1.07*bell((h-218)*.26)*bell((qx+.17)*.29)
            bank=.94*ramp(221.,229.,h)+.43*bell((h-212)*.44)*bell((qx-3)*.61)
            lower=-8.+vault+bank
            qy=lower+(.5*(pad-lower)+.5*sqrt((pad-lower)**2+.0025))
            qy+=.27*ramp(201,194,h)*sin(1.46*qx+.76*s)*ramp(-7.8,-5.9,qy)
        if h<238:
            # Groove over extensor tendons, with slight knuckle elevations.
            qy+=.16*peak((h-211)*.38)*cos(1.2*qx)*ramp(-7.7,-3,qy)
        w=fingers(s,qx,h,qy)
        if z>117:
            weight=max(ramp(13.4,19.5,a),ramp(129,117,z))*(1-ramp(131,136,z))
            w=blend(4,7 if s>0 else 11,weight)
            right=1.-ramp(120,130,z)
            qx=qx*right+(x-1.09)*2.12*(1-right)
            qy=qy*right+(a*2.32-39)*(1-right)
            h=h*right+bodice_z(min(z,143))*(1-right)
        q=qx,s*(39+qy),h
        corded=peak((z-107-.3*(a-axisY))/.68)+.42*peak((z-108-.34*(a-axisY))/.46)
        cover=116.5+1.28*sin(1.01*x+.39*y)+1.55*s
        if z>cover:
            return q,mul(mourning,.81+.2*sin(2.6*x+.47*y+z)),36,.57,w
        if s>0 and z<103+.14*x:
            return q,mul(jet,.83+.14*sin(5*atan2(qy,qx)+z*.35)),35,.448,w
        pigment=skincolour(x,y,z)
        veins=peak((qx-1.88*sin(.32*z)-1.76*cos(.68*abs(qy)))/.43)*peak((z-92)*.069)
        c=mix(pigment,(.232,.251,.266),min(.89,.41*corded+.55*veins))
        if h<202:c=mix(c,(.252,.244,.253),.38)
        if h<227 and qy< -6.8:c=mix(c,(.382,.313,.316),.45)
        return q,c,39,.49,w


    if z>=143:
        point=headpoint(x,y,z)
        color,mat,rough=visage(x,y,z)
        mark=6
        if x>7.15 and 151.6<z<155.4 and 1.16<a<5.64:
            # A very small lid check on release. Keep commissures fixed.
            lim=sat(1-((a-3.26)/2.1)**2)
            height=z-153.18+.059*(a-3.15)
            mark=(706 if height>0 else 806)+.25*lim*bell(height/1.01)
        elif x>7.61 and 144.4<z<148.4 and a<4.23:
            mark=906+.25*bell((z-146.2)*.66)*bell(a*.34)
        return point,color,mat,rough,(6,mark,0.)
    if z<81:
        h=lerp(z,((0,0),(4,9.6),(7.5,18),(45.5,138),(81,253)))
        ankle=lerp(z,((0,-4.02),(12,-4.1),(30,-3.36),(46,.36),(60,1.11),(77,-.23),(81,.2)))
        hip=lerp(z,((0,12.61),(16,12.45),(30,12.09),(46,10.61),(67,9.64),(81,9.28)))
        radius=1.96-.25*bell((z-28)*.096)+.16*bell((z-50)*.125)+.18*ramp(58,79,z)
        qx=(x-ankle)*radius
        qy=23.+(a-hip)*radius
        # Prominent patella and lateral ridge, then a hollow behind
        # the bent knee. The calf heads and shin edge are offset.
        plane=atan2(qy-23.,qx)
        qx+=2.23*bell((z-45.51)/2.6)*ramp(.15,.88,cos(plane))
        qx+=1.32*bell((z-46.04)/1.37)*ramp(-.29,-.85,cos(plane))
        qx-=1.86*bell((z-33.2)/6.91)*ramp(-.1,-.97,cos(plane))
        qy+=.87*cos(2.1*plane+.61*s)*bell((z-35.1)/8.63)
        if z<9:
            sole=1-ramp(4,9,z)
            if s<0:
                # A plantar heel pad and the first metatarsal support
                # the bare foot. Preserve the vault between them.
                h-=1.977*sole*bell((qx+1.32)/7.11)
            h=max(0.,h-.62*sole)
            # The lost shoe leaves a bare heel. Pull the opposite foot
            # into a narrow leather toe and raise its heel over a sole.
            if s>0:
                qx+=1.84*ramp(17,34,qx)
                qy+=(23-qy)*ramp(23,37,qx)*.44
                h+=2.43*sole
        fade=ramp(65,81,z)
        q=mix((qx,qy*s,h),((x-.2)*2.05,2.33*y,h),fade)
        w=leg(s,h)
        if s<0 and w[0]==20 and qx>11.:
            w=(20,920+.25*ramp(11.,19.5,qx),0.)
        if z>69 and a<5.1:w=blend(0,15 if s>0 else 18,ramp(1.4,7.3,a)*ramp(82.,68.,z))
        if s>0 and z<20.1-.09*x:
            return q,mul(jet,.86+.084*sin(.88*z+.35*y)),35,.42,w
        if s<0 and z<13.9+.67*sin(.76*x):
            grime=ramp(6.4,.4,z)
            return q,mix(skincolour(x,y,z),(.172,.163,.151),grime*.79),39,.544,w
        shin=.82+.14*cos(.71*y+.06*z)*cos(.62*x-.15*z)
        if s<0 and 27.5+1.18*x+.34*y<z<48.4+.86*y and x>1.5:
            return q,mix(ash,(.271,.279,.313),.36*peak((z-46)*.26)),39,.57,w
        return q,mul((.082,.087,.109),shin),37,.702,w
    # A closed, independently cut bodice, long collarbone plane and
    # narrowed waist. The only torn opening lies over the upper back.
    h=bodice_z(z)
    centre=lerp(z,((81,.2),(90,1.2),(102,4.9),(112,4.5),(124,3.49),(132,1.2),(138,1.1),(143,4.7)))
    sy=lerp(z,((81,2.33),(95,2.10),(102,1.92),(117,2.20),(130,2.32),(136,2.01),(143,1.32)))
    depth=lerp(z,((81,2.05),(99,1.73),(110,1.86),(116,1.76),(133,2.05),(143,1.32)))
    qx=(x-centre)*depth
    qy=y*sy
    gap=4.1+4.21*bell((z-124)/9)+1.1*sin(.36*z+.21*y)+.74*sin(1.1*z+.32*y)
    if z>126 and x>3:
        qx-=1.02*bell((z-130+.28*a)*1.19)*ramp(4,10,x)
    if x<0 and 102<z<136:
        # A line of strained skin, not exposed bone. Shift the crest
        # independently at each process and let the sides sink away.
        ridge=bell((y-.39*sin(.4*z))*.76)
        qx-=ridge*(1.42+.69*cos(2.38*z+.12*sin(z)))
        qx+=.84*bell((a-2.41)*1.39)
    q=(qx,qy,h)
    w=spine(h)
    if z>137:
        q=mix(q,headpoint(x,y,z),ramp(137,143,z))
    floor=130.61+.078*a+1.12*sin(.28*y)
    bare=z>floor or (x<0 and z>104 and a<gap)
    if bare:
        c=skincolour(x,y,z)
        # Draw the surface over the projecting shoulder blades and ribs.
        shade=bell((a-6.22)*.58)*peak((z-126)*.31)
        c=mix(c,(.251,.273,.299),.47*shade)
        return q,c,39,.454,w
    a0=atan2(qy,qx)
    folds=sin(12*a0+.21*z+.65*sin(.46*z))*peak((z-99)*.124)
    q=(qx+.4*folds*cos(a0),qy+.4*folds*sin(a0),h)
    return q,mul(satin if z>117 else mourning,.84+.135*folds+.055*sin(8*a0+.12*z)),36,.591,w

# The female rest topology carries the nose, mouth, lids, pinna, fingers,
# bare heel and toes at source resolution, plus the subdivision above.
cage,faces=subdivide(*base('female'))
for p in cage:vertex(*seat(*p))
for f in faces:face(*f)
body_end=len(vertices)

for name in ('female.eye.L','female.eye.R'):
    points,faces=subdivide(*base(name))
    mid=mean(points);sign=1 if mid[1]>0 else -1
    offset=len(vertices)
    for x,y,z in points:
        rho=sqrt((y-mid[1]+.18)**2+(z-mid[2]-.09)**2)
        grey=mix((.373,.373,.34),(.082,.098,.105),ramp(.63,.48,rho))
        grey=mix(grey,(.015,.017,.022),ramp(.31,.18,rho))
        if sign>0:
            grey=mix((.527,.551,.527),(.061,.091,.118),ramp(.65,.53,rho))
            grey=mix(grey,(.002,.005,.007),ramp(.46,.41,rho))
        else:
            grey=mix((.16,.153,.142),(.409,.434,.443),ramp(.62,.3,rho))
        limbus=bell((rho-.56)/.082)
        vertex(headpoint(x,y,z),mul(grey,1.-.51*limbus),40,.144,(6,106,float(sign>0)))
    for f in faces:face(*(offset+i for i in f))

# Intersect the actual subdivided bind surface to seat the comb, the
# broken neckline, the sleep line over the lid and the lower tear.
# Intersections are evaluated once during sculpture, never while posing.
bins={}
for tri in triangles:
    if max(tri)>=body_end:continue
    pts=[vertices[i][0] for i in tri]
    lo=min(p[2] for p in pts);hi=max(p[2] for p in pts)
    if hi<246 or min(abs(p[1]) for p in pts)>33:continue
    for k in range(int(lo/4),int(hi/4)+1):bins.setdefault(k,[]).append(pts)
def depth(y,z,front=True):
    values=[]
    for p,a,b in bins.get(int(z/4),[]):
        u=a[1]-p[1];v=a[2]-p[2];s=b[1]-p[1];t=b[2]-p[2]
        den=u*t-v*s
        if abs(den)<1e-8:continue
        q=y-p[1];r=z-p[2]
        i=(q*t-r*s)/den
        if i<-.0001 or i>1.0001:continue
        j=(r*u-q*v)/den
        if j>=-.0001 and i+j<1.0001:values.append(p[0]+i*(a[0]-p[0])+j*(b[0]-p[0]))
    if not values:raise ValueError(('No surface for attachment',y,z))
    return max(values) if front else min(values)

# Neck and cranium are fitted to the upper body as one surface. The
# nape ends 10 cm earlier. Pinna, sclera, sockets and roots move together.
def cranium(p):
    x,y,z=p
    w=ramp(423.,454.,z)
    return (x*(1+.38*w), y*(1+.38*w), z+w*(-10+.38*(z-454.)))
def dressed_head(i):
    p,col,m,r,w=vertices[i]
    if w[0] in (5,6,27,28) or (w[0]==4 and w[1]==5):
        vertices[i]=cranium(p),col,m,r,w

# Disarranged hairline, with irregular growth over only one temple.
# Lay narrow bands back from the edge of the part over the actual scalp.
for side in (-1,1):
    for j in range(34):
        a=j/33
        path=[]
        for k in range(16):
            t=k/15
            y=side*((.14+6.21*a)*(1-t)+t*(7.48-1.27*a)+.54*sin(t*pi))-.54*(1-t)
            z=473.94-2.62*a+(1.56+.52*side+.171*sin(4*j))*sin(t*2.32)+1.47*t-.49*t*t
            z+=.76*sin(j*1.31+.69*t)+.92*side+.28*cos(6.13*t+j*.91)
            x=depth(y,z)+.072+(.27+.58*sin(1.49*j)**2)*sin(t*pi)
            path.append((x,y,z))
        cord(path,lambda f:.041+(.123+.09*cos(9*j))*sin(pi*f),mul(hair,.54+.31*cos(9*j)),35,.42,link(6),5,.48)
# No skullcap, no intact pin. The few teeth of the open comb are caught
# off-axis inside the roots. Seat both ends of the spine on the crown.
def pin(t,d=0.):
    y=-6.69+7.22*t+.49*d
    z=474.38+2.61*t-2.47*d
    return depth(y,z,False)-.31-.14*sin(t*8),y,z
cord([pin(j/19) for j in range(20)],.219,silver,33,.337,link(6))
for j in (1,2,3,5,6,9):
    cord([pin(j/10,v*(1.26-.38*abs(sin(j)))) for v in (0,.3,.72,1.)],.087,platinum,33,.316,link(6),5)
# One droplet travelling with gravity across the inverted brow.
wet=[]
for j in range(26):
    t=j/25;y=4.11+2.51*t+.19*sin(6.17*t);z=469.27+5.05*t
    wet.append((depth(y,z)+.052,y,z))
cord(wet,lambda u:.083+.176*peak((u-.94)*24)+.037*cos(14*u),(.334,.368,.375),40,.121,link(6),8,.63)
# Sparse cilia at the two banks. The profile and temples remain human.
for s in (-1,1):
    for j in range(15):
        t=j/14;y=s*(2.86+2.9*t);z=468.88+.42*sin(pi*t)-.19*t
        p=depth(y,z)
        path=[(p+.54*v,y+s*.26*v,z+.12*v+.13*v*v) for v in (0,.48,1.)]
        cord(path,lambda u:.047-.04*u,(.071,.067,.067),35,.541,(6,706+.21*sin(pi*t),0.),4)
# Mismatched drops. Both hang in the direction of gravity as the skull
# turns beneath the chin. Only one retains the lower silver setting.
for i,s in enumerate((1,-1)):
    root=(-.27,s*10.1,465.)
    def jewel(u,t):
        a=2*pi*u
        notch=.77+.14*cos(7*a)+.1*cos(14*a)
        r=(.205+1.38*pow(sin(pi*t),.77)*(.39+.83*t))*notch
        x,y,z=root
        return (x+r*cos(a),y+r*sin(a),z+3.+t*(9.3 if s>0 else 5.1)),silver if t<.28 or t>.91 else (.341,.366,.383),33,.241,link(27+i)
    lattice(21,16,jewel)
    cord([add(root,(.82*sin(2*pi*j/21),0,1.4-1.76*cos(2*pi*j/21))) for j in range(22)],.19,silver,33,.262,link(27+i))
# Scale all the cranial surfaces and fittings once before adding drapery.
for i in range(len(vertices)):dressed_head(i)
# The vertebral line is still covered. The thin relief sits on the actual
# back rather than on a row of separate bosses or an ornamental chain.
def crest(u,t):
    z=345.6+87.3*t
    wave=8.69*t+.142*sin(4.6*t)
    ridge=peak((sin(pi*wave)*1.62))
    y=.63*sin(.09*z)+(2*u-1)*(7.51+1.17*ridge)
    x=depth(y,z,False)
    k=sin(pi*t)**.46
    h=bell((u-.5)*6.4)*(1.27+2.42*ridge)+.94*bell((abs(u-.5)-.304)*8.3)
    q=(x+.37-k*(h+.57*sin(pi*u)),y,z)
    c=mul(ash,.766+.18*ridge+.112*cos(pi*(2*u-1)))
    return q,c,39,.442,spine(z)
lattice(16,120,crest,False,True)
# A torn back vent turned over to expose the faded braid on the inside.
for s in (-1,1):
    def vent(u,t):
        z=337.4+87.6*t
        y=s*(5.83+8.11*sin(t*pi*.77)+.62*sin(43*t+.41*s)+1.07*sin(14*t)+4*u)
        x=depth(y,z,False)-.78-1.14*sin(pi*u)-.46*sin(15*t)*u
        return (x,y,z),mul(satin,.71+.43*u+.14*sin(17*t)),36,.546,spine(z)
    lattice(6,67,vent,False,s>0)
    cord([vent(.085,j/67)[0] for j in range(68)],.224,lace,37,.564,lambda j,p:spine(p[2]))

# Foundation stays draw the front into a long point. The outer layer
# bridges the sternum, rather than painting the contours of the chest.
def front(y,z):
    lifted=1.61*bell((z-380)/13.)*bell(y/14.)
    return depth(y,z)+.81+lifted

def insert(u,t):
    w=u*2-1
    z=251.2+144.4*t+12.44*w*w*(1.-t)
    width=6.3+5.32*t+8.7*bell((t-.96)/.26)
    y=w*width
    rib=.56*cos(2*pi*w*3.9+.29*sin(t*18.1))
    s=.71*peak(sin(pi*(t*6.5+.26*abs(w)+.09*w))*3.32)
    x=front(y,z)+.42+.43*(1-w*w)+rib*(.32+.76*t)+s
    return (x,y,z),mul(black,.86+.27*abs(w)+.19*max(rib,0)),37,.521,spine(z)
lattice(42,69,insert,False)
for side in (0,1):
    cord([insert(side,j/68)[0] for j in range(69)],.465,satin,36,.401,lambda i,p:spine(p[2]),7)
    cord([add(insert(side,j/68)[0],(.25,(-1 if side else 1)*.67,0)) for j in range(69)],.218,lace,37,.55,lambda i,p:spine(p[2]),5)
    def stay(j):
        z=280.44+7.37*j
        y=(-1 if side else 1)*(3.1+.22*j)
        return (front(y,z)+2.03,y,z)
    for j in range(13):
        p=stay(j);q=(stay(j+1)[0],-stay(j+1)[1],stay(j+1)[2])
        path=[add(mix(p,q,v),((.53 if side else 1.)*sin(pi*v),0,-.43*sin(pi*v))) for v in (0,.11,.43,.71,.91,1)]
        cord(path,.314,mul(satin,1.35 if side else 1.03),36,.422,lambda i,p:spine(p[2]),5,.62)

def pearl(centre,h,owner,scale=1.,warm=False):
    def seed(u,t):
        a=2*pi*u
        radius=h*scale*(.054+.951*sin(pi*t))*(1.+.069*cos(a*4+t*.73))
        p=add(centre,(radius*cos(a),radius*.91*sin(a),h*(2*t-1)))
        return p,mul((.489,.452,.398) if warm else (.417,.468,.493),.87+.12*t),33,.238,owner
    lattice(8,6,seed)

for s in (-1,1):
    # Pleated silk bertha. A dark doubled facing supports a gathered
    # turnover. The braiding sits on top, with a pale worn inner rim.
    def bertha(u,v,layer=0):
        y=s*(.12+u*29.16+.57*sin(2.1*u))
        drop=(1-u)**1.76
        width=18.6-3.19*u+1.3*sin(4.04*u+.49*s)
        z=408.7+14.56*u-5.15*drop + width*(v-1.)+2.1*s*sin(u*pi)
        fold=cos(19.36*pi*u+.841*sin(6.71*u)+.47*v+1.74*s)
        wave=.64*sin(8.21*u+.66*s)+1.41*sin(pi*v)
        x=front(y,z)+1.29+wave+.97*(v+.27)*fold
        if layer==1:
            x+=.86+1.15*sin(pi*v)
            z+=1.15+1.12*fold*(1.-v)
        if layer==2:
            x+=.86+v*.43
            z+=.81+.27*fold
        c=mul((.142,.166,.201) if layer else satin,1.+.13*wave+.22*fold)
        return (x,y,z),c,37 if layer==2 else 36,.53 if layer==0 else .413,spine(z)
    lattice(83,14,bertha,False,s<0)
    lattice(83,6,lambda u,v:bertha(u,.12+.43*v,1),False,s<0)
    lattice(83,4,lambda u,v:bertha(u,.81+.186*v,2),False,s<0)
    for v,m,r,c in ((.034,36,.47,satin),(.994,37,.316,lace),(.801,37,.193,lace)):
        cord([add(bertha(i/86,v,2 if v>.7 else 0)[0],(.24,0,0)) for i in range(87)],
                r,c,m,.475,lambda i,p:spine(p[2]),6)
    for j in range(16):
        path=[]
        for k in range(9):
            t=k/8.
            p=bertha((j+t)/16,.99,2)[0]
            d=sin(t*pi)
            path.append(add(p,(.19+d*.35,0,(1.34+.37*cos(j*1.45+s))*d)))
        cord(path,.129,lace,37,.54,lambda i,p:spine(p[2]),5)
    # Thread drops unevenly from two eyelets. Follow the actual collar
    # instead of suspending an unconnected row in front of the face.
    chain=[]
    for j in range(34):
        t=j/33.
        y=s*(.38+23.72*t)
        z=410.81+10.39*t+3.67*sin(pi*t)+.88*y/24.
        x=front(y,z)+1.62+1.93*t
        chain.append((x,y,z))
    cord(chain,.112,silver,33,.361,lambda i,p:spine(p[2]),5)
    for j,p in enumerate(chain[1::2]):
        if s<0 and j in (2,3,8):continue
        pearl(p,.631+.12*cos(j*2.34+s),spine(p[2]),.89, j in (3,14))

# A silver setting, a broken hook and three graduated drops. Let these
# move from one actual pin on the facing while the sternum comes through.
pin=(19.62,.38,410.)
for k,dy in enumerate((-2.21,.01,1.74)):
    path=[add(pin,(.56*sin(q*3.1),dy*q,q*(5.57 if k==1 else 3.33))) for q in [j/10 for j in range(11)]]
    cord(path,.198,silver,33,.294,link(29))
    pearl(path[-1],(1.31,2.38,1.1)[k],link(29),.68)
pearl(pin,1.78,link(29),1.23)

# Faded sleeves over the upper arms. One cuff remains, the other wrist
# is bare except for the slender bracelet that turns with the hand.
for s in (-1,1):
    def sleeve(u,t):
        a=2*pi*u
        edge=355.61+5.1*s+5.43*sin(a+.41*s)+1.38*sin(6*a)
        z=edge+t*(434.8-edge)
        pleat=.67*cos(7*a+.86*sin(4*t))+.34*cos(13*a+.98*t)
        radius=11.42+4.83*sin(t*pi)**.8+pleat*(1.82-.84*t)-8.27*ramp(.76,1.,t)+1.61*ramp(.41,.69,t)
        p=(radius*cos(a)+.88*t,39*s+radius*sin(a)-s*4.71*ramp(.71,1.,t),z)
        return p,mul(mourning,.89+.18*pleat),36,.571,blend(4,7 if s>0 else 11,1.-.94*ramp(403.,433.,z))
    lattice(74,23,sleeve)
    def cuff(u,t):
        p=sleeve(u,0)[0]
        a=2*pi*u
        v=.83+1.12*cos(14*a+.64*s)
        n=2.+.47*sin(7*a)+.64*sin(14*a)
        h=8.23+3.1*sin(3*a+s)+1.33*max(cos(14*a),0)
        r=1.23+n*t+1.78*sin(pi*t)+v*t
        q=add(p,(r*cos(a),r*sin(a),.37-h*t))
        return q,mul((.137,.161,.194),.78+.117*v+.06*cos(7*a)),37,.554,link(7 if s>0 else 11)
    lattice(95,8,cuff,True,True)
    cord([cuff(j/95,1)[0] for j in range(96)],.307,lace,37,.56,link(7 if s>0 else 11),6)
    for j in range(22):
        if (j in (12,13,15,16)) and s<0:continue
        path=[]
        for k in range(9):
            t=k/8.;a=(j+t)/22.
            p=cuff(a,.94)[0]
            path.append(add(p,(.19*cos(a*2*pi),.19*sin(a*2*pi),-(1.82+1.46*cos(j*3.56))*sin(t*pi))))
        cord(path,.162,lace,37,.57,link(7 if s>0 else 11),5)
    cord([sleeve(j/64,0)[0] for j in range(65)],.67,satin,36,.542,link(7 if s>0 else 11),8)
    if s>0:
        def glove(u,t):
            a=2*pi*u
            r=8.98+.66*sin(t*pi)+.43*sin(6*a+.91*t)
            return (r*cos(a),39+r*sin(a),304+8*t+1.52*sin(a)),black,37,.483,link(8)
        lattice(48,5,glove)
    else:
        def bracelet(u,t):
            a=u*2*pi
            z=242+2.38*t+.72*sin(a)
            r=7.06+.28*sin(pi*t)+.12*sin(a*16)
            return (r*cos(a),-39+.83*r*sin(a),z),mul(silver,.627+.222*sin(7*a)),33,.371,link(12)
        lattice(60,6,bracelet)


# The skirt is cut into two distinct gores, with a heavy obsolete train
# tucked beneath the belt. One side stays full length. The other has
# pulled open on the knee. The lower border receives the spectral tag.
def panel_weight(side,t,edge=0):
    j=21+2*side
    i,k,w=blend(0,j,ramp(0,.55,t)) if t<.55 else blend(j,j+1,ramp(.55,1,t))
    return i+.25*sat(edge),k,w
def gore(side,u,v,inside=False,border=False):
    s=1 if side==0 else -1
    a=-.175+(pi+.248)*u
    split=sin(pi*u)**.7
    long=(.912+.041*cos(7.11*u)+.027*sin(12.88*u)-.054*split)
    if side:long-=.324*bell((u-.434)/.314)+.134*bell((u-.758)/.126)
    torn=(.022*sin(38*u+1.04*s)+.013*sin(87*u)+.005*sin(247*u))
    bite=0
    for tooth,depth0,taper in ((.127,.104,.021),(.212,.057,.018),(.277,.081,.017),(.587,.13,.042),(.706,.072,.021),(.823,.132,.013),(.91,.056,.016)):
        bite+=depth0*bell((u-tooth-.031*side)/taper)
    long+=torn*(.68+1.18*side)-bite*(.83+.36*side)
    t=long*v
    sweep=t*t*(3.-2.*t)
    turn=a+.13*t*s+.054*sin(4.2*t+a)+.073*sin(4*a)*sweep
    fold=cos(8.4*a+.54*sin(4*a)+1.03*t)+.462*cos(14*a+.65*cos(3*a)+.93*t)
    division=peak(sin(5.1*a+.73*t)*4)
    wrist=1.83*bell((t-.07)/.037)
    radius=fold*(1.21+4.6*t)-3.49*t*division+wrist
    radius+=-.82 if inside else .25
    radius+=.41 if border else 0
    x=(26.76+29.4*sweep+radius)*cos(turn)
    y=s*(45.3+27.69*sweep+radius)*sin(turn)
    z=258.64-199.6*t+(.51+2.45*t)*sin(4.4*a+.72*t)
    rag=ramp(.868,1.,v)*(.72+.25*cos(43*a-3*v)+.053*sin(120.7*u))
    shade=.926+.104*fold-.14*division-.078*t+.071*sin(13*a+3*t)
    if inside:shade*=.68
    base=lace if border else satin if inside else mourning
    return (x,y,z),mul(base,shade),36 if inside else 37,.671 if not inside else .586,panel_weight(side,t,rag)
for side in (0,1):
    lattice(94,49,lambda u,t:gore(side,u,t),False,not side)
    lattice(94,25,lambda u,t:gore(side,u,.59+.41*t,True),False,bool(side))
    lattice(94,4,lambda u,t:gore(side,u,.974+.022*t,False,True),False,not side)
    def binding(u,t):
        p,c,k,r,w=gore(side,u,1.)
        q=gore(side,u,1.,True)[0]
        return mix(p,q,t),mul(black,1.29),37,.741,w
    lattice(94,2,binding,False,bool(side))
    # A turned-up pleated petticoat, tall gathered pleats compressed
    # between the surviving panel and its binding. Wear thins the weft
    # above pointed tears before pulling out the individual ends.
    def petticoat(u,t):
        lift=1.37*sin(197*u+1.63*t+.67*side)+.63*sin(94*u-1.12*t)
        v=.786+.151*t+.017*sin(11.12*u+side)+.012*lift*t
        p,col,m,r,w=gore(side,u,v)
        q=add(p,(.09,.13,0))
        off=2.27+lift+.48*sin(12.3*t+.81)
        angle=pi*u+.034
        x,y,z=add(q,(off*cos(angle),(1-2*side)*off*sin(angle),1.43*t*lift))
        c=mul((.075,.093,.129),.78+.21*lift+.17*cos(28*u+.51*side))
        return (x,y,z),c,37,.582,w
    lattice(177,8,petticoat,False,not side)
    for v in (0.,.985):
        cord([petticoat(j/176,v)[0] for j in range(177)],.341,lace if v else satin,37,.628,
             lambda j,p:petticoat(j/176,v)[-1],5)
    for j in range(6):
        u=(.038,.174,.284,.573,.709,.842)[j]
        def turnback(a,t):
            p,c,m,r,w=gore(side,u+.046*a,.092+.686*t)
            z=p[2]
            x,y,_=p
            angle=atan2(y,x)
            overlap=.68+1.61*sin(pi*a)+1.79*sin(pi*t)
            return (x+overlap*cos(angle),y+overlap*sin(angle),z),mul(satin,.9+.31*sin(pi*a)),36,.541,w
        lattice(5,29,turnback,False,not side)
    for j in range(1,94):
        if (j*17+side*19)%29>17:continue
        u=j/94
        p,_,_,_,w=gore(side,u,1.)
        count=6
        length=(2.11+1.92*sin(j*9.78)+2.17*side+2.07*cos(1.3*j)**2)
        strand=[add(p,(.312*sin(t*5.3+j),.27*sin(t*3.17),-length*t)) for t in [k/count for k in range(count+1)]]
        cord(strand,lambda t:.132-.113*t,lace if j%5==0 else satin,37,.74,w,4)
# Convert the wider rear folds into a long triangular sweep rather
# than duplicating a closed skirt under the split outer layer.
def train(u,v):
    w=u*2-1
    a=2*pi*u
    tip=.976-.223*w*w+.017*sin(9*a)+.027*sin(3*a+.72)-.073*peak(6.31*sin(3.13*a+.26))
    t=v*tip
    edge=ramp(.851,.996,v)*(.71+.29*cos(35*a))
    ridge=2.11*cos(a*5+.93*t)+1.24*cos(11*a-.7*t)
    x=22-14*w*w+6*t+ridge*(.51+1.43*t)
    y=w*(31.4+33*sin(t*pi)+11*t)+2.6*sin(3*a)*t
    z=256.7-195.42*t+.68*ridge
    return (x,y,z),mul(black,1.12+.121*ridge),37,.77,panel_weight(2,t,edge)
lattice(97,41,train,False,True)
# Preserve a quiet panel in the gap between the two legs. It hangs
# behind the split overskirt, then rolls inward with the lower train.
def apron(u,v):
    t=v*(.64+.114*sin(pi*u)+.044*sin(7*u+.32)+.017*sin(61.3*u))
    h=u*2-1
    y=h*(31.41+41.38*t)+3.73*sin(6.39*u)*t
    x=-26.43-9.21*t+11.4*h*h+(.88+1.56*t)*cos(24*u+3.76*t)+3.09*sin(24*t+1.31*u+1.68*h*h)*(.16+.84*sin(pi*u))
    z=258.71-183.11*t+1.19*cos(13.71*h+.12)
    c=mul((.037,.043,.054),.94+.19*sin(18.81*t+u+.69*h*h)+.19*cos(24*u+3.76*t))
    return (x,y,z),c,37,.67,panel_weight(2,t,ramp(.91,1.,v))
lattice(67,38,apron,False)
cord([apron(j/67,1.)[0] for j in range(68)],.414,satin,37,.61,lambda j,p:apron(j/67,1.)[-1],6)
# Broken returns over the dragged edge, each lobed pleat weighted
# against the same lower station as the heavier cloth behind it.
def flounce(u,v):
    p,c,m,r,w=train(u,.847+.144*v)
    h=1.93*cos(237*u+v+.39)+1.17*cos(128*u-v+.6)
    return add(p,(2.78+h+.82*sin(v*pi),0,1.26*h*v)),mul(satin,.69+.13*h),36,.6,w
lattice(173,9,flounce,False,True)
for i in (10,19,21,23,36,37,46,47,58,63,74,76,88):
    x0=i/96
    def tail(u,v):
        p,c,m,r,w=train(x0+.014*u,.964+.036*v)
        return add(p,(1.56+cos(pi*u),.27*sin(v*4.71),-v*(3.26+.35*i%3))),mul(black,1.09),37,.63,w
    lattice(4,5,tail,False,True)
# Structured waist facing. Stitching stays with the pelvis, not the tail.
def belt(u,t):
    a=2*pi*u;val=cos(11*a+.7)
    x=(25.83+.74*val+1.42*sin(t*pi))*cos(a)
    y=(45.15+.93*val+1.4*sin(t*pi))*sin(a)
    return (x,y,250.7+11.2*t-4.6*peak(sin(a)*5.1)),satin,36,.429,link(0)
lattice(91,8,belt)
for t in (.075,.98):
    cord([belt(j/91,t)[0] for j in range(92)],.391,lace,37,.51,link(0))

# The remaining button boot. A shaped last, arched welt, sole and
# stacked heel follow the left foot. Keep both contact islands planar.
def last(u,t):
    a=2*pi*u;sa,ca=sin(a),cos(a)
    x=14.76+27.4*ca
    width=10.7+2.1*ca+1.16*cos(2*a)
    y=25.3+3.15*ca+sa*width
    arch=1.88*bell((x-3.2)/7.2)
    turn=ramp(.4,1,t)
    toe=ramp(3,32,x)
    x+=turn*(-8.9*ca-6.9)
    y=23+(y-23)*(1-.54*turn)
    z=arch+11.9*t+(13.2-8.1*toe)*t*t
    return (x,y,z),mul(jet,.83+.11*sin(4*a+12*t)),35,.417,link(17)
lattice(69,18,last)
def welt(u,t):
    q=last(u,0)[0]
    x,y,z=q
    return (x+(x-14.76)*.029*t,y+(y-25.3)*.075*t,z+2.34*t),(.052,.046,.048),35,.595,link(17)
lattice(69,4,welt)
# Close the underside from its perimeter. The pad at the heel is flat.
q=vertex((9.7,25.4,.02),jet,35,.744,link(17))
rim=[]
for i in range(69):
    p=last(i/69,0)[0]
    rim.append(vertex((p[0],p[1],max(0.,p[2]-.05)),jet,35,.73,link(17)))
for i in range(69):face(q,rim[i],rim[i-1])
def top(u,v):
    a=2*pi*u
    r=7.94+1.1*cos(v*5.9)+.39*sin(4*a)+.51*sin(17*v+.43*cos(a))
    z=14.1+44.81*v+.64*sin(3*a+.49*v)
    return (r*cos(a)-1.21,23+.92*r*sin(a),z),mul(jet,.97+.197*sin(13*v+cos(a))),35,.377,leg(1,z)
lattice(46,32,top)
for j in range(6):
    def button(u,v):
        centre=top(.173,.31+.113*j)[0]
        a=u*2*pi
        r=.13+.709*sin(pi*v)
        return add(centre,(r*cos(a),.969*(v-.18),r*sin(a))),platinum,33,.346,leg(1,centre[2])
    lattice(11,6,button,True,True)


# Each guide has a permanent root sampled inside the fitted scalp, eight
# length constraints and a different freely hanging length. Only binding
# and rest offsets live in this file. The motion comes from GalleryLoad.
#    y       z    anterior   extent   width
roots=(
   (-7.48, 470.43, 1, 88., 1.81),
   (-6.42, 473.41, 1,133., 2.83),
   (-2.16, 476.91, 1,117., 2.52),
   ( 4.98, 476.25, 1, 78., 1.63),
   ( 7.22, 473.58, 0,141., 2.69),
   ( 4.81, 469.19, 0,174., 3.72),
   ( 2.49, 475.12, 0,129., 3.65),
   ( 1.12, 470.87, 0,156., 3.33),
   (-1.91, 472.51, 0,193., 3.27),
   (-4.18, 469.24, 0,164., 3.14),
   (-7.34, 471.56, 0,127., 2.88),
   (-5.21, 476.53, 0,181., 3.67),
   ( 1.47, 480.01, 0,108., 2.46),
)
fall_roots=[]
for g,(ys,zs,front,extent,width) in enumerate(roots):
    xs=depth(ys,zs,front)+(-.47 if front else .47)
    start=cranium((xs,ys,zs))
    fall_roots.append((*start,extent))
    # A dense core, three dividing banks and tapered free hairs. Those
    # that separate early from a bank end at different stations. Tiny
    # ripples replace the periodic tubes that failed in distant views.
    for j in range(19):
        fine=j>3
        phase=j*2.39996+g*.826
        twist=.49*sin(51.8*g+.7*j)
        reach=1. if j==0 else .65+.346*(.5+.5*sin(23.15*j+7.736*g))
        def bundle(u,t):
            angle=u*2*pi
            v=t*reach
            s=sin(11.71*v+1.28*g+.7*sin(v*12+g))+ .38*sin(26.9*v+g*.62+.44*cos(g*3.58))
            b=1-.77*v
            a=phase+twist*v*4.71+.57*s+.29*sin(g+v*21.13)
            r0=(.55+.25*cos(3.97*j+g*.36))*width
            sep=0 if j==0 else r0*b+(v**1.61)*(1.86+3.12*float(fine))*(1+.67*cos(9.72*v+g+j*1.272))
            x=sep*cos(a)+b*(.84*s+.39*cos(11*v+phase))
            y=sep*sin(a)+b*(.67*cos(16.4*v+phase)+s*.27)
            taper=.06+.94*(1.-t)**.68
            if j==0:r=width*(.87+.28*s)*taper
            elif fine:r=(.049+.041*sin(g+2.8*j)**2)*taper
            else:r=width*(.178+.126*sin(g+j*1.725)**2)*taper
            flat=.54 if j<4 else .81
            tilt=.193*sin(17*v+.62*g)+3.14*v*twist+.617*j
            flute=1.+.076*cos(4*angle+13.5*v)+.09*sin(7.3*angle+1.28*g+27.7*v)
            x+=flute*r*(cos(angle)*cos(tilt)-flat*sin(angle)*sin(tilt))
            y+=flute*r*(cos(angle)*sin(tilt)+flat*sin(angle)*cos(tilt))
            c=mix((.019,.021,.031),(.071,.067,.073),.42+.34*cos(4.21*j+g*.73)+.17*sin(7*angle+.71*g))
            if j in (8,18) and g in (0,2,4,7,8,11):c=(.217,.224,.239)
            return (x,y,v*extent),c,35,.311+.075*cos(3*angle+j), (6,1000+g,v)
        lattice(4 if fine else 7 if j else 11,23 if fine else 36 if j else 49,bundle)

def root_header():
    out=['#pragma once','// Generated with Fall.orra by Art/orra_balcony.py. Centimetres.','#include "Shared.h"',
        'namespace orra::fall {', 'inline constexpr V4 fallRoot[13] = {']
    for r in fall_roots:
        out.append('\tV4{ '+', '.join(f"{v:.6f}f" for v in r)+' },')
    out.extend(['};','} // namespace orra::fall',''])
    ATTACHMENTS.write_text('\n'.join(out))

def export():
    # Split only material transitions. A material boundary should not
    # change the smooth normal of a cheek, knuckle or collarbone.
    normals=[(0.,0.,0.) for _ in vertices]
    active=[]
    for f in triangles:
        p,q,r=(vertices[i][0] for i in f)
        n=cross(sub(q,p),sub(r,p))
        if dot(n,n)<1.e-17:continue
        active.append(f)
        for i in f:normals[i]=add(normals[i],n)
    cache={};body=bytearray();idx=bytearray()
    for f in active:
        a,b,c=(vertices[i][2] for i in f)
        material=b if b==c else a
        for i in f:
            key=(i,material)
            if key not in cache:
                p,col,m,r,w=vertices[i]
                n=unit(normals[i])
                data=(*p,float(material),*n,r,*col,0.,*w,0.)
                if not all(map(isfinite,data)):raise ArithmeticError('Nonfinite vertex')
                cache[key]=len(cache)
                body.extend(struct.pack('<16f',*data))
            idx.extend(struct.pack('<I',cache[key]))
    head=struct.pack('<4sII',b'OSS1',len(cache),len(active)*3)
    OUTPUT.write_bytes(head+body+idx)
    root_header()
    print(OUTPUT,len(cache),'vertices',len(active),'triangles',hashlib.sha256(head+body+idx).hexdigest())
export()
