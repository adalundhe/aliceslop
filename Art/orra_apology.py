#!/usr/bin/env python3
"""Build The Apology R4 from Blender Studio's static CC0 heads and hand.
Run with python3 Art/orra_apology.py Art/Anatomy/Applause Art/Anatomy/Apology/Courtier.orra. No site packages.
Centimetres. +X anterior, +Y anatomical left, +Z up. Linear reflected colours.
"""
import argparse
from collections import defaultdict
import hashlib
import json
import math
from math import cos, sin, sqrt, exp, pi, atan2
from pathlib import Path
import struct

X, Y, Z = (1,0,0), (0,1,0), (0,0,1)
zero = (0,0,0)
tau = 2*pi
def add(a,b): return a[0]+b[0],a[1]+b[1],a[2]+b[2]
def sub(a,b): return a[0]-b[0],a[1]-b[1],a[2]-b[2]
def dot(a,b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def mul(a,k): return a[0]*k,a[1]*k,a[2]*k
def cross(a,b): return a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]
def norm(a): return sqrt(dot(a,a))
def unit(a): return mul(a,1/max(1e-11,norm(a)))
def mix(a,b,f): return add(a,mul(sub(b,a),f))
def mean(array):
    n=len(array)
    return tuple(sum(i)/n for i in zip(*array))
def clamp(f,lo=0,hi=1): return max(lo,min(hi,f))
def smooth(a,b,t):
    f=clamp((t-a)/(b-a))
    return f*f*(3-2*f)
def bell(t): return exp(-t*t)
def fall(x,y): return exp(-x*x-y*y)
def wave(a,b,c):
    return .48*sin(.89*a-.43*c+.72*cos(b*.8))+.34*cos(.84*b-.95*a+.35*sin(c*2.1))+.18*sin(2.17*c+a+1.3*b)
def shape(table,f):
    # Shape-preserving Hermite interpolation through uneven stations.
    if f<=table[0][0]: return table[0][1:]
    if f>=table[-1][0]: return table[-1][1:]
    k=next(i for i in range(1,len(table)) if f<=table[i][0])
    a,b=table[k-1],table[k]
    d=b[0]-a[0]
    t=(f-a[0])/d
    def slope(i,j):
        left=table[max(0,i-1)]
        right=table[min(i+1,len(table)-1)]
        here=table[i]
        if i==0 or i==len(table)-1:
            return (right[j]-left[j])/(right[0]-left[0])
        m=(here[j]-left[j])/(here[0]-left[0])
        n=(right[j]-here[j])/(right[0]-here[0])
        return 2*m*n/(m+n) if m*n>0 else 0
    return tuple(a[j]+(b[j]-a[j])*t*t*(3-2*t)+d*t*(1-t)*((1-t)*slope(k-1,j)-t*slope(k,j))
                 for j in range(1,len(a)))
def basis(z,anchor=X):
    z=unit(z)
    if abs(dot(z,anchor))>.985: anchor=Y
    y=unit(cross(z,anchor))
    return cross(y,z),y,z
def point(frame,q):
    return add(add(mul(frame[0],q[0]),mul(frame[1],q[1])),mul(frame[2],q[2]))
def rx(q,a):
    x,y,z=q
    return x,cos(a)*y-sin(a)*z,sin(a)*y+cos(a)*z
def ry(q,a):
    x,y,z=q
    return cos(a)*x+sin(a)*z,y,-sin(a)*x+cos(a)*z
def rz(q,a):
    x,y,z=q
    return cos(a)*x-sin(a)*y,sin(a)*x+cos(a)*y,z
def headDown(p):
    return rz(ry(rz(rx(p,-.15),-.92),1.21),.28)
grind=tuple(headDown(axis)[2] for axis in (X,Y,Z))
skull=(0,0,386)
def source(name):
    path=options.cages/(name+'.json')
    data=path.read_bytes()
    cage=json.loads(data)
    if cage.get('source')!='Blender Studio Human Base Meshes 1.4.1 CC0':
        raise ValueError('Unexpected provenance for '+name)
    print(name,len(cage['vertices']),'vertices',hashlib.sha256(data).hexdigest())
    return cage['vertices'],cage['faces']

# slot, roughness, linear colour. No self-light.
Wool=(37,.784,(.038,.041,.053))
Gore=(37,.846,(.028,.033,.043))
Facing=(37,.525,(.053,.056,.065))
Lining=(37,.592,(.058,.032,.036))
Breech=(37,.79,(.048,.048,.052))
Stock=(37,.749,(.293,.245,.19))
Braided=(37,.598,(.144,.125,.086))
Iron=(33,.51,(.103,.09,.077))
Dark=(33,.62,(.035,.032,.033))
Pitted=(33,.577,(.087,.065,.049))
Steel=(33,.341,(.214,.205,.176))
Nickel=(33,.371,(.263,.224,.151))
Lead=(33,.46,(.121,.122,.119))
Lock=(35,.565,(.052,.037,.031))
Fired=(43,.377,(.48,.394,.298))
Earthen=(43,.732,(.162,.119,.083))
Deep=(43,.612,(.022,.016,.014))
Ash=(43,.472,(.065,.055,.048))
Glove=(35,.553,(.165,.137,.109))
Glass=(44,.182,(.255,.221,.169))

