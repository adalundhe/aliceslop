"""Storm Rook, original flight plumage and local anatomical charts.

Blender --background --factory-startup -P orra_rook.py -- --output Flight.orra --blend StormRook.blend
World +X looks along skull. +Y is damaged. Lengths are centimetres.
Every chart has an orthonormal mounting frame. No cloth, draped cowl,
material atlas, transparency cards, rig remap, or cuts from a movie.
"""
from pathlib import Path
from math import sin, cos, pi, sqrt
import argparse
import hashlib
import json
import sys
import struct
import zlib
import numpy as np

# Linear reflectances. Body, vanes, keratin, exposed integument,
# unfeathered legs, eye surfaces, weathered iron, rubbed brass.
DOWN, VANE, BILL, FLESH, SCUTE, EYE, IRON, METAL = range(55, 63)
NAMES = ("Mantle", "Pennaceous", "Rhamphotheca", "Cere", "Scales", "Cornea", "Iron", "Orichalc")
ROUGH = np.array([.57, .46, .39, .62, .59, .108, .76, .48])
def vec(*p):
    return np.array(p, dtype=float)
X, Y, Z = np.eye(3)
ORIGIN = vec(0, 0, 0)
BASE = vec(.014, .012, .019)
VIOLET = vec(.050, .036, .070)
SLATE = vec(.038, .055, .071)
VELLUM = vec(.46, .355, .245)
SHALE = vec(.062, .050, .042)
CHITIN = vec(.084, .078, .066)
WINE = vec(.196, .043, .038)
RUST = vec(.146, .064, .034)
COPPER = vec(.286, .154, .05)

def length(p):
    return np.sqrt((p*p).sum(axis=-1))
def unit(p):
    return p / np.maximum(1.e-15, length(p))[..., None]
def axis(p, q):
    return unit(np.cross(p, q))
def col(s):
    return np.asarray(s)[..., None]
def mix(a, b, w):
    return a + (b-a) * col(w)
def ramp(x):
    u = np.clip(x, 0, 1)
    return u*u*(3-2*u)
def lin(n):
    return np.linspace(0, 1, n+1)
def chart(n, m):
    return np.meshgrid(lin(n), lin(m), indexing="ij")
def cart(*xyz):
    return np.stack(np.broadcast_arrays(*xyz), axis=-1)
def turn(a):
    return np.array([[cos(a),-sin(a),0],[sin(a),cos(a),0],[0,0,1]])
def cross_y(a):
    return np.array([[cos(a),0,sin(a)],[0,1,0],[-sin(a),0,cos(a)]])
def open_frame(forward, up):
    f = unit(forward)
    l = axis(up, f)
    return np.stack((f, l, np.cross(f, l)))
def sample(points, u):
    return np.stack([np.interp(u, lin(len(points)-1), x) for x in np.asarray(points).T], axis=-1)

