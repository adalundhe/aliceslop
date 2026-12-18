"""Ashmouth. Original local-centimetre fly geometry for Saint Orra.

Run with Python 3.11+ for the game surface or Blender 5.3+ for an editable
authoring assembly as well. Each physical insect has its own topology.
No animation is baked here. AshRig and AshSkin use these anatomical seats.
"""
import argparse
from array import array
from binascii import crc32
from collections import Counter
from hashlib import sha256
import math
from math import sin, cos, sqrt, pi, exp, tau
from pathlib import Path
import struct
import sys

COHORTS, INSECTS = 30, 6
HULL, EYE, FOIL, SETA, OCHRE = range(50,55)
BODY, HEAD, WING, LEG, TAIL = range(5)

# All coordinates refer to a body 11.4 cm long. The game scales the whole
# insect after articulation. Root, then knee positions from front to back.
NECK = (1.86, 0, .32)
TAIL_SOCKET = (-1.91, 0, -.08)
WING_SOCKET = (.42,1.63,1.07)
COUNTER = (-1.51,1.63,.06)
HIPS = ((1.37,1.16,-.96), (.12,1.41,-1.05), (-1.38,1.21,-.98))
KNEES = ((3.82,2.28,-1.88), (-.22,3.67,-1.84), (-4.35,2.49,-1.26))
ANKLES = ((4.56,2.51,-4.57), (-1.83,4.84,-4.04), (-6.83,3.15,-3.12))
TOES = ((5.33,2.24,-5.23), (-2.73,5.72,-4.81), (-8.49,3.24,-3.98))