class Model:
    def __init__(self):
        self.data=[]; self.normals=[]; self.index=[]
    def vert(self,p,binding,mat,tag,shade=1.,uv=(0.,0.)):
        a,b,t=(binding,binding,0.) if isinstance(binding,int) else binding
        if a==b: t=0.
        slot,rough,pigment=mat
        # Cloth carries a continuous panel chart in centimetres. Other
        # materials carry a per-part identifier and an optional coverage.
        u,v=uv if slot==37 else (clamp(uv[0]) if 101<=tag<=106 else 0.,tag)
        pair=a+(b+1)*32 if a!=b else a
        tint=mul(pigment,shade)
        idx=len(self.data)
        self.data.append((p,slot,clamp(rough,.081,.975),tint,(u,v,t,pair)))
        self.normals.append(zero)
        return idx
    def tri(self,a,b,c,flip=False):
        if flip: b,c=c,b
        p=self.data[a][0]
        n=cross(sub(self.data[b][0],p),sub(self.data[c][0],p))
        if dot(n,n)<1.e-15: return
        self.index.extend((a,b,c))
        weight=mul(n,1/sqrt(norm(n)))
        for ix in (a,b,c): self.normals[ix]=add(self.normals[ix],weight)
    def quad(self,a,b,c,d,flip=False):
        self.tri(a,b,c,flip);self.tri(c,d,a,flip)
    def grid(self,n,m,func,closed=False,flip=False):
        # Tangents follow u then v. Closed rows wrap exactly.
        strips=[]
        for j in range(m+1):
            row=[func(i/n,j/m) for i in range(n if closed else n+1)]
            if j:
                prev=strips[-1]
                for i in range(n):
                    k=(i+1)%len(row)
                    self.quad(prev[i],prev[k],row[k],row[i],flip)
            strips.append(row)
        return strips
    def write(self,path):
        # Compact disconnected cage interiors and flag any ambiguous normal.
        # The shader reads the material with flat interpolation. Keep a
        # material seam from depending on which triangle vertex provokes it.
        cuts={}
        for k in range(0,len(self.index),3):
            a,b,c=self.index[k:k+3]
            i,j,l=self.data[a],self.data[b],self.data[c]
            if i[1]==j[1]==l[1]:continue
            chosen=i if i[1]==j[1] or i[1]==l[1] else j
            for ix in range(k,k+3):
                vertex=self.index[ix]
                p,slot,rgbR,color,uv=self.data[vertex]
                if slot==chosen[1]:continue
                key=vertex,chosen[1],chosen[4][1]
                if key not in cuts:
                    cuts[key]=len(self.data)
                    self.data.append((p,chosen[1],rgbR,color,(uv[0],chosen[4][1],uv[2],uv[3])))
                    self.normals.append(self.normals[vertex])
                self.index[ix]=cuts[key]
        ids=sorted(set(self.index))
        lookup={i:k for k,i in enumerate(ids)}
        out=bytearray(struct.pack('<4sII',b'OSS1',len(ids),len(self.index)))
        parts=defaultdict(int)
        for i in ids:
            p,slot,rough,shade,uv=self.data[i]
            n=unit(self.normals[i])
            if abs(norm(n)-1)>.000001 or not all(map(math.isfinite,(*p,*n,*shade,*uv,rough))):
                raise ValueError(f'bad vertex {i} at {p}, material {slot}, binding {uv}')
            parts[slot]+=1
            out.extend(struct.pack('<16f',*p,slot,*n,rough,*shade,0.,*uv))
        for i in self.index: out.extend(struct.pack('<I',lookup[i]))
        path.write_bytes(out)
        print(len(ids),'vertices',len(self.index)//3,'triangles',dict(parts))
        print(len(out),'bytes',hashlib.sha256(out).hexdigest())
mesh=Model()
V=mesh.vert

def disc(c,axis,profile,bone,mat,tag,steps=24,offset=0,warp=None):
    # (axial, radius) sorted back to front along outer wall. Cap normals
    # come from a separate ring when a bevel has a distinct end face.
    axes=basis(axis)
    rows=[]
    for j,(h,r) in enumerate(profile):
        if not r:
            q=add(c,mul(axes[2],h))
            row=[V(q,bone,mat,tag)]*steps
        else:
            row=[]
            for i in range(steps):
                a=offset+tau*i/steps
                q=add(c,point(axes,(r*cos(a),r*sin(a),h)))
                if warp:q=warp(a,h,r,q)
                row.append(V(q,bone,mat,tag,1+.095*wave(*mul(q,.35)),(a*r,h)))
        if rows:
            for i in range(steps):
                k=(i+1)%steps
                mesh.quad(rows[-1][i],rows[-1][k],row[k],row[i])
        rows.append(row)

def bolt(p,axis,r,bone,mat=Iron,tag=119,steps=16):
    disc(p,axis,[(-r*.24,0),(-r*.24,.91*r),(0,r),(.21*r,.98*r),(.31*r,.8*r),(.37*r,0)],bone,mat,tag,steps)

def pathTube(path,r,bone,mat,tag,sides=7,cap=True,bias=X):
    rows=[]; dist=0
    for j,p in enumerate(path):
        axis=sub(path[min(j+1,len(path)-1)],path[max(j-1,0)])
        frame=basis(axis,bias);bias=frame[0]
        t=j/(len(path)-1)
        rr=r(t) if callable(r) else r
        owner=bone(t) if callable(bone) else bone
        if j: dist+=norm(sub(p,path[j-1]))
        row=[]
        for i in range(sides):
            a=tau*i/sides
            q=add(p,point(frame,(rr*cos(a),rr*sin(a),0)))
            row.append(V(q,owner,mat,tag,.93+.12*wave(*mul(q,.4)),(a*rr,dist)))
        if j:
            for i in range(sides):
                k=(i+1)%sides
                mesh.quad(rows[-1][i],rows[-1][k],row[k],row[i])
        if cap and j in (0,len(path)-1):
            center=V(p,owner,mat,tag)
            for i in range(sides):
                mesh.tri(center,row[i],row[(i+1)%sides],j==0)
        rows.append(row)

def segment(a,b,r,bone,mat,tag,sides=16):
    h=norm(sub(b,a))
    disc(a,sub(b,a),[(0,0),(0,.92*r),(.08*r,r),(h-.08*r,r),(h,.92*r),(h,0)],bone,mat,tag,sides)

def box(c,dimensions,bone,mat,tag,axis=(X,Y,Z),bevel=.2):
    # Chamfered casting. Cross section winds counterclockwise in local XY.
    x,y,z=mul(dimensions,.5);k=min(bevel,.44*x,.44*y,.44*z)
    for layer,(t,h) in enumerate(((.72*k,-z),(0,-z+k),(0,z-k),(.72*k,z))):
        a=x-t;b=y-t
        row=[]
        for i,(xv,yv) in enumerate(((a,-b+k),(a,b-k),(a-k,b),(-a+k,b),(-a,b-k),(-a,-b+k),(-a+k,-b),(a-k,-b))):
            p=add(c,point(axis,(xv,yv,h)))
            row.append(V(p,bone,mat,tag,.94+.08*wave(*p)))
        if layer:
            for i in range(8):mesh.quad(prev[i-1],prev[i],row[i],row[i-1])
        if layer in (0,3):
            center=V(add(c,mul(axis[2],h)),bone,mat,tag)
            for i in range(8): mesh.tri(center,row[i-1],row[i],layer==0)
        prev=row

def catmull(vertices,faces):
    # Catmull-Clark subdivision, with the true edge stencil on openings.
    centres=[mean([vertices[i] for i in face]) for face in faces]
    links=defaultdict(list)
    stars=defaultdict(list)
    neighbours=defaultdict(set)
    for j,face in enumerate(faces):
        for k,a in enumerate(face):
            b=face[k-1]
            links[min(a,b),max(a,b)].append(j)
            stars[a].append(j)
            neighbours[a].add(b);neighbours[b].add(a)
    new=[];edges={}
    for a,p in enumerate(vertices):
        ns=sorted(neighbours[a])
        border=[vertices[b] for b in ns if len(links[min(a,b),max(a,b)])==1]
        if border:
            new.append(mix(p,mean(border),.25))
        elif ns:
            n=len(ns)
            new.append(add(mul(p,(n-2)/n),mul(add(mean([vertices[b] for b in ns]),mean([centres[j] for j in stars[a]])),1/n)))
        else:new.append(p)
    for (a,b),js in links.items():
        edges[a,b]=edges[b,a]=len(new)
        new.append(mean([vertices[a],vertices[b]]+[centres[j] for j in js]) if len(js)==2 else mix(vertices[a],vertices[b],.5))
    offset=len(new); new.extend(centres)
    return new,[(i,edges[i,face[(k+1)%len(face)]],offset+j,edges[i,face[k-1]]) for j,face in enumerate(faces) for k,i in enumerate(face)]

# The abrasion is a plane in the actual prostrate frame. The scar travels
# with the head through recovery. No height clamp or moving clip is used.
def parting(p):
    x,y,z=p
    return y-3.99+.271*(z-31)-6.32*smooth(29.8,26.8,z)+.168*sin(z*2.08)+.22*sin(z*.64+.6)+.082*sin(z*5.12)+.055*wave(*p)
def glaze(p,fragment,bed=False):
    x,y,z=p
    a=abs(y)
    front=smooth(6.8,12.1,x)
    side=1 if y>0 else -1
    # Severe asymmetrical supraorbital ridge. The grounded side is lower.
    arc=32.33+.148*(a-2.3)-.077*(a-3.43)**2-.278*side-.474*bell((y-3.23)/1.48)
    ridge=fall((a-3.45)/2.54,(z-arc)/.622)*front
    eye=fall((a-3.56)/1.69,(z-30.875)/1.21)*smooth(9.9,11.7,x)
    lip=bell((z-23.05)/1.4)*bell((a-2.37)/1.04)*front
    jaw=fall((a-3.32)/2.33,(z-21.24)/2.44)
    hollow=fall((a-5.14)/1.96,(z-25.24)/1.98)*front
    nose=bell(a/.93)*bell((z-27.94)/2.63)*front
    fold=bell((a-(1.63+.31*(26.2-z)))/.235)*bell((z-24.45)/1.63)*front
    temple=bell((a-6.78)/1.3)*bell((z-32.8)/2.11)*front
    # Quiet forehead planes interrupted locally at the bridge and temple.
    malar=fall((a-5.32)/1.88,(z-28.8+.28*(a-4))/.97)*front
    underEye=bell((z-29.64+.092*(a-3.2)+.121*(a-3.8)**2)/.216)*bell((a-3.41)/1.58)*front
    brow=(.567+.209*side)*ridge-.48*hollow-.285*fold-.21*temple+.16*malar-.128*underEye
    brow-=.185*fall((a-.73+.122*(z-33))/.155,(z-33.47)/.905)*front
    wrinkle=0.
    for level in (34.13,34.815,35.93):
        wrinkle+=bell((z-level-.056*y-.088*cos(y*1.34+.43*level))/.12)*bell((y-.3)/3.91)*front
    brow-=.104*wrinkle
    px=x-4.4+brow+.166*nose+.236*jaw-.058*lip
    py=y*(1+.095*jaw-.037*hollow+.082*lip)+.25*nose
    pz=z-30-lip*(.379+.14*side)-.155*ridge*side-(z-30.88)*(.664+.092*side)*eye-.279*nose
    pz-=.175*eye*side+.142*eye*smooth(30.82,31.41,z)+.141*bell((y-4.4)/1.96)*bell((z-31.67)/.68)*front
    px+=.128*eye*bell((x-12.55)/.46)
    q=(px*3.24,py*3.10,pz*3.22)
    outer=unit((px,1.28*py,.82*pz))
    # A seam in the cast rises unevenly over the cranium.
    fine=bell((x-3.98+.11*y+.16*cos(.41*z))/.135)*smooth(30,39,z)
    q=add(q,mul(outer,-.169*fine))
    crack=parting(p)
    if fragment: q=add(q,(-.44,.48,-.34))
    if bed:q=(q[0]*.742,q[1]*.91,q[2]*.923)
    else:q=add(q,mul(outer,-.48*bell(crack/.22)))
    d=dot(grind,q)+27.75
    fx,fy,_=headDown(q)
    chip=.41*wave(*mul(q,1.17))+.188*wave(*mul(q,2.82))+.35*sin(.74*fx+.327*fy)
    torn=d-chip
    cut=1-smooth(-.49,.33,torn)
    recess=max(.94*(1-smooth(1.82,2.72,math.hypot(fx+14.,fy+17.5))),
               1.13*(1-smooth(1.68,2.54,math.hypot(fx+3.0,fy+6.1))))
    pits=.083*max(0,wave(fx,fy,.4)+.25)*cut
    exposed=bell((torn+.29)/.516)
    lost=1.48*exposed+.52*bell((torn+.92)/.82)+pits
    level=max(0.,d,recess,lost)
    if bed:level=max(2.97,d)
    q=add(q,mul(grind,level-d))
    if bed:return add(q,skull),Dark,107,1,0
    if torn<-.54:
        # The centre of the wear patch includes a true planar bearing.
        if lost<.065 and recess<.001:q=add(q,mul(grind,-level))
        grain=.19*wave(*mul(q,.52))+.245*wave(fx*.43,fy*2.97,fx*.2)
        shade=.89+grain-.35*exposed
        return add(q,skull),(33,.316+.19*exposed,(.084,.073,.064)),102,shade,1.
    if torn<.51:
        return add(q,skull),(43,.578,(.697,.596,.435)),106,.91+.172*chip,1.
    under=bell((a-3.7)/1.76)*bell((z-30.24)/.74)*front
    browpaint=smooth(1.17,2.15,a)*(1-smooth(5.1,6.8,a))*bell((z-arc+.085)/.415)*front
    mark=bell((z-22.97-.039*y)/.127)*front*(1-smooth(2.,2.8,a))
    runs=bell((y-4.94+.095*(z-30))/.224)*bell((z-28.62)/1.53)*front
    naso=fall((a-1.22)/.69,(z-25.89)/.31)*front
    pigment=Fired[2]
    # The orbit is a fired metal recess. Keep highlights out of its bed.
    pigment=mix(pigment,(.098,.061,.038),clamp(.91*under+.42*runs+.407*underEye+.28*wrinkle))
    pigment=mix(pigment,(.107,.068,.049),clamp(.88*browpaint+.21*fold+.41*temple))
    pigment=mix(pigment,(.262,.136,.082),front*bell((z-23.14)/.98)*bell(a/2.71))
    pigment=mix(pigment,(.017,.012,.012),clamp(.97*mark+.97*naso+.26*eye+.4*bell((z-30.91)/.8)*eye))
    pigment=mix(pigment,(.213,.161,.119),.682*bell((a-8.28)/1.477)*bell((z-27.35)/2.47)*smooth(6,0,x))
    rough=.34+.075*wave(*mul(p,.56))+.13*under
    shade=.96+.092*wave(*mul(p,.71))+.038*wave(*mul(q,1.41))
    shade*=.39+.61*smooth(0,.55,abs(crack))
    shade*=1-.517*fine
    shade*=1.-.56*bell((x-12.53)/.66)*eye-.43*smooth(.3,1.7,12.44-x)*front*eye
    rim=smooth(1.1,0.,d+.14*wave(*q))
    pigment=mix(pigment,Earthen[2],rim)
    if fragment:shade*=.815
    shade*=1-.356*fall((a-8.23)/.858,(z-27.91)/1.388)*smooth(4.71,1,x)
    return add(q,skull),(43,rough,pigment),105 if fragment else 101,shade,rim

def head():
    v,faces=source('anim')
    for level in range(2):v,faces=catmull(v,faces)
    # The cheek plate is cut clean through. Recessed walls retain a broken
    # dark gap from brow to jaw even with very bright rim lighting.
    cache={}
    def vid(i,plate,inside=False):
        k=i,plate,inside
        if k not in cache:
            p,mat,tag,f,wear=glaze(v[i],plate,inside)
            cache[k]=V(p,24 if plate and not inside else 5,mat,tag,f,(wear,0))
        return cache[k]
    edges={}
    def trim(indices,field):
        result=[]
        for j,b in enumerate(indices):
            a=indices[j-1];da=field(v[a]);db=field(v[b])
            if (da>0)!=(db>0):
                key=(min(a,b),max(a,b),field.__name__)
                if key not in edges:
                    edges[key]=len(v);v.append(mix(v[a],v[b],da/(da-db)))
                result.append(edges[key])
            if db>0:result.append(b)
        return result
    def collar(q):return q[2]-16.63
    def other(q):return -parting(q)
    # Keep one shared cut coordinate across the opposed ceramic edges.
    other.__name__=parting.__name__
    for face in faces:
        face=trim(face,collar)
        if len(face)<3:continue
        signs=[parting(v[i]) for i in face]
        if min(signs)>0 or max(signs)<=0:
            plate=min(signs)>0
            ids=[vid(i,plate) for i in face]
            for k in range(2,len(ids)):mesh.tri(ids[0],ids[k-1],ids[k])
        else:
            for plate,fn in ((False,other),(True,parting)):
                ins=trim(face,fn)
                ids=[vid(i,plate) for i in ins]
                for k in range(2,len(ids)):mesh.tri(ids[0],ids[k-1],ids[k])
                for k,b in enumerate(ins):
                    a=ins[k-1]
                    if a in face or b in face:continue
                    pa,pb=mesh.data[ids[k-1]][0],mesh.data[ids[k]][0]
                    ma,mb=mesh.data[vid(a,False,True)][0],mesh.data[vid(b,False,True)][0]
                    mesh.quad(*[V(q,24 if plate else 5,Earthen,107) for q in (pb,pa,mix(pa,ma,.34),mix(pb,mb,.34))])
            inside=[vid(i,False,True) for i in face]
            for k in range(2,len(inside)): mesh.tri(inside[0],inside[k-1],inside[k])
    # The gap inside the split also needs backing beyond the cut edge.
    for face in faces:
        d=[parting(v[i]) for i in face]
        if min(v[i][2] for i in face)>16.65 and max(d)>-2.67 and (min(d)>0 or max(d)<0):
            ids=[vid(i,False,True) for i in face]
            for k in range(2,len(ids)): mesh.tri(ids[0],ids[k-1],ids[k])
    # The enamel blanks are turned individually. Their centres follow the
    # sclera cage, with a deeper seat under the fatigued side of the brow.
    for j,side in enumerate(('L','R')):
        points,_=source('anim.sclera.'+side)
        cx,cy,cz=[.5*(min(a)+max(a)) for a in zip(*points)]
        center=((cx-4.4)*3.24-.37,cy*3.10,386+(cz-30)*3.22-.29)
        r=4.104
        def vitreous(u,t):
            a=tau*u
            h=.005+(pi-.01)*t**1.42
            radial=r*sin(h)
            local=(r*cos(h),radial*cos(a),radial*sin(a))
            v=radial+(.038*sin(17*a)+.035*sin(53*a))*smooth(.45,1.3,radial)
            iris=smooth(1.97,1.74,v) if h<1 else 0.
            pupil=smooth(.943,.79,v)*iris
            enamel=mix(Glass[2],(.077,.064,.044),.37*abs(sin(a))*(1-iris))
            stria=.69+.33*sin(43*a+.73*cos(h*41))+.18*sin(61*a)
            enamel=mix(enamel,mul((.051,.043,.024) if j==0 else (.045,.052,.049),stria),iris)
            enamel=mix(enamel,(.004,.0035,.0031),clamp(pupil+.59*iris*bell((v-1.7)/.19)))
            return V(add(center,local),6+j,(44,.163+.042*j,enamel),103+j,1,(iris,0))
        cap=mesh.grid(46,38,vitreous,True,True)
        for k,ring in enumerate((cap[0],cap[-1])):
            q=V(add(center,((1-2*k)*r,0,0)),6+j,(44,.161,(.004,.003,.003) if not k else Glass[2]),103+j)
            for i in range(len(ring)):mesh.tri(q,ring[i-1],ring[i],k==1)
    # Sample the actual ceramic triangles to bury hairline fracture edges.
    # No parallel lines and no crack network over the remaining brow.
    cells=defaultdict(list)
    for j in range(0,len(mesh.index),3):
        tri=[mesh.data[i][0] for i in mesh.index[j:j+3]]
        if min(p[0] for p in tri)<7.:continue
        ys=[p[1] for p in tri];zs=[p[2] for p in tri]
        for a in range(math.floor(min(ys)),math.floor(max(ys))+1):
            for b in range(math.floor(min(zs)),math.floor(max(zs))+1):
                cells[a,b].append(tri)
    def surface(y,z):
        best=-100
        for a,b,c in cells[math.floor(y),math.floor(z)]:
            x1,y1,z1=sub(b,a);x2,y2,z2=sub(c,a)
            det=y1*z2-z1*y2
            if abs(det)<1.e-7:continue
            r=((y-a[1])*z2-(z-a[2])*y2)/det
            t=((z-a[2])*y1-(y-a[1])*z1)/det
            if min(r,t,1-r-t)<-.0001:continue
            best=max(best,a[0]+r*x1+t*x2)
        return best,y,z
    paths=[[(17.8,402.8),(14.,405.),(10.9,405.3),(9.2,406.2),(6.7,405.7),(2.9,408.),(.83,411.8)],
           [(10.93,405.3),(10.24,407.45),(8.43,409.78),(8.6,412.38)],
           [(6.71,405.7),(6.24,403.81),(4.61,402.63),(3.65,400.23)],
           [(20.15,383.),(22.,386.3),(21.8,387.9),(22.72,390.81)],
           [(5.15,370.62),(3.44,367.7),(2.02,366.91),(-1.04,364.51)],
           [(12.1,353.3),(9.01,353.3),(7.09,351.1),(3.92,350.6),(3.11,349.2)]]
    for j,path in enumerate(paths):
        if j==3:continue
        if j<3:path=[(a-9,b) for a,b in path]
        seq=[]
        for k,aa in enumerate(path[1:]):
            n=7
            for i in range(n):
                t=i/n
                u=path[k][0]*(1-t)+aa[0]*t
                h=path[k][1]*(1-t)+aa[1]*t
                seq.append(surface(u+.094*sin(i*3.71+k),h+.107*sin(i*2.41-k)))
        if min(p[0] for p in seq)>6 and min(dot(grind,sub(p,skull)) for p in seq)>-27.50:
            pathTube(seq,lambda t:(.204 if j==0 else .131)*(1-.8*t),5,Deep,107,4)
    eyeWorks()
    # Two flush slotted heads sit below the abrasion plane. The slot is
    # a recess between two chord-cut lands, not a dark line decal.
    dx=tuple(headDown(a)[0] for a in (X,Y,Z))
    dy=tuple(headDown(a)[1] for a in (X,Y,Z))
    outward=mul(grind,-1)
    for fx,fy,r,angle in ((-14.,-17.5,1.76,.29),(-3.,-6.1,1.49,-1.102)):
        corroded=fx<-8
        base=add(skull,add(add(mul(dx,fx),mul(dy,fy)),mul(grind,-26.91)))
        disc(base,outward,[(0,0),(0,r*1.15),(.41,r*1.13),(.58,r*1.01),(.58,0)],5,Dark,125,20)
        for sign in (0,pi):
            u=add(mul(dx,cos(angle+sign)),mul(dy,sin(angle+sign)))
            v=cross(outward,u)
            edge=.133
            previous=[]
            for t,h in ((1.01,.44),(.98,.719),(.876,.78)):
                now=[]
                for i in range(13):
                    a=edge+(pi-2*edge)*i/12
                    p=add(base,point((u,v,outward),(t*r*cos(a),t*r*sin(a),h)))
                    now.append(V(p,5,(Steel if i==0 else Dark) if corroded else Iron,125,.81+.16*wave(*p)))
                if previous:
                    for k in range(len(now)):
                        mesh.quad(previous[k-1],previous[k],now[k],now[k-1])
                previous=now
            centre=V(add(base,add(mul(v,r*.48),mul(outward,.78))),5,Dark if corroded else Lead,125)
            for k in range(len(now)):mesh.tri(centre,now[k-1],now[k])
    # Blackened enamel behind the compressed lip line.
    pads=[(24.3,-7,361.4),(27.75,-4,362.7),(28.67,0,363.0),(27.73,4.1,362.38),(23.1,6,361.2)]
    pathTube(pads,.91,5,Deep,107,10)
    allHead=[sub(p,skull) for p,_,_,_,uv in mesh.data if uv[3] in (5,24,25)]
    limits=[(round(min(a),6),round(max(a),6)) for a in zip(*map(headDown,allHead))]
    print('Head limits at impact',limits)
    print('Plane contact count',sum(abs(headDown(p)[2]+27.75)<.00001 for p in allHead))

# Coat drafted about five adult body stations. The chest is much broader
# than the waist, shell and fabric split together into a working aperture.
torso=[(138,28,38,-3),(148,38,46,-3),(161,39,47,-2),
       (178,42,50,-2),(201,47,60,-1),(223,55,68,0),(258,60,76,1),
       (274,59,78,0),(291,53,80,-2),(302,47,77,-4),
       (311,41,66,-6),(319,34,49,-6),(326,25,28,-4),(330,19,21,-2)]
def aperture(z):
    open=smooth(158,217,z)*(1-smooth(279,325,z))
    closed=.125-.052*sin(z*.048)
    return closed+open*.753+.16*bell((z-193)/17),closed-.462*open-.106*bell((z-235)/32)
def shell(u,z,layer=0,tailor=True):
    a,b,c=shape(torso,z)
    s,t=cos(u),sin(u)
    front=max(0,s)
    y=b*t
    # Fold fans leave most of the broadcloth still. Pull originates at
    # the remaining fastening and independently under each armhole.
    drape=0.
    if tailor:
        waist=bell((z-183-7*t)/18)
        arms=bell((abs(y)-61)/16)*bell((z-263-11*t)/32)
        wavelet=.57*sin(.25*z+3.17*t)+.43*sin(.43*z+2.4*t)
        drape=waist*(2.69*wavelet+.43*sin(.81*z+.32*y))*(.29+.71*t*t)
        drape+=arms*(1.52*sin(.29*z-6.41*s+2.3*t)+.71*sin(.55*z-10*s))*(.32+.68*front)
        drape+=1.32*bell((z-214-.85*y)/9)*front*bell((y+34)/23)
        drape-=1.1*bell((z-219-.85*y)/3.01)*front*bell((y+34)/26)
        drape+=.45*wave(u*6.3,y*.117,z*.083)+.43*sin(6.1*u+.043*z)
        rear=bell((z-247-.57*abs(y)-.21*y)/26)*max(0,-s)**2
        drape+=rear*(1.67*sin(.24*z-.169*abs(y)+.48*cos(.12*y))+.55*cos(.43*z-.216*abs(y)))
    x=c+(a+layer+drape)*s+.039*max(0,z-185)*front*front
    return x,(b+layer+drape)*t,z+2.5*t*bell((z-304)/25)
def selvedge(side,v):
    z=162+v*164
    torn=side==0
    if torn:z+=1.36*sin(17*v)*bell((v-.34)/.19)
    lo,hi=aperture(z)
    ease=bell((z-229)/54)
    n=.015*sin(.69*z)+.026*sin(.27*z)
    if torn:n+=.044*sin(1.31*z+1.7*cos(.25*z))*bell((z-201)/29)
    return (lo+.033+n*ease if torn else hi-.022-.21*n*ease),z
def coat():
    # Hollow cast breast has its own inward returns. Subtle dark rolls
    # at the opening are the turned edge and lining of the broken front.
    def ironwall(u,v):
        z=138+188*v
        a,b=aperture(z)
        angle=a+(tau+b-a)*u
        q=shell(angle,z,-4,False)
        return V(q,4,Iron,108,.75+.089*wave(*mul(q,.13)))
    mesh.grid(56,37,ironwall)
    def broadcloth(u,v):
        lo,_=selvedge(0,v);hi,_=selvedge(1,v)
        # A raised setting at the waist, giving way to the back skirts.
        a=lo+(tau+hi-lo)*u
        waist=162-16*max(0,-cos(a))+3*sin(a)+1.8*cos(3*a)
        z=waist+(326-waist)*v
        q=shell(a,z)
        damp=.76+.23*smooth(154,236,z)-.075*bell((z-244)/21)+.056*sin(3.18*a)
        color=Gore if .166<u<.23 or .74<u<.80 else Wool
        return V(q,4,color,0,damp+.074*wave(*mul(q,.23)),(63*a,z))
    mesh.grid(98,72,broadcloth)
    for side in (0,1):
        s=1-2*side
        def joinery(t,v):
            a,z=selvedge(side,v)
            edge=add(shell(a,z,-1),(-1.,0,0))
            inner=(19.,edge[1]*.905,z)
            p=mix(inner,edge,t)
            return V(p,4,Dark if side else Pitted,108,.67+.32*t)
        mesh.grid(5,98,joinery,False,side==1)
        def border(t,v):
            a,z=selvedge(side,v)
            rag=bell((z-214)/32) if not side else 0
            width=(5.6+.94*sin(.13*z)+5.4*rag) if not side else 12.35
            fold=1.06+.73*sin(t*pi)+rag*(1.43+1.76*sin(.4*z)*(1-t))
            z+=.48*sin(.8*z)*rag*(1-t)
            p=shell(a+s*t*width/61,z,fold)
            return V(p,4,Facing,0,.82+.13*t+.084*wave(*mul(p,.16)),(t*width,z))
        mesh.grid(6,124,border,False,side==1)
        def stitch(t):
            a,z=selvedge(side,t)
            return shell(a+s*.007,z,1.42)
        for start,end in ((.013,.27),(.31,.43),(.449,.62),(.635,.92)):
            pathTube([stitch(start+(end-start)*i/28) for i in range(29)],.327,4,Lock,117,5)
        if not side:
            for k in range(15):
                t=.162+k*.0142
                if k in (3,5,9,10):continue
                p=stitch(t);d=2.41+3.87*(.5+.42*cos(2.4*k))
                pathTube([add(p,(1.21*sin(2.78*m/6),-d*m/6,-.093*m*m+.32*cos(m+k))) for m in range(7)],
                         lambda u:.184-.123*u,4,Braided,0,4)
        for sign in (-1,1):
            # Structural side seams on the curved body.
            aa=(1.92 if not side else 4.38)+sign*.017
            if sign<0:continue
            pathTube([shell(aa+.062*sin(.039*z),z,.36) for z in range(158,300,3)],.466,4,Gore,0,6)
    for j,z in enumerate((177.,199.,223.,248.,273.,298.,314.)):
        a,_=selvedge(1,(z-162)/164)
        a-=.113
        p=shell(a,z,2.68);axis=unit((cos(a),.82*sin(a),.048))
        if j==1:
            bolt(p,axis,1.58,4,Dark)
            continue
        radius=3.59 if j<5 else 3.17
        bolt(p,axis,radius+.42,4,Lock)
        bolt(add(p,mul(axis,.99)),axis,radius,4,Nickel)
        bolt(add(p,mul(axis,2.07)),axis,radius*.56,4,Iron)
    # The back takes the strain as the bound arms drag across it.
    # Two curved darts and a slightly raised yoke remain visible to a
    # player above the prostrate head. Leave most of the wool unbroken.
    for sign in (-1,1):
        def dart(t):
            z=168.+t*128.
            a=pi+sign*(.45+.24*t+.126*sin(5.08*t))
            return shell(a,z,.46)
        pathTube([dart(i/38) for i in range(39)],.544,4,Facing,0,6)
        def slash(u,v):
            a=pi+sign*(.09+u*.844)
            z=281.+7.7*u+9.8*u*u+v*(15.-5.3*u)
            p=shell(a,z,.81+1.17*(1-v)**2+.25*cos(7*u))
            return V(p,4,Gore,0,.892+.112*wave(*mul(p,.22)),(u*52.,v*14.))
        mesh.grid(20,6,slash,False,sign<0)
    pathTube([shell(pi+.018*sin(.046*z),z,.427) for z in range(170,317,3)],.57,4,Gore,0,6)
    # Narrow waist seam and pointed lower corner. A pair of back buttons
    # seats the two skirts. No support is hidden under the middle.
    for k in range(2):
        pathTube([shell(.13+(tau-.076)*i/64,165+2.54*sin(tau*i/64)+k*1.13,.62) for i in range(65)],
                 .47,4,Facing,0,7)
        s=1-2*k
        bolt((-42,18*s,163),(-1,.35*s,0),3.6,4,Nickel)

    # Stiff stock follows the thorax. The iron stems inside it and the
    # fired neck attached to the skull overlap the collar separately.
    disc((0,0,312),Z,[(0,0),(0,21.9),(14,21.8),(19,20),(21,0)],4,Dark,120,39)
    for k in range(2):
        def collar(u,v):
            a=(.111+.143*v)+u*(tau-.222-.286*v)
            s=cos(a);t=sin(a)
            height=(22+4*t-3*max(0,s)) if not k else (25+2*t+6*max(0,s)**5)
            z=313.5+v*height+k*1.06
            r=30.1-3.15*v+2.2*v*v-3.2*k+.74*sin(3*a+v)
            p=(r*s+.7,1.065*r*t,z)
            return V(p,4,Stock if k else Facing,0,.83+.16*v+.055*sin(14*a),(a*30,v*height))
        mesh.grid(57,10,collar)
        s=1-2*k
        p=(28.31,s*7.91,325.)
        bolt(p,(1,.27*s,.08),2.16,4,Steel,121)
    # Impressed tracing along the upper edge, with a missing run.
    for a0,a1 in ((.29,2.24),(2.69,4.03),(4.41,5.958)):
        def trim(t):
            a=a0+(a1-a0)*t
            r=29.47+.73*sin(3*a+1)
            return (r*cos(a)+.74,r*sin(a)*1.065,333.31+4*sin(a)-3*max(0,cos(a)))
        pathTube([trim(i/36) for i in range(37)],.52,4,Braided,0,6)
    disc((0,0,310),Z,[(0,0),(0,15),(22,16),(24,17),(25,16),(38,15),(56,16),(62,12),(65,0)],8,Dark,120,32)
    for z in (342.,353.):
        disc((0,0,z),Z,[(-2.1,15),(-1.,17.),(.73,17),(1.48,15)],8,Iron,120,32)
    segment((0,-21.94,310),(0,21.94,310),12.78,4,Lead,121,24)
    disc((0,0,342.1),Z,[(0,0),(0,15.37),(.84,16.1),(2.13,16.28),(2.68,15.6),(2.83,0)],5,Iron,121,32)
    # Tucked black stock inside the high collar. It wraps the lower
    # mechanical neck, leaving the hinge above it free to turn.
    def stock(u,v):
        a=tau*u
        h=317.+24.13*v+1.17*sin(a)*v+1.35*cos(a)
        r=21.63-3.89*v+.55*sin(11.1*v+sin(2.13*a))+.33*cos(7.32*v-1.4*sin(a))
        return V((r*cos(a),r*sin(a),h),8,Gore,0,.9+.11*sin(a+11.3*v),(129.*u,24.*v))
    mesh.grid(42,12,stock,True)

def works():
    # A deep, flat oil-dark backplate, the return underneath the broken
    # front, and the iron dividing rail. All following offsets are local
    # to this bearing. The ratchet has exactly three 9.5 cm pitches of travel.
    def plate(u,v):
        z=160.+v*158
        w=shape(torso,z)[1]
        front=(u*1.11-.32)*w
        p=(24.3-11.31*(front/w)**2,front,z)
        return V(p,4,Dark,108,.577+.096*wave(*mul(p,.215)))
    mesh.grid(29,31,plate)
    box((31.,4.,204),(30.,48.,9.),4,Pitted,108,bevel=1.6)
    box((31.,5.,296.5),(30.,44.,9.),4,Pitted,108,bevel=1.5)
    for y in (-12.,22.):
        segment((35,y,203),(35,y,297),2.55,4,Iron,108)
        for z in (211.,289.):
            disc((35,y,z),Z,[(-2.4,2.31),(-1.3,3.95),(.46,3.95),(1.8,2.31)],4,Steel,108,18)
    # The two overlapping coaxial stems pass into the bell behind the
    # plunger. The upper one, rim, crossbar and rack are one rigid piece.
    x,y=45.5,5.9
    disc((x,y,199),Z,[(0,0),(0,17.4),(1.4,18.2),(5.1,18.2),(7.3,15.2),(8.,7.14),
                       (10.4,6.14),(43.1,6.14),(43.7,6.98),(46.,6.98),(46.4,0)],4,Iron,108,32)
    disc((x,y,289),Z,[(-76.,0),(-76.,4.7),(-4.,4.7),(-3.,8.23),(0.,14.6),(1.7,16.16),
                       (4.6,16.16),(5.27,14.9),(5.7,0)],9,Steel,111,32)
    disc((x,y,285.62),Z,[(-1.3,4.),(-1.1,7.),(1.,7.),(1.28,4.)],9,Nickel,111,28)
    box((42.8,21.,291.1),(14.8,16.,6.01),9,Iron,111,bevel=1)
    # Single formed helical band. Constant material cross section is
    # approximated by a mild axial squeeze along the full 82 cm stroke.
    def band(u,v):
        t=.11+tau*6.38*v
        a=tau*u
        rr=12.74+2.28*cos(a)
        p=(x+rr*cos(t),y+rr*sin(t),207.+82.*v+2.78*sin(a))
        f=.812+.17*sin(a-.62)+.047*wave(*mul(p,.46))
        return V(p,(4,9,clamp((p[2]-207.)/82.)),Steel,110,f)
    mesh.grid(12,268,band,True,True)
    # Rack face and individual teeth. The sloped flank forces the slider
    # right as the rack descends. A short drop at the shoulder seats it.
    box((46.5,26.1,260.),(11.2,5.8,77.),9,Iron,112,bevel=.48)
    for j in range(-2,6):
        z=244.5+j*9.5
        edge=[(28.51,z),(29.,z),(35.,z+8.65),(34.7,z+9.03),(28.56,z+9.23)]
        # Closed prism. Front face on +X, root buried in the rack.
        old=[]
        for x1 in (41.8,51.5):
            row=[V((x1,y1,z1),9,Steel,112,.78+.11*((i+j)%3)) for i,(y1,z1) in enumerate(edge)]
            for i in range(2,len(row)):mesh.tri(row[0],row[i-1],row[i],x1<45)
            if old:
                for i in range(len(row)):mesh.quad(old[i-1],old[i],row[i],row[i-1])
            old=row
    # The catch is guided along +Y through a dovetail in the side bridge.
    # A square shank and a tapered nose make its travel legible from +X.
    for z in (237.84,251.2):
        box((41.1,48.2,z),(20.3,24.,5.71),4,Iron,108,bevel=.88)
        bolt((51.4,43.2,z),X,2.21,4,Nickel,108,15)
    box((45.8,48.5,244.5),(11.1,20.2,6.02),10,Pitted,113,bevel=.61)
    disc((46.,29.,244.5),Y,[(0.,0),(.1,.31),(3.4,2.84),(4.1,3.06),(11.4,3.06),(11.5,0)],
         10,Steel,113,12)
    # This polished strip disappears into the keeper with each step.
    box((51.73,44.2,244.5),(2.31,10.2,3.12),10,Nickel,113,bevel=.44)
    # Eccentric spindle under the lower bridge. The travelling cap turns
    # only while the rack winds or returns.
    segment((23,5.9,188.1),(51,5.9,188.1),10.27,4,Iron,108,22)
    disc((51.,5.9,188.1),X,[(0,0),(0,8.9),(1.7,8.9),(2.2,7.5),(2.4,0)],23,Lead,123,24)
    box((54.,5.9,188.1),(2.6,11.2,2.31),23,Dark,123,bevel=.35)
    bolt((55.11,8.53,188.1),X,1.41,23,Steel,123,13)

def eyeWorks():
    # A sector of the driven eye socket is visible when the left temple
    # unlatches. The hand-ground enamel remains independently seated.
    center=(22.782,11.12,388.94)
    disc(center,X,[(-7.1,3.01),(-6.83,7.65),(-5.,8.4),(-3.8,8.4),(-3.52,6.11),
                   (-2.61,5.81),(-2.07,4.37),(-3.41,3.74)],5,Dark,126,33)
    disc(center,X,[(-3.6,5.44),(-3.36,6.72),(-2.09,6.72),(-1.89,5.59),(-2.02,5.42)],25,Lead,127,33)
    for k in range(10):
        a=-.94+k*.275
        radial=(0,cos(a),sin(a))
        p=add(center,add((-2.74,0,0),mul(radial,7.13)))
        box(p,(1.74,1.49,1.18),25,Iron,127,(X,radial,cross(X,radial)),.179)
    disc(center,X,[(-2.78,4.12),(-1.22,5.36),(-.21,5.39),(.002,4.62),(-.32,4.12)],5,Nickel,126,28)
    # Coupling leaves the bearing through the upper cut, with a witness
    # stroke that can be checked against the rotating toothed sector.
    box((17.41,19.63,393.),(2.91,3.83,11.8),5,Dark,126,bevel=.47)
    segment((19.9,16.4,397.4),(19.7,20.57,395.),1.07,5,Steel,126,12)
    pivot=(-18.5,13.7,394.)
    # Recessed hinge spindle and two opposed knuckles. Both revolute
    # knuckles turn about exactly the same line as the split plate.
    disc(pivot,Z,[(-13,0),(-13,1.5),(12.,1.52),(12.7,0)],5,Lead,126,15)
    for i,owner in enumerate((5,24,5)):
        h=-9.87+i*6.88
        disc(pivot,Z,[(h,1.48),(h+.1,2.67),(h+6.41,2.73),(h+6.63,1.48)],owner,Iron,126,18)
        box(add(pivot,(3.92,(1 if i==1 else -1)*2.21,h+3.19)),(8.21,5.31,5.11),owner,Dark,126)
    # The cut reveals the upper socket stop through the lifted brow.
    # It backs onto the cast rather than bridging the moving split.
    segment((14.5,10.45,396.1),(14.5,10.45,411.8),2.08,5,Iron,126,14)
    for z in (399.41,407.01):
        box((14.7,10.45,z),(5.4,10.83,2.87),5,Pitted,126,bevel=.388)
        bolt((17.27,10.45,z),X,1.16,5,Lead,126,13)
    # Tiny chipped circular hallmarks in the thickness of the ear.
    bolt((-6.11,24.96,387.45),Y,1.93,24,Pitted,126,14)
    bolt((-6.11,25.46,387.45),Y,1.1,24,Dark,126,14)

def sleeves():
    hand,faces=source('hand')
    hand,faces=catmull(hand,faces)
    for k in range(2):
        s=1-2*k
        # Sleeves turn behind the back in a single seam. The cuff and
        # the sleeve root stay fixed while the elbow can lag under load.
        stations=[(0,-4,62,311.,7.,6.),
                  (.085,-5,70,301.,23.8,24.6),
                  (.19,-9,75,286.,23.1,24.8),
                  (.32,-18,80,259.,21.6,21.4),
                  (.44,-34,83,237.,19.17,19.39),
                  (.54,-47,82,225.,18.97,18.31),
                  (.61,-61,74,215.+2*s,18.5,17.6),
                  (.72,-72,61,210.+6*s,17.3,17.2),
                  (.87,-77,42,212.+10*s,13.4,14.54),
                  (1,-78,23,216.+12*s,12.1,12.83)]
        def arm(t):
            x,y,z,w,d=shape(stations,t)
            return (x,y*s,z-.89*s*bell((t-.24)/.26)+s*7.38*bell((t-.55)/.124)),w,d
        def place(a,t,addWidth=0):
            p,w,d=arm(t)
            direction=sub(arm(min(1,t+.007))[0],arm(max(0,t-.007))[0])
            f=basis(direction,unit((1.,.18*s,0.)))
            a+=.82*t*s
            folds=bell((t-.513)/.132)*(.4+.6*max(0.,cos(a-.77)))+.37*bell((t-.169)/.14)
            gathered=folds*(2.47*sin(92*t+2.2*cos(a-.31))+.93*cos(166*t+1.19*sin(3*a)))
            gathered+=.43*wave(5*cos(a),t*5,3.1*sin(a))+.54*sin(4.76*a+.6*t)
            gathered*=smooth(.018,.127,t)*(1-smooth(.82,.976,t))
            q=point(f,((w+gathered+addWidth)*cos(a),(d+gathered+addWidth)*sin(a),0))
            return add(p,q)
        def weight(t):
            return (4,13+k,smooth(.085,.43,t)*(1-smooth(.63,.955,t)))
        def broad(u,v):
            a=tau*u; p=place(a,v)
            dye=.97+.097*wave(*mul(p,.204))-.201*bell((v-.554)/.102)
            return V(p,weight(v),Wool,0,dye,(108*u,172*v))
        mesh.grid(38,62,broad,True)
        for u in (.183,.683):
            pathTube([place(tau*u,t/64,.39) for t in range(2,64)],.424,lambda t:weight((2+61*t)/64),Gore,0,5)
        for u in (.111,.123):
            pathTube([place(tau*i/32,u,.43) for i in range(33)],.572,weight(u),Facing,0,6,False)
        # Faced cuff, curling pale turn-in and a narrow tarnished braid.
        def cuff(u,v):
            a=tau*u
            t=.881+.119*v
            p=place(a,t,1.27+.53*cos(a*3)*v)
            return V(p,weight(t),Facing,0,.872+.079*wave(*mul(p,.34)),(91*u,19*v))
        mesh.grid(36,9,cuff,True)
        for t in (.89,.902,.979):
            pathTube([place(tau*i/31,t,1.59) for i in range(32)],.59,weight(t),Braided,0,5,False)
        start=arm(1)[0]
        fore=unit(sub(arm(1)[0],arm(.912)[0]))
        disc(start,fore,[(-3.12,0),(-2.8,11.7),(.2,12.09),(4.08,11.24),(4.6,9.21),(4.6,0)],4,Stock,0,26)
        # Real adult hands, reflected once with the winding reversed.
        # Slightly curl the fingertips around the back of the opposing cuff.
        frame=basis(mul(fore,-1),mul(X,-1))
        wrist=add(start,mul(fore,1.93))
        glove=[]
        for x,y,z in hand:
            bend=smooth(-6,-20,z)
            local=(x*1.99-7.67*bend,1.79*(y-.52)*s*(1-.18*bend),1.971*z+3.83*bend)
            p=add(wrist,point(frame,local))
            shade=.83+.082*wave(*mul(p,.51))-.146*bell((z+14)/1.42)
            glove.append(V(p,4,Glove,117,shade))
        for f in faces:
            for n in range(2,len(f)):
                mesh.tri(glove[f[0]],glove[f[n-1]],glove[f[n]],k==1)
        epaulette(k)
    # One short leather cross-strap over both gloves. It terminates at the
    # metal sockets in the sleeve cuffs, beyond the split in the skirts.
    def belt(u,v):
        y=61*(v-.5)
        z=216.+.54*y+(u-.5)*8.4
        p=(-87.5-6.3*(y/30.5)**2-1.41*sin(pi*u),y,z)
        return V(p,4,Lock,118,.82+.142*wave(*mul(p,.17)))
    mesh.grid(6,27,belt)
    for s in (-1,1):bolt((-92.,26*s,216.+14.*s),(-1,0,0),3.28,4,Iron,118,16)

def epaulette(k):
    s=1-2*k
    # Bent backing sewn into the sleeve cap. Only the wearer's right
    # shoulder retains the fuller, gravity-driven length of old bullion.
    def row(t,u):
        y=(37.+61.*t)*s
        z=320.-4.*t-14.5*t**3-(4.47+1.41*t)*u*u+1.39*sin(3.7*t)-4.8*(1-k)*t*t
        return (-4+u*(9.+10.84*t)+.74*sin(3.3*t),y,z)
    def top(u,v):
        p=row(u,2*v-1)
        return V(p,4,Facing,0,.86+.126*wave(*mul(p,.179)),(61*u,42*v))
    mesh.grid(30,13,top,False,s>0)
    for j in (-1,1):
        edge=[row(i/28,j*.95) for i in range(29)]
        pathTube(edge,1.18,4,Lock,118,7)
        if k:
            for off in (0.,pi):
                pathTube([add(row(i/74,j*.91),(.394*cos(.79*i+off),0,1.49+.394*sin(.79*i+off))) for i in range(75)],
                         .55,4,Braided,0,6)
    p=row(.107,0)
    bolt(add(p,(0,0,.81)),Z,3.19,4,Iron,119,18)
    if k:
        for f in (-1,1):
            def braid(t):return add(row(t,.25*f*cos(t*9.2)),(0,0,1.4+.58*cos(9.2*t+pi*f*.5)))
            pathTube([braid(.184+.751*i/54) for i in range(55)],1.16,4,Braided,0,7)
    for i in range(21):
        if i in ((3,14) if k else (2,3,4,6,8,9,10,11,12,13,14,16,17,18)):continue
        a=(i/20-.5)*2
        h=34.41-7.4*a*a+4.38*cos(i*1.96)+1.21*sin(i*4.1) if k else 6.+5.6*cos(i*2.3)**2
        if i in (11,20):h*=.51
        c=row(.998,a)
        def tassel(t):
            return add(c,(.77*sin(4*t+i)+.46*t*i/16, s*(1.37+3.27*sin(1.28*t)+1.63*t*cos(i)), -h*t))
        def wrap(t):return (4,11+k,smooth(.0,.21,t))
        pathTube([tassel(m/11) for m in range(12)],
                 lambda t:(.574 if not k else .841)*(.92+.168*sin(5.92*t+i)-.46*smooth(.85,1,t)),wrap,Braided,0,6)
        if k and i%3:
            seq=[]
            for m in range(37):
                t=m/36.;a=t*5.34*tau
                seq.append(add(tassel(t),(.61*cos(a),.67*sin(a),0)))
            pathTube(seq,.263,wrap,Braided,0,4)
        if i%4==0:
            p=tassel(1)
            pathTube([add(p,(.41*sin(m+i),.26*m,-m*.94)) for m in range(5)],lambda t:.24-.159*t,11+k,Braided,0,4)

# Both knee bearings and both small trailing bearings are centred on one
# moving carriage. The rollers, not an invisible support, touch the street.
def undercarriage():
    segment((58,-61,39),(58,61,39),6.1,0,Dark,116,22)
    segment((-79,-53,21),(-79,53,21),4.93,0,Dark,116,19)
    for j in range(2):
        s=1-2*j
        for x,y,r,b in ((58.,50.,24.,1),(-84.,48.,16.,2)):
            axle=(x,y*s,r)
            disc(axle,Y,[(-12.,0),(-12.,r*.55),(-11.3,r*.77),(-9.21,r*.836),(-8.7,r*.983),
                         (-6.8,r),(6.8,r),(8.7,r*.983),(9.21,r*.836),(11.3,r*.77),(12.,r*.55),
                         (12.,0)],b,Dark,115,64)
            for flank in (-1,1):
                axis=(0,flank,0)
                p=add(axle,mul(axis,11.9))
                disc(p,axis,[(0.,r*.295),(.24,r*.592),(.88,r*.59),(1.23,r*.30)],
                     b,Iron,115,22)
                bolt(add(p,mul(axis,1.34)),axis,r*.273,b,Lead,115,16)
            for q in range(5):
                a=tau*q/5+.15
                p=add(axle,(r*.44*cos(a),s*12.69,r*.44*sin(a)))
                bolt(p,(0,s,0),1.35,b,Lead,115,10)
        # Folded rear shin and boot. The layered sole at the back is seen
        # edge-on during a bow. The underside clears both actual tyres.
        rows=[(-143.,42.,9.,7.),(-138.,42.,17.,16.),(-117.,43.,21.,19.),
              (-93.,41.,20.,17.),(-76.,38.,18.,15.),(-56.,38.,19.,15.),
              (-25.,41.,24.,21.),(16.,37.,24.,24.),(42.,40.,25.,25.),
              (71.,43.,26.,24.),(91.,38.,14.,18.),(94.,36.,9.,12.)]
        def shin(u,v):
            x=-143.+237.*v
            h,w,d=shape(rows,x);a=tau*u
            fold=1.22*bell((x+69)/23)*sin(.33*x+1.28*sin(a))+.342*wave(x*.05,cos(a),sin(a))
            p=(x,(46.+3.*v)*s+(w+fold)*cos(a),h+(d+fold)*sin(a))
            return V(p,0,Lock if x<-62 else Dark,116,.94+.12*wave(*mul(p,.171)))
        mesh.grid(26,36,shin,True)
        disc((-139.,46.*s,42),X,[(-6,0),(-5,14.),(-3,16.9),(2,18.1),(3.5,0)],0,Lock,116,23)
        for x in (-94.,-66.):
            def cuff(u,v):
                a=tau*u
                h,w,d=shape(rows,x+9.*v)
                p=(x+9*v,(46.+3.*(x+143+9*v)/237)*s+(w+1.57)*cos(a),h+(d+1.57)*sin(a))
                return V(p,0,Pitted if x<-88 else Lock,116)
            mesh.grid(23,4,cuff,True)
        # Run a substantial worn runner above the wheel hubs. Ends taper
        # into housings at heel and knee. No flat board spans the knees.
        pathTube([(-98.,65.*s,23.),(-85.,65.*s,22.),(-48.,68.*s,18.4),
                  (10.,69.*s,18.5),(48.,69.*s,24.),(64.,69.*s,31.)],4.23,0,Iron,114,9)
        for x,z in ((-84.,16.),(58.,24.)):
            segment((x,53*s,z),(x,71*s,z),6.1,0,Dark,114,15)
            bolt((x,71*s,z),(0,s,0),7.1,0,Steel,114)
        # Wool breeches are drafted over folded thigh masses. All
        # longitudinal folds gather at the rear of the hinge.
        table=[(32,41,21,20),(43,42,27,23),(61,43,26,24),(85,42,22,23),
               (114,38,26,25),(140,32,30,30),(164,25,31,28),(187,23,22,23)]
        def breeches(u,v):
            z=32.+155.*v
            w,a,b=shape(table,z)
            angle=tau*u
            fold=bell((z-75.)/21)*(1.67*sin(.35*z+1.33*cos(angle))+.83*cos(.57*z+1.14*sin(angle)))
            fold+=1.02*bell((z-134)/34)*cos(7*angle+.154*z)
            p=(58.+(a+fold)*cos(angle),s*w+(b+fold)*sin(angle),z)
            return V(p,3,Breech,0,.84+.14*v+.09*wave(*mul(p,.29)),(u*153,155*v))
        mesh.grid(36,30,breeches,True)
        # Narrow side seam fades into the curved knee guard.
        path=[]
        for m in range(21):
            h=66.+m*4.91
            y,a,b=shape(table,h)
            path.append((58.+2.8*cos(m*.27),s*(y+b+.43),h))
        pathTube(path,.731,3,Facing,0,6)
        pivot=(58,45*s,39)
        segment((58,32*s,39),(58,81*s,39),12.,3,Iron,114,24)
        bolt((58,78*s,39),(0,s,0),14.1,3,Dark,114,23)
        def knee(u,v):
            a=-1.143+u*2.286
            h=-17.3+v*55.
            r=31.4-.0182*(h-8.)**2
            p=add(pivot,((r+.24*wave(a*2.,h*.64,s))*cos(a),.90*r*sin(a),h))
            wear=bell((h-3.4+3.18*s+1.51*cos(3*a))/11.6)*bell((a-.21*s)/.71)
            metal=(33,.58-.23*wear,mix((.066,.059,.051),(.178,.156,.117),wear))
            return V(p,3,metal,114,.81+.31*wave(*mul(p,.13))+.17*wave(p[0]*.45,h*2.81,p[1]*.21))
        mesh.grid(28,19,knee)
        for side in (-1,1):
            a=side*1.094
            pts=[]
            for m in range(16):
                h=-17.3+55*m/15
                r=31.53-.0182*(h-8.)**2
                pts.append(add(pivot,(r*cos(a),.90*r*sin(a),h)))
            pathTube(pts,.813,3,Lead,114,6)
        # Knee ram is two rigid pieces seated at fixed pivots. Both axes
        # are solved from the actual eccentric collar and outer knee pin.
        ram=19+j*2
        base=(58.,84.*s,39.)
        pin=(-7.,79.*s,206.)
        disc(base,Z,[(0,0),(0,9.),(5.,9.),(7.1,7.98),(83.,7.98),(85.,9.1),
                     (95.,9.1),(97.,7.6),(97.,5.31)],ram,Pitted,122,22)
        disc(add(base,(0,0,91)),Z,[(-2.24,8.9),(-1.,9.43),(1.1,9.43),(2.7,8.91)],ram,Steel,122,22)
        disc(pin,Z,[(-99.,0),(-99.,5.14),(-11.,5.14),(-9.,7.62),(-4.3,7.62),(0.,7.),(0.,0)],
             ram+1,Lead,122,19)
        segment((-7.,s*46.,206.),(-7.,83.*s,206.),9.,4,Dark,122,18)
        for pp,owner in ((base,0),(pin,4)):
            disc(pp,(0,s,0),[(-5.,0),(-4.,11.8),(2.3,11.8),(4.1,10.6),(4.2,0)],owner,Iron,114,23)
            bolt(add(pp,(0,s*4.23,0)),(0,s,0),6.95,owner,Steel,114)
    disc((58.,0,169.),Y,[(-52,0),(-52,24),(-43,28),(40,28),(52,24),(52,0)],3,Dark,114,28)
    segment((0.,-50.,145.),(0.,50.,145.),16.3,4,Iron,114,25)
    for s in (1,-1):
        bolt((0.,50*s,145.),(0,s,0.),13.,4,Lead,114,24)

def skirts():
    for k in range(2):
        s=1-2*k
        first=15+2*k
        length=137. if not k else 121.
        def crease(u,t):
            # Two independently cut tails, with curved turnings and a
            # staggered cut-away. Each begins behind its waist fastener.
            h=length*t
            hem=smooth(.83,1,t)
            ripple=2.25*cos(7.34*u+t*3.2)+1.09*sin(u*17.42-t*5.82)
            width=42.+16.6*t-4.77*t*t+2.64*sin(t*pi)
            wear=.89*wave(33*u,2*t,k)
            edge=bell((u-.78)/.218) if k else bell((u-.241)/.168)
            y=3.4+width*u+.93*sin(7*t)+9.*t
            x=-46.+18.*u*u-13.*sin(t*pi)+ripple*(.35+t)+1.27*sin(1.82*u+2.45*t)
            z=166.-h+hem*(5.*u*u+2.8*u+wear+edge*(3.21+1.62*wear+2.24*sin(43*u)))
            return x,s*y,z
        def cut(u,t):
            p=crease(u,t)
            bind=(first,first+1,smooth(.178,.72,t))
            fade=.76+.161*bell((t-.87)/.135)+.101*wave(*mul(p,.18))
            return V(p,bind,Lining if u<.033 else Gore,0,fade,(u*56,t*length))
        mesh.grid(27,28,cut,False,s<0)
        for u in (.016,.767,.982):
            pathTube([crease(u,t/41) for t in range(42)],.49,lambda t:(first,first+1,smooth(.178,.72,t)),
                     Facing,0,5)
        edge=[crease(i/31,.996) for i in range(32)]
        pathTube(edge,.67,first+1,Facing,0,6)
        for i in range(10):
            p=edge[17+i if k else 2+i]
            pathTube([add(p,(.56*sin(.77*m+i),.39*cos(m*.51),-m*(.709+.36*cos(i)))) for m in range(5)],
                     lambda t:.249-.177*t,first+1,Gore,0,4)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('cages',type=Path)
    parser.add_argument('output',type=Path)
    options=parser.parse_args()
    head()
    coat()
    works()
    sleeves()
    undercarriage()
    skirts()
    mesh.write(options.output)