class Rook:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.count = 0
        self.rng = np.random.default_rng(313676)
        self.tags = {}
        self.claws = []
        self.select(-1)
    def select(self, link):
        self.link = link
    def mark(self, name):
        self.tags[name] = int(self.count)
    def patch(self, mat, p, color, u, v, *, n=None, smooth=False, flip=False, rough=None):
        # A surface grid i,j with winding d/di x d/dj. The seam is split in
        # UV and differentiated periodically at both vertices when closed.
        p = np.asarray(p)
        L, M = p.shape[:2]
        if n is None:
            dv = np.gradient(p, axis=1)
            if smooth:
                dv[:,0] = dv[:,-1] = .5*(p[:,1]-p[:,-2])
            n = unit(np.cross(np.gradient(p, axis=0), dv))
        if flip:
            n = -n
        a = np.empty((L,M,16), dtype=np.float32)
        a[...,:3] = p
        a[...,3] = mat
        a[...,4:7] = n
        a[...,7] = ROUGH[mat-DOWN] if rough is None else rough
        a[...,8:11] = color
        a[...,11] = 0
        a[...,12] = u
        a[...,13] = v
        b = self.link
        a[...,14] = max(0,b)
        a[...,15] = (0 if b < 0 else 2 if b in (6,7,8,24,30) or 40 <= b < 60
                     else 3 if b in (9,10,11,25,31) or b >= 60 else 4 if b in (2,3,5,29) else 1)
        ids = np.arange(L*M,dtype=np.uint32).reshape((L,M)) + self.count
        self.count += L*M
        k = ids[:-1,:-1].reshape(-1)
        f = k[:,None] + np.array([0,M,1,M,M+1,1],dtype=np.uint32)
        self.faces.append(f.reshape(-1,3)[:,::-1] if flip else f.reshape(-1,3))
        self.vertices.append(a.reshape(-1,16))
    def solid(self, origin, size, color, mat=DOWN, nu=9, nv=14, basis=None, waist=0, bend=0):
        # X is the long axis of the solid. A gentle shoulder at +X or -X,
        # optional convex crest along Z. Non-singular polar rings.
        u, v = chart(nu,nv)
        t, a = pi*(u-.5)*.996, v*2*pi
        span = np.sin(t)
        r = np.cos(t)*(1+waist*span)
        p = cart(span,r*np.cos(a),r*np.sin(a)+bend*r*r)*size
        if basis is not None:
            p = p@basis
        tint = color*col(.83+.17*np.sin(a)*np.cos(t)+.085*r)
        self.patch(mat, p+origin, tint, u, v, flip=True, smooth=True)
    def tube(self, line, radius, color, mat, *, side=7, ref=Y, ellipse=1, plane=None, stripe=0, endcap=False):
        line = np.asarray(line)
        r = np.broadcast_to(radius,(len(line),))
        if endcap:
            # Do not use overlapping pole vertices for the closing rings.
            step = unit(np.gradient(line,axis=0))
            line = np.vstack((line[0]-min(.06,.04*r[0])*step[0],line,line[-1]+min(.06,.04*r[-1])*step[-1]))
            r = np.r_[.002,r,.002]
        f = unit(np.gradient(line,axis=0))
        if plane is None:
            h = axis(f,ref)
            l = np.cross(h,f)
        else:
            l,h = plane
        u, v = chart(len(line)-1,side)
        a = 2*pi*v
        taper = r[:,None]
        if stripe:
            taper = taper*(1+stripe*np.cos(a*4+u))
        p = line[:,None] + col(taper*np.cos(a))*l[:,None] + col(ellipse*taper*np.sin(a))*h[:,None]
        tint = np.asarray(color)
        if tint.ndim == 2:
            tint=tint[:,None]
        tint = tint*col(.93+.07*np.cos(a+u)+.035*np.sin(a*2+.75))
        self.patch(mat,p,tint,u,v,smooth=True,flip=True)
    def lock(self, start, end, radius, tip, mat, color, ref=Y, side=8):
        h=np.stack((start,end))
        self.tube(h, np.array((radius,tip)),color,mat,side=side,ref=ref,endcap=True)
    def filament(self, sites, r, color, mat=DOWN, ref=Y, side=5):
        self.tube(sites, np.linspace(r,.024,len(sites)),color,mat,side=side,ref=ref)
    def leaf(self, root, basis, span, width, hue, *, lift=0, belly=0, shear=0, cant=.12,
             nick=0, split=False, mat=DOWN, n=5, m=4, pin=False, shaft=0, roll=0, under=False,
             ragged=.04, bald=0, slot=0):
        # Cambered, asymmetrical vane + barbs split all the way through.
        # Chart coordinates describe position along the shaft and signed
        # position across its two vanes. Flight quills have an actual rachis.
        u,v = chart(n,m)
        y = 2*v-1
        margin = np.abs(y)
        slit = 0
        w = self.rng.random()
        if nick and n>=8:
            cx = 1 if self.rng.random()>.5 else -1
            q = int(self.rng.uniform(.51,.86)*n)/n
            slit = nick*np.exp(-((u-q)*n*1.15)**2)*ramp((cx*y-.12)*1.2)
            if split:
                slit += .47*nick*np.exp(-((u-q+2/n)*n*1.25)**2)*ramp((cx*y-.3)*1.5)
        broken = .73+.24*w
        t = u - u*u*(.033*margin**1.85+ragged*margin*(.43+.36*np.cos(y*14+6.28*w)))
        t -= .68*ragged*margin*np.sin(15*u+y*3.2+w*19)*np.sin(pi*u)
        body = (.16+.93*ramp(u*4.1)) * np.power(.075+np.sin(np.pi*(.055+.899*u)), .38)
        body *= 1-(.35 if mat==VANE else .69)*ramp((u-.68)*3)
        if split:
            body *= 1-.44*ramp((u-broken)*9)*ramp(y*3+.2)
        # Individual vanes taper sharply beyond the emargination, leaving
        # aerodynamic slots between the long outer primaries.
        body *= 1-slot*.61*ramp((u-.515)*5.1)
        leading=1+cant*y
        chord = width*body*leading*y*(1-.86*slit)
        edge = ramp((margin-.58)*2.5)
        quirk = np.sin(u*52+y*13+6*w)
        chord *= 1-edge*(.027+.045*ragged*8)*(.52+.48*quirk)
        chord *= 1-.85*bald*ramp((u-.51)*3.7)*ramp(-y*3)
        off = shear*t*t + chord
        arch = lift*t*t+belly*(4*t*(1-t)) + roll*t*chord
        arch += (.075-.085*margin*margin-.038*margin)*width*body + width*.021*np.sin(21*t+w*8)*margin**2
        arch += .028*width*edge*quirk
        arch -= .34*width*slit
        p = cart(span*t,off,arch)@basis+root
        shade = .63+.31*ramp(u*2.3)+.074*np.cos(y*5+u*3+w*11)
        shade -= .16*margin+.23*slit
        quill = .19*np.exp(-y*y*32)*(.32+u)
        color = hue*col(shade)+col(quill)*(hue+.033)
        if pin:
            color = mix(color,VELLUM*.39,ramp((t-.73)*3)*.46)
        self.patch(mat,p,color,t,y,flip=under,rough=.45+.12*margin+.059*np.cos(t*3))
        if shaft:
            q = p[:,m//2]
            self.tube(q,shaft*(1.05-.995*lin(n)),CHITIN*.98,BILL,side=5,ref=basis[1],ellipse=1.4)
        return p


    def mantle(self, center, size, tracts, *, slope=0, arch=0, bias=0, dark=.78):
        # Flank tracts overlap obliquely. Their roots sit inside the breast
        # solid. Only the distal edges lift out of the underlying contour.
        self.solid(center,size,BASE,DOWN,nu=21,nv=28,waist=slope,bend=arch)
        def surface(t,a):
            h = sqrt(1-t*t)*(1+slope*t)
            pos = vec(t,h*cos(a),h*sin(a)+arch*h*h)*size
            dr = -t/sqrt(1-t*t)*(1+slope*t)+slope*sqrt(1-t*t)
            dx = vec(1,dr*cos(a),dr*(sin(a)+arch*2*h))*size
            da = vec(0,-h*sin(a),h*cos(a))*size
            normal = axis(da,dx)
            return pos+center,dx,da,normal
        for row,(t,count,span,width,lift) in enumerate(tracts):
            count=round(count*1.54)
            for j in range(count):
                h=t+self.rng.uniform(-.031,.031)
                a=2*pi*(j+.491*(row%2)+.08*self.rng.normal())/count
                p,dx,da,N=surface(h,a)
                rake=.26*sin(2*a+.15)+bias*(abs(cos(a))-.56)+.16*self.rng.normal()
                basis=open_frame(-unit(dx)+rake*unit(da),N)
                # A few longer, split gorget hackles look down the breast.
                beard=ramp((-sin(a)-.45)*2)
                scale=.82+.39*self.rng.random()
                tide=self.rng.uniform(0,1)*.63+.27*sin(a)
                tone=mix(VIOLET,SLATE,.3+.43*tide)*dark*scale
                fell=span*scale*(1+.47*beard)
                height=lift*scale*(.73+.41*beard)
                self.leaf(p-N*1.18,basis,fell,width*(.46+.37*self.rng.random()),tone,
                    lift=height-.28*fell,belly=height*.42+.54,shear=self.rng.normal()*.68,
                    cant=.18*cos(a),roll=.1*sin(a),n=6,m=4,
                    split=bool(beard>.53),ragged=.081)
    def torso(self):
        self.mark("body")
        self.select(0)
        self.mantle(vec(-6,0,-1),vec(54,27,32),
            [(-.68,16,22,7,6),(-.422,24,23,7,4.5),(-.15,26,24,6.2,5),(.11,26,21,6,5),
             (.36,26,22,6.2,5),(.61,23,22,6.5,6),(.817,20,18,5.6,5),(.938,15,15,5,5)],
             slope=.14,arch=-.10,dark=.72)
        self.solid(vec(18,0,2),vec(27,26,30),BASE*1.3,DOWN,nu=14,nv=24,bend=-.03)
        for s in (-1,1):
            # A shaggy junction between the legs and the thorax.
            for j in range(19):
                c=(j-9)/9.
                p=vec(-2+22*c,22*s*(1-.15*c*c),-13+3*c*c)
                basis=open_frame(vec(-.81,s*.28,-.83+.32*c),vec(0,s,-.57))
                self.leaf(p,basis,22+self.rng.uniform(-5,6),4.6,SLATE*.76,
                    lift=-4,belly=2,shear=self.rng.normal()*1.61,n=6,m=4,split=j%3==1)
        self.mark("hackles")
        self.select(1)
        self.mantle(vec(11,0,-1),vec(23,21,23),
            [(-.13,23,23,5.7,7.4),(.23,23,23,5.9,7.1),(.67,21,26,5.3,7.1)],
            slope=-.13,bias=.71,dark=.88)
        self.select(28)
        self.mantle(vec(8,0,1),vec(20,17.3,19.9),
            [(-.33,23,20,4,7),(.15,25,17,4.8,6),(.5,22,18,4,4),(.814,19,17,4,5)],
            slope=-.05,bias=-.34,dark=.96)
        for j in range(47):
            a=(j-23)/23
            p=vec(13+self.rng.normal()*2,15.6*a,-13+7*a*a)
            basis=open_frame(vec(-.62,.37*a,-1.16),vec(.81,.34*a,-.54))
            self.leaf(p,basis,33+6*cos(a*5)+self.rng.uniform(-7,5),2.37,
                      mix(VIOLET,SLATE,self.rng.random())*.9,
                      lift=-2.38,belly=2.1,shear=self.rng.normal()*1.7,n=7,m=4,split=True)
        self.mark("tail")
        self.select(4)
        self.solid(vec(-9,0,0),vec(25,16,11),BASE,DOWN,nu=12,nv=14)
        # Bridge the saddle without a bare spheroid between coverts and
        # rectrices. The centre stays narrow even when the tail is fanned.
        for dorsal in (-1,1):
            for band in range(3):
                for j in range(13):
                    q=(j-6)/6
                    p=vec(-.4-7*band,14*q,dorsal*(9.6-4.5*q*q-.5*band))
                    basis=open_frame(vec(-1,.071*q,.035*dorsal),vec(0,.36*q,dorsal))
                    self.leaf(p,basis,23+self.rng.uniform(-3,7),4.1,SLATE*.71,belly=1.56,
                              lift=-5.66,shear=.75*q,n=7,m=4)
        for j in range(12):
            d=(j-5.5)/5.5
            self.select(4 if abs(d)<.67 else 26+int(d>0))
            a=-d*.179-.05*sin(1.7*j)
            p=vec(-.74,10*d,3-5.7*d*d)
            span=116-36*abs(d)**1.5+self.rng.uniform(-3,4)
            if j==8: span-=29
            if j==10:span-=14
            basis=open_frame(vec(-1,-a,-.064-.036*abs(d)),vec(0,.39*d,1))
            self.leaf(p,basis,span,9,SLATE*.69, lift=-8+6*sin(j*3.14+.8),belly=1.8,shear=2*d,
                cant=-d*.23,nick=.74 if j in (1,8,10) else .24,split=j in (0,7,8,10,11),
                mat=VANE,n=20,m=8,pin=True,shaft=.28,roll=-.05*d,ragged=.07,bald=.35 if j==8 else 0)
            for h in (-1,1):
                self.leaf(p+Z*(h*2.2),basis,span*(.53-.09*h),9.2,SLATE*.65,
                    lift=h*1.6,belly=h*.47,shear=d,cant=.26*d,n=7,m=4,under=h<0)
    def wings(self):
        # Local +X increases along the supporting link. The two outer
        # tracts carry separate upper and lower coverts. +Y P6 and P8
        # are ruptured. The broken shafts still travel with the hand.
        second=(64,68,71,71,73,72,74,73,75,77)
        primary=(84,88,99,112,122,128,130,126,112,87)
        for side in (0,1):
            s=side*2-1
            self.mark(("clear","damaged")[side]+" humerus/ulna/hand")
            for j,(span,width,depth) in enumerate(((47,8,6.9),(50,5.9,4.4),(42,4.1,3.6))):
                self.select(6+side*3+j)
                self.solid(vec(span*.49,0,0),vec(span*.62,width,depth),BASE,DOWN,nu=13,nv=18,waist=-.19,bend=.07)
                for dorsal in (-1,1):
                    for ring in range(2 if j<2 else 1):
                        for i in range(11):
                            t=(i+self.rng.uniform(.0,.7))/11
                            a=(ring*.76+.25)*s
                            bias=vec(.64 if j!=1 else -.39,s*(1 if j!=2 else .71),.07*dorsal)
                            p=vec(span*t,width*sin(a)*.64,depth*cos(a)*dorsal)*vec(1,1,.72+.2*sin(t*pi))
                            basis=open_frame(bias,vec(0,.09*s,1))
                            self.leaf(p,basis,self.rng.uniform(14,28)+(4 if j==0 else 0),
                                5.8 if j==0 else 4.6,mix(SLATE,VIOLET,.5+.3*cos(5*t))*(.73+.34*self.rng.random()),
                                lift=-3*dorsal,belly=dorsal*1.83,shear=-1.29*s,
                                roll=.13*s,cant=.2*s,n=6,m=4,under=dorsal<0)
            self.select(30+side)
            # Propatagium charts. The deforming frame has x from shoulder to
            # carpus, y from chord centre to elbow and z normal to the wing.
            u,v=chart(29,23)
            a=2*pi*v
            stretch=np.sin(pi*u)
            camber=np.maximum(.036,stretch)**.69
            width=(7.27+20*camber)*(.2+.8*ramp(12*u)*ramp(12*(1-u)))
            depth=(4.96+4*camber)*(.23+.77*ramp(13*u)*ramp(13*(1-u)))
            surface=cart(-3+86*u,2+11*stretch+width*np.cos(a),
                         depth*np.sin(a)+.074*width*np.cos(a))
            self.patch(DOWN,surface,SLATE*.65,u,v,flip=True,smooth=True)
            for dorsal in (-1,1):
                for row in range(5):
                    for j in range(19):
                        k=(j+.71*(row%2)+self.rng.uniform(-.34,.34))/19
                        stretch=max(.036,sin(k*pi))
                        w=7.27+20*stretch**.69
                        depth=5.2+4*stretch**.69
                        a=-1.51+.54*row
                        root=vec(80*k,2+11*stretch+w*sin(a),
                                  dorsal*depth*cos(a)+.074*w*sin(a)) 
                        sweep=vec(.56-.47*k+.19*self.rng.normal(),1,.18*dorsal*cos(a))
                        normal=vec(0,sin(a),dorsal*cos(a))
                        basis=open_frame(sweep,normal)
                        wound=side and 6<=j<=9 and 1<=row<=3 and dorsal>0
                        self.leaf(root+.04*normal,basis,
                            (14+row*2.2+self.rng.uniform(-2,4))*(.47 if wound else 1.),
                            4.18+self.rng.uniform(-.8,.4),
                            mix(SLATE,VIOLET,self.rng.random()*.87)*(.54+.49*self.rng.random()),
                            lift=-1.33 if row<4 else -4.2,belly=1.97,shear=1.27*self.rng.normal(),
                            roll=.074*s,n=6,m=4,split=wound,nick=.65 if wound else .13)
            # The leading edge carries a narrow fringe, folded over a
            # reinforced seam. Four overlapping files face oncoming air.
            for k in range(34):
                u=(k+.5+self.rng.uniform(-.37,.37))/34
                c=max(.035,sin(pi*u))
                width=(7.27+20*c**.69)*(.2+.8*ramp(12*u)*ramp(12*(1-u)))
                d=(4.96+4*c**.69)*(.23+.77*ramp(13*u)*ramp(13*(1-u)))
                for row in (-2,-1,1,2):
                    theta=row*.196+self.rng.uniform(-.136,.136)
                    p=vec(-3+86*u,2+11*c-width*cos(theta),d*sin(theta)-.074*width*cos(theta))
                    normal=unit(vec(0,-cos(theta),2.21*sin(theta)))
                    aim=unit(vec(.78,.33,np.sign(row)*.83))
                    length=7.54+self.rng.uniform(-3,4)
                    self.leaf(p-.39*normal,open_frame(aim,normal),length,2.47,
                        SLATE*.54+VIOLET*.18,lift=-.39*length,belly=1.12,shear=.29*row,n=5,m=4)
            if side:
                # A triangular patch of stripped integument with raised,
                # converging margins. The root and both lips move together.
                u,v=chart(33,13)
                y=2*v-1
                t=.271+.196*u+.137*y*np.sin(pi*u)**.65
                w=7.27+20*np.sin(pi*t)**.69
                a=-.88+1.38*u-.072*np.sin(12*t)+.027*np.sin(13*u)
                height=(4.96+4*np.sin(pi*t)**.69)*np.cos(a)
                y0=w*np.sin(a)
                h=height+.074*y0+1.53-.63*np.cos(y*pi)+.22*np.sin(y*11+u*27)
                torn=cart(-3+86*t,2+11*np.sin(pi*t)+y0,h)
                torn[...,0]+=.43*np.cos(9*y+11*u)
                tint=mix(WINE*.32,WINE*.84,ramp(u*2)+.23*np.sin(y*pi))
                tint=mix(tint,SHALE*1.54,ramp((np.abs(y)-.58)*3))
                self.patch(FLESH,torn,tint,u,v,flip=True)
                for j in (0,3,5,9,13):
                    tissue=VELLUM*.38 if j in (0,13) else WINE*.58
                    width=.61 if j in (0,13) else .32
                    self.tube(torn[:,j,:],.063+width*np.sin(pi*lin(33)),tissue,FLESH,side=6,ref=X)
                for j in (6,13,19,26):
                    lip=torn[j,0]+Z*.63
                    self.filament(np.stack([lip,lip+vec(2,-.86,1.17),lip+vec(5,1,-.53)]),.42,CHITIN,BILL)
            self.select(24+side)
            for i in range(3):
                # First digit, a tiny set of slats just ahead of the carpus.
                basis=open_frame(vec(1,s*(-.46+.26*i),.067),Z)
                self.leaf(vec(0,-s+i*s,i*.53),basis,24+i*4,4.36,SLATE*.85,
                    lift=-3.5,belly=1.42,n=8,m=6,mat=VANE,shaft=.23)
            self.mark(("clear","damaged")[side]+" fan")
            for k in range(20):
                j=k%10
                outer=k>=10
                self.select(40+side*20+k)
                failed=side and k in (12,15,17,18)
                snapped=side and k in (15,17)
                span=(primary if outer else second)[j]+self.rng.uniform(-1.36,1.36)
                span*=({12:.87,15:.42,17:.73,18:.94}.get(k,1.) if side else 1.)
                width=(11.4-.337*j if outer else 11.84+.11*j)
                # S-shaped vane and a thicker rachis at the calamus.
                wash=.47+.21*cos(9.4*k)
                base=mix(SLATE,VIOLET,wash)*self.rng.uniform(.72,1.09)
                skew=-s*(.23+.37*j/9) if outer else -s*.089
                camber=2.7+.8*sin(k*2.1)
                split=failed or k in (0,4,9,13,19)
                self.leaf(ORIGIN,np.eye(3),span,width,base,
                    lift=-.034*span+1.21*sin(k*1.77),belly=camber,
                    shear=s*(1.35-.33*j),cant=skew,
                    roll=-.07*s,nick=.94 if failed else .38 if split else .15,
                    split=split,mat=VANE,n=29,m=12,pin=True,shaft=.39 if outer else .323,
                    ragged=.076 if failed else .031,bald=.93 if snapped else .19 if split else 0,slot=ramp((j-2)/4) if outer else 0)
                # Greater coverts overlap the shaft. Shorter median and
                # lesser rows overlap their roots in turn.
                common=primary[j] if outer else second[j]
                for d,length_ratio,w,ab in ((1,.56,.99,2.41),(1,.365,.88,3.66),(1,.225,.84,4.95),
                                            (-1,.478,.96,-1.4),(-1,.24,.87,-2.57)):
                    length_cm=common*length_ratio+self.rng.uniform(-1.6,2.)
                    start=vec(-2.31,s*(.84 if w<.9 else -1),ab)
                    self.leaf(start,np.eye(3),length_cm,width*w,
                        base*(.78+.45*self.rng.random()),
                        lift=-1.4*d,belly=1.43*d+.79,shear=s*(1.35+.23*k*.13),
                        cant=skew*.6,roll=.11*s,nick=.31 if failed else .09,
                        mat=VANE if length_ratio>.4 else DOWN,n=9 if length_ratio>.4 else 7,m=6,
                        under=d<0,split=failed,ragged=.036)
                if failed:
                    # Exposed, wind-stripped shaft and a few isolated
                    # pennula on the distal split. Nothing is emissive.
                    end=span+({12:5,15:20,17:13,18:5}[k])
                    points=np.array([vec(t, (1.35-.33*j)*(t/span)**2,.85-3.3*(t/span)**2) for t in lin(9)*end])
                    self.filament(points,.41,VELLUM*.38,BILL)
                    for it in range(5):
                        loc=points[-3+it//2]
                        self.filament(np.stack([loc,loc+vec(2,3*(-1)**it,1),loc+vec(4,4*(-1)**it,-1.7)]),
                            .112,SLATE*.96,VANE)


    def eyes(self, s):
        # The dark eye sits in an inclined palpebral opening. The membrane
        # is a separate hooked spherical patch parked medial to the rim.
        self.select(2)
        c=vec(18.4,13.5*s,3.2)
        aim=unit(vec(.465,s,.066))
        basis=open_frame(aim,Z)
        self.solid(c-aim*.8,vec(3.65,5.32,4.36),BASE*.64,FLESH,nu=13,nv=19,basis=basis)
        self.solid(c,vec(3.73,3.76,3.7),vec(.013,.009,.008),EYE,nu=15,nv=24,basis=basis)
        u,v=chart(14,36)
        a=2*pi*v
        b=.006+.877*u
        r=np.sin(b)
        iris=cart(np.cos(b)*3.81,r*np.cos(a)*3.77,r*np.sin(a)*3.74)
        pupil=ramp((r-.42+.018*np.sin(a*8))*20)*ramp((.739-r)*21)
        flax=(.85+.19*np.sin(23*a+.53*u)+.13*np.sin(11*a+1.31*u))
        tint=mix(vec(.006,.004,.006),vec(.071,.039,.023),pupil*flax)
        if s==1:
            # A thin avascular haze under the damaged side.
            tint=mix(tint,vec(.115,.124,.126),.26+.12*np.cos(r*3+a))
        self.patch(EYE,c+iris@basis,tint,u,v,smooth=True)
        for j in range(2):
            a=np.linspace(-.07,pi+.19,19)+pi*j
            rings=c+cart(1.84+.25*np.sin(a),4.13*np.cos(a),2.49*np.sin(a)+.76*s*np.cos(a))@basis
            self.tube(rings,.46+.28*np.sin(lin(18)*pi),SHALE*(.61+.33*j),SCUTE,side=7,ref=aim,ellipse=.82)
            if j==0:
                brow=c+cart(1.12,5.41*np.cos(a),2.39*np.sin(a)+1.47+1.16*s*np.cos(a))@basis
                self.tube(brow,1.42+.54*np.sin(lin(18)*pi),BASE,DOWN,side=8,ref=aim,ellipse=1.05)
                for j in range(21):
                    h=(j-10)/10
                    root=c+basis[1]*s*h*5+aim*1.92+Z*(3.48+h*.94+self.rng.uniform(-.29,.69))
                    b=open_frame(vec(-.96,.28*s,.21+h*.12),vec(0,s,.87))
                    self.leaf(root,b,self.rng.uniform(6,10),1.43,SLATE*.77,belly=.61,lift=-1.28,n=5,m=4)
        # Thin concentric folds broken at the inner canthus.
        for j in range(3):
            t=lin(19)
            a=pi*(.08+t*.86)
            lift=-2.95-.51*j
            furrow=c+cart(1.71-.19*j,(4.32+.28*j)*np.cos(a),
                        lift*np.sin(a)+.69*s*np.cos(a))@basis
            self.tube(furrow,.051+.21*np.sin(pi*t),SHALE*(.79+.18*j),SCUTE,side=6,ref=aim,ellipse=.74)
        self.select(29 if s>0 else 5)
        u,v=chart(14,22)
        a=s*(1.14+(v-.5)*1.81)
        b=(u-.5)*1.88
        dish=3.86*cart(np.cos(b)*np.cos(a),np.cos(b)*np.sin(a),np.sin(b))
        haze=mix(vec(.054,.046,.05),vec(.216,.226,.213),
                 .42+.29*u+.12*np.cos(a*8)*np.sin(b*6))
        self.patch(EYE,dish,haze,u,v,flip=s>0,rough=.27)
        self.select(2)
    def head(self):
        self.mark("occiput")
        self.select(2)
        self.mantle(vec(8,0,.6),vec(24.5,16.34,15.83),
            [(-.47,18,14,4.57,4.5),(-.095,21,13,4.36,4.8),(.20,24,11,4,4.28)],
            slope=.058,arch=.043,bias=.28,dark=.78)
        self.solid(vec(17,0,5.7),vec(16.8,14.61,9.51),BASE*1.34,DOWN,nu=15,nv=22,waist=-.12,bend=.16)
        # Ruffled, swept-back short crown feathers interrupted by a bare
        # beak-root. No human brow, teeth, crest, or wearable shapes.
        for j in range(113):
            a=self.rng.uniform(-1.06,1.05)
            d=self.rng.uniform(.04,.85)
            p=vec(6+26*d,15.81*sin(a)*sqrt(1-d*d),1.6+16.82*cos(a)*sqrt(1-d*d))
            basis=open_frame(vec(-1,.28*a,.22*d),vec(.21*d,a,1))
            self.leaf(p,basis,11+self.rng.uniform(-2,5),1.87,SLATE*self.rng.uniform(.51,.93),
                      lift=-2.05,belly=1.04,shear=1.34*a,n=5,m=4)
        for s in (-1,1):
            self.mark("left face" if s<0 else "right face")
            self.eyes(s)
            cheek=open_frame(vec(.96,-s*.24,-.08),Z)
            self.solid(vec(27.6,10.33*s,-1.63),vec(14.11,3.19,6.26),SHALE*1.62,
                       FLESH,nu=14,nv=19,basis=cheek,waist=-.14,bend=-.137)
            # Pale papillary bristles and small lesions break the outline.
            for j in range(24):
                a=self.rng.uniform(-1.17,1.18)
                q=self.rng.uniform(-.78,.52)
                n=vec(q,s*cos(a)*sqrt(1-q*q),sin(a)*sqrt(1-q*q))
                origin=vec(27.6,10.33*s,-1.63)+(n*vec(14.11,3.13,6.18))@cheek
                scar=(s==1 and (j%3==1))
                self.solid(origin,vec(.98,.42,.36)*(1.34 if scar else .74),
                           RUST*.74 if scar else SHALE*1.74,FLESH,nu=4,nv=7)
                if j%2==1:
                    self.filament(np.array([origin,origin+vec(-.68,s*.84,.4),origin+vec(-2.69,s*1.18,.47)]),
                                  .112,CHITIN,DOWN,ref=Z)
            # Tangled line of feather follicles around the jaw hinge.
            for j in range(19):
                a=self.rng.uniform(0,.94)
                p=vec(18+a*9,s*(12.7-.73*a),-4.6-a*5.1+self.rng.uniform(-2,1))
                basis=open_frame(vec(-.84,.29*s,-.27),vec(0,s,-.46))
                self.leaf(p,basis,14+self.rng.uniform(-3,5),2.8,SLATE*.81,
                    lift=-1,belly=1.81,shear=self.rng.normal(),n=6,m=4)
        # Loose barbs break the transition into the root rather than
            # a mask-like colour cut at the forehead.
            for j in range(41):
                t=j/40.
                p=vec(21.86+5.77*t+self.rng.normal(),s*(3.51+9.03*t),13.59-9.43*t*t)
                basis=open_frame(vec(-.94,s*.13,.27+.39*t),vec(.13,s*t,1))
                self.leaf(p,basis,10.26+self.rng.uniform(-2,4),1.37,
                    mix(VIOLET,SLATE,self.rng.random())*.74,
                    lift=-1.52,belly=.64,shear=.61*s,n=5,m=4)
        self.mark("upper bill")
        # Pinched, crossed culmen. Closed oral roof and steep lateral
        # walls. One side is frayed where the tip has failed to occlude.
        u,v=chart(78,44)
        a=2*pi*v
        x=22.3+62*u-5.53*u**8
        y=-.82*u-10.22*u**3
        edge=-6.75+.53*np.sin(4*u)-22.17*u**6
        w=(1-u)**.75*13.35+.06
        h=(1-u)**.67*(9.41+1.18*np.sin(1.54*pi*u))+.06
        split=np.exp(-((u-.72)*18)**2)*ramp((np.cos(a)+.03)*2.6)
        seam=np.maximum(0,np.cos(a*4+12*u))**6
        hull=np.cos(a)*w*(1-.21*np.sin(a))*(1-.6*split)
        roof=h*(1+np.sin(a))**1.05+4.36*split*seam
        # The horny covering has cracked across three growth boundaries.
        # One fissure runs into the split on the damaged side.
        crack = np.zeros_like(u)
        for k,at in enumerate((.27,.393,.568,.71,.832)):
            trace=at+.023*np.sin(3*a+.76*k)+.011*np.sin(7*a+k)+.006*np.cos(11*a)
            channel=np.abs(u-trace)
            decay=ramp((np.sin(a+.76*k)+.15)*2)
            crack += np.exp(-(channel/.0072)**2)*decay*(.72+.19*k)
        crack=np.clip(crack,0,1.4)
        weather=.047*np.sin(11*a+8*u)+.063*np.cos(23*a+7*u)+.086*np.sin(49*u+a)
        erosion=(weather-.59*crack)*ramp((1-u)*7)
        p=cart(x,y+hull+erosion*np.cos(a),edge+roof+erosion*np.sin(a))
        root=ramp((.32-u+.042*np.cos(a*7+u)+.013*np.cos(17*a))/.23)
        horn=mix(CHITIN,vec(.029,.021,.018),u)
        tint=mix(horn,VELLUM*.46,root)
        tint*=col(1+.059*np.sin(12*a+u*6)+.074*np.cos(a*17+u*6.3)-.23*split)
        tint=mix(tint,WINE*.63,ramp((split-.2)*2)*seam)
        tint*=col(1-.38*crack)
        self.patch(BILL,p,tint,u,v,smooth=True,flip=True,rough=.315+.23*root+.137*ramp((u-.76)*4)+.09*crack)
        # Raised lips on the worn growth lines. These follow the actual
        # irregular cross-section. Broken ends fade into the horny sheath.
        for k in range(14):
            i=9+3*k+(k%2)*2
            t=lin(10)
            ids=i+np.rint(t*13).astype(int)
            j=(np.arange(11)*0+((5*k+3)%41)+np.rint(np.sin(t*pi)*1.3).astype(int))%44
            strip=p[ids,j].copy()
            self.tube(strip,.034+.183*np.sin(pi*t),VELLUM*(.18+.07*(k%3)),
                      BILL,side=6,ref=Y)
        for k in (0,1):
            t=lin(13)
            place=58+np.arange(14)
            groove=p[place,(1+2*k+np.rint(1.6*np.sin(t*pi)).astype(int))].copy()
            groove[:,1]+=np.sin(t*pi)*(.65+.77*k)
            groove[:,2]-=np.sin(t*pi)*1.08
            self.tube(groove,.081+.38*np.sin(t*pi),CHITIN*(1+.27*k),BILL,side=7)

        for s in (-1,1):
            # Nares set into a rolled lip of pale keratin.
            c=vec(35.38,8.065*s,6.15)
            basis=open_frame(vec(1,-.18*s,-.15),vec(0,.65*s,.72))
            self.solid(c,vec(4.57,2.2,1.87),VELLUM*.47,BILL,nu=10,nv=16,basis=basis)
            self.solid(c+1.05*basis[-1],vec(3.65,1.29,.97),BASE*.77,FLESH,nu=9,nv=13,basis=basis)
            line=lin(22)
            x=25.3+44.8*line
            w=(x-22.3)/62
            y=s*(1-w)**.75*10.9-.82*w-10.22*w**3
            z=-5.19+.53*np.sin(4*w)-22.17*w**6
            self.tube(cart(x,y,z),.68-.52*line,WINE*.72,FLESH,side=7)
        # Thin separated outer growth ridges and a loose horn strip.
        for j in range(10):
            t=lin(15)
            u=.484+.025*j+.197*t
            path=cart(22.3+62*u-5.53*u**8,(1-u)**.75*13.35-.82*u-10.22*u**3+1.48*np.sin(3*t),
                  -6.39+.43*j+.53*np.sin(4*u)-22.17*u**6)
            self.filament(path,.39,CHITIN*.89 if j%2 else VELLUM*.34,BILL)
        self.mark("jaw")
        self.select(3)
        u,v=chart(36,22)
        a=2*pi*v
        w=12.12*(1-u)**.74+.17
        x=4.7+54.9*u
        y=.82*u+1.34*u**2+w*np.cos(a)
        r=4.21*(1-u)**.76+.44
        fissure=np.exp(-((u-.478-.041*np.sin(a*4))/.026)**2)*np.maximum(np.cos(a),0)
        z=-.15-r*(1-np.sin(a))-5.79*u**7+.56*fissure-.13*np.sin(a*4+22*u)
        p=cart(x,y,z)
        tint=mix(CHITIN*.71,VELLUM*.45,ramp((.46-u)*6))
        tint*=col(1-.59*fissure+.081*np.cos(a*13+u*9))
        self.patch(BILL,p,tint,u,v,flip=True,smooth=True)
        for k in (0,1,2,3):
            t=lin(15)
            h=4+3*k+np.arange(16)
            seam=p[h,1+5*k].copy()
            self.tube(seam,.041+.15*np.sin(pi*t),VELLUM*.19,BILL,side=5)
        self.solid(vec(20,0,-.68),vec(20,9.21,1.47),WINE*.73,FLESH,nu=14,nv=19,
                   waist=-.23,bend=-.17)
        self.solid(vec(22,.21,.39),vec(16,4.48,1.31),WINE*.78,FLESH,nu=12,nv=17,
                   waist=-.44,bend=.53)
        for s in (-1,1):
            for j in range(8):
                t=lin(4)
                self.filament(cart(27+j-2.1*t,s*(1.1+.32*j+1.55*t),1.31-.54*t),
                              .183,WINE*.98,FLESH)
            self.solid(vec(6.73,10.46*s,-3.82),vec(7.22,3.43,5.39),WINE*.63,
                       FLESH,nu=8,nv=11,waist=-.17)


    def legs(self):
        self.mark("femur and hock")
        for side in (0,1):
            s=2*side-1
            self.select(12+side)
            self.solid(vec(0,0,-15),vec(11,12.46,21),BASE*1.6,DOWN,nu=12,nv=15)
            for j in range(31):
                a=j/31*2*pi
                d=vec(cos(a),sin(a),0)
                p=vec(0,0,-13)+d*9.46+Z*self.rng.uniform(-2,1.29)
                self.leaf(p,open_frame(.22*d-Z,d),21+self.rng.uniform(-1,6),3.42,
                   SLATE*self.rng.uniform(.54,.85),lift=-2.1,belly=1.11,shear=.56*sin(2*a),n=5,m=4)
            self.select(14+side)
            for ring in range(2):
                for j in range(19):
                    a=j/19*2*pi+.23*ring
                    r=vec(cos(a),sin(a),0)
                    p=vec(0,0,3-ring*8)+r*7.74
                    self.leaf(p,open_frame(.11*r-Z,r),17+self.rng.uniform(-3,3),
                       3.74,SLATE*self.rng.uniform(.57,.87),lift=-1.09,belly=2.12,n=5,m=4)
            t=lin(18)
            self.tube(-37*col(t)*Z,4.38+4.63*(1-t)**2+.7*np.sin(2*pi*t),CHITIN*.71,
                      SCUTE,side=16,ellipse=.97,stripe=.055)
            self.solid(vec(0,0,-12),vec(9.71,10.64,16),BASE*1.46,DOWN,nu=12,nv=18)
            for j in range(21):
                a=j/21*2*pi
                radial=vec(cos(a),sin(a),0)
                p=vec(0,0,-12)+radial*6.36
                self.leaf(p,open_frame(.1*radial-Z,radial),13+self.rng.uniform(-1,6),
                    3.76,SLATE*self.rng.uniform(.51,1.15),lift=-1.66,belly=1.47,n=5,m=4)
            self.select(16+side)
            self.solid(ORIGIN,vec(5.7,5.61,5.96),CHITIN*.79,SCUTE,nu=11,nv=14)
            # Longitudinal flexor cords behind the lower leg. The shields
            # overlap out of register and do not circle the entire limb.
            t=lin(22)
            r=3.22+1.38*(1-t)**3+.52*t*t+.093*np.sin(14*t)
            self.tube(-26*col(t)*Z,r,SHALE*1.06,SCUTE,side=16,stripe=.061)
            for tendon in (-1,0,1):
                a=pi+.57*tendon+.22*np.sin(pi*t)*s
                pos=cart((r-.26)*np.cos(a),(r-.26)*np.sin(a),-26*t)
                self.tube(pos,.34+.41*np.sin(t*pi),SHALE*1.34,SCUTE,side=6)
            for j in range(8):
                for band in (-1,0,1):
                    u,v=chart(4,6)
                    theta=(v-.5)*1.15+1.04*band
                    t=(j+.15+(.41 if band else 0)+u*1.17)/8.87
                    t+=.016*np.cos(3.3*theta+.67*j)
                    r=3.27+1.39*(1-t)**3+.54*t*t+.088*np.sin(14*t)
                    ring=r+.38*np.sin(u*pi)*np.sin(pi*v)+.18*u
                    pos=cart(ring*np.cos(theta),ring*np.sin(theta),-26*t)
                    hue=mix(SHALE,vec(.172,.148,.113),ramp((u-.69)*3)*.56+.08*sin(j*4))
                    self.patch(SCUTE,pos,hue,u,v)
            self.select(18+side)
            self.solid(vec(0,0,1.64),vec(4.34,4.78,3.68),CHITIN,SCUTE,nu=11,nv=15)
            self.solid(vec(0,0,.24),vec(3.7,4.86,2.329),CHITIN*.68,SCUTE,nu=12,nv=20)
            self.mark("plant"+str(side))
            for j in (-1,0,1,2):
                hind=j==2
                self.select(22+side if hind else 20+side if j==0 else 32+2*side+int(j>0))
                d=-1 if hind else 1
                # Opposed toes follow the circular section of the vane.
                # Keratin claw tips and impact witnesses share a chart.
                stop=2.782 if hind else 2.49-.31*abs(j)
                def claw(t):
                    a=t*stop
                    r=6.64+(.29 if hind else .33)*np.sin(pi*t)
                    x=r*d*np.sin(a)
                    z=-6.6+r*np.cos(a)
                    y=.47*s*t if hind else j*(2.46+2.18*np.sin(.64*pi*t))+.19*s*t
                    return cart(x,y,z)
                t=.665*lin(17)
                radius=1.47+.139*np.cos(t*pi*7.77)-.36*t
                if hind:radius+=.18
                self.tube(claw(t),radius,CHITIN*.85,SCUTE,side=9,ellipse=.927,stripe=.027)
                for h in range(3):
                    t=.129+h*.183+lin(3)*.132
                    radius=1.584-.25*t+.148*np.sin(lin(3)*pi)
                    self.tube(claw(t),radius,CHITIN*.936,SCUTE,side=8,ellipse=.842)
                t=.589+.411*lin(12)
                self.tube(claw(t),1.42*(1-lin(12))**1.19+.073,vec(.114,.105,.086),BILL,side=8,ellipse=.86)
                self.claws.append((self.link,claw(1.).tolist(),claw(.812).tolist()))
    def perch(self):
        self.mark("vane")
        self.select(-1)
        # The snapped vane is fixed architecture. A slender square stem
        # rises from a scuffed iron shoe with bolts and worn flanges.
        for z,r,h in ((.06,22,3.94),(4,17.6,2.76),(6.76,10.35,6.16),(12.92,6.24,73.29),
                      (86.21,7.43,3.26),(89.47,5.6,23.67)):
            t=lin(15)
            radius=r*(.917+.072*np.sin(pi*t)+.023*np.cos(t*12+z))
            bow=np.sin(t*pi) if z>12 else np.zeros_like(t)
            pos=cart(.049*h*bow,-.025*h*bow,h*t+z)
            self.tube(pos,radius,SHALE*.93,IRON,side=9 if h>13 else 13,endcap=True,stripe=.057)
        # Flaking asymmetrical shoe and the buckle of the bent shank.
        for j in range(16):
            u,v=chart(5,4)
            a=2*pi*(j+v)/16
            z=.03+3.86*u
            r=21.3+.79*np.sin(7*a+2*u)+.69*np.cos(11*a-u)+.61*np.sin(5*a)
            if j in (2,6,9,13): r-=3*u*u
            pos=cart(r*np.cos(a),r*np.sin(a),z)
            self.patch(IRON,pos,mix(SHALE,RUST,ramp((u-.44)*1.7)),u,v,flip=True)
        for j in range(5):
            t=lin(18)
            y0=37.26+j*2.29
            span=3.74+.61*np.cos(j+t*5.76)
            angle=3.1*t+.41*j
            path=cart(3.4+5.74*np.cos(angle),-1.9+5.74*np.sin(angle),y0+span*t)
            self.tube(path,.53+.14*np.sin(t*6*pi),RUST*(.57+.086*j),IRON,side=6,ref=Z)
        for i in range(4):
            p=turn(pi*.5*i+pi*.25)@vec(17.41,0,4.07)
            self.solid(p,vec(2.32,2.32,1.66),RUST*.73,IRON,nu=5,nv=8)
        for j in range(4):
            d=turn(pi*.5*j)@X
            t=lin(18)
            p=cart(3.57*np.sin(t*pi),-1.83*np.sin(t*pi),t*71+14.2)+col(5.89-.16*np.sin(pi*t))*d
            self.tube(p,.78,SHALE*1.36,IRON,side=7)
        for s in (-1,1):
            t=lin(24)
            brace=cart(0,s*(3.72+28.74*t*t),85+28.29*t*(2-t))
            self.tube(brace,1.58+.35*np.cos(3*pi*t),RUST*.85,IRON,side=9,ref=X)
            # The intentional central worn patch is exactly circular to
            # seat both feet. No turning vane is attached to the bird.
            p=cart(0,s*lin(22)*(44 if s<0 else 41),116)
            self.tube(p,4.5,SHALE*1.29,IRON,side=30,ref=X,endcap=True)
            for d in (28.67,30.14,38.66):
                p=cart(0,s*(d+lin(4)*1.56),116)
                self.tube(p,4.78+.37*np.sin(lin(4)*pi),COPPER*.69,METAL,side=13,ref=X)
        # Broken end of a sheet-iron vane clamped outside the foot seats.
        u,v=chart(19,12)
        rag=np.sin(14*v)*2.17+1.56*np.sin(28*v)+.43*np.cos(43*v)
        x=-.87+1.31*u-.58*v+1.43*np.sin(4*u)*np.sin(2.7*v)
        remote=43.2+u*(12+rag*u+1.47*np.sin(6*v))
        z=114.32-(2*v-1)*(2.63+4.61*u)-1.52*u*u
        vane=cart(x,-remote,z)
        self.patch(IRON,vane,mix(RUST,SHALE,.14+.74*ramp(1.4*u)),u,v)
        for j in (0,12):
            self.tube(vane[:,j],.77-.52*lin(19),RUST*.88,IRON,side=6,ref=X)
        for j in range(3):
            # Shorn windward edge, readable from the street without
            # blade-like spikes crossing the landing arc.
            p=cart(0,-43.18-lin(6)*(4.4+j*.79),112.72+3.17*j-.94*lin(6)**2)
            self.tube(p,1.13-.56*lin(6),RUST,IRON,ref=X,side=6)
    def author(self):
        self.torso()
        self.wings()
        self.head()
        self.legs()
        self.perch()
        self.mark("end")
        vertices=np.vstack(self.vertices).astype("<f4")
        faces=np.vstack(self.faces).astype("<u4")
        if not (np.isfinite(vertices).all() and np.all((vertices[:,8:11]>=0)&(vertices[:,8:11]<1))):
            raise ValueError("Nonphysical surface")
        if np.max(np.abs(length(vertices[:,4:7])-1))>1e-4:
            raise ValueError("Degenerate chart normal")
        # The left membrane frame is mirrored at runtime. Reverse its
        # winding once so visible and shadow projections agree.
        p=vertices[faces,:3]
        d=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
        bad=(d*vertices[faces,4:7].sum(axis=1)).sum(axis=1)<0
        bad ^= vertices[faces[:,0],14]==30
        faces[bad]=faces[bad,::-1]
        return vertices,faces


# Rest fixture only, sampled from the construction study of RookRig.
# Each row is [origin, axis X, axis Y, axis Z] in cm. The leading
# membranes use affine bases. Gameplay rejects a stale mounted surface.
PERCH = {
    -1: (0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1),
    0: (-8, -3.8, 194, 0.7455589994, -0.6539058659, 0.1286425161, 0.6643275562, 0.7445745105, -0.0654041006, -0.05301581341, 0.1342233841, 0.9895319129),
    1: (6.328006041, -15.40166009, 207.4577014, 0.7226631382, -0.6039056045, 0.3362380252, 0.6578612108, 0.750196396, -0.06651311693, -0.2120769107, 0.2692645322, 0.939425354),
    2: (36.56148783, -41.45554715, 209.2684915, 0.7535198748, -0.6393240187, -0.1532076933, 0.6370627915, 0.7676276051, -0.06999185364, 0.1623539278, -0.04486266798, 0.985712201),
    3: (44.45101344, -48.80891043, 200.4314426, 0.7535198748, -0.6393240187, -0.1532076933, 0.6370627915, 0.7676276051, -0.06999185364, 0.1623539278, -0.04486266798, 0.985712201),
    4: (-43.96178416, 28.03041873, 191.0906145, 0.6020364168, -0.7106925032, 0.3639619743, 0.7733614694, 0.6324122546, -0.0443483682, -0.19865596, 0.3081735, 0.9303574063),
    5: (42.34543841, -63.7256423, 210.548639, 0.4666808986, 0.8836661712, -0.03664746653, -0.8693964234, 0.4659629159, 0.164403224, 0.1623539278, -0.04486266798, 0.985712201),
    6: (-9.84239127, -30.77714362, 215.2456894, -0.8411189261, 0.4034590365, -0.360194056, -0.3728469436, -0.9149862663, -0.1542248007, -0.3917960039, 0.004575854101, 0.9200407343),
    7: (-49.3749808, -11.81456891, 198.3165687, 0.5553344818, -0.800952964, 0.2237810598, 0.7693341938, 0.5969706315, 0.2274883808, -0.3157982135, 0.04583027916, 0.9477188791),
    8: (-21.60825671, -51.86221711, 209.5056217, -0.8161076313, 0.4827986568, -0.3176063463, -0.5060906074, -0.8624158643, -0.0105439142, -0.2789993393, 0.1521326199, 0.9481640336),
    9: (20.31807978, 3.02653916, 212.2763432, -0.4667764095, 0.7146160981, -0.5210025105, -0.8217694063, -0.1327641141, 0.5541378284, 0.326825376, 0.6868023896, 0.6492208031),
    10: (-1.620411468, 36.61349577, 187.7892252, 0.938161744, -0.3441610594, -0.0374927646, 0.2257513344, 0.6902725197, -0.68743013, 0.2624669069, 0.636456608, 0.7252820893),
    11: (45.28767573, 19.4054428, 185.914587, -0.4613089367, 0.7369212788, -0.4941063587, -0.8643493333, -0.2475837593, 0.4377242421, 0.2002355985, 0.6290066065, 0.7511700168),
    12: (-20.77948215, -8.471074249, 189.9066027, 0.5661031232, 0.2844748285, 0.7736933022, 0.2844748285, 0.8134904112, -0.5072547908, -0.7736933022, 0.5072547908, 0.3795935344),
    13: (-5.234217335, 8.951969298, 188.3761468, 0.6469781034, 0.01407682621, 0.7623786308, 0.01407682621, 0.9994386834, -0.03040001654, -0.7623786308, 0.03040001654, 0.6464167868),
    14: (1.657623613, -23.18146318, 178.8983902, 0.9351897886, 0.05466902856, -0.3499019243, 0.05466902856, 0.9538853119, 0.2951509936, 0.3499019243, -0.2951509936, 0.8890751005),
    15: (16.87476296, 8.070368818, 169.6300599, 0.6464078938, 0.05261170856, -0.7611759606, 0.05261170856, 0.9921717939, 0.1132569622, 0.7611759606, -0.1132569622, 0.6385796877),
    16: (-11.28874759, -12.26087642, 146.0026115, 0.9007870713, 0.008253634887, 0.4341825994, 0.008253634887, 0.9993133709, -0.03612013775, -0.4341825994, 0.03612013775, 0.9001004422),
    17: (-11.28874759, 12.26087642, 146.0026115, 0.9007870713, -0.008253634887, 0.4341825994, -0.008253634887, 0.9993133709, 0.03612013775, -0.4341825994, -0.03612013775, 0.9001004422),
    18: (0, -13.2, 122.6, 0.996474074, -0.08390125085, 0, 0.08390125085, 0.996474074, 0, 0, 0, 1),
    19: (0, 13.2, 122.6, 0.996474074, 0.08390125085, 0, -0.08390125085, 0.996474074, 0, 0, 0, 1),
    20: (0, -13.2, 122.6, 0.996474074, -0.08390125085, 0, 0.08390125085, 0.996474074, 0, 0, 0, 1),
    21: (0, 13.2, 122.6, 0.996474074, 0.08390125085, 0, -0.08390125085, 0.996474074, 0, 0, 0, 1),
    22: (0, -13.2, 122.6, 0.996474074, -0.08390125085, 0, 0.08390125085, 0.996474074, 0, 0, 0, 1),
    23: (0, 13.2, 122.6, 0.996474074, 0.08390125085, 0, -0.08390125085, 0.996474074, 0, 0, 0, 1),
    24: (-24.90148837, -52.72300568, 210.3621661, -0.8866729158, 0.3963726827, -0.2381172752, -0.4134409363, -0.9102043235, 0.02438609722, -0.2070693906, 0.1200699211, 0.9709302145),
    25: (46.75987321, 22.47989695, 185.0777081, -0.3460112521, 0.8086149805, -0.4758340328, -0.9097670018, -0.1651894214, 0.3808365232, 0.2293473692, 0.5646718236, 0.792808625),
    26: (-43.96178416, 28.03041873, 191.0906145, 0.6020364168, -0.7106925032, 0.3639619743, 0.7733614694, 0.6324122546, -0.0443483682, -0.19865596, 0.3081735, 0.9303574063),
    27: (-43.96178416, 28.03041873, 191.0906145, 0.6020364168, -0.7106925032, 0.3639619743, 0.7733614694, 0.6324122546, -0.0443483682, -0.19865596, 0.3081735, 0.9303574063),
    28: (21.86526351, -28.38563059, 214.6868189, 0.7204031529, -0.6406821845, -0.265604284, 0.6488898997, 0.7578349636, -0.06802989039, 0.2448697517, -0.1233389897, 0.9616788956),
    29: (59.54613378, -42.99969697, 208.658859, -0.7796644233, -0.618115266, 0.1002841209, 0.6047847461, -0.7848062557, -0.1353312674, 0.1623539278, -0.04486266798, 0.985712201),
    30: (-9.84239127, -30.77714362, 215.2456894, -0.147073318, -0.2635634186, -0.07175084551, -1.051551775, 0.9220347331, -0.4393464629, -0.4032522748, -0.02400994939, 0.914773811),
    31: (20.31807978, 3.02653916, 212.2763432, 0.3121199494, 0.2047362955, -0.3295219528, -1.075727788, 0.7936720246, -0.3533199963, 0.2757407481, 0.6773524832, 0.6820268714),
    32: (0, -13.2, 122.6, 0.996474074, -0.08390125085, 0, 0.08390125085, 0.996474074, 0, 0, 0, 1),
    33: (0, -13.2, 122.6, 0.996474074, -0.08390125085, 0, 0.08390125085, 0.996474074, 0, 0, 0, 1),
    34: (0, 13.2, 122.6, 0.996474074, 0.08390125085, 0, -0.08390125085, 0.996474074, 0, 0, 0, 1),
    35: (0, 13.2, 122.6, 0.996474074, 0.08390125085, 0, -0.08390125085, 0.996474074, 0, 0, 0, 1),
    40: (-50.38102185, -14.67118665, 200.6432752, -0.6037701054, 0.5975537095, -0.527627922, 0.0154804468, -0.6529719641, -0.7572238572, -0.7970081653, -0.4653570441, 0.3849945531),
    41: (-47.57055903, -18.68085531, 201.6607746, -0.6116803953, 0.5890294777, -0.5281016649, 0.02687762413, -0.651690682, -0.7580084751, -0.7906482703, -0.4778530417, 0.382794701),
    42: (-44.76009621, -22.69052397, 202.6782739, -0.636473063, 0.5880495423, -0.499098964, 0.02064205811, -0.6338703258, -0.7731638348, -0.7710226621, -0.502400384, 0.391302835),
    43: (-41.9496334, -26.70019263, 203.6957733, -0.6440430313, 0.5790577159, -0.4999007257, 0.03186243971, -0.6326020072, -0.7738213524, -0.7643254273, -0.5143023062, 0.3889727228),
    44: (-39.13917058, -30.70986129, 204.7132727, -0.6682494674, 0.5767571294, -0.4698870748, 0.02397759117, -0.6145957539, -0.7884777324, -0.7435507545, -0.5381665849, 0.3968740385),
    45: (-36.32870776, -34.71952995, 205.7307721, -0.6754753548, 0.5673390035, -0.4710196388, 0.03503246935, -0.6133601957, -0.7890259795, -0.7365499108, -0.5494685846, 0.3944344096),
    46: (-33.51824494, -38.72919861, 206.7482715, -0.6989837979, 0.5637420943, -0.4400187512, 0.0254889938, -0.5952624856, -0.8031269417, -0.7146831196, -0.5725883551, 0.4017096142),
    47: (-30.70778213, -42.73886727, 207.7657708, -0.7058646361, 0.5539383641, -0.4414831869, 0.03638999407, -0.5940777496, -0.8035840938, -0.7074113964, -0.5832871645, 0.3991806607),
    48: (-27.89731931, -46.74853593, 208.7832702, -0.7285647259, 0.5490767994, -0.4095218047, 0.02518625957, -0.5759838652, -0.8170729707, -0.6845137635, -0.6056048674, 0.4058123361),
    49: (-25.08685649, -50.75820459, 209.8007696, -0.7351021875, 0.538927362, -0.4113174837, 0.03594516349, -0.5748662933, -0.8174574546, -0.6770027468, -0.6156996373, 0.4032136376),
    50: (-24.19567158, -52.03057235, 209.9474496, -0.7240575542, 0.5691282679, -0.3896584053, -0.09693054684, -0.6432894455, -0.7594624141, -0.6828946678, -0.5121246958, 0.5209444968),
    51: (-27.58314772, -50.02472509, 208.4769673, -0.7268667832, 0.5620643184, -0.3946496945, -0.08603829485, -0.6446363319, -0.7596324186, -0.6813678091, -0.5181965858, 0.5169237925),
    52: (-30.97062387, -48.01887783, 207.006485, -0.7448063159, 0.5592239459, -0.3640496258, -0.09624076775, -0.6298943073, -0.7706950604, -0.6603039197, -0.5389821332, 0.5229694004),
    53: (-34.35810002, -46.01303057, 205.5360028, -0.7474828931, 0.5520819224, -0.3694250608, -0.08526708093, -0.6312683009, -0.7708630599, -0.6587858904, -0.5447071537, 0.5189366699),
    54: (-37.74557616, -44.00718331, 204.0655205, -0.7647735242, 0.5484600943, -0.3381020284, -0.09657405003, -0.6164114931, -0.7814795737, -0.6370203368, -0.5650030054, 0.5243822025),
    55: (-41.13305231, -42.00133605, 202.5950382, -0.7673342193, 0.5412596451, -0.3438549004, -0.08551580021, -0.6178129627, -0.7816611741, -0.6355196644, -0.5703903398, 0.520355279),
    56: (-44.52052846, -39.99548878, 201.1245559, -0.7839178648, 0.5368725284, -0.3118343624, -0.09792578471, -0.6028881552, -0.7917931631, -0.6130932408, -0.5901641811, 0.5251884589),
    57: (-47.9080046, -37.98964152, 199.6540737, -0.7863799726, 0.5296320401, -0.3179566649, -0.08678064389, -0.6043167598, -0.7920040238, -0.6116172484, -0.5952236184, 0.5211844065),
    58: (-51.29548075, -35.98379426, 198.1835914, -0.8021997495, 0.5244987888, -0.2852658101, -0.1002886386, -0.5893710488, -0.8016133456, -0.5885726385, -0.6144451053, 0.5253945772),
    59: (-54.68295689, -33.977947, 196.7131091, -0.8045809659, 0.5172353579, -0.2917482713, -0.08905513272, -0.5908257932, -0.8018691074, -0.5871274586, -0.61918694, 0.5214296508),
    60: (1.558449029, 38.70747354, 188.0991437, -0.8239546096, 0.4191009788, -0.3813832336, -0.3873925244, 0.07458018291, 0.9188932628, 0.4135526971, 0.9048713532, 0.1009059006),
    61: (6.22117379, 36.91856738, 187.8340747, -0.8108019461, 0.4298396665, -0.3972883906, -0.3971626164, 0.09456916544, 0.9128628205, 0.4299558819, 0.8979390481, 0.0940393832),
    62: (10.88389855, 35.12966123, 187.5690057, -0.7938769845, 0.4663111523, -0.3902732923, -0.3886306854, 0.1045403716, 0.915443882, 0.4676810065, 0.8784220056, 0.09823062777),
    63: (15.54662331, 33.34075507, 187.3039367, -0.7798267857, 0.4760911104, -0.4064571796, -0.3977388505, 0.1245636863, 0.9090036825, 0.4833983772, 0.8705292314, 0.09222183183),
    64: (20.20934807, 31.55184892, 187.0388677, -0.760708109, 0.511947356, -0.3990401956, -0.3886528515, 0.1331374542, 0.9117145273, 0.5198770374, 0.8486367439, 0.09769105871),
    65: (24.87207283, 29.76294277, 186.7737987, -0.7458179317, 0.5207312647, -0.4154450177, -0.3971081963, 0.1531791025, 0.9048984711, 0.5348464203, 0.8398661277, 0.09254293189),
    66: (29.53479759, 27.97403661, 186.5087297, -0.72456357, 0.5558141956, -0.4075269475, -0.3876027583, 0.1603091439, 0.9077803039, 0.5698874755, 0.8157031067, 0.09928094973),
    67: (34.19752235, 26.18513046, 186.2436607, -0.7088933459, 0.5635712555, -0.4240962912, -0.3954150201, 0.1803553942, 0.9006213931, 0.5840523829, 0.8061385562, 0.09499180047),
    68: (38.86024711, 24.3962243, 185.9785916, -0.685577695, 0.5977282711, -0.4155768737, -0.3856296988, 0.1860071003, 0.9037096293, 0.6174730435, 0.7798219493, 0.1029794541),
    69: (43.52297188, 22.60731815, 185.7135226, -0.6691892121, 0.6044341139, -0.4322559432, -0.3928090686, 0.2060463274, 0.8962398934, 0.6307827154, 0.7695481225, 0.09954322186),
    70: (45.89241111, 21.85868864, 185.1837306, -0.6728181135, 0.612618952, -0.4147454711, -0.4561147837, 0.0978890782, 0.8845207926, 0.5824732528, 0.7842931518, 0.2135630159),
    71: (43.92607965, 24.86318106, 183.0003154, -0.6521867617, 0.6190613822, -0.4375104946, -0.4684909164, 0.1245773249, 0.8746409271, 0.5959603083, 0.7753989265, 0.2087769521),
    72: (41.95974819, 27.86767348, 180.8169002, -0.6219391811, 0.651992964, -0.4337013141, -0.4658688038, 0.137096599, 0.8741686223, 0.6294107662, 0.7457276295, 0.2184774357),
    73: (39.99341673, 30.87216589, 178.633485, -0.6003226719, 0.6568240475, -0.4562837496, -0.4768881532, 0.1640109829, 0.8635265409, 0.642020544, 0.735990875, 0.2147720956),
    74: (38.02708527, 33.87665831, 176.4500699, -0.5679720328, 0.6881151484, -0.4515587587, -0.4736626643, 0.1754016891, 0.8630631077, 0.6730909674, 0.7040822325, 0.2263112006),
    75: (36.06075381, 36.88115073, 174.2666547, -0.5851774217, 0.5571835044, -0.5891637527, -0.5438199859, 0.269297203, 0.7948200044, 0.6015207462, 0.7855097446, 0.1454208826),
    76: (34.09442235, 39.88564315, 172.0832395, -0.5111772457, 0.7208212444, -0.468096739, -0.479615973, 0.212709042, 0.8513068671, 0.7132084842, 0.6596753725, 0.2369853603),
    77: (32.12809089, 42.89013557, 169.8998243, -0.4559969436, 0.7857448104, -0.4179376513, -0.459400338, 0.1943891645, 0.866697284, 0.762245444, 0.5872120108, 0.2723305666),
    78: (30.16175943, 45.89462799, 167.7164091, -0.4518358484, 0.749971027, -0.4831022923, -0.4838559256, 0.2489389746, 0.8389951312, 0.7494850294, 0.6128399837, 0.2503983727),
    79: (28.19542797, 48.89912041, 165.5329939, -0.4278657004, 0.7498346701, -0.5046572203, -0.4907268283, 0.2761653275, 0.8263896732, 0.7590244544, 0.6012326334, 0.2498023181),
}


def mount(vertices):
    keys = np.where(vertices[:,15]>0,vertices[:,14],-1)
    if set(keys.tolist()) != set(PERCH):
        raise ValueError("Unbound Storm Rook chart")
    world = np.empty((len(vertices),3),dtype=np.float32)
    normals = np.empty_like(world)
    for j,m in PERCH.items():
        pick = (keys==j)
        origin,*axes = np.array(m).reshape(4,3)
        world[pick] = vertices[pick,:3]@axes+origin
        normals[pick] = unit(vertices[pick,4:7]@np.linalg.inv(axes).T)
    return world,normals

def write_attribute(mesh,name,kind,property_name,data):
    if kind=="FLOAT_COLOR":
        attr=mesh.color_attributes.new(name=name,type=kind,domain="POINT")
    else:
        attr=mesh.attributes.new(name=name,type=kind,domain="POINT")
    attr.data.foreach_set(property_name,np.ascontiguousarray(data,dtype=np.float32).ravel())

def evaluate(vertices,faces,blend):
    import bpy
    # Build and evaluate in a separate scene. No deletion or material
    # mutation in a caller's existing scene and no change to any device.
    scene=bpy.data.scenes.new("Storm Rook | Perch")
    bpy.context.window.scene=scene
    scene.unit_settings.system="METRIC"
    scene.unit_settings.scale_length=.01
    mesh=bpy.data.meshes.new("Corvus | mounted centimetres")
    world,n=mount(vertices)
    mesh.from_pydata(world.tolist(),[],faces.tolist())
    mesh.update()
    actor=bpy.data.objects.new("Storm Rook | A ruined vane",mesh)
    scene.collection.objects.link(actor)
    write_attribute(mesh,"ChartMount","FLOAT_VECTOR","vector",vertices[:,0:3])
    write_attribute(mesh,"ChartNormal","FLOAT_VECTOR","vector",vertices[:,4:7])
    write_attribute(mesh,"LocalUV","FLOAT_VECTOR","vector",vertices[:,12:15])
    write_attribute(mesh,"Anatomy","FLOAT","value",vertices[:,15])
    write_attribute(mesh,"RookPigment","FLOAT_COLOR","color",np.column_stack((vertices[:,8:11],vertices[:,7])))
    # Native material nodes show the same linear pigment and microfacet
    # width. The runtime performs view-dependent sheen and weathering.
    for i,name in enumerate(NAMES):
        mat=bpy.data.materials.new("Storm Rook | "+name)
        mat.use_nodes=True
        tree=mat.node_tree
        tree.nodes.clear()
        surface=tree.nodes.new("ShaderNodeBsdfPrincipled")
        finish=tree.nodes.new("ShaderNodeOutputMaterial")
        paint=tree.nodes.new("ShaderNodeVertexColor")
        paint.layer_name="RookPigment"
        paint.location=(-250,0)
        finish.location=(350,0)
        tree.links.new(paint.outputs["Color"],surface.inputs["Base Color"])
        tree.links.new(paint.outputs["Alpha"],surface.inputs["Roughness"])
        surface.inputs["Metallic"].default_value=(.72 if i+DOWN in (IRON,METAL) else 0)
        tree.links.new(surface.outputs["BSDF"],finish.inputs["Surface"])
        mesh.materials.append(mat)
    slots=(vertices[faces[:,0],3]-DOWN).astype(np.int32)
    mesh.polygons.foreach_set("material_index",slots)
    mesh.polygons.foreach_set("use_smooth",np.ones(len(faces),dtype=bool))
    mesh.normals_split_custom_set_from_vertices(n.tolist())
    mesh.update()
    bpy.context.view_layer.objects.active=actor
    actor.select_set(True)
    bpy.context.view_layer.update()
    graph=bpy.context.evaluated_depsgraph_get()
    evaluated=actor.evaluated_get(graph)
    piece=evaluated.to_mesh(preserve_all_data_layers=True,depsgraph=graph)
    try:
        if len(piece.vertices)!=len(vertices) or len(piece.polygons)!=len(faces):
            raise ValueError("Blender changed Storm Rook topology")
        corners=np.empty_like(faces,dtype=np.int32)
        piece.loops.foreach_get("vertex_index",corners.ravel())
        assigned=np.empty(len(faces),dtype=np.int32)
        piece.polygons.foreach_get("material_index",assigned)
        if not np.array_equal(corners,faces) or not np.array_equal(slots,assigned):
            raise ValueError("Blender changed Storm Rook draw order or materials")
        def attribute(name,field,n):
            target=np.empty((len(vertices),n),dtype=np.float32)
            piece.attributes[name].data.foreach_get(field,target.ravel())
            return target
        positions=np.empty_like(world)
        piece.vertices.foreach_get("co",positions.ravel())
        out=np.zeros_like(vertices)
        out[:,:3]=attribute("ChartMount","vector",3)
        out[corners.reshape(-1),3]=np.repeat(assigned+DOWN,3)
        out[:,4:7]=attribute("ChartNormal","vector",3)
        color=attribute("RookPigment","color",4)
        out[:,7]=color[:,3]
        out[:,8:11]=color[:,:3]
        out[:,12:15]=attribute("LocalUV","vector",3)
        out[:,15]=attribute("Anatomy","value",1).reshape(-1)
        if not np.array_equal(out,vertices) or not np.allclose(positions,world,rtol=0,atol=.00008):
            raise ValueError("A chart, pigment or mounted position changed during evaluation")
        corner_n=np.empty((len(piece.loops),3),dtype=np.float32)
        piece.corner_normals.foreach_get("vector",corner_n.ravel())
        error=float(length(corner_n-n[faces.reshape(-1)]).max())
        if not np.isfinite(error) or error>.013:
            raise ValueError(f"Storm Rook normal mismatch after evaluation: {error:g}")
    finally:
        evaluated.to_mesh_clear()
    if blend:
        Path(blend).parent.mkdir(exist_ok=True,parents=True)
        # Asset library output does not touch the active .blend on disk.
        bpy.data.libraries.write(str(Path(blend).absolute()),{scene},compress=True)
    return out,corners.astype("<u4"),error,bpy.app.version_string

def pack(vertices,faces):
    payload=vertices.astype("<f4").tobytes()+faces.astype("<u4").tobytes()
    # Local chart CRC verifies an independent byte-exact read. The shot
    # receipt also addresses the full compressed file by SHA-256.
    body=zlib.compress(payload,6)
    return struct.pack("<4sIIII",b"ORK1",len(vertices),faces.size,zlib.crc32(payload),len(body))+body

def main():
    opts=argparse.ArgumentParser(description=__doc__)
    opts.add_argument("--output",type=Path)
    opts.add_argument("--blend",type=Path)
    opts.add_argument("--receipt",type=Path)
    opts.add_argument("--geometry-only",action="store_true",help="inspect charts without creating a runtime asset")
    args=opts.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else sys.argv[1:])
    model=Rook()
    vertices,faces=model.author()
    world,normals=mount(vertices)
    print("Storm Rook",len(vertices),"vertices",len(faces),"triangles",world.min(axis=0),world.max(axis=0))
    if args.geometry_only:
        if args.output or args.blend or args.receipt:
            opts.error("--geometry-only does not write or replace production files")
        return
    if not args.output or not args.receipt:
        opts.error("Both --output and --receipt are required for export")
    vertices,faces,error,version=evaluate(vertices,faces,args.blend)
    binary=pack(vertices,faces)
    report={
        "source":Path(__file__).name,
        "scriptSHA256":hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        "file":args.output.name,
        "assetSHA256":hashlib.sha256(binary).hexdigest(),
        "blender":version,
        "vertices":len(vertices),
        "triangles":len(faces),
        "chartBytes":vertices.nbytes+faces.nbytes,
        "compressedBytes":len(binary),
        "cornerNormalMaxError":error,
        "chartStarts":model.tags,
        "materialTriangles":dict(zip(NAMES,np.bincount(vertices[faces[:,0],3].astype(int)-DOWN).tolist())),
        "mountMinCm":world.min(axis=0).tolist(),
        "mountMaxCm":world.max(axis=0).tolist(),
        "clawWitnesses":model.claws,
    }
    for path,data in ((args.output,binary),(args.receipt,(json.dumps(report,indent=2)+"\n").encode())):
        path.parent.mkdir(parents=True,exist_ok=True)
        temp=path.with_suffix(path.suffix+".tmp")
        temp.write_bytes(data)
        temp.replace(path)

if __name__=="__main__":
    main()