def add(a,b): return (a[0]+b[0],a[1]+b[1],a[2]+b[2])
def sub(a,b): return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def mul(a,t): return (a[0]*t,a[1]*t,a[2]*t)
def dot(a,b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def unit(a):
    m=dot(a,a)
    if m<1.e-18: raise ValueError("collapsed normal")
    return mul(a,1./sqrt(m))
def cross(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def mix(a,b,t): return add(mul(a,1.-t),mul(b,t))
def side(a,s): return (a[0],a[1]*s,a[2])
def bump(t): return exp(-t*t)
def sat(t): return min(1.,max(0.,t))

def ray(t,knots):
    k=0
    while k+2<len(knots) and t>knots[k+1][0]: k+=1
    a,b=knots[k],knots[k+1]
    f=sat((t-a[0])/(b[0]-a[0]))
    return tuple(x+f*(y-x) for x,y in zip(a[1:],b[1:]))

class Skin:
    def __init__(self):
        self.v=array('f')
        self.i=array('I')
        self.started=[]
        self.bind(0,0,0)
    def bind(self,fly,region,link):
        self.fly=fly
        self.region=region
        self.link=link
    @property
    def start(self): return len(self.v)//16
    def vert(self,p,n,color,mat,rough,u,v):
        self.v.extend((*p,mat,*n,rough,*color,self.link,u,v,self.fly,self.region))
    def tri(self,i,j,k):
        self.i.extend((i,j,k))
    def stitch(self,n,r,flip=False):
        k=self.start-n*(r+1)
        for _ in range(r):
            for j in range(n):
                a,b=k+j, k+(j+1)%n
                if flip:
                    self.i.extend((a,a+n,b,b,a+n,b+n))
                else:
                    self.i.extend((a,b,a+n,b,b+n,a+n))
            k+=n
    def blob(self,c,r,col,mat=HULL,rough=.34,n=7,h=4,tilt=0.,color_fn=None):
        # Rings with single poles. No duplicate cap row or zero area faces.
        def spin(a):
            if tilt==0: return a
            return (a[0]*cos(tilt)-a[2]*sin(tilt),a[1],a[0]*sin(tilt)+a[2]*cos(tilt))
        south=self.start
        self.vert(add(c,spin((0,0,-r[2]))),spin((0,0,-1)),col,mat,rough,0,0)
        for y in range(1,h):
            t=y/h
            lat=pi*(t-.5)
            for x in range(n):
                ang=tau*x/n
                a=(cos(lat)*cos(ang),cos(lat)*sin(ang),sin(lat))
                p=add(c,spin((a[0]*r[0],a[1]*r[1],a[2]*r[2])))
                normal=spin(unit((a[0]/r[0],a[1]/r[1],a[2]/r[2])))
                color=col if color_fn is None else color_fn(p,a,col)
                self.vert(p,normal,color,mat,rough,x/n,t)
        if h>2:self.stitch(n,h-2)
        north=self.start
        self.vert(add(c,spin((0,0,r[2]))),spin((0,0,1)),col,mat,rough,0,1)
        for x in range(n):
            j=(x+1)%n
            self.tri(south,south+1+j,south+1+x)
            self.tri(north,north-n+x,north-n+j)
    def rod(self,a,b,r0,r1,col,mat=SETA,rough=.42,n=4,other=None):
        axis=sub(b,a)
        length=sqrt(dot(axis,axis))
        w=mul(axis,1/length)
        u=unit(cross(w,(0.,0.,1.) if abs(w[2])<.87 else (1.,0.,0.)))
        v=cross(w,u)
        slope=mul(w,(r0-r1)/length)
        for i in range(2):
            for j in range(n):
                ang=tau*j/n
                q=add(mul(u,cos(ang)),mul(v,sin(ang)))
                p=add(b if i else a,mul(q,r1 if i else r0))
                self.vert(p,unit(add(q,slope)),other if other and i else col,mat,rough,j/n,i)
        self.stitch(n,1)
    def thorn(self,p,d,r,col,n=3):
        # Square or triangular taper with a single finite tip.
        k=self.start
        axis=unit(d)
        a=unit(cross(axis,(0,0,1) if abs(axis[2])<.81 else (0,1,0)))
        b=cross(axis,a)
        for j in range(n):
            w=tau*j/n
            q=add(mul(a,cos(w)),mul(b,sin(w)))
            self.vert(add(p,mul(q,r)),q,col,SETA,.46,j/n,0)
        self.vert(add(p,d),axis,mul(col,.54),SETA,.54,0,1)
        for j in range(n):self.tri(k+j,k+(j+1)%n,k+n)
    def tube(self,points,radii,col,mat=SETA,rough=.38,n=5,closed=False):
        # Transport the section by the least rotation from the previous
        # tangent. Bisect unit directions even at a sharply torn margin.
        if closed:raise ValueError("loops use bands")
        previous=None
        edges=[unit(sub(b,a)) for a,b in zip(points,points[1:])]
        for k,p in enumerate(points):
            axis=unit(add(edges[max(0,k-1)],edges[min(k,len(edges)-1)]))
            if previous is None:
                u=unit(cross(axis,(0,0,1) if abs(axis[2])<.86 else (0,1,0)))
            else:
                e=cross(previous,axis)
                d=cross(e,u)
                u=add(add(u,d),mul(cross(e,d),1./(1.+dot(previous,axis))))
            v=unit(cross(axis,u))
            u=cross(v,axis)
            previous=axis
            for j in range(n):
                a=tau*j/n
                q=add(mul(u,cos(a)),mul(v,sin(a)))
                self.vert(add(p,mul(q,radii[k])),q,col,mat,rough,j/n,k/(len(points)-1))
        self.stitch(n,len(points)-1)

# Linear light. Muted gold-grey facial dust, cold wet umber eyes, near-black
# bristles, and a copper to peacock green range over the overlapping plates.
bone=(.67,.418,.135)
face=(.266,.175,.096)
ink=(.012,.009,.012)
leg=(.032,.036,.039)
rust=(.115,.039,.019)
ebony=(.006,.005,.006)
gold=(.41,.196,.032)
peacock=(.012,.167,.14)
green=(.044,.202,.079)
coal=(.028,.049,.068)
vein=(.043,.032,.021)


def trunk(mesh,j,level,tail):
    mesh.bind(j,TAIL if tail else BODY,0)
    n=(7,11,26)[level]
    h=(5,12,39)[level] if tail else (5,10,28)[level]
    phase=j*3.576
    lacquer=mix(peacock,green,.5+.5*sin(phase))
    lacquer=mix(lacquer,(.047,.087,.168),.48+.43*cos(.83*phase))
    if tail:lacquer=mix(lacquer,(.229,.158,.042),.22+.17*sin(.41*phase))
    tone=.83+.24*cos(phase*.531)
    def shape(t,a):
        q=max(0.,sin(pi*t))
        if tail:
            x=-6.63+5.16*t
            y=.117*sin(phase)*t*(1-t)
            z=-.505+.476*t+.325*q-.14*(1.-t)**3
            r=(1.14+1.64*t-.76*t*t)*q**.46
            angle=a+.066*(1.-t)
            # Telescoping tergites, each with a lip and a returned edge.
            if level:
                f=4.61*t+.046*cos(a)+.027*sin(2*a+.46)
                r*=1.+.031*sin(tau*(f-.26))-.048*bump((f-round(f))/.123)
            return (x,y+r*cos(angle),z+.846*r*sin(angle))
        x=-2.45+4.61*t
        z=.008+.174*q+.054*t
        r=2.08*q**.524
        if level:
            r*=1.+.019*cos(10*a)*max(0.,sin(a))**2-.071*bump((t-.61+.073*cos(a))/.048)
        return (x,r*cos(a),z+.831*r*sin(a))
    start=mesh.start
    for k in range(h+1):
        t=k/h
        for i in range(n if 0<k<h else 1):
            a=tau*i/n
            p=shape(t,a)
            if 0<k<h:
                outward=sub(shape(t,a+.012),shape(t,a-.012))
                along=sub(shape(t+.004,a),shape(t-.004,a))
                normal=unit(cross(outward,along))
            else:normal=(1 if k else -1,0,0)
            if tail:
                band=4.61*t+.046*cos(a)+.027*sin(2*a+.46)
                ridge=band-round(band)
                pigment=mix(lacquer,(.247,.155,.032),.15+.11*cos(12*t+phase)+.22*bump((ridge+.13)/.09))
                pigment=mix(pigment,coal,.86*bump(ridge/.113))
                pigment=mix(pigment,ink,.51*max(0.,-sin(a)))
                sheen=.277+.178*bump(ridge/.21)
            else:
                stripes=.72*bump((abs(cos(a))-.37)/.096)+.43*bump(cos(a)/.061)
                pigment=mix(lacquer,coal,stripes*sat(sin(a)*1.12))
                pigment=mix(pigment,ink,.73*bump((t-.61+.073*cos(a))/.042))
                sheen=.244+.177*sat(-sin(a))
            erosion=sat(.56*sin(20*t+phase)*cos(a*9+phase)+.48*sin(a*3-6*t)-.26)
            pigment=mix(pigment,face,.6*erosion)
            pigment=mul(pigment,tone*(.42+.58*(.5+.5*sin(a)))**.562)
            mesh.vert(p,normal,pigment,HULL,sheen+.133*erosion,i/n,t)
    ring=start+1
    for i in range(n):
        a,i2=i,(i+1)%n
        mesh.tri(start,ring+i2,ring+a)
        for k in range(h-2):
            u,v=ring+k*n+a,ring+k*n+i2
            mesh.i.extend((u,v,u+n,v,v+n,u+n))
        end=ring+(h-1)*n
        mesh.tri(end,end-n+a,end-n+i2)
    if level==0:
        for s in (-1,1):
            for k in range(4):
                a=(0 if s>0 else pi)+s*(.394+.492*(k%2))
                p=shape(.196+.18*k,a)
                mesh.thorn(p,(-.824,s*.306,.241),.081,ink)
        return
    for s in (-1,1):
        a=0 if s==1 else pi
        # Dark spiracular seams and a raised scutellum behind the wings.
        if tail:
            for k in range(4):
                t=.178+.189*k
                c=shape(t,a-s*.047)
                mesh.blob(c,(.108,.051,.074),ink,SETA,.47,6 if level==2 else 4,3)
            if level==2:
                for row,t in enumerate((.22,.45,.67,.895)):
                    edge=[shape(t,s0) for s0 in (a-.66*s,a-.29*s,a+.094*s,a+.47*s,a+.92*s,a+1.4*s)]
                    mesh.tube(edge,[.027,.032,.023,.035,.029,.012],mul(lacquer,1.42),HULL,.33,4)
        else:
            mesh.blob((-.414,s*1.872,.231),(.9,.35,.542),mul(lacquer,.76),HULL,.358,9 if level==2 else 6,4)
            mesh.blob((-1.65,s*.598,1.22),(.85,.797,.516),mul(lacquer,1.14),HULL,.219,11 if level==2 else 6,5,tilt=.288)
            mesh.blob((.162,s*1.83,.123),(.34,.29,.41),face,OCHRE,.512,7,4)
            if level==2:
                # Paired dorsal bristle tracks and lateral waxy ridges.
                for track in (.29,.76):
                    rail=[shape(.25+.043*l,a+s*track) for l in range(14)]
                    mesh.tube(rail,[.036+.018*sin(l*.217) for l in range(14)],coal,HULL,.331,5)
        for i in range(47 if level==2 else 8):
            f=i*.67773+j*3.172
            angle=a+s*(.192+1.23*abs(sin(1.86*f)))
            t=(.08+.854*((i*.23714+j*.132)%1))
            if tail:t=(1+int(4*t)+.135*sin(f))/4.94
            t=min(.948,t)
            q=shape(t,angle)
            fuzz=unit((-.52-.564*t,cos(angle),sin(angle)))
            size=(.26+.4*abs(sin(3.34*f)))*(1.31 if i%5==2 else 1.)
            mesh.thorn(sub(q,mul(fuzz,.047)),mul(fuzz,size),.027 if i%4 else .039,ebony)

def lenses(m,c,spread,sign,colour):
    # A field of slightly convex lenses, each inset into the larger
    # ellipsoid with its own six-sided return and bright tangent.
    theta=.087
    def rotate(a):
        return (a[0]*cos(theta)-a[2]*sin(theta),a[1],a[0]*sin(theta)+a[2]*cos(theta))
    r=(1.109,.955*spread,1.438)
    for row in range(-9,10):
        latitude=row*.128
        step=.142/cos(latitude)
        count=int(2.54/step)
        for col in range(count):
            a=sign*(.238+step*(col+.5*(row%2)))
            if a*sign>2.784:continue
            k=m.start
            for edge in range(7):
                q=(edge-1)*pi/3
                p=a if edge==0 else a+.469*step*cos(q)
                h=latitude if edge==0 else latitude+.071*sin(q)
                n=(cos(h)*cos(p),cos(h)*sin(p),sin(h))
                scale=1.017 if edge==0 else 1.0016
                x=add(c,mul(rotate(tuple(u*v for u,v in zip(n,r))),scale))
                normal=unit(rotate(tuple(u/v for u,v in zip(n,r))))
                pigment=mul(colour,(.82+.19*sin(row*23.1+col*8.7))*(1. if edge==0 else .57))
                m.vert(x,normal,pigment,EYE,.178 if edge==0 else .235,.5+cos(q)*.47,.5+sin(q)*.47)
            for i in range(6):m.tri(k,k+1+i,k+1+(i+1)%6)

def faceplate(m,j,level):
    m.bind(j,HEAD,0)
    ash=mix(face,bone,.21+.16*cos(2.093*j))
    m.blob((3.01,0,.218),(1.399,1.78,1.605),ash,OCHRE,.51,(7,12,22)[level],(5,7,14)[level],-.089)
    hue=.029+.019*sin(j*.437)
    cornea=(.242+.068*cos(j*3.4),hue,.021+.009*cos(j*2.03))
    for s in (1,-1):
        # Eye width differs slightly even in the lead pair. Saturation
        # changes down the globe. Hexagonal facets are in AshFinish.
        c=(3.314,1.141*s,.474)
        spread=.92+.078*sin(j*.683+s*1.21)
        def tint(p,a,col):
            return mul(mix(col,(.062,.023,.021),.42*sat(-a[2])+.285*bump((a[2]+.26)/.175)),.705+.26*a[2]+.215*a[0])
        m.blob(c,(1.109,.955*spread,1.438),cornea,EYE,.244,(6,10,24)[level],(4,7,16)[level],.087,tint)
        if level==2:lenses(m,c,spread,s,cornea)
        if not level:
            m.thorn((4.144,.419*s,.432),(.87,.931*s,.838),.121,leg)
            m.thorn((2.85,.286*s,1.425),(-.673,.373*s,.863),.107,ebony)
        if level:
            # Powdery cheek below the cornea and two-segment funicle.
            m.blob((3.608,.926*s,-.667),(.59,.591,.647),ash,OCHRE,.62,8,5)
            m.blob((4.355,.333*s,.814),(.286,.184,.348),rust,OCHRE,.446,6,4,.16)
            m.blob((4.547,.476*s,.323),(.187,.216,.406),ink,SETA,.3,7,5,.35)
            arista=[(4.664,.583*s,.553),(4.864,.861*s,.971),(5.091,1.34*s,1.53),(5.233,1.816*s,1.794)]
            m.tube(arista,[.087,.052,.031,.007],leg,SETA,.41,4)
            if level==2:
                for k in range(12):
                    f=(k+.5)/12
                    u=min(2,int(f*3))
                    root=mix(arista[u],arista[u+1],f*3-u)
                    m.thorn(root,(.028,-.19*s+.107*sin(20*f),(.3-.085*f)*(1 if k%2 else -.72)),.019,ebony)
                # Sockets with an interrupted copper rim.
                curve=[(3.343+1.034*cos(k*.19),1.439*s,.447+1.39*sin(k*.19)) for k in range(32)]
                m.tube(curve,[.06+.03*cos(k*.17) for k in range(32)],coal,HULL,.343,5)
                for k in range(18):
                    a=.116+k*.169
                    p=(3.009+1.292*cos(a),.479*s,.151+1.473*sin(a))
                    m.thorn(p,(-.42+.238*cos(k*1.238),s*(.16+.218*sin(k*.92)),.41+.2*sin(k)),.037,ink)
                for k in range(8):
                    p=(4.122-.037*k,.57*s,-.428-.102*k)
                    m.thorn(p,(.52-.023*k,.075*s,-.211),.025,ebony)
    if level:
        m.blob((3.149,0,1.758),(.594,.52,.246),coal,HULL,.26,9,5)
        for dx,y in ((.304,0),(-.14,.251),(-.14,-.251)):
            m.blob((3.101+dx,y,1.954),(.15,.16,.126),(.052,.018,.014),EYE,.137,7,4)
        m.tube([(3.427,0,-.739),(3.806,0,-1.363),(4.33,0,-1.561),(4.602,0,-1.751)],
               [.42,.466,.309,.227],rust,OCHRE,.362,7)
        for s in (-1,1):
            m.blob((4.662,.231*s,-1.942),(.532,.314,.174),face,OCHRE,.48,8,4,.081)
            if level==2:
                for k in range(7):
                    m.rod((4.249+.125*k,.09*s,-2.044),(4.252+.119*k,.48*s,-2.009),.026,.019,ebony,n=4)
    else:
        m.rod((3.546,0,-.477),(4.551,0,-1.72),.426,.267,face,OCHRE,n=4)


# The terminal medial vein turns forward. The last two connecting veins
# close the middle cell and separate the anal lobe from the radial fan.
VEINS=(
    ((.00,.035),(.15,.027),(.42,.022),(.71,.016),(.88,.015),(.98,.07),(1.,.57)),
    ((.022,.26),(.18,.165),(.39,.133),(.55,.014)),
    ((.057,.25),(.313,.219),(.506,.157),(.707,.133),(.85,.0)),
    ((.066,.27),(.326,.234),(.521,.276),(.761,.247),(.936,.275),(.993,.11)),
    ((.062,.407),(.335,.394),(.552,.487),(.78,.546),(.824,.379),(.957,.341),(.99,.202)),
    ((.064,.482),(.265,.524),(.506,.682),(.768,.946)),
    ((.056,.565),(.195,.731),(.387,.85)),
    ((.029,.74),(.222,.977)),
    ((.315,.211),(.343,.401)), ((.621,.505),(.589,.765)),
    ((.245,.409),(.236,.524),(.205,.742)),
)
def wing(m,j,level,s):
    m.bind(j,WING,s)
    # Fore edge and chord measured relative to the hinge. Damage changes
    # the contour itself. The opposite wing retains its own flight area.
    seed=j*3.712+1.24*s
    size=.973+.052*sin(seed)
    torn=(j%4==1 and s>0) or (j%6==0 and s<0)
    def surface(u,v):
        bow,w=ray(u,[(0.,0.,.23),(.097,.094,1.493),(.18,.24,1.922),
                     (.279,.314,2.614),(.545,.481,3.257),(.698,.36,3.191),
                     (.792,.174,2.882),(.876,-.045,2.431),(.924,-.386,1.754),
                     (.977,-.96,.846),(1.,-1.39,.148)])
        if torn:
            cut=.462*bump((u-.695-.017*cos(seed))/.035)+.277*bump((u-.853)/.024)
            w*=1.-cut
        w*=1.-.046*(.5+.5*sin(67*u+seed))*(.52+.48*sin(23*u+seed))
        x=WING_SOCKET[0]+bow-w*v
        y=s*(WING_SOCKET[1]+8.54*u*size)
        z=WING_SOCKET[2]+.224*sin(pi*v)*sin(pi*u)+.058*sin(4*pi*v+u*7.28)*sin(pi*u)
        z+=.276*u-.28*u*v+.086*sin(v*5.39+seed)*u*u
        return (x,y,z)
    lengths=(6,11,38)
    widths=(2,4,15)
    n,h=lengths[level],widths[level]
    start=m.start
    for i in range(n+1):
        t=i/n
        for k in range(h+1):
            v=k/h
            p=surface(t,v)
            dx=sub(surface(min(1.,t+.002),v),surface(max(0.,t-.002),v))
            dy=sub(surface(t,min(1.,v+.003)),surface(t,max(0.,v-.003)))
            normal=mul(unit(cross(dx,dy)),s)
            pigment=mix((.175,.187,.174),(.263,.315,.339),sat(.39+.46*cos(3*v+2*t+seed)))
            pigment=mix(pigment,vein,sat(.66*bump((v-.055)/.082)+.27*bump((v-1.)/.13)+.4*(1.-t)**5))
            if torn:pigment=mix(pigment,rust,.531*bump((v-1)/.145)*bump((t-.726)/.187))
            m.vert(p,normal,pigment,FOIL,.283+.077*sin(pi*v),t,v)
    for i in range(n):
        for k in range(h):
            a=start+i*(h+1)+k
            b=a+h+1
            if s>0: m.i.extend((a,b,b+1,a,b+1,a+1))
            else: m.i.extend((a,b+1,b,a,a+1,b+1))
    def on_film(u,v):
        # The exact indexed triangle beneath a junction or marginal hair.
        # Analytic points can miss the coarser membrane by several radii.
        i,k=min(n-1,int(n*u)),min(h-1,int(h*v))
        x,y=n*u-i,h*v-k
        r=start+i*(h+1)+k
        def at(idx):return tuple(m.v[16*idx:16*idx+3])
        a,b=at(r),at(r+h+2)
        c=at(r+h+1 if x>=y else r+1)
        return add(add(mul(a,1.-max(x,y)),mul(b,min(x,y))),mul(c,abs(x-y)))
    if level==0:
        for i in (0,4):
            line=[on_film(*p) for p in VEINS[i]]
            m.tube(line,[.065-.007*k for k in range(len(line))],vein,SETA,.32,3)
    if level:
        # Curves, cross-veins and marginal hairs live on the membrane.
        for index,anchors in enumerate(VEINS):
            if level==1 and index not in (0,3,4):continue
            points=[]
            widths=[]
            for k in range(len(anchors)-1):
                a,b=anchors[k:k+2]
                count=max(1,math.ceil(abs(b[0]-a[0])*(28 if level==2 else 7)))
                for l in range(count):
                    u=a[0]+(b[0]-a[0])*l/count
                    v=a[1]+(b[1]-a[1])*l/count
                    points.append(on_film(u,v))
                    widths.append((.059 if index==0 else .033 if index<7 else .023)*(1.1-.59*u))
            points.append(on_film(*anchors[-1]))
            widths.append(.023 if index==0 else .013)
            m.tube(points,widths,vein,SETA,.287,4 if level==2 else 3)
        if level==2:
            for l in range(26):
                p=on_film(.052+.032*l,0)
                m.thorn(p,(.139,.05*s,.081),.016,ebony)
            for l in range(36):
                p=on_film(.159+.022*l,1.)
                m.thorn(p,(-.089,.083*s,.023),.013,ink)
    # The calypter is seated on the body. Only the small counterweight
    # behind it oscillates in opposition to the wing.
    m.bind(j,BODY,0)
    if level:m.blob((-1.252,1.827*s,.633),(.921,.693,.205),(.314,.278,.176),OCHRE,.42,8,4,-.32)
    m.bind(j,BODY,s)
    hinge=side(COUNTER,s)
    knob=(-2.326,2.81*s,.213)
    m.rod(hinge,knob,.065,.073,face,OCHRE,.32,4)
    m.blob(knob,(.247,.238,.311),bone,OCHRE,.323,6 if level else 4,4 if level else 3)

def limbs(m,j,level):
    for s in (-1,1):
        for row in range(3):
            # +1 to avoid an ambiguous signed zero. Each distal link
            # receives both proximal rotations.
            base=s*(1+3*row)
            hip,knee,ankle,toe=[side(q[row],s) for q in (HIPS,KNEES,ANKLES,TOES)]
            m.bind(j,LEG,base)
            if level:
                m.blob(hip,(.436,.312,.331),coal,HULL,.274,7,4)
                femur=[hip,mix(hip,knee,.278),mix(hip,knee,.582),mix(hip,knee,.918),knee]
                m.tube(femur,[.226,.293,.269,.156,.159],leg,SETA,.318,7 if level==2 else 5)
                m.blob(knee,(.192,.219,.21),rust,SETA,.367,6,4)
            else:
                m.rod(hip,knee,.277,.152,leg,n=4)
                m.blob(knee,(.207,.226,.216),rust,SETA,.38,4,3)
            m.bind(j,LEG,base+s)
            m.rod(knee,ankle,.153,.091,leg,SETA,.367,(3,5,7)[level],rust)
            if level==2:
                for l in range(9):
                    p=mix(knee,ankle,.115+.087*l)
                    m.thorn(add(p,(0,.098*s,0)),(-.326,s*.194,-.31+.035*sin(l+j)),.029,ebony)
                for l in range(6):
                    p=mix(knee,ankle,.23+.107*l)
                    m.thorn(add(p,(0,-.09*s,0)),(.169,-.14*s,-.22),.027,ink)
                m.blob(ankle,(.118,.136,.126),rust,SETA,.43,7,5)
            m.bind(j,LEG,base+2*s)
            if level==2:
                p0=ankle
                for h in range(5):
                    t=(h+1)*.2
                    p1=add(mix(ankle,toe,t),(.05*sin(t*pi),0,-.122*sin(t*pi)))
                    m.rod(p0,p1,.103-.028*t,.062-.023*t,leg,n=5)
                    p0=p1
                for c in (-1,1):
                    hook=add(toe,(.007,c*.094,-.138))
                    m.blob(hook,(.161,.11,.072),face,OCHRE,.52,7,4)
                    m.tube([toe,add(toe,(.105,c*.123,-.055)),add(toe,(.203,c*.157,-.151)),
                            add(toe,(.151,c*.167,-.248))],[.047,.049,.038,.01],ink,SETA,.263,4)
            else:m.rod(ankle,toe,.119,.051,leg,n=3)


def save_blender(model, path):
    """Editable source gallery, laid out for inspection at local scale."""
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    names=['Patinated cuticle','Compound eye','Membrane','Vein and bristle','Facial dust']
    pigments=[]
    for number,name in enumerate(names):
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        tree=mat.node_tree
        surf=tree.nodes.get('Principled BSDF')
        for offset,(attr,input_name) in enumerate((('pigment','Base Color'),('roughness','Roughness'))):
            node=tree.nodes.new('ShaderNodeAttribute')
            node.attribute_name=attr
            node.location=(-442,158-194*offset)
            tree.links.new(node.outputs['Color' if offset==0 else 'Fac'],surf.inputs[input_name])
        surf.inputs['Metallic'].default_value=(.553,.02,.08,.102,.0)[number]
        surf.inputs['Coat Weight'].default_value=(.28,.68,.32,.093,.074)[number]
        pigments.append(mat)
    for i in range(COHORTS):
        coll=bpy.data.collections.new(f'Flight {i:02d}')
        scene.collection.children.link(coll)
        for f in range(INSECTS):
            index=i*INSECTS+f
            start,first=model.started[index]
            end,last=model.started[index+1]
            raw=model.v[start*16:end*16]
            count=end-start
            points=[raw[k:k+3] for k in range(0,len(raw),16)]
            faces=[tuple(v-start for v in model.i[k:k+3]) for k in range(first,last,3)]
            me=bpy.data.meshes.new(f'Ashmouth {i:02d}.{f}')
            me.from_pydata(points,[],faces)
            ob=bpy.data.objects.new(me.name,me)
            coll.objects.link(ob)
            ob.location=((i//5)*22,((i%5)*INSECTS+f)*25,0)
            ob['flight']=i
            ob['member']=f
            for mat in pigments:me.materials.append(mat)
            me.polygons.foreach_set('material_index',[int(raw[face[0]*16+3])-50 for face in faces])
            me.polygons.foreach_set('use_smooth',[True]*len(faces))
            tint=me.color_attributes.new(name='pigment',type='FLOAT_COLOR',domain='POINT')
            tint.data.foreach_set('color',[q for k in range(0,len(raw),16) for q in (*raw[k+8:k+11],1.)])
            for name,channel in [('roughness',7),('attached_segment',11),('anatomy',15)]:
                me.attributes.new(name,'FLOAT','POINT').data.foreach_set('value',raw[channel::16])
            coords=me.uv_layers.new(name='membrane')
            coords.data.foreach_set('uv',[q for k in model.i[first:last] for q in raw[(k-start)*16+12:(k-start)*16+14]])
            me.normals_split_custom_set_from_vertices([raw[k+4:k+7] for k in range(0,len(raw),16)])
            me.update()
    bpy.ops.wm.save_as_mainfile(filepath=str(path.resolve()),compress=True)

def save_sites(path):
    # Write the same anatomical landmarks into the CPU and Metal programs.
    def v(p):
        return 'AshV{ '+', '.join('%.6ff'%x for x in p)+' }'
    with path.open('w',encoding='ascii') as out:
        out.write('// Generated by Art/orra_ashmouth.py. Unit is the centimetre.\n'
                  '#pragma once\n#ifndef __METAL_VERSION__\n#include "Shared.h"\nnamespace orra {\n'
                  'using AshV = V3;\n#else\nusing AshV = float3;\n#endif\n')
        for name,p in (('Neck',NECK),('Petiole',TAIL_SOCKET)):
            out.write(f'inline AshV ash{name}() {{\n\treturn {v(p)};\n}}\n')
        for name,p in (('Hinge',WING_SOCKET),('Halter',COUNTER)):
            out.write(f'inline AshV ash{name}( float side ) {{\n\tauto p = {v(p)};\n\tp.y *= side;\n\treturn p;\n}}\n')
        for name,data in (('Hip',HIPS),('Knee',KNEES),('Ankle',ANKLES),('Foot',TOES)):
            out.write(f'inline AshV ash{name}( int row, float side ) {{\n\tauto p = {v(data[0])};\n')
            for i in (1,2):
                out.write(f'\tif ( row == {i} )\n\t\tp = {v(data[i])};\n')
            out.write('\tp.y *= side;\n\treturn p;\n}\n')
        out.write('#ifndef __METAL_VERSION__\n}\n#endif\n')

def build():
    m=Skin()
    levels=Counter()
    for j in range(COHORTS*INSECTS):
        level=(2 if j//INSECTS<3 else 1) if j%INSECTS==0 else 0
        m.started.append((m.start,len(m.i)))
        trunk(m,j,level,False)
        trunk(m,j,level,True)
        faceplate(m,j,level)
        for s in (-1,1):wing(m,j,level,s)
        limbs(m,j,level)
        levels[level]+=(len(m.i)-m.started[-1][1])//3
    m.started.append((m.start,len(m.i)))
    if set(m.i)!=set(range(m.start)):raise RuntimeError('unlinked authored rows')
    assert len(m.v)==m.start*16 and len(m.i)%3==0
    assert m.v.itemsize==4 and m.i.itemsize==4 and sys.byteorder=='little'
    print('Triangle counts by anatomical detail',levels)
    return m

def save(m,path):
    check=crc32(m.i,crc32(m.v))
    with path.open('wb') as out:
        out.write(struct.pack('<4sIIII',b'ASH1',COHORTS*INSECTS,m.start,len(m.i),check))
        m.v.tofile(out)
        m.i.tofile(out)
    print('Vertices',m.start,'triangles',len(m.i)//3,hex(check),'SHA256',sha256(path.read_bytes()).hexdigest())

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--surface',type=Path,default=Path('Art/Anatomy/Ashmouth/Flight.orra'))
    parser.add_argument('--sites',type=Path,default=Path('OrraMetal/AshSites.h'))
    parser.add_argument('--blend',type=Path)
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else sys.argv[1:])
    model=build()
    save(model,args.surface)
    save_sites(args.sites)
    if args.blend:save_blender(model,args.blend)

