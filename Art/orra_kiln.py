"""Kiln Maw, a riveted foundry hound. Original surfaces in cm, +X forward.

Run with Python and NumPy to author the game file. An optional Blender
pass builds an editable inspection scene on the same evaluated mounts.
Read the accompanying study before changing a tooth or a foot.
"""
from __future__ import annotations

import argparse
import hashlib
import math
from math import sin, cos, pi
from pathlib import Path
import struct
import sys
import zlib

import numpy as np

X, Y, Z = np.eye(3)
O = np.zeros(3)
TAU = 2 * pi

# Shared surface slots, discrete finish ID, linear RGB, roughness, emission.
# Iron slag and brick are dark absorbers. Enamel has its own ceramic return.
SOOT = (32, 0, (.018, .014, .014), .815, 0.)
COKE = (32, 1, (.046, .029, .023), .752, 0.)
CAST = (33, 2, (.084, .085, .083), .653, 0.)
IRON = (33, 3, (.163, .163, .155), .494, 0.)
WORN = (33, 4, (.267, .249, .213), .362, 0.)
BRASS = (33, 5, (.343, .184, .064), .409, 0.)
COPPER = (33, 6, (.267, .091, .043), .451, 0.)
BLUE = (35, 7, (.025, .080, .078), .421, 0.)
ASH = (35, 8, (.257, .212, .142), .583, 0.)
TOOTH = (35, 9, (.487, .393, .261), .326, 0.)
COAL = (34, 10, (.734, .149, .031), .675, .45)
EMBER = (34, 11, (.944, .302, .052), .51, 1.67)
STEEL = (33, 12, (.335, .361, .379), .224, 0.)
SALT = (32, 13, (.054, .133, .115), .787, 0.)
RUST = (32, 14, (.203, .081, .048), .816, 0.)
STOCK = (SOOT, COKE, CAST, IRON, WORN, BRASS, COPPER, BLUE, ASH, TOOTH, COAL, EMBER, STEEL, SALT, RUST)
NAMES = ('Soot', 'Coke', 'Cast', 'Wrought', 'Worn', 'Brass', 'Copper', 'Enamel',
         'Fireclay', 'Canine', 'Coal', 'Ember', 'Turned', 'Salt', 'Scale')


def unit(x):
    return x / np.maximum(1.e-13, np.linalg.norm(x, axis=-1, keepdims=True))


def axes(vec, ref=None):
    x = unit(np.array(vec, dtype=float))
    y = np.array(ref if ref is not None else (Y if abs(x[1]) < .87 else Z))
    z = unit(np.cross(x, y))
    return x, np.cross(z, x), z


def region(i):
    if i==46:
        return 1
    if i in (3, 4, 5, 6) or i >= 42:
        return 4
    if 8 <= i < 24 or 30 <= i < 38:
        return 2
    return 3 if 24 <= i < 30 else 1


def spline(p, count):
    if count == 1:
        return p
    a, b = p[:-1], p[1:]
    d = b - a
    slopes = .5 * (d[:-1] + d[1:])
    slopes = np.where(d[:-1] * d[1:] <= 0, 0, slopes)
    slopes = np.sign(slopes)*np.minimum(abs(slopes), 2*np.minimum(abs(d[:-1]), abs(d[1:])))
    m = np.vstack([d[:1], slopes, d[-1:]])
    u = np.arange(count)[None, :, None]/count
    row = a[:, None, :] + d[:, None, :]*(u*u*(3-2*u))
    row += u*(1-u)*((1-u)*m[:-1,None,:] - u*m[1:,None,:])
    return np.vstack([row.reshape(-1,p.shape[1]), p[-1:]])


class Dies:
    """Fit a strip of rolled metal to a particular casting's own surface.
    Local profiles are drawn in the X,Z (or X,Y) plane seen from a side.
    Keep bevels, dents and mountings attached even on the narrow end."""
    def __init__(self, foundry, link, axis):
        self.foundry = foundry
        self.link = link
        self.sign = axis
        self.depth = abs(axis)
        self.flat = 3-self.depth
        self.out = np.eye(3)[self.depth]*np.sign(axis)
        q = np.vstack([v[:,:3][t-start] for start,v,t in foundry.chunks if int(v[0,14])==link])
        tri = q[:,:,[0,self.flat]]
        o = tri[:,0]
        mat = (tri[:,1:]-o[:,None,:])
        good = abs(np.linalg.det(mat)) > 1.e-7
        self.inv=np.linalg.inv(mat[good])
        self.o=o[good]
        self.depths=q[good,:,self.depth]*np.sign(axis)

    def project(self,xy):
        points=[]
        for start in range(0,len(xy),32):
            p=xy[start:start+32]
            bary=np.einsum('ijk,jkl->ijl',p[:,None,:]-self.o,self.inv)
            uv=np.concatenate([1-bary.sum(axis=2,keepdims=True),bary],axis=2)
            z=np.max(np.where(np.min(uv,axis=2)>=-1.e-6,
                    np.einsum('ijk,jk->ij',uv,self.depths),-1.e4),axis=1)
            for j,x in enumerate(z):
                if x < -1000:
                    raise ValueError(f'Die misses link {self.link} axis {self.sign} at {p[j]}')
            points.extend(z)
        q=np.empty((len(xy),3))
        q[:,0]=xy[:,0]
        q[:,self.flat]=xy[:,1]
        q[:,self.depth]=np.array(points)*np.sign(self.sign)
        return q

    def strip(self,metal,path,width,depth=.47,height=.06,rough=.03,n=8,steps=3):
        w=np.broadcast_to(width,(len(path),))
        knots=spline(np.column_stack([path,w]),steps)
        line=self.project(knots[:,:2])+height*self.out
        self.foundry.cable(self.link,metal,line,knots[:,2],n,1,depth,ref=self.out,damage=rough)

    def stud(self,metal,p,r):
        q=self.project(np.array([p]))[0]
        self.foundry.button(self.link,metal,q,self.out,r,8)

    def plate(self,metal,keys,relief=.96,sides=14,steps=3,wear=True):
        # The underside penetrates the host by a fraction of a centimetre.
        # Stamp the broad section first. A narrow rim returns over the edge.
        row=spline(np.array(keys,dtype=float),steps)
        x,lo,hi=row.T
        u=np.arange(sides)*TAU/sides
        if (self.depth==1)==(self.sign>0):
            u=-u
        rail=np.array([x[:,None]*np.ones((1,sides)),.5*(lo+hi)[:,None]+
                       .5*(hi-lo)[:,None]*np.sign(np.cos(u))*abs(np.cos(u))**.51])
        skin=self.project(rail.reshape(2,-1).T).reshape(len(x),sides,3)
        thickness=relief*(.36+np.sign(np.sin(u))*abs(np.sin(u))**.61)
        plate=skin+thickness[None,:,None]*self.out
        self.foundry.emit(self.link,metal,plate)
        if wear:
            self.strip(IRON,[(a,b) for a,b,c in keys],min(.57,relief*.57),1.23,relief*.62,.071,7,steps)
            self.strip(WORN,[(a,c) for a,b,c in keys],min(.37,relief*.45),1.27,relief*.83,.094,7,steps)

    def crack(self,keys,w=.43):
        marks=np.linspace(w,.048,len(keys))
        self.strip(SOOT,keys,marks,.68,.17,.149,7,2)
        self.strip(RUST,[(x-.21,y+.081) for x,y in keys],.78*marks,.56,.13,.134,7,2)


class Kiln:
    def __init__(self):
        self.v, self.f = [], []
        self.first = 0
        self.rng = np.random.default_rng(186444)

    def emit(self, link, stock, surface, rough=0., caps=True, marker=None):
        """u wraps around the section. v advances along its centre line."""
        k, n = surface.shape[:2]
        du = np.roll(surface,-1,1)-np.roll(surface,1,1)
        dv = np.gradient(surface, axis=0)
        normals = unit(np.cross(du,dv))
        xyz = surface.reshape(-1,3)
        norm = normals.reshape(-1,3)
        i = np.arange(n*(k-1))
        j = (i+1)%n+(i//n)*n
        idx = [np.stack([i,j,j+n],1), np.stack([i,j+n,i+n],1)]
        if caps:
            ids = np.arange(n)
            for edge in (0,1):
                ring = surface[-1 if edge else 0]
                cap = len(xyz)
                centre = ring.mean(axis=0)
                normal = unit(np.sum(np.cross(ring-centre,np.roll(ring,-1,axis=0)-centre),axis=0))
                new = np.vstack([ring,centre])
                xyz = np.vstack([xyz,new])
                norm = np.vstack([norm, np.tile(normal*(2*edge-1),(n+1,1))])
                f = np.stack([ids,(ids+1)%n,np.full(n,n)],1)+cap
                idx.append(f if edge else f[:,::-1])
        v = np.zeros((len(xyz),16),dtype=np.float32)
        v[:,:3] = xyz
        v[:,3] = stock[0]
        v[:,4:7] = norm
        v[:,7] = stock[3] + rough
        # Slow variations in the sand casting only. Fine scratches, scale
        # and oil are evaluated on stable local coordinates in Metal.
        x,y,z = xyz.T
        exposure = .955 + .032*np.sin(.41*x-.21*y) * np.cos(.27*z+.22*x)
        v[:,8:11] = np.array(stock[2])*exposure[:,None]
        v[:,11] = stock[4]
        v[:,12] = stock[1]
        v[:,13] = .5
        if marker == 'tip':
            v[k*n-1,13] = 1
        if marker == 'shoe':
            v[xyz[:,2] < -5.19,13] = 0
        v[:,14] = link
        v[:,15] = region(link)
        self.v.append(v)
        self.f.append(np.vstack(idx)+self.first)
        self.first += len(xyz)

    def loft(self, link, stock, keys, sides=16, steps=2, box=1., damage=0.,
             basis=None, ref=None, marker=None, caps=True):
        """Each key is x,y,z,half breadth,half height. Optional local basis
        fixes the plane of every section, as on a lathe or a stamped panel.
        """
        p = spline(np.array(keys,dtype=float), steps)
        x = p[:,:3]
        if basis is not None:
            by,bz = [np.tile(v,(len(p),1)) for v in basis]
        else:
            tangent = unit(np.gradient(x,axis=0))
            if ref is None:
                ref = np.eye(3)[np.argmin(abs(tangent).max(axis=0))]
            bz = unit(np.cross(tangent,ref))
            by = np.cross(bz,tangent)
        a = (TAU/sides)*np.arange(sides)[None,:]
        def square(w):
            return np.sign(w)*np.abs(w)**box
        y = square(np.cos(a))*p[:,3:4]
        z = square(np.sin(a))*p[:,4:5]
        dents = 1
        if damage:
            s = np.linspace(0,1,len(p))[:,None]
            dents = (1+damage*(.39*np.sin(3*a+5*s)+.23*np.sin(4*a-2.35*s)
                              +.19*np.cos(7*a-8*s)+.14*self.rng.normal(size=(len(p),sides))))[:,:,None]
        section = y[:,:,None]*by[:,None,:]+z[:,:,None]*bz[:,None,:]
        self.emit(link,stock,x[:,None,:]+dents*section,marker=marker,caps=caps)

    def cast(self, i, f, keys, n=18, steps=2, box=.8, damage=.026):
        self.loft(i,f,keys,n,steps,box,damage,(Y,Z))

    def cable(self, i, f, points, r, n=9, steps=2, flatten=1., ref=None, damage=0.):
        radius = np.broadcast_to(r,(len(points),))
        self.loft(i,f,[(*xyz,d,d*flatten) for xyz,d in zip(points,radius)],n,steps,
                  damage=damage,ref=ref)

    def axle(self, i, f, a, b, r, n=12, taper=1., bevel=.14, ref=None, flat=1.):
        a,b=np.asarray(a),np.asarray(b)
        _,y,z = axes(b-a,ref)
        q = np.linalg.norm(a-b)
        w = min(.24,bevel*r/q)
        fits = ((0,1-bevel),(w,1),(1-w,taper),(1,taper*(1-bevel))) if bevel else ((0,1),(1,taper))
        self.loft(i,f,[(*(a+(b-a)*u),r*k,r*k*flat) for u,k in fits],n,1,basis=(y,z))

    def ring(self, i, f, a, axis, r, gauge, n=16, m=7, ratio=1.):
        x,y,z=axes(axis)
        u = np.arange(n+1)[:,None,None]*TAU/n
        v = np.arange(m)[None,:,None]*TAU/m
        out = y*np.cos(u)+z*np.sin(u)
        p = np.asarray(a)+r*(y*ratio*np.cos(u)+z*np.sin(u))
        self.emit(i,f,p+gauge*(np.cos(v)*out-np.sin(v)*x),caps=False)

    def button(self,i,f,p,out,r,n=8):
        a=np.asarray(p)
        x,y,z=axes(out)
        self.loft(i,f,[(*(a+r*u*x),r*b,r*b) for u,b in ((-.22,.9),(.14,1),(.39,.84),(.61,.38))],
                  n,1,basis=(y,z))

    def wheel(self,i,centre,axis,r,brass=False):
        p=np.array(centre)
        x,y,z=axes(axis)
        self.axle(i,CAST,p-.56*r*x,p+.26*r*x,r,20)
        self.ring(i,WORN,p+.22*r*x,x,.86*r,.086*r,20)
        self.axle(i,BRASS if brass else IRON,p+.23*r*x,p+.39*r*x,r*.68,16)
        self.axle(i,SOOT,p+.36*r*x,p+.46*r*x,r*.47,14)
        self.axle(i,WORN,p+.4*r*x,p+.57*r*x,r*.33,6)
        if r>4:
            for a in (.09,1.991,3.137,5.18):
                self.button(i,BRASS if brass else CAST,p+.258*r*x+r*.76*(y*cos(a)+z*sin(a)),x,r*.088,6)

    def muzzle(self):
        # Broad socket and a narrow cantilevered bite. The roof has a
        # parting seam. A dark lower shelf separates it from the cheek.
        self.cast(4,CAST,[(-14,0,4,5,5),(-9,-1,8,11,11),(-1,-1,10,13,13),
            (11,-.4,7,11.5,13),(19,0,5,10,10),(26,0,4.5,7,7.7),
            (34,.4,3.8,6.6,6.4),(42,.6,3.1,4.2,4.7),(46,.9,3.4,1.3,1.8)],22,3,.82,.13)
        self.cast(4,COKE,[(-6,0,0,6,3),(13,0,-.3,10,4),(31,-.3,-.7,7.1,2.1),
                            (43,1,-1,3.6,1.4)],16,2,.59,.127)
        # Two split runners form the forward rake. One buckled when
        # it last struck stone. Daylight between them from above.
        self.cast(4,CAST,[(8,-3,17,7.8,6),(16,-3,14.4,8.4,6.3),
            (23,-3,11,6.4,4.8),(29,-3,10.1,4.7,4.37),(42,-4,6.6,3.04,4.81),
            (52,-5.87,3.93,4.4,4.03),(55,-6.8,1.9,3.9,4.6),(56,-7.1,-1.8,3.6,3.9)],16,2,.55,.081)
        self.cast(4,IRON,[(12,5,13,4.12,4),(22,6,10.2,4.29,4.22),
             (34,5,6.8,3.9,4.53),(47,6.72,4.15,4.2,6.27),(52,6.13,1.7,3.63,5.47),
             (54,6.93,.24,1.99,3.04)],16,2,.47,.092)
        self.cast(4,WORN,[(25,-2,12.8,1.9,2.32),(36,-3.49,11.15,3.26,2.71),
             (51,-6.88,8.48,3.78,1.41),(57,-7.72,4.64,1.23,1.67)],14,2,.67,.098)
        self.cable(4,BRASS,[(21,4.84,16.2),(32,4.74,12.27),(44,6.4,10.06),(50,6.29,8.13)],.43,8,3)
        for s in (-1,1):
            # The sloping brow ends early on the side that lost its visor.
            self.cast(4,IRON,[(-12,8*s,9,1.2,2),(-4,10*s,12,6,6),(4,11*s,15,5.2,4),
               (12,10.7*s,12,4.8,3.1),(18,10.2*s,10,3.2,2),(23,8.7*s,10,1.4,.76)],18,2,.71,.061)
            self.cast(4,SOOT,[(1,14*s,8,1,2),(4,14.6*s,8.1,1.6,4),
                (11,13.9*s,7.1,1.42,3.6),(16,12*s,8.1,.87,.56)],14,2,.96)
            if s<0:
                self.cable(4,BRASS,[(1,-15.43,10.8),(8,-15.66,11.5),(13,-14,10.6),(15,-13.6,9.9)],
                           [.31,.52,.38,.09])
                self.cable(4,RUST,[(5,-16.13,7.1),(9,-15.9,8.04),(12,-15,8.91)],[.14,.82,.106])
                self.axle(4,SOOT,(8,-16.1,7),(8,-16.8,7.34),1.09,8,.7,flat=.55)
            else:
                self.cable(4,RUST,[(1,15,10),(7,15.3,10.3),(10,14.9,9.83)],[.25,.52,.13])
            # Sweep the side rails away from the unsupported centre.
            self.cast(4,CAST,[(-11,11*s,3,2,2),(-2,13*s,2.1,4.6,4.9),(12,11*s,1,3.2,3.9),
                 (20,10*s,3.7,3,3.2),(28,7*s,2.2,2.9,3),(47,7.9*s,2.4,1.92,2.39),
                 (53,7.1*s,.5,2.91,3.24)],14,2,.69,.13)
            self.cast(4,IRON,[(-7,13*s,1,3.26,4.21),(-4,15*s,2,4.7,6.82),(1,15*s,-1,4.91,7),
                (6,16*s,-3.9,3.71,5.41),(9,15*s,-1,1.42,2.72)],16,2,.69,.154)
        # Scarred cap, heat grooves, deep clay partitions and a line
        # of salt at the junction of two separately riveted castings.
        # The control vane rakes over one blind side. No matching plate.
        self.cast(4,BLUE,[(-16,-3,17,5,4),(-7,-2,21,8,5.6),(-1,-3,22.8,11.2,6.71),
            (10,-3.7,20,11.4,5.12),(17,-4,16.4,7.3,4.2),(25,-5,13.61,3.81,2.16)],18,2,.56,.12)
        self.cast(4,CAST,[(-13,8,16,4.1,7.6),(-3,11.8,12,7.2,14),(4,13,10.5,7.2,14.2),
             (11,12,10.3,5.45,10.2),(21,9,7.3,2.21,5.3)],16,2,.68,.127)
        self.cast(4,RUST,[(-18,4,17,2,1.3),(-11,7,20,2.51,2.16),(-1,9,23,3.55,3.4),
                           (9,5,22,2.88,2.61),(14,3,16,1.13,1.24)],12,2,.88,.29)
        # The lower rail is like a fractured shoe, not a second copy
        # of the face. The gap between the bars stays open to daylight.
        self.cast(5,CAST,[(-9,0,-1,7,3.1),(-5,0,-2,12,5.6),(3,0,-2,13,4.5),
                           (13,.2,-3.4,8,2.3),(19,.6,-3.3,4,1.44)],16,2,.66,.09)
        for s in (-1,1):
            self.cast(5,IRON,[(-3,10*s,0,3.3,3.1),(3,10.8*s,-.7,4.5,4),
                (13,11.6*s,-3.6,3.7,4.1),(27,8.2*s,-3.5,2.14,2.75),
                (41,6.9*s,-3.1,2.3,2.6),(49,6.9*s,-2,2.1,3.5),(54,5.4*s,-.6,1.3,1.84)],14,2,.59,.072)
            self.cable(5,COPPER,[(1,11*s,-3),(11,9*s,-8),(26,7.9*s,-6.7),
                  (44,6.7*s,-5.5),(47,6*s,-4.9)],.67,9)
            for x in (15,24,39,50):
                self.button(5,BRASS,(x,(13-4.1*(x>18))*s,-2.5),Y*s,.78)
        self.cast(5,WORN,[(46,0,-3.6,2,1.37),(50,.2,-3,7.9,2.1),(54,.6,-1.9,7.6,2.14),
                          (55,.72,-1.2,5,.78)],16,2,.7)
        # Hand-placed, asymmetric interlocks. A fractured left canine
        # exposes the darker core. The tips themselves become the hit sites.
        for i,s,x,y,z,r,h in [
                (4,-1,54,8.2,-2.1,3.13,18.4),(4,-1,46,7.1,1.3,2.21,8.8),
                (4,-1,28,8.2,1.27,2.36,6.17),
                (4,1,51.1,8.7,.23,2.14,9.8),(4,1,42,8.37,1.6,1.81,9.1),
                (4,1,27,8.66,1.7,1.7,4.38),(4,1,19,11.3,2.11,2.2,4.7),
                (5,-1,47.5,5.71,-.91,1.79,7.94),
                (5,-1,23,8.56,-1.2,2.23,5.4),(5,1,49.4,6.24,.4,1.42,7.3),
                (5,1,33,6.8,-1.12,1.93,5.5),(5,1,21,8.2,-.8,1.93,5.05)]:
            d=1 if i==5 else -1
            y*=s
            keys=[(x-.4,y,z-d*r*.5,r*.8,r*.76),(x,y,z,r,r*.79),
                  (x+.39,y+.1*s,z+d*h*.24,r*.89,r*.63),(x-.15,y+.12*s,z+d*h*.63,r*.59,r*.36),
                  (x-r*1.25,y+.14*s,z+d*h,.109,.08)]
            self.loft(i,TOOTH,keys,15,2,.89,.1,ref=Y,marker='tip')
            self.axle(i,COKE,(x,y,z-d*r),(x-.13,y,z+d*.29*r),r*1.36,12,.87)
            self.ring(i,IRON,(x,y,z+d*.26*r),Z,r*1.15,r*.174,12,6,.86)
        # Ear with a folded inner flange, broken tip and a dark air gap.
        self.cast(6,CAST,[(-6,0,0,3.7,3.1),(1,0,1,7,4.91),(7,1,2,5.57,3.7),
             (16,2,4.1,2.9,2.2),(23,3.41,4.6,.84,1.43)],16,2,.7,.089)
        self.cast(6,SOOT,[(1,1,5,3,.57),(5,1,5.7,4.62,1),(13,2,6.1,1.47,.87),(17,2,6,.2,.26)],14,2)
        self.cable(6,WORN,[(1,6,2),(4,7,5),(14,5,6),(20,4.2,5)], [.9,1,.58,.11],9)
        self.cable(6,COPPER,[(1,2,3),(10,1,6.9),(15,1.4,7.25)],[.66,.39,.23])

    def power(self):
        # The firebox hangs down from the forward beam. Only the near
        # shoulder still carries its shutter. Keep the waist empty.
        self.cast(1,CAST,[(-36,0,2,7,9),(-29,0,2,14,18),(-14,0,-1,22,29),
          (0,0,0,23.9,31),(12,0,1,23,25),(22,0,3,16,15),(27,0,6,11,10)],26,3,.93,.063)
        self.cast(1,COKE,[(-33,0,-7,8,7),(-24,0,-7,15,12),(-12,0,-4,20,18),
             (1,0,-4,19,22),(7,0,-2,14,12)],18,2,.75,.098)
        # Slotted breastplate, deep coals, enclosing ribs and narrow
        # strips of enamel. Keep most of the head in a single value range.
        self.cast(1,BLUE,[(-15,0,-15,11,12),(-8,0,-16,15,15),(2,0,-16,17,19),
            (9,0,-11,16,17),(16,0,-6,12,15),(20,0,1,9,8)],20,2,.72,.08)
        for s in (-1,1):
            self.cast(1,COAL,[(-31,14*s,1,1,3),(-24,17*s,-3,2.89,12.2),
               (-14,20.7*s,-4,3,13),(-7,22*s,-5,2.04,9)],14,2,.8,.162)
            for j in ((0,1,3) if s<0 else (1,2,4)):
                a=-42+j*8.2
                d=0 if j<2 or s>0 else 1.5
                w=13.6+3.13*j+d
                lower=-12.5-j*4
                path=[(a+13,2*s,11+4*j),(a+5,w*.77*s,12+j*3.2),(a,w*s,4.6+j*2),
                      (a+.6,w*s,-5),(a+4,(w-3.4)*s,lower+4),(a+13,(w-9)*s,lower-.33*j)]
                self.cable(1,CAST if j%2 else IRON,path,[1.8,2.93,2.86,2.41,2.16,1.27],
                    10,3,1.37,ref=X,damage=.07)
                self.cable(1,WORN if j==3 else COPPER,[(x+1.4,y+1.87*s,z+1) for x,y,z in path[1:-1]],
                           [.24,.51,.5,.19],7)
                if j>0:
                    self.button(1,BRASS,(a,(w+2.23)*s,5+j*2),Y*s,.89)
                    self.button(1,IRON,(a+.5,(w+2.04)*s,-4),Y*s,1.14)
            # Shoulder covers set the major break in the silhouette.
            if s>0:
                self.cast(1,BLUE,[(-28,16,17,2,3),(-19,16,20,6,9),(-6,17.7,19,9.6,13.3),
                       (7,19,15,10,12.1),(15,18,12,8,10),(23,16,8,3,5)],20,2,.77,.067)
                self.cable(1,BRASS,[(-21,20,23),(-14,24,27),(-2,26,26),(12,25.4,21),(22,18,13)],.94,9,3)
                self.cable(1,SALT,[(-11,24,25),(-7,26,23),(-3,27.2,18)],
                           [.14,.91,.37],7,3,1.52)
                for k in range(3):
                    self.button(1,IRON,(-13+9*k,26+1.4*k,20-2*k),Y,1.08)
            else:
                self.cast(1,IRON,[(-24,-12,13,2.3,5),(-9,-18,17,8,10),
                    (1,-19,14,9,12),(13,-17,11,8,9),(21,-16,9,3,3)],18,2,.83,.078)
                self.cast(1,CAST,[(-28,-17,17,2,2),(-19,-21,19,5,7),
                     (-11,-23,18,7,9),(2,-24,17,7,9),(17,-19,14,3,6)],16,2,.73,.154)
                self.cable(1,COPPER,[(-12,-19,24),(-7,-23,29),(4,-22,28),(17,-19,14),(20,-16,10)],
                    [1.62,2.33,2.4,2.14,1.94],12,3,.87,ref=Y)
                for j in range(3):
                    self.cable(1,CAST,[(1+j*4,-24,9),(6+j*4,-28,13),(7+j*4,-25,19)],
                     1.4,9,2,ref=X)
            self.cable(1,COPPER,[(24,5*s,-2),(20,10*s,-15),(9,14*s,-29),(-1,9*s,-32),
                    (-15,6*s,-23)], [1.4,2.5,2.1,1.86,1.2],10,3)
            for j in range(3):
                a=17-j*2.9
                self.cable(1,COKE,[(a,15*s,-12),(a-2,11*s,-19),(a-4,3*s,-23)],[1.27,2,1.69],8)
        self.cast(1,CAST,[(-27,0,15,9,4),(-20,0,22,15,5),(-3,0,29,16,6.4),
                    (9,0,26,14,5),(17,0,20,7,1.48)],20,2,.84,.074)
        # Pressure relief hood. This opens past the shoulder, offset
        # from the hearing plate. It has a black well with internal webs.
        self.cast(7,CAST,[(-16,0,0,3,6),(-7,1.1,5,7,11),(8,.57,7,9.2,13),
               (17,1.97,6,7.1,13.5),(23,2.4,3,5.4,10),(27,4,1,2,5)],16,2,.72,.154)
        self.cast(7,IRON,[(-3,-2,10,2.3,4.21),(4,-3,15,5.77,6.17),(8,-4,19,3.8,6.78),
                    (12,-2,22,2.87,7.81),(14,-3,22,1.82,5.18)],14,2,.55,.135)
        self.cast(7,BLUE,[(-14,0,16,4,3),(-5,2,17.4,7,4.32),(6,3.47,20.73,5.82,4.76),
              (16,4,21.4,3.4,2.83),(24,4,27.8,1.84,2.12)],16,2,.58,.175)
        self.cable(7,CAST,[(6,-5,14),(9,-12,23),(19,-17,24),(26,-18,16),
                (24,-12,6),(19,-6,2)], [2.41,3.4,3.41,2.6,2.24,1.34],12,3,.83,ref=Y,damage=.083)
        self.cable(7,COPPER,[(8,-6,14),(11,-11,20),(18,-13,21),(22,-13,16),(20,-11,11)],
                 [1.8,1.17,.97,.88,.42],9,3)
        self.cast(7,IRON,[(12,1,12,3,3),(19,2,13,6,6),(27,1,14,5,5),
                         (33,.5,17,3.67,4.87),(39,-1,27,1.21,1.42)],16,2,.61,.173)
        self.cable(7,COKE,[(7,-1,26),(17,-3,18),(25,-4,13),(36,-4,14)],
                   [4.18,4.33,3.72,3.49],10,2,ref=Y)
        self.cable(7,WORN,[(27,-4,13),(33,-4,15),(35,-4,15)],
                   [4.9,4.47,4.33],13,2,ref=Y,damage=.13)

    def chassis(self):
        # Keel, open web, steam spine, paired torque rods, flexible
        # engine mount and the much smaller pelvis counterweight.
        self.cast(0,CAST,[(-8,0,0,7,7),(5,0,2,8,10),(23,0,6,8.3,8.23),
                       (42,0,7,9,7),(46,0,1,9,9)],18,2,.58)
        self.cast(0,IRON,[(5,0,17,5,2.5),(23,0,19.32,7,3),(37,0,17.82,9,4.5),
                          (43,0,14,10,4)],18,2,.55,.051)
        self.cast(46,CAST,[(-4,0,5,8,7),(1,0,6,10,8),(14,0,7,9,8),(26,0,4,12,13),
                       (50,0,0,14,14)],18,2,.61,.076)
        self.cast(46,IRON,[(2,0,14,9.4,4.17),(9,0,16.37,10,5.39),(17,0,16.1,9.3,5.3),
                (28,0,14.3,9,5.73),(33,0,13,10,3.16)],14,2,.51,.13)
        self.axle(0,IRON,(46,-11,0),(46,11,0),7.73,16)
        self.axle(46,CAST,(0,-9,0),(0,9,0),9.83,20)
        for j in [0,1,2]:
            u=12.34+j*10
            self.cast(0,BLUE if j<3 else CAST,[(u-7,0,17,6.3,2),(u-4,0,18.5,8.3,4),
                   (u,0,18.72,10.1,5),(u+5,0,17.31,11.2,3.52)],14,2,.65,.038)
        for s in (-1,1):
            self.cable(0,COPPER,[(5,8*s,3),(14,11*s,9),(31,10.8*s,7.57),(45,9*s,2)],
                     [1.44,2.64,2.71,2.5],10,3,1,ref=Y,damage=.075)
            self.cable(46,COPPER,[(0,10*s,0),(7,13*s,3),(20,14*s,-1.5),(46,14*s,4)],
                     [2.2,2.49,2.31,2.46],10,3,1,ref=Y,damage=.075)
            for j in ([0,1] if s<0 else [2]):
                u=13+j*10
                self.cable(0,IRON,[(u-2,6*s,19),(u+1,12*s,14),(u+2,13.1*s,5.1),
                        (u+6,9*s,-1.3)],1.36,8,2,.83)
                self.button(0,BRASS,(u+1.1,13*s,13),s*Y,.76)
            self.axle(0,WORN,(46,10*s,0),(46,12*s,0),4.64,7)

        self.cast(2,CAST,[(-24,0,4,4,5),(-16,0,5.1,14,13.7),(-4,0,4,18,18.5),
              (5,0,2,16,17.6),(16,0,2,12.5,11),(22,-.64,2,8,5)],20,3,.82,.081)
        for s in (-1,1):
            self.cast(2,BLUE if s<0 else IRON,[(-23,7*s,9,1,2),(-15,12*s,12,6,8),
                 (0,14*s,14,8.1,10.8),(9,13*s,14,7,9.1),(17,9*s,9,3,4)],18,2,.81,.068)
            self.cast(2,CAST,[(-22,14*s,1,3,3),(-15,16*s,6,8,9),(-4,17*s,6,8,9),
                    (4,19*s,7,5,8),(10,18*s,9,2.3,4)],13,2,.66,.093)
            self.cable(2,BRASS,[(-21,11*s,13),(-13,14.8*s,18),(1,17*s,22.6),
                  (9,16*s,18),(16,11*s,13)],.98,9)
            self.cable(2,COKE,[(6,15*s,-5),(3,13*s,-11),(-3,9*s,-13),(-13,8*s,-7)],
                  [1,2,2.36,1.83],10)
        # Neck has a recessed pressure sleeve with broad sliding bands.
        self.cast(3,SOOT,[(-6,0,0,13,13),(3,0,1,14,15),(24,0,3,10,11),
                     (39,0,3.3,9,9)],18,2)
        for j in range(5):
            x=2.27+6.5*j
            r=15.47-1.21*j
            self.cast(3,IRON if j in (1,4) else CAST,[(x-1.6,0,.1*x,r-1,r),
                (x,0,.1*x,r,r+1),(x+3.1,0,.1*x,r+.31,r+.82),(x+4,0,.1*x,r-1.4,r)],16,2,.81)
        for s in (-1,1):
            self.cable(3,COPPER,[(-1,14*s,0),(1,16*s,-6),(12,14*s,-11),(22,12*s,-7),(33,10*s,0)],
                         [2.3,2.9,2.31,2.17,1.62],10,3)
            self.cable(3,CAST,[(-1,6*s,16),(7,6*s,16),(24,5*s,14),(38,7*s,10)],
                         [2.31,3.71,2.69,1.88],10,3,.84)
        for j in range(6):
            r=8.33-.921*j
            # Overlapping sheaths, pin bearings and small cooling flanges.
            self.cast(24+j,CAST if j!=2 else IRON,[(-2,0,0,r*.76,r*.74),(2,0,0,r,r),
                 (6,0,0,r*.81,r*.93),(14,0,0,r*.73,r*.85),(18,0,0,r*.59,r*.52)],12,2,.57,.055)
            self.cast(24+j,BLUE if j<2 else IRON,[(-2,0,-r*.41,r*.94,.44*r),(0,0,-r*.57,1.04*r,r*.72),
              (6,0,-r*.76,r*.74,.51*r),(13,0,-r*.76,r*.49,.21*r)],12,2,.69)
            self.axle(24+j,CAST,(0,-r*1.06,0),(0,r*1.06,0),r*.63,12)
            self.axle(24+j,COPPER,(7,r*.79,0),(20,r*.56,0),r*.26,8)
            for s in (-1,1):
                self.button(24+j,BRASS,(0,r*1.08*s,0),s*Y,r*.43)

    def limbs(self):
        for j in range(4):
            i=8+4*j
            s=1 if j%2 else -1
            fore=j<2
            d=-1 if fore else 1
            upper=40 if fore else 42
            distal=15 if fore else 27
            # Heavy proximal frame and a cutaway that exposes the tendon rod.
            self.cast(i,CAST, [(-8,0,0,6,6),(0,1*s,0,10,12),(10,0,0,9.78,14),
                     (18,-.7*s,1.1*d,8.13,11.61),(30,0,1.6*d,5.8,6.8),
                     (upper,0,0,4.84,5.68),(upper+3,0,0,3.76,4.43)],18,2,.68,.05)
            self.cast(i,BLUE if j in(0,3) else IRON,[(-4,5*s,-3*d,3.6,7),
                 (3,6.5*s,-3*d,4.91,10),(14,5.9*s,-4*d,4.49,11.6),
                 (24,5.1*s,-4*d,3.6,6.7),(32,4*s,-2*d,2,2.8)],16,2,.63,.076)
            if j==2:
                self.wheel(i,(.8,10.67*s,0),s*Y,7.19,False)
            elif fore:
                self.cast(i,CAST,[(-16,1*s,1,5,6),(-10,5*s,1,8,12),(-1,8*s,0,10,17),
                    (9,8*s,0,9,15),(19,7*s,1,6,12),(27,6*s,1,2.84,5.73)],18,2,.79,.126)
                self.cast(i,IRON,[(-12,8*s,-7,7,6),(-4,12*s,-6,7.2,5),(5,13*s,-5,5,6),
                    (11,13*s,-6,2,3)],12,2,.53,.071)
            self.cable(i,COPPER,[(1,4*s,-10*d),(12,4.26*s,-15*d),(23,4.28*s,-12*d),
                     (upper,5*s,-4*d)],[1.67,2.21,1.68,1.42],9)
            self.cable(i,SOOT,[(0,8*s,4*d),(8,7*s,10*d),(18,4*s,10*d),
                     (upper,2*s,3*d)],[1.91,3.46,2.17,1.25],9)
            for x in (12,17,22):
                self.button(i,WORN,(x,(10.68-.19*(x-12))*s,-7*d),s*Y,.85)
            self.cast(i+1,IRON,[(-6.4,0,0,3.78,4),(0,0,0,6.58,7.8),(8,0,-.1*d,6.19,6.1),
                (23,0,-2.2*d,3.76,5.92),(33,0,-1.3*d,3.14,4.55),(42,0,0,3.86,5.3),
                (46,0,0,3.14,4.3)],16,2,.56,.059)
            if j==1:
                self.wheel(i+1,(0,6.04*s,0),Y*s,6.3)
            else:
                self.cast(i+1,CAST,[(-8,4*s,0,4.61,6),(-3,5*s,0,5.2,8),
                           (3,7*s,0,5.3,9),(16,4*s,-d,3.62,4.77)],14,2,.62,.11)
            self.cast(i+1,CAST,[(4,4*s,.5*d,2.55,4.45),(14,4.32*s,-.94*d,2.57,5.13),
                   (28,3.14*s,-.85*d,2.18,4.38),(37,2.5*s,.4*d,2,3.74)],12,2,.71)
            self.cable(i+1,BRASS,[(0,5*s,-4*d),(11,5.66*s,-6*d),(30,5*s,-5*d),(44,3*s,-4*d)],
                       [1.3,1.72,1.1,.64],8,2)
            self.cable(i+1,IRON,[(0,1*s,5*d),(14,2*s,9*d),(31,2*s,6*d),(44,1*s,3*d)],1.9,9)
            if j==0:
                self.wheel(i+2,(0,4.24*s,0),s*Y,4.14,False)
            else:
                self.axle(i+2,CAST,(0,-5,0),(0,5,0),5,10)
            self.cast(i+2,CAST,[(-3,0,0,4,4),(1,0,0,4.12,5.1),
               (distal*.61,0,0,2.95,3.5),(distal,0,0,4.34,4.1)],14,2,.72)
            if not fore:
                for sign in (-1,1):
                    self.cable(i+2,WORN,[(0,3.4*sign,1),(13,4*sign,.53),(26,2.42*sign,1)],1.19,8,1)
            # Flat, abrasion-coloured tread under a cast pad. The tips
            # overhang in the air. Load sites are the actual outer sole.
            u=i+3
            width=1.16 if fore else .81
            self.cast(u,CAST,[(-8,0,-1,4,3.24),(-4,0,.5,7.6*width,4.47),
                  (4,0,1,9.2*width,4.15),(9,0,-1,8.8*width,2.41)],16,2,.56,.037)
            self.cast(u,SOOT,[(-7,0,-3.2,4.3,.88),(-4,0,-3.3,6.8,1.33),
                (4,0,-3.4,7.41,1.56),(9,0,-3.4,7.4,1.43)],12,2,.51,.022)
            for k in ((0,1,2,3) if fore else (0,1,2)):
                o=k-(1.5 if fore else 1.)
                v=o*4.36*width
                toe=16.2+(2.5 if fore else -.3)-3.3*abs(o)+1.37*sin(3*j+1.1*k)
                self.cast(u,IRON if k!=2 else CAST,[(1,v*.78,0,1.78,1.79),(7,v,-.21,2.38,3.19),
                   (toe-3,v*1.05,-.91,2.21,2.91),(toe,v*1.1,-1.62,1.63,1.94)],10,2,.67,.032)
                self.loft(u,COKE,[(6,v,-4.1,1.44,.86),(10,v,-4.21,1.97,.99),
                    (toe-1,v*1.09,-4.18,1.61,1.02)],8,1,.42,basis=(Y,Z),marker='shoe')
                self.cast(u,WORN,[(toe-3,v,-.2,1.73,1.3),(toe,v*1.08,-.79,1.42,1.32),
                    (toe+2.62,v*1.1,-1.51,.94,.83),(toe+4,v*1.17,-3.55,.18,.27)],9,2,.77,.08)
                if not k:
                    self.button(u,CAST,(8,v,2.62),Z,.69,6)
            self.loft(u,COKE,[(-6,0,-4.12,3.9,.71),(-4,0,-4.22,5.6,.98),
                               (3,0,-4.17,6.6,1.03)],12,1,.44,basis=(Y,Z),marker='shoe')
        # Eight independent double-ended actuators. Separate cylinders
        # and rods slide on one line. Geometry preserves the visible overlap.
        for k in range(8):
            i=30+2*k
            r=(3.8 if k<4 else 2.62 if k<6 else 1.74)
            outer=(30 if k<2 else 34 if k<4 else 39 if k<6 else 16)
            inner=(27 if k<2 else 27 if k<4 else 30 if k<6 else 17)
            self.axle(i,CAST,O,outer*X,r,16)
            self.axle(i,COPPER if k in(1,5) else IRON,.46*r*X,(outer-r)*X,r*1.05,14)
            for u in (r,outer-r,outer-.14*r):
                self.axle(i,IRON,X*(u-.29*r),X*(u+.29*r),r*1.21,14)
            self.ring(i,SOOT,(outer+.19*r)*X,X,r*.76,r*.13,14,6)
            self.axle(i+1,STEEL,-X*inner,O,.61*r,14)
            self.axle(i+1,WORN,-X*.66*r,O,.91*r,12)
            for u in (i,i+1):
                self.axle(u,CAST,-1.17*Y*r,1.17*Y*r,r*.94,12)
                for s in (-1,1):
                    self.axle(u,CAST,1.1*s*Y*r,1.39*s*Y*r,r*.63,7)

    def dies(self):
        # Seat each relief part on its own parent plate. Take the
        # substrate once so a second emboss cannot lift the first.
        self.chunks=[]
        start=0
        for v,t in zip(self.v,self.f):
            self.chunks.append((start,v,t))
            start+=len(v)
        # Battered iron rim around an empty socket. The opposite eye
        # was plated shut. The two planes meet in a diagonal tear.
        d=Dies(self,4,-1)
        d.plate(BLUE,[(-12,12,13.3),(-9,12,16.2),(-1,12.8,21.2),
              (7,13.1,21.9),(14,11.3,17.7),(22,9.7,11.6),(27,9.2,10.23)],1.13)
        d.strip(BRASS,[(-8,13.21),(0,14.56),(8,14.61),(18,11.49),(25,10.72)],
                       [.14,.51,.42,.29,.07],1.1,1.5)
        d.strip(CAST,[(-10,5.4),(-7,6.4),(-5,9.47),(-1,11.72),(6,12.37),(13,11.33),
           (18,8.27),(24,6.7),(31,6.3),(41,4.36),(46,3.18)],
            [1.1,1.91,2.7,2.26,1.34,.94,1.7,1.32,.93,1.47,.7],1.39,.66,.09,10)
        d.strip(RUST,[(-7,5),(-4,3.27),(1,2.63),(6,3.17),(12,4.46),(16,7)],
                       [.77,1.44,1.91,1.3,.73,.07],1.16,.35)
        d.plate(IRON,[(-6,-.6,1.23),(-2,-3.9,4.24),(2,-5.3,2.6),(6,-3.2,.28),(8,-1.53,-.87)],.76)
        d.strip(SOOT,[(-2,-1.92),(1,-2.06),(5,-1.48)],[.47,.91,.25],.86,1.37)
        for xy in [(-5,16),(1,19),(10,16),(19,13)]:
            d.stud(WORN,xy,.96)
        d.plate(IRON,[(17,2.1,3.6),(20,1.7,5.12),(25,.94,4.36),(34,.8,3.94),
                        (41,.52,3.19),(48,.6,2.39),(51,1.72,2.58)],.58)
        d.strip(COPPER,[(21,7.06),(28,6.69),(32,5.92),(40,5.33),(45,4.96)],
                      [.12,.5,.44,.54,.13],1.18,.74,.073)
        d.plate(RUST,[(49,1,2.35),(52,-1.7,5),(54,-3,3.3),(55.4,-1.63,1.14)],1.17)
        d=Dies(self,4,1)
        d.plate(IRON,[(-10,10,11),(-8,8,17),(-3,2.6,22.1),(2,.5,20.7),
                   (8,2.44,17.6),(16,4.37,11.27),(21,4.4,6.2)],1.26)
        d.strip(CAST,[(-6,8),(0,12.2),(8,12.3),(13,11.7),(19,8.51)],
              [1.28,2.54,1.6,1.34,.47],.91,1.89,.076)
        d.strip(WORN,[(-3,8),(3,10.6),(7,10.61),(14,8.47)],[.31,.46,.45,.21],.7,1.93)
        d.plate(CAST,[(21,3.2,5.47),(28,1.49,8.1),(36,.6,7.89),(42,.8,7.39),
                (47.1,.3,4.84),(52,-.73,1.7)],.9)
        for x in (24,27.4,31.1,35.7):
            d.strip(SOOT,[(x+1.86,6.82),(x,5.67),(x-.16,3.6)],
                         [.46,.86,.19],.76,1.26,.083)
        for s in (-1,1):
            d=Dies(self,5,s)
            d.plate(CAST,[(-4,-2,1),(2,-3.4,.97),(11,-6.36,-1.53),(16,-6.1,-2.3),
                     (25,-5.11,-3.73),(33,-4,-3.19)],.77)
            d.strip(BRASS,[(-4,-3.3),(0,-5),(11,-6.53),(21,-5.56),(39,-4.81),(45,-4),(50,-2.78)],
                     [.27,.48,.69,.48,.35,.52,.25],1.47,.39)
            for x in (18,22,33,45,48.8):
                d.stud(IRON,(x,-2.94),.56+.11*(x<24))
        d=Dies(self,4,2)
        d.plate(CAST,[(-11,-4,2),(-6,-5.5,8),(-1,-6.8,4.2),(6,-5.3,2.55),
              (12,-7.2,-1.53),(16,-5.71,-3)],1.56)
        d.strip(COPPER,[(-8,-1.31),(1,.36),(7,-1.57),(13,-3.36)],[1.7,1.92,1.65,.1],.64,1.72)
        d.plate(IRON,[(17,-5.93,7.47),(23,-7,8),(28,-6,6.71),(31,-5.71,4.7)],.69)
        for x in (18,21,25,28):
            d.strip(SOOT,[(x,-4),(x+.82,-1.72),(x-.51,4.21)],[.15,.64,.46],.6,.94)
        d.strip(IRON,[(25,-6),(31,-5),(43,-6),(48,-8),(54,-9)],[1.4,1.9,1.4,.86,.36],.85,.37)
        # Rib cage, one wide rolled shoulder cover and one bolted repair.

        for s in (-1,1):
            d=Dies(self,1,s)
            d.strip(CAST,[(-19,-9),(-17,-4),(-21,2),(-20,10),(-17,15),(-14,20)],
                       [1.1,2.3,2.14,2.41,2.88,.67],1.17,.66,.14,11)
            d.strip(IRON,[(-15,-13),(-13,-4),(-17,4),(-15,11),(-13,21)],
                      [1.14,1.8,2.1,1.69,.4],1.14,.8,.104,10)
            d.strip(RUST,[(4,-28),(9,-21),(7,-13),(4,-4)],[1.04,1.62,.73,.28],1.13,.33)
            if s<0:
                d.plate(CAST,[(-22,13,18),(-17,15,23),(-9,15.2,23.7),(1,10,19.6),
                       (11,10,18),(18,8,12)],1.34)
                d.strip(WORN,[(-16,17),(-8,17),(1,14),(8,10),(16,10)],[.17,.71,.42,.24,.09],1.21,1.93)
                d.plate(IRON,[(-19,5,6),(-16,4,12),(-11,5,12.3),
                              (-7,5,10.2),(-2,3,8),(9,5.2,6.23)],1.37)
                d.strip(COPPER,[(-13,9),(-8,8),(-2,5.5),(2,5.72)],[.6,1.34,.75,.12],1.31,1.86)
                for x in (-12,-7,6,9):
                    d.stud(WORN,(x,18 if x<0 else 14),1.76)
            else:
                d.plate(BLUE,[(-20,12,17),(-14,9,22),(-4,10.4,23.3),
                    (3,13.74,23),(10,13,19),(16,12,16)],1.16)
                d.strip(COPPER,[(-17,13.3),(-11,17),(-4,20.1),(4,19.9),(15,15.77)],
                            [.14,.57,.67,.69,.36],1.12,1.72)
                for x in (-15,-12,9):
                    d.stud(IRON,(x,13.7),1.72)
        d=Dies(self,1,2)
        d.plate(IRON,[(-25,-11,-8),(-17,-15,2),(-4,-12,6.8),
                    (5,-16,10),(12,-8,.72),(16,-5,-3.6)],1.58)
        d.plate(CAST,[(-6,-3,1.93),(2,-7,4),(11,-9,-2.3)],2.43)
        d.strip(BRASS,[(-21,-7.6),(-15,-4),(-3,-4.2),(6,-6.21),(12,-6.48)],
                     [.27,.52,.61,.4,.09],1.11,1.94)
        d=Dies(self,7,-1)
        d.plate(IRON,[(-10,3,6),(-4,4,13),(5,8,17.5),(11,10,16.43),(17,7,12),(20,3,7)],1.24)
        for x in (0,3,8,12):
            d.strip(SOOT,[(x-1,8),(x,11.29),(x+2,13.4)],[.1,.62,.4],1.1,1.87)
        for s in (-1,1):
            d=Dies(self,2,s)
            d.plate(CAST,[(-21,5,7.6),(-14,6,14),(-3,5.4,17.3),(3,7.7,18.62),
                 (11,5.3,14),(15,7,11.2)],1.24)
            d.strip(WORN,[(-16,8),(-8,13),(5,16),(12,11.7)],[.19,.46,.58,.29],1.21,1.49)
            for x in (-16,-13,8):
                d.stud(IRON,(x,8.6),1.32)
            d=Dies(self,3,s)
            d.strip(WORN,[(3,-4.1),(9,-1),(15,2.6),(22,2.57),(33,-1.13)],
                        [1.14,2.13,1.9,1.6,.17],1.16,1.17,.13,9)
            d.strip(SALT,[(9,4),(11,2.5),(17,1.9),(20,2.56)],
                        [.24,.54,.71,.16],1.11,2.61,.15)
            d=Dies(self,0,s)
            d.plate(CAST,[(9,7.8,9.1),(14,7,12.1),(22,4.86,13.93),
                        (34,7,11.21),(42,8.77,10.14)],.88)
            d.strip(BRASS,[(18,10),(29,9.2),(37,9.72),(42,9.46)],[.1,.46,.46,.39],1.06,1.11)
            d.strip(WORN,[(27,17.23),(31,16.87),(34,16.75),(38,15.19)],
                    [.2,.42,.73,.16],1.07,.82)
        # Leg shields break in different places. Relief follows the
        # die of a single moving casting. Nothing spans two joints.
        for j in range(4):
            s=1 if j%2 else -1
            k=8+4*j
            fore=j<2
            d=Dies(self,k,s)
            if fore:
                if j==0:
                    d.plate(IRON,[(-11,-2,3),(-8,-7,7),(-1,-9,12),(8,-8,8),
                              (15,-3.6,7),(23,-3.2,3.17),(26,-1,2)],1.22)
                    d.plate(CAST,[(-7,-4,2.8),(-3,-5.7,8.3),(5,-3.4,5.1),
                         (10,-1,4),(18,-.33,2.41)],1.96)
                else:
                    d.plate(BLUE,[(-14,-1,4),(-10,-6,5),(-3,-10,8),(6,-10,11),
                            (12,-8,9),(21,-4.61,4.61),(25,-1.19,.82)],1.27)
                d.strip(BRASS,[(-9,1),(-2,4.2),(6,4.68),(13,2.8),(19,1.29)],
                         [.21,.66,.53,.32,.06],1.19,2.65)
                d.strip(IRON,[(-12,-5),(-9,-8),(-1,-14),(4,-13.2),(11,-12.8),(15,-10.22)],
                        [.32,1.07,1.72,1.24,1.03,.39],1.47,.87)
                for u,v in ((-3,-4),(14,-1.1),(21,.12)):
                    d.stud(WORN,(u,v),1.92)
            else:
                d.plate(IRON,[(3,-5,7),(8,-6,9),(14,-6,8),(19,-5,8),
                         (29,-2,5),(36,-1.22,2.34)],1.36)
                d.strip(WORN,[(8,-4),(17,-1),(24,1),(29,4)],
                       [.22,.52,.44,.16],.71,1.93)
                for x in (12,17,22):
                    d.stud(CAST,(x,3.44 if x!=17 else 3),1.62)
            d=Dies(self,k+1,s)
            d.plate(CAST,[(-5,-3.1,1.73),(-1,-3.64,3.47),(5,-2.1,4.7),(9,-1,3.43),
                       (15,-1,2.18)],.89)
            d.strip(WORN,[(7,.36),(14,1.1),(23,1),(28,.73),(36,.24)],
                       [.12,.88,.72,.58,.19],.86,.71)
            d=Dies(self,k+3,2)
            d.plate(IRON,[(-6,-4,4),(-3,-5.1,5),(1,-6,6),(4,-6,5.8),(7,-3.2,3.8)],.78)
            for x in (-4,2):
                d.stud(WORN,(x,1.5),1.07)
        for link,side,keys in [
                (4,-1,[(19,10),(22,11),(25,9.1),(29,9.7),(32,7.4)]),
                (4,-1,[(-5,11),(-3,14.9),(1,15),(3,16.84),(4,19),(9,20)]),
                (4,1,[(-9,12),(-5,13),(-4,15),(-2,17),(1,11)]),
                (1,1,[(-8,20),(-5,15),(-2,14.87),(.23,10.22),(2.45,11)]),
                (8,-1,[(6,-8),(7,-5),(12,-4),(14,-2.87),(18,-3.21)]),
                (12,1,[(7,11),(9,7),(9.2,5),(12,4.72),(16,1.8)])]:
            d=Dies(self,link,side)
            d.crack(keys,.62)

    @staticmethod
    def profile(v):
        # Shape a deep stop behind the raised nose. The lower rake cups
        # inward under it. Re-evaluate covectors from the same map used
        # for positions so the irregular ridge catches light in motion.
        def transform(i,p):
            x,y,z=p.T
            if i==4:
                step=1/(1+np.exp(-(x-18)*.43))
                bridge=np.exp(-((x-44)/8.33)**2)
                ridge=1/(1+np.exp(-(z-5.5)*.63))
                crest=1/(1+np.exp((x-15)*.49))
                pit=np.exp(-((x-25)/6.61)**2)
                return np.stack([x-.247*np.maximum(0,x-15), y*(1+.193*step),
                          z+3.85*ridge*crest-2.23*ridge*pit+3.64*bridge*ridge+1.24*step],1)
            x2=x-.295*np.maximum(0,x-12)
            return np.stack([x2,y*(1.09-.16*np.tanh((x-25)*.2)),
                z+2.7*np.exp(-((x-12)/9)**2)-1.87*np.exp(-((x-30)/12)**2)-.97*np.exp(-((x-49)/7.46)**2)],1)
        for i in (4,5):
            group=v[:,14]==i
            p=v[group,:3].astype(float)
            diff=np.stack([(transform(i,p+.001*a)-transform(i,p-.001*a))/.002 for a in (X,Y,Z)],1)
            v[group,:3]=transform(i,p)
            v[group,4:7]=unit(np.linalg.solve(diff,v[group,4:7,None])[:,:,0])

    def apron(self):
        # One side lacks the entire cheek. The other keeps an arch
        # and a terminal boss mortised to the floating jaw shoe.
        self.cast(4,CAST,[(-16,-11,6,2,7),(-8,-14,9,7,11),(-3,-16,6,6,9),
                     (1,-17,1,5,7),(4,-18,-1,4,6),(11,-15,-4,2,4)],17,2,.67,.15)
        self.cast(4,IRON,[(-13,-15,9,2,6),(-9,-17,7,5,8),(-3,-19,6,6,7),
                 (1,-21,3,3.8,7),(5,-20,1,2.4,4.5)],15,2,.58,.126)
        self.cast(4,COKE,[(1,-13,5,1.4,6),(5,-15,6,2.61,4),(11,-14.9,6,2.82,4.5),
               (15,-14.1,5,1.54,2.94),(20,-12,5,.7,1.8)],12,2,.61,.13)
        self.cable(4,WORN,[(7,-17,6.1),(11,-17.53,8.1),(16,-14.81,8.36)],
                 [.11,.36,.16],8)
        self.cable(4,COAL,[(6,-17.36,5.71),(9,-17.95,6.13),(13,-17.42,6.41),(15,-15.63,6.01)],
                        [.12,.54,.24,.13],8)
        self.cable(1,EMBER,[(-19,-26,-6),(-18,-24.3,-4),(-15,-22,3),(-10,-21,7)],
                    [1.08,.42,1.23,.33],9,3)
        self.cable(1,ASH,[(-19,23.9,14),(-20,23.8,12),(-22,22.74,11),(-25,22.1,10.22)],
                    [.41,.73,.64,.19],8)
        self.cast(5,COKE,[(14,0,-.7,5,2.4),(15,0,.62,8,1.84),
                (19,0,1.16,10,2.42),(23,0,1.21,8.1,2.62),(28,0,-.62,4.17,1.29)],13,2,.63,.134)
        self.cast(4,COKE,[(9,0,.5,7.41,2.91),(14,0,.92,11,3.19),
                (20,0,.17,10,3.92),(26,0,.25,8.3,2.43),(29,0,.16,7.58,2.1)],14,2,.78,.095)
        self.cable(4,CAST,[(4,-19,14),(8,-18,14.6),(17,-15,10.1),(22,-11,9.7)],
                 [2.77,2.33,1.9,.14],11,3,1.23,ref=Z,damage=.112)
        self.temple_relief()
        for side in (-1,1):
            self.axle(5,CAST,(13,10.1*side,-2),(13,14.5*side,-2),3.81,11)
            self.button(5,IRON,(13,14.53*side,-2),Y*side,2.13,7)
            self.cast(5,CAST,[(5,11*side,-4,2.6,3),(11,12*side,-3.21,3.81,6.75),
                     (15,11*side,-3.27,2.77,6.36),(21,9*side,-4.11,2.46,4.42),
                     (24,8*side,-4.79,1.9,3.12)],14,2,.65,.093)
        self.cast(4,CAST,[(40,.1,3.5,4.81,4.71),(44,-1,5.2,5.41,5.29),
                  (48,-1,3.91,5.73,4.14),(52,0,2.33,4.66,2.89)],14,2,.61,.146)
        for k in range(3):
            s=k*2.13-2.13
            self.cable(4,COKE,[(48,s,9.54),(51,s,4.78),(52.5,s,1.36)],
                        [.23,.86,.79],8)
        self.cast(6,IRON,[(-4,0,0,4,4),(1,2,1,7,6),(7,3,1,8.82,4.6),
                       (11,2,.2,7,4.73),(18,4,.3,2.52,1.6)],15,2,.53,.096)
        self.cable(6,SOOT,[(2,-4,4),(7,-5,4.1),(13,-1,3.1),(18,2,1.39)],
                  [.6,1.4,1.73,.7],8)
        # A deep register obscures the firebox. Vary the cast webs by
        # side so the front reads as mass and the rear cuts to shadow.
        self.cast(1,CAST,[(-29,-21,-1,1,4),(-24,-23,-.32,4,10),(-20,-24,1,4.06,12),
                          (-16,-21,3,1.72,8)],14,2,.51,.15)
        self.cable(1,CAST,[(-32,-15,6),(-29,-23,0),(-21,-23,-13),
            (-12,-19,-17)],[2.41,3.68,3.11,1.24],11,3,1.44,ref=X,damage=.085)
        self.cable(1,COPPER,[(-39,-7,1),(-33,-13,0),(-26,-22,0),(-21,-27,0)],
                [2.31,2.82,1.93,1.27],10,3,1,ref=Z)
        self.cable(46,CAST,[(23,7,4),(16,18,3),(10,17,-4),(4,14,-4)],[2.2,3.7,2.41,1.17],
                                11,3,ref=Z)
        self.cast(0,CAST,[(31,0,18,7,3.11),(41,1,18,11,5),(51,0,16.6,10,2.37),
                 (54,0,15,8,1.68)],18,2,.77,.073)
        self.cable(0,WORN,[(41,-11,19),(45,0,23),(43,11,21)],[.68,1.23,.78],10,3)
        # Splintering toe casts. They overhang a scored sole, with
        # one short toe and much longer central claws on the lead foot.
        for j in range(4):
            toe=11+4*j
            if j<2:
                self.cast(toe,CAST,[(-10,0,-.1,3,2),(-7,-1,1,5.1,4.9),(-4,-.3,2,8.1,6.7),
                     (1,-.7,2,10.93,5.67),(6,.34,.7,8.83,4.73),(10,.8,0,4.21,1.86)],16,2,.64,.116)
                for y in (-6,-2,3,7.23):
                    self.cable(toe,IRON,[(1,y,4.7),(6,y,4),(9,y*.95,3.81),(13,y*.91,1.21)],
                       [1.31,2.33,1.87,1.3],9,3,.78,ref=Y,damage=.134)
                self.cable(toe,COKE,[(11,3,1.3),(18,2,1.7),(23,1.3,.69),(25,.01,-3.93)],
                      [2.41,2,1.19,.31],10,3,.78,ref=Y,damage=.053)
            self.button(toe,IRON,(0,0,7.2 if j<2 else 4.1),Z,1.65 if j<2 else .85)

    def temple_relief(self):
        self.cable(4,IRON,[(-6,-13,16),(-9,-19,11),(-8,-21,4),
                (0,-22,-2),(2,-19,-5),(7,-16,-7)], [2.1,2.31,3.4,1.86,1.27,.71],
                      11,3,.78,ref=Y,damage=.137)
        self.cable(4,BRASS,[(-7,-15,16),(-11,-19.4,11),(-9,-24,4),
                (0,-23.4,-2),(4,-19,-6)], [1.24,.63,.81,.41,.08],8,2,ref=Y)
        self.cable(4,CAST,[(3,12,24),(7,15,19),(11,19,12.5),(10,19,3),
                (13,15.75,-4)], [.71,1.48,2.42,2.13,1.27],10,3,ref=X)
        self.cable(4,COPPER,[(-11,11,18),(-6,18,20),(1,21,15),(3,21.68,7),(11,18,1)],
                [1.13,1.76,1.47,1.84,.67],9,3,ref=X)
        for k in range(4):
            self.button(4,WORN,(-6+3*k,21,13-k),Y,.69,7)

    def author(self):
        self.muzzle()
        self.power()
        self.chassis()
        self.limbs()
        self.dies()
        self.apron()
        v=np.vstack(self.v).astype('<f4')
        f=np.vstack(self.f).astype('<u4')
        self.profile(v)
        v,f=finish(v,f)
        if not np.all(np.isfinite(v)) or abs(np.linalg.norm(v[:,4:7],axis=1)-1).max()>.0001:
            raise ValueError('Missing or non-unit authored normal')
        if len(v)!=len(np.unique(f)) or f.max()>=len(v):
            raise ValueError('Unused or out-of-range vertex')
        return v,f


def finish(v,f):
    # Projected edges can turn through 90 degrees along a torn lip.
    # Isolate those facets before deriving curvature and optical masks.
    a,b,c=v[f,:3].astype(float).transpose(1,0,2)
    n=np.cross(b-a,c-a)
    if np.linalg.norm(n,axis=1).min()<.00001:
        raise ValueError('Degenerate die')
    opposed=(n*v[f,4:7].mean(axis=1)).sum(axis=1)<=0
    if np.any(opposed):
        patch=v[f[opposed]].copy()
        patch[:,:,4:7]=unit(n[opposed])[:,None,:]
        f[opposed]=np.arange(opposed.sum()*3).reshape(-1,3)+len(v)
        v=np.vstack([v,patch.reshape(-1,16)])
        ordered,ix=np.unique(f,return_inverse=True)
        f=ix.reshape(-1,3).astype('<u4')
        v=v[ordered]
    # Convex rails catch polish. The return just inside them carries
    # combustion residue. The marked contact sites keep exact sentinels.
    depth=np.zeros(len(v))
    for k in range(3):
        i,j=f[:,k],f[:,(k+1)%3]
        d=unit(v[i,:3]-v[j,:3])
        s=(d*v[i,4:7]).sum(axis=1)
        np.add.at(depth,i,s)
    count=np.bincount(f.ravel(),minlength=len(v))
    exposed=np.clip(.42+depth/np.maximum(1,count),.052,.94)
    v[:,13]=np.where(v[:,13]==.5,exposed,v[:,13])
    # A slow colour field in casting centimetres. The shader layers
    # the close-range mineral, scale and oil response on these defects.
    x,y,z=v[:,:3].T
    salt=.4*np.sin(.32*x+.16*y)+.27*np.sin(.37*z+.21*x)+.24*np.sin(1.05*y-.27*z)
    rust=np.clip(.14+.6*salt-.46*exposed,0,.5)*np.isin(v[:,12],[2,3,4,5,6,7])
    v[:,8:11]=v[:,8:11]*(.7+.42*exposed[:,None]+.21*salt[:,None])
    v[:,8:11]+=rust[:,None]*(np.array([.135,.051,.023])-v[:,8:11])
    v[:,8:11]=np.clip(v[:,8:11],.002,.99)
    v[:,7]=np.clip(v[:,7]+.081*salt+.143*(.42-exposed),.173,.947)
    return v,f


def inspection(verts,faces,mounts,destination):
    import bpy
    from mathutils import Matrix
    # One material per finish. Keep each rigid casting independently
    # movable. This scene is a way to inspect the very same vertices.
    m=np.fromfile(mounts,dtype='<f4')
    if m.size!=47*4*3:
        raise ValueError('Expected all 47 rest frames from KilnTest')
    m=m.reshape(47,4,3)
    if not np.isfinite(m).all() or np.abs(np.linalg.det(m[:,:3])-1).max()>.0001:
        raise ValueError('Malformed Kiln Maw rest frame')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    world=bpy.context.scene
    world.unit_settings.system='METRIC'
    world.unit_settings.scale_length=.01
    finishes=[]
    for name,(mat,kind,c,r,e) in zip(NAMES,STOCK):
        paint=bpy.data.materials.new(name)
        paint.diffuse_color=(*c,1)
        paint.use_nodes=True
        bs=paint.node_tree.nodes.get('Principled BSDF')
        source=paint.node_tree.nodes.new('ShaderNodeVertexColor')
        source.layer_name='Foundry'
        paint.node_tree.links.new(source.outputs['Color'],bs.inputs['Base Color'])
        bs.inputs['Metallic'].default_value=.716 if mat==33 else 0.
        bs.inputs['Roughness'].default_value=r
        if e:
            bs.inputs['Emission Color'].default_value=(*c,1)
            bs.inputs['Emission Strength'].default_value=e
        finishes.append(paint)
    for link in range(47):
        local_faces=faces[verts[faces[:,0],14]==link]
        indices,tri=np.unique(local_faces,return_inverse=True)
        points=verts[indices]
        data=bpy.data.meshes.new(f'Foundry.{link:02d}')
        data.from_pydata(points[:,:3].tolist(),[],tri.reshape(-1,3).tolist())
        for paint in finishes:
            data.materials.append(paint)
        data.polygons.foreach_set('material_index',verts[local_faces[:,0],12].astype(np.int32))
        data.polygons.foreach_set('use_smooth',np.ones(len(local_faces),dtype=bool))
        data.normals_split_custom_set_from_vertices(points[:,4:7].tolist())
        color=data.color_attributes.new(name='Foundry',type='FLOAT_COLOR',domain='POINT')
        rgba=np.column_stack([points[:,8:11],np.ones(len(points),dtype=np.float32)])
        color.data.foreach_set('color',rgba.ravel())
        for field,column in [('Roughness',7),('Heat',11),('Mask',13)]:
            data.attributes.new(name=field,type='FLOAT',domain='POINT').data.foreach_set(
                'value',np.ascontiguousarray(points[:,column]))
        data.update()
        obj=bpy.data.objects.new(f'Kiln.{link:02d}',data)
        world.collection.objects.link(obj)
        frame=np.eye(4)
        frame[:3,:]=m[link].T
        obj.matrix_world=Matrix(frame.tolist())
        obj['Chart']=link
    bpy.context.view_layer.update()
    for obj in world.objects:
        obj_eval=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        link=int(obj['Chart'])
        points=verts[verts[:,14]==link,:3]
        got=np.empty(points.size,dtype=np.float32)
        obj_eval.data.vertices.foreach_get('co',got)
        expected=points@m[link,:3,:]+m[link,3,:]
        actual=got.reshape(-1,3)@np.array(obj_eval.matrix_world)[:3,:3].T+np.array(obj_eval.matrix_world)[:3,3]
        if np.max(np.abs(actual-expected))>.0002:
            raise RuntimeError('Evaluated mount mismatch')
    bpy.ops.wm.save_as_mainfile(filepath=str(destination.resolve()))


def run(argv):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--blend',type=Path)
    p.add_argument('--mounts',type=Path)
    args=p.parse_args(argv)
    if bool(args.blend)!=bool(args.mounts):
        p.error('Pass --blend with --mounts for the optional inspection scene')
    v,f=Kiln().author()
    if args.blend:
        inspection(v,f,args.mounts,args.blend)
    raw=v.tobytes()+f.tobytes()
    packed=zlib.compress(raw,6)
    header=struct.pack('<4s4I',b'OKH1',len(v),f.size,zlib.crc32(raw),len(packed))
    out=header+packed
    print(f'{len(v)} vertices, {len(f)} facets, {len(out)} bytes, SHA-256 {hashlib.sha256(out).hexdigest()}')
    args.output.write_bytes(out)


if __name__=='__main__':
    run(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else sys.argv[1:])
