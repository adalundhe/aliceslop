"""The Broken Pillar. Original hand-authored castings for the street procession.

Lengths are centimetres. XYZ is local to the labelled casting. A Blender
inspection scene is optional. The live pose always comes from PillarRig.
"""
from array import array
import argparse
import hashlib
from math import sin, cos, sqrt, pi, exp, isfinite
from pathlib import Path
import struct
import sys
import zlib

TAU = pi*2
IRON = (63, 0x697788, .457)
BLUE = (63, 0x46566b, .446)
SMOKE = (63, 0x414047, .535)
UNDER = (63, 0x2c2d33, .756)
ABRADE = (63, 0x929491, .357)
BRONZE = (64, 0x947043, .464)
GOLD = (64, 0xcaa570, .324)
BRASS = (64, 0xb9965b, .389)
BONE = (65, 0xe1d6be, .322)
INK = (65, 0x242737, .347)
HIDE = (66, 0x792635, .67)
SILK = (66, 0xa7463b, .475)
THREAD = (66, 0xe1ae72, .607)

def add(a, b): return a[0]+b[0], a[1]+b[1], a[2]+b[2]
def sub(a, b): return a[0]-b[0], a[1]-b[1], a[2]-b[2]
def mul(a, v): return a[0]*v, a[1]*v, a[2]*v
def mix(a, b, f): return add(a, mul(sub(b, a), f))
def dot(a, b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a, b): return a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]
def unit(a):
    n=dot(a,a)
    if n<1e-16: raise ValueError(('empty normal', a))
    return mul(a, 1/sqrt(n))
def bez(a,b,c,d):
    return lambda t: mix(mix(mix(a,b,t),mix(b,c,t),t),mix(mix(b,c,t),mix(c,d,t),t),t)
def smooth(t):
    q=max(0.,min(t,1.))
    return q*q*(3-2*q)
def bell(x, width):return exp(-(x/width)**2)
def shape(f, *knots):
    for i in range(1,len(knots)):
        if f <= knots[i][0]:
            a,u=knots[i-1]
            b,v=knots[i]
            return u+(v-u)*smooth((f-a)/(b-a))
    return knots[-1][1]
def pigment(mat):
    return tuple((((mat[1]>>j)&255)/255+.055)**2.4/1.055**2.4 for j in (16,8,0))

class Foundry:
    def __init__(self):
        self.rows=array('f')
        self.draw=array('I')
        self.part=0
        self.names=[]
        self.counts=[]
        self.patches=[]
        self.small=1e6
        self.hard=0

    def joint(self, ident, name, offset):
        self.part=ident
        self.names.append((ident,name,offset,len(self.rows)//16,len(self.draw)))
        self.counts.append((name, len(self.rows)//16, len(self.draw)//3))

    def grid(self, fn, n, m, mat, feature=1, reverse=False, phase=0):
        """A chart with shared smooth normals and independent edge returns."""
        points=[fn(i/n,j/m) for j in range(m+1) for i in range(n+1)]
        faces=[]
        normals=[(0.,0.,0.)]*len(points)
        for j in range(m):
            for i in range(n):
                a=j*(n+1)+i
                b,c,d=a+1,a+n+2,a+n+1
                for tri in ((a,c,b),(a,d,c)) if reverse else ((a,b,c),(a,c,d)):
                    p,q,r=map(points.__getitem__,tri)
                    normal=cross(sub(q,p),sub(r,p))
                    area=.5*sqrt(dot(normal,normal))
                    if area<1e-8:raise ValueError(('zero area',self.part,feature,i,j,p))
                    self.small=min(self.small,area)
                    for k in tri:normals[k]=add(normals[k],normal)
                    faces.append((tri,normal))
        normals=list(map(unit,normals))
        base=len(self.rows)//16
        # Split a rare sharp corner of a torn return. Never reverse all
        # the normals on a panel to hide a folded edge.
        for tri,normal in faces:
            if dot(normal,add(add(normals[tri[0]],normals[tri[1]]),normals[tri[2]]))<=0:
                k=base+len(points)
                self.draw.extend((k,k+1,k+2))
                points.extend([points[i] for i in tri])
                normals.extend([unit(normal)]*3)
                self.hard+=1
            else:
                self.draw.extend((base+tri[0],base+tri[1],base+tri[2]))
        rgb=pigment(mat)
        self.patches.append((base,len(points),mat,feature))
        for p,norm in zip(points,normals):
            x,y,z=p
            tarnish=.49*sin(x*.123+z*.094+self.part)+.29*cos(.353*y+z*.177-x*.163)+.22*sin(.716*y+.227*z+cos(x*.43))
            worn=(.091 if feature==3 else .164)*tarnish
            c=(rgb[0]*(1-worn),rgb[1]*(1-.79*worn),rgb[2]*(1-.62*worn))
            u=z/64 if self.part==30 else 0
            v=phase(p) if callable(phase) else phase
            self.rows.extend((*p,mat[0],*norm,mat[2]+.067*tarnish,*c,0.,feature,u,v,self.part))

    def shell(self, layout, n, m, metal=IRON, thick=1.2, reverse=False, feature=1, rim=ABRADE, inside=UNDER):
        self.grid(lambda u,v:layout(u,v,0),n,m,metal,feature,reverse)
        self.grid(lambda u,v:layout(u,v,-thick),n,m,inside,2,not reverse)
        # Relative to the outer wall the low returns run backwards on
        # one aisle and forwards on the other.
        for fixed in (0,1):
            self.grid(lambda v,r:layout(fixed,v,-r*thick),m,1,rim,3,reverse!=(fixed==1))
            self.grid(lambda u,r:layout(u,fixed,-r*thick),n,1,rim,3,reverse!=(fixed==0))

    def roll(self, curve, width, mat=BRASS, steps=20, sides=6, feature=4, phase=0):
        line=[curve(i/steps) for i in range(steps+1)]
        frame=[]
        for i,p in enumerate(line):
            v=unit(sub(line[min(i+1,steps)],line[max(i-1,0)]))
            a=frame[-1][0] if i else unit(cross(v,(0,0,1) if abs(v[2])<.89 else (0,1,0)))
            a=unit(sub(a,mul(v,dot(a,v))))
            frame.append((a,cross(v,a)))
        def tube(u,t):
            k=round(t*steps)
            a,b=frame[k]
            r=width(t) if callable(width) else width
            return add(line[k],add(mul(a,r*cos(TAU*u)),mul(b,r*sin(TAU*u))))
        self.grid(tube,sides,steps,mat,feature,phase=phase)

    def stud(self, centre, normal, r=.82, mat=BRASS, n=9, height=.53):
        v=unit(normal)
        a=unit(cross(v,(0,0,1) if abs(v[2])<.89 else (0,1,0)))
        b=cross(v,a)
        def cap(u,t):
            q=round(t*3)
            radial=(.94,1,.74,.14)[q]*r
            z=(-.43,.12,.74,1.)[q]*r*height
            return add(centre,add(mul(v,z),add(mul(a,radial*cos(u*TAU)),mul(b,radial*sin(u*TAU)))))
        self.grid(cap,n,3,mat,4)

    def relief(self,f,u0,v0,u1,v1,thickness,mat=BRASS,n=14,bend=0,h=.12):
        def route(t):
            return f(u0+(u1-u0)*t+bend*sin(pi*t),v0+(v1-v0)*t,h)
        self.roll(route,thickness,mat,n,5)

    def rosette(self,point,normal,size=1.0):
        n=unit(normal)
        a=unit(cross(n,(0,0,1) if abs(n[2])<.89 else (0,1,0)))
        b=cross(n,a)
        def trace(t):
            r=size*(1.69+.52*cos(4*t*TAU))
            return add(point,add(mul(n,.22*size),add(mul(a,r*cos(TAU*t)),mul(b,r*sin(TAU*t)))))
        self.roll(trace,.26*size,BRONZE,24,5)
        self.stud(point,normal,.89*size,GOLD)

    def fracture(self, f, u, v, end, width=.21):
        def line(t):
            x=u+.014*sin(t*11)+.006*cos(t*44)+.022*t
            return f(x,v+(end-v)*t,.112)
        self.roll(line,lambda t:width*(1.04-.92*t),UNDER,14,5)

    def save(self,path):
        if sys.byteorder!='little' or self.rows.itemsize!=4 or self.draw.itemsize!=4:
            raise RuntimeError('Binary surface requires little-endian float32 and uint32')
        nv,ni=len(self.rows)//16,len(self.draw)
        if set(self.draw)!=set(range(nv)): raise ValueError('unreferenced corner')
        if set(row[0] for row in self.names)!=set(range(31)):raise ValueError('missing casting')
        if not all(map(isfinite,self.rows)):raise ValueError('nonfinite')
        crc=zlib.crc32(self.draw,zlib.crc32(self.rows))
        path.parent.mkdir(exist_ok=True,parents=True)
        with path.open('wb') as f:
            f.write(struct.pack('<4sIII',b'EFF1',nv,ni,crc))
            self.rows.tofile(f)
            self.draw.tofile(f)
        print('EFF1',nv,'vertices',ni//3,'triangles','min area',self.small,'sharp corners',self.hard,
              'CRC %08x'%crc)
        print(hashlib.sha256(path.read_bytes()).hexdigest())
        for start,end in zip(self.counts,self.counts[1:]+[('',nv,ni//3)]):
            print('%26s %6d %7d'%(start[0],end[1]-start[1],end[2]-start[2]))


def cuirass(g):
    g.joint(0,'Hip yoke',(0,0,170))
    # A rolled hoop remains empty on the inside. Its front two returns
    # part above the hip sockets, leaving room for a deeply flexed thigh.
    def yoke(u,v,d):
        a=.19+u*(TAU-.38)
        low=4+5*cos(a)+5*cos(a*2)
        h=low+(21-low)*v-3*sin(a*2)
        k=1+.018*cos(8*a)
        return ((22+2*v+d)*cos(a)*k,(33-3*v+d)*sin(a)*k,h)
    g.shell(yoke,52,6,SMOKE,2,rim=BRONZE)
    for v,c,w in ((.08,ABRADE,.6),(.73,BRONZE,.65),(.89,BRASS,.21)):
        g.roll(lambda u:yoke(u,v,.2),w,c,54,6)
    for i in range(17):
        p=yoke((i+.5)/17,.4,0)
        g.stud(p,(p[0],p[1],0),.79,ABRADE)
    for sign in (-1,1):
        side=sign>0
        g.joint(1+int(side),'Ribs raised' if not side else 'Ribs fallen',(0,0,238))
        def plate(u,v,h):
            # The diagonal break is open all the way to the rear seam.
            rim=.295+.13*sin(1.4+v*3.1)+.094*sign*cos(v*3.4)+.047*sin(16*v+.4)
            rim+=.11*bell(v-.33,.043)*(1+.75*sign)
            end=pi-.1-.25*bell(v-.71,.19)
            a=rim+u*(end-rim)
            low=-37+9*sin(u*pi)+sign*(2.8-4*u)-3.6*bell(u-.05,.09)+1.17*sin(TAU*u*4)
            top=24+12*sin(pi*u)**2-5*bell(u-.39,.12)+6*bell(u-.08,.09)+1.5*sin(19*u)
            z=low+(top-low)*v
            bow=sin(v*pi*.92)
            x=19.5+8.7*bow+4.8*v
            y=23+17*v+4.9*bow
            # Broad die-pressed flutes draw the eye up from the break.
            relief=.65*cos(a*10-1.9*v)*(.5+.5*sin(pi*v))+.37*sin(13*a+3*v)
            relief+=1.84*bell(u-.078-.077*v,.063)
            relief-=2.5*bell(u-.296,.089)*bell(v-.335,.133)
            relief-=2.17*bell(u-.49,.119)*bell(v-.774,.123)
            relief+=.475*bell(v-.919,.033)-.31*bell(v-.07,.033)
            return ((x+h+relief)*cos(a)-2.5*(1-v),sign*(y+h+relief)*sin(a),z)
        g.shell(plate,56,30,IRON if sign<0 else BLUE,1.4,sign<0,rim=BRONZE)
        # A worn ivory fillet meets the fork of a single pointed arch.
        for u,w,c in ((.018,.83,ABRADE),(.057,.48,BRONZE),(.078,.32,GOLD)):
            g.relief(plate,u,.008,u,.988,w,c,29)
        for v,c,w in ((.031,BRONZE,.56),(.925,BRASS,.48)):
            g.roll(lambda u:plate(u,v,.15),w,c,45,6)
        for i in range(2):
            base=.106+i*.052
            g.relief(plate,base,.027,.326+i*.114,.853,
                     lambda t:.13+(.76 if i==0 else .38)*sin(t*pi),BONE if i==0 else BRASS,25,-.055)
            g.relief(plate,base+.009,.073,.261+i*.062,.859,
                     lambda t:.087+.31*sin(t*pi),BRONZE,23,.067)
        for i in range(4):
            x=.55+.102*i
            g.relief(plate,x,.08,x+.035,.85,lambda t:.19+.42*sin(pi*t),SMOKE if i%2 else ABRADE,19,.035)
        for i in range(8):
            u=.093+.106*i
            p=plate(u,.86,.07)
            g.stud(p,(p[0],p[1],2),.71,ABRADE if i%3 else BRASS)
        for i in range(4):
            p=plate(.026,.13+i*.195,.4)
            g.stud(p,(p[0],p[1],.3),.65,SMOKE)
        g.fracture(plate,.36,.012,.278)
        g.fracture(plate,.19,.992,.749,.26)
        # Riveted tabs step outward from the chest to the web eyelets.
        p=(24,-21,25) if sign<0 else (23,20,-22)
        home=plate(.096,.925 if sign<0 else .26,-1)
        g.roll(lambda t:mix(home,p,t),lambda t:3.81-.53*t,SMOKE,4,11)
        g.rosette(add(p,(1.34,0,0)),(1,sign*.17,0),1.63)
        g.stud(add(p,(.5,0,0)),(1,sign*.17,0),2.1,BRONZE,height=1.0)
        # One dished rib below the high gap. Cut the inner face back.
        def rib(u,v,h):
            a=.34+2.38*u
            y=26.7+4.4*v
            z=-47+11*v+8*sin(u*pi)+2*sin(9*u)
            return ((20+v*3+h)*cos(a)-2,sign*(y+h)*sin(a),z)
        g.shell(rib,24,4,SMOKE,1,sign<0,rim=BRASS)
        g.roll(lambda t:rib(t,.19,.1),.42,BRASS,24)
    g.joint(4,'Open collar',(0,0,279))
    def collar(u,v,h):
        a=.82+.08*sin(v*9)+u*(TAU-1.64)
        r=19.7-5.4*v+1.6*bell(v-.96,.16)+h+1.4*cos(5*a)
        return (r*cos(a),(r+3.5)*sin(a),-8+(10.5-6.2*cos(a))*v-2.5*cos(a)-3*v*sin(4*a))
    g.shell(collar,48,9,BLUE,1.4,rim=BRONZE)
    g.roll(lambda t:collar(t,.92,.26),.86,BRASS,48)
    g.roll(lambda t:collar(t,.799,.06),.31,GOLD,48,5)
    for i in range(11):
        p=collar((i+.3)/11,.386,.11)
        g.stud(p,(p[0],p[1],0),.94,ABRADE)

def helm(g):
    g.joint(3,'The vacant helm',(0,0,318))
    # A single face opening, without eyes or a slit. The cheek turns
    # inward around its own black interior. A much narrower opening
    # pierces the rear so daylight can cross the helmet from behind.
    for sign in (-1,1):
        def hood(u,v,h):
            throat=shape(v,(0,1.17),(.16,.927),(.36,1.04),(.55,.893),(.664,.54),(.753,.086),(1,.047))
            throat+=.031*sin(17*v+.84*sign)*(1-v)
            # One cheek is gone below a broken line, where two rivet
            # holes and a folded return have pulled through the soft edge.
            if sign>0:
                throat+=(1-u)*(.323+.11*sin(24*v)+.036*cos(43*v))*bell(v-.197,.117)
                throat+=(1-u)*.097*bell(v-.314,.044)
            else:
                throat-=.128*bell(v-.484,.077)
                throat+=.11*bell(v-.46,.041)
            rear=pi-.095-.112*bell(v-.39,.18)
            a=throat+(rear-throat)*u
            depth=shape(v,(0,13.4),(.19,18.5),(.516,22.8),(.698,22.1),(.864,15.6),(1,4.8))
            width=shape(v,(0,11.1),(.31,17.1),(.51,18.53),(.713,17.27),(.903,11.1),(1,3.2))
            flute=.58*cos(8*a-1.4*v)*sin(pi*v)
            dent=-1.39*bell(u-.718,.097)*bell(v-.596,.16)
            dent+=.92*bell(u-.077-.19*v,.051)
            dent-=.84*bell(u-.526,.255)*bell(v-.492+.114*sin(u*6),.069)
            d=h+flute+dent+.128*cos(31*a+7.2*v)*sin(pi*v)
            z=-24.5+54*v+6.5*(u-.5)*(1-v)+sign*(1-v)*1.1*cos(u*6)
            if sign>0:z+=(4.91*bell(u-.036,.208)-.84*sin(u*19))*bell(v,.327)
            else:z-=1.54*bell(v-.17,.197)*cos(8.31*u)
            return ((depth+d)*cos(a)-8.4*v**2-1.2*sin(7*v),
                    sign*(width+d)*sin(a),z)
        g.shell(hood,42,46,IRON,1.33,sign<0,rim=ABRADE)
        # Soot-black cheek returns have a polished interior lip.
        for u,w,c in ((.002,.73,ABRADE),(.031,.39,BRONZE),(.061,.24,GOLD),(.982,.56,SMOKE)):
            g.relief(hood,u,.025,u,.976,w,c,35)
        g.roll(lambda t:hood(t,.036,.1),.5,BRASS,26,6)
        for i in range(3):
            a=.15+.22*i
            g.relief(hood,a,.094,.205+.164*i,.94,lambda t:.12+.43*sin(t*pi),
                     BONE if i==0 else BLUE,28,.076-.026*i)
        for i in range(4):
            p=hood(.086,.16+.125*i,.13)
            if i<=1 and sign>0:
                g.stud(p,(p[0],p[1],-.2),.87,UNDER)
                g.stud(add(p,(.39,.39,0)),(p[0],p[1],-.2),.308,SMOKE)
            else:g.stud(p,(p[0],p[1],-.2),.49,BRASS)
        # Stepped inner surround. Keep the dark opening uninterrupted.
        def lip(u,v,h):
            p=hood(.001+.033*u,.014+.92*v,-1.28)
            n=unit((p[0]+3,p[1],.89))
            r=.071+(1.17+.41*sin(1.87*u))*u+h
            return add(p,mul(n,-r))
        g.shell(lip,4,39,SMOKE,.51,sign>0,rim=BRONZE)
        g.roll(lambda t:lip(.85,t,.06),.182,ABRADE,38,6)
        # Nested lancet relief curves behind the temples.
        for j in range(3):
            a=.499+j*.123
            z=.19+.05*sin(3*j)
            top=.667-.081*j
            for turn in (-1,1):
                def spine(t):
                    return hood(a+turn*.049*sin(pi*t)**.458,z+(top-z)*t,.149)
                g.roll(spine,lambda t:.136+.235*sin(pi*t)**1.7,BRONZE,16,5)
            g.relief(hood,a,z+.04,a,top-.051,lambda t:.017+.38*sin(pi*t),SMOKE,14,.01*(-1)**j)
        p=hood(.378,.455,.08)
        g.rosette(p,(p[0]+4,p[1],2.5),1.55)
        # A wrought line sweeps up behind the temple and doubles back.
        g.relief(hood,.404,.534,.416,.845,.39,BRASS,15,.126)
        g.relief(hood,.398,.543,.416,.833,.16,BRONZE,16,.026)
        g.fracture(hood,.652,.021,.26,.197)
        if sign>0:g.fracture(hood,.325,.972,.742,.24)
        # A swept brow in two leaves. Its broken left end stays open.
        def brow(u,v,h):
            chip=sign>0
            diag=.676+.084*v-.211*u+u*.047*sin(u*5)
            d=1.26+1.62*(1-u)*(1-v)+h
            if chip:
                diag+=.034*bell(u-.622,.068)*(1-v)
                d-=.466*bell(u-.423,.078)
            return hood(u*(.575 if not chip else .362+.008*sin(v*7)),diag,d)
        g.shell(brow,22,5,BLUE,.85,sign<0,rim=BRASS)
        g.roll(lambda t:brow(t,.138,.14),.42,ABRADE,24)
        # Broken white lines meet in a three-leaf figure across the brow.
        for i in range(3):
            left=.018+i*.21
            g.relief(brow,left,.224,left+.174,.234,.147,BONE,13,-.027)
            g.relief(brow,left+.029,.314,left+.168,.33,.115,BRONZE,12,.032)
    # Folded ridge fits close to the hollow crown.
    def spine(u,v,h):
        line=bez((10,0,14),(5,0,36),(-14,0,37),(-23,0,12))
        p=line(v)
        sweep=unit(sub(line(min(1,v+.003)),line(max(0,v-.003))))
        n=unit(cross((0,1,0),sweep))
        return add(p,add((0,(u-.5)*(3.17+3*sin(pi*v)),0),
                         mul(n,.29+2.3*sin(pi*u)+h)))
    g.shell(spine,9,23,BLUE,1.26,True,rim=BRONZE)
    for u in (.045,.516,.947):
        g.roll(lambda t:spine(u,t,.02),.23,BRASS if u<.25 or u>.72 else ABRADE,26,6)


def shoulder(g,side):
    s=2*side-1
    place=(0,46*s,267 if side else 272)
    g.joint(5+side,'High shoulder' if not side else 'Dropped shoulder',place)
    # A 25 cm spherical front is shared with the narrow contact test.
    # Rearward the cap narrows and has irregular cut-outs over the hinge.
    R=19.6 if side else 25
    def dome(u,v,h):
        a=-pi+u*TAU
        low=-.404-.24*sin(a*2)**2-.09*cos(5*a)
        e=low+(1.52-low)*v
        back=max(0.,-cos(a))
        off=smooth((.872-cos(e)*cos(a))/.43)
        flute=(1.44*cos(9*a-1.9*v)+.73*sin(4*a+v))*(1-.69*smooth((v-.877)/.123))
        r=R+h-2.9*back+off*(flute+3.6*bell(a-s*1.88,.44))
        hunch=off*((1.43*sin(3*a)+2.92*back)*(1-.84*smooth((v-.846)/.154))-3.3)
        return r*cos(a)*cos(e),(1+.11*off)*r*sin(a)*cos(e),r*sin(e)+hunch
    g.shell(dome,48,18,BLUE if side else IRON,1.34,feature=1 if side else 10,rim=BRONZE)
    g.stud((0,0,R-2.79),(0,0,1),1.34,SMOKE)
    for v,w,c in ((.027,.71,BRASS),(.063,.33,BRONZE),(.109,.21,GOLD)):
        g.roll(lambda u:dome(u,v,.1),w,c,51)
    for i in range(13):
        t=.017+i/13
        p=dome(t,.175,.05)
        g.stud(p,p,.724,ABRADE if i%3 else BRASS)
    for i in range(6):
        f=.22+.109*i
        g.relief(dome,f,.24,f-.11*s,.94,
                 lambda t:.16+.34*sin(pi*t),BRONZE if i==2 else SMOKE,21,.07*s)
    g.fracture(dome,.614,.037,.49,.139)
    # Two overlapping, open wing plates over the outboard side.
    for j in range(2):
        def lappet(u,v,h):
            a=.43+2.36*u
            r=R-1.2-2*j+1.21*v+h+2.13*cos(a*5)
            z=-26-8*j+14*v+7*(2*u-1)**2+4*cos(8*u+.6)+4*cos(a*3)
            return r*cos(a),s*r*sin(a),z
        g.shell(lappet,26,5,IRON if j else BLUE,1.05,s<0,rim=BRONZE)
        g.roll(lambda t:lappet(t,.117,.11),.41,BRASS if j else ABRADE,26)
    if side:return
    # A broken lancet. Two deep flanges on the high side meet over
    # a broad opening. The relief below it has three missing sections.
    g.joint(29,'Broken flying buttress',(-7,-65,283))
    def lancet(p0,p1,p2,p3,radius,split):
        line=bez(p0,p1,p2,p3)
        def rib(u,v,h):
            if split:
                v=v*(.702+(.045*cos(TAU*3*u)+.065*sin(TAU*2*u)+.028*sin(TAU*5*u))*v**6)
            else:v=v*(.933+(.032*cos(TAU*3*u)+.021*sin(TAU*2*u))*v**6)
            p=line(v)
            tangent=unit(sub(line(min(1,v+.003)),line(max(0,v-.003))))
            normal=unit(cross(tangent,(.71,-.48,.13)))
            outward=cross(tangent,normal)
            flute=.939+.114*cos(6*TAU*u)
            r=radius*(1-.41*v+.24*bell(v-.78,.09))*flute+h
            return add(p,add(mul(normal,r*cos(TAU*u)),mul(outward,r*1.09*sin(TAU*u))))
        g.shell(rib,18,23,BLUE,1.11,rim=BRONZE)
        for u,c,w in ((0,BRASS,.48),(.168,ABRADE,.33),(.666,BRONZE,.49)):
            g.roll(lambda t:rib(u,t,.09),w,c,23,5)
        for v in (.138,.777):
            g.roll(lambda t:rib(t,v,.2),.81,BRONZE,19,5)
    lancet((14,4,-7),(23,9,36),(11,-14,56),(-18,-47,59),7.9,False)
    lancet((-9,-2,-9),(-24,-16,6),(-35,-45,36),(-21,-46,58),8.9,True)
    arc=bez((8,2,-4),(-7,-9,28),(-16,-42,33),(-18,-37,38))
    g.roll(arc,lambda t:1.62+.76*cos(pi*t),BRONZE,24,9)
    g.roll(lambda t:add(arc(t),(1.54,-.34,0)),.49,GOLD,24,5)
    def apron(u,v,h):
        a=(u-.5)*2.76
        low=-29+9*cos(a)-6*sin(a*2)
        top=16-13*u+19*(1-u)**3+1.21*sin(27*u)+2.2*cos(13*u)
        z=low+(top-low)*v
        q=14+4*v+1.89*cos(a*6)+h
        return (1.77*q*sin(a)-11*v,9-q*cos(a)-7*v,z)
    g.shell(apron,36,12,IRON,1.28,rim=BRASS)
    for a in (.077,.192,.35,.59,.744,.918):
        g.relief(apron,a,.075,.41+.79*(a-.41),.923,
                 lambda t:.27+1.17*sin(pi*t),BONE if a==.59 else BRONZE,17)
    for v in (.069,.947):
        g.roll(lambda t:apron(t,v,.24),.7,BRASS,39)
    for i in range(6):
        p=apron(.087+.163*i,.17,.45)
        g.stud(p,(p[0],p[1]-9,0),.93,ABRADE)
    for i in range(3):
        line=bez((-12+7*i,-8,-12),(-27+6*i,-13,6),(-37+4*i,-29,11),(-28+6*i,-36,20+5*i))
        g.roll(line,lambda t:3.31-1.22*t,BLUE,14,10)
        g.roll(lambda t:add(line(t),(.71,-1.9,0)),.46,BRASS,16,5)

def long_shell(g,rad,axis,kind,sign):
    # Unequal lengths, articulated bands, a hollow palm-side seam.
    thigh=kind=='thigh'
    shank=kind=='shank'
    arm=kind=='arm'
    calve=thigh or shank
    depth=axis[1]-axis[0]
    def plate(u,v,h):
        a=(-pi+.334+.064*sin(7*v))+(TAU-.668-.11*sin(v*7))*u
        rear=abs(a)/pi
        z=axis[0]+depth*v+(.8*cos(a*3)+1.3*sign*sin(a))*(2*v-1)
        z+=(-6 if thigh else 4.35)*cos(a)*(1-v)+4.21*rear*v+2.91*sign*sin(3*a+v)
        swell=(1-v)*rad[0]+v*rad[1]+rad[2]*sin(pi*(v**.89))+3.3*bell(v-.722,.182)-1.62*bell(v-.23,.144)
        k=1+.069*cos(9*a+1.2*v)+.042*cos(4*a+v)
        sharp=2.83*bell(a-.04,.21) if calve else 2.39*bell(a,.293)
        cut=-.69*bell(u-.327,.057)*bell(v-.61,.23)
        if sign>0 and arm:cut-=1.39*bell(v-.325,.127)*bell(u-.631,.133)
        if sign<0 and shank:cut-=1.14*bell(v-.529,.15)*bell(u-.256,.084)
        r=k*swell+h+sharp+cut+.212*sin(17*a+4.7*v)*sin(pi*v)
        if shank and sign>0:
            r-=3.78*max(0,cos(a))**3*bell(v-.727,.285)
        return (r*cos(a),r*sin(a)*(.83 if calve else .93),z)
    g.shell(plate,36,16,IRON if shank or arm else BLUE,1.15 if calve else .86,rim=BRONZE)
    for v,c,w in ((.04,ABRADE,.53),(.102,BRONZE,.21),(.943,BRASS,.418)):
        g.roll(lambda t:plate(t,v,.1),w,c,36,5)
    for j in (-1,0,1):
        a=.5+.115*j
        g.relief(plate,a,.074,.503+j*.18,.919,
                 lambda t:.089+(.514 if j==0 else .277)*sin(pi*t),
                 BONE if shank and j==0 else ABRADE if j else BRASS,19,j*.033)
    for u in (.124,.866):
        for v in (.17,.45,.756):
            p=plate(u,v,.063)
            g.stud(p,(p[0],p[1],0),.673,BRASS)
    g.fracture(plate,.38,.017,.33)
    if shank or not calve:
        def overlap(u,v,h):
            return plate(.148+u*.694,.774+.112*v-.073*cos(pi*2*u),1.02+h)
        g.shell(overlap,24,4,SMOKE,.806,rim=ABRADE)

def arms(g,side):
    s=side*2-1
    root=7+6*side
    g.joint(root,'Upper arm '+str(side),(0,46*s,267 if side else 272))
    long_shell(g,(10.6,13.1,1.9),(-66,-19),'arm',s)
    # Recurved cup on the exposed elbow, carried from the lower member.
    g.joint(root+1,'Forearm '+str(side),(0,46*s,190 if side else 195))
    long_shell(g,(7.65,11.4,1.72),(-61,-15),'lower',s)
    def elbow(u,v,h):
        a=(u-.5)*3.9
        b=(v-.45)*2.3
        r=12.6+h+1.44*cos(6*a)+1.2*sin(3*a+v)
        fin=4.7*bell(a,.38)*sin(pi*v)
        return ((r+fin)*cos(a)*cos(b),1.15*r*sin(a)*cos(b),r*sin(b)+3.1*cos(a*2)+5*(u-.5))
    g.shell(elbow,22,8,BLUE,1,rim=BRONZE)
    g.roll(lambda t:elbow(t,.13,.17),.445,BRASS,23)
    for u in (.24,.5,.76):
        g.relief(elbow,u,.17,u,.82,.4,BRONZE,14)
    g.rosette(elbow(.464,.544,.41),(1,0,.21),1.4)

def hands(g,side):
    s=side*2-1
    root=9+6*side
    x,y,z=0,46*s,117 if side else 122
    # Empty sleeve opens onto a hollow palm. Leave the sides cut back.
    g.joint(root,'Open gauntlet '+str(side),(x,y,z))
    def cuff(u,v,h):
        a=(u-.5)*4.33
        r=9.7+3.5*(1-v)**2+h
        return (.68*r*cos(a),r*sin(a),-11+15*v+1.77*cos(2*a)*(1-v))
    g.shell(cuff,24,6,BLUE,.92,rim=BRASS)
    g.roll(lambda t:cuff(t,.114,.1),.45,BRASS,26)
    def palm(u,v,h):
        a=(u-.5)*4.94
        r=6.1+h+.27*cos(a*9)*sin(v*pi)
        return (r*cos(a), (9.7+1.4*sin(pi*v)+h)*sin(a),1.3+14.8*v+.54*cos(a*5))
    g.shell(palm,29,10,IRON,.93,rim=ABRADE)
    g.roll(lambda t:palm(t,.824,.083),.341,BRONZE,24)
    for j in range(4):
        a=.29+j*.137
        g.relief(palm,.5+(a-.5)*.68,.1,a,.787,lambda t:.13+.28*sin(t*pi),ABRADE,12)
        p=palm(a,.907,.147)
        g.stud(p,(p[0],p[1],0),.705,BRASS)
    # Two bars supporting the hollow back. A small flat worn sole bears
    # the floor load rather than the rim of a fingertip.
    for i in range(2):
        def bar(u,v,h):
            r=(2*u-1)
            return (-8+.077*r*r-h,8.2*r,3.4+7.6*i+v*2.86)
        g.shell(bar,12,3,SMOKE,2.79,True,feature=10,rim=ABRADE)
    for row in (0,1):
        g.joint(root+1+row,'Knuckles %d.%d'%(side,row),(x,y,z+16+9*row))
        for i in range(4):
            if side and i==2 and row:continue
            # A missing ring finger leaves a short, broken socket.
            broken=side and i==2
            length=(4.1 if broken else 7.8) if not row else (8.03,10.27,9.25,6.83)[i]
            loc=s*(7.56-5.04*i)
            def cap(u,v,h):
                a=(u-.5)*(5.17 if not row else 5.44)
                r=(2.23+.17*cos(i*1.4))*(1-(.27 if row else .071)*v)+h+.235*bell(v-.139,.102)
                jag=1.14*sin(a*4.7+2)*v**3 if broken else 0
                z=.28+length*v+jag
                return (1.11*r*cos(a)-1.18*v*row-.24*row,loc+r*sin(a)+.086*loc*(row+v),z)
            g.shell(cap,13,6,IRON if not row else BLUE,.51,feature=9,rim=BRONZE if not broken else ABRADE)
            g.roll(lambda t:cap(t,.203,.046),.203,BRASS,13,5,feature=9)
            if not broken and row:
                g.relief(cap,.5,.29,.51,.92,.15,ABRADE,8)
    g.joint(root+3,'Thumb '+str(side),(x,y+7.6*s,z+7))
    for n in range(2):
        def thumb(u,v,h):
            a=(u-.5)*5.31
            r=2.813-.46*n-.211*v+h
            return r*cos(a)-.37*(n+v),s*3.62*(n+v)+r*sin(a),6.2*n+5.88*v
        g.shell(thumb,15,6,BLUE,.644,feature=9,rim=ABRADE)
        g.roll(lambda t:thumb(t,.14,.14),.247,BRONZE,16,5,feature=9)


def legs(g,side):
    s=side*2-1
    base=19+3*side
    g.joint(base,'Thigh '+str(side),(0,21*s,170))
    long_shell(g,(13.3,15.93,1.62),(-62.4,-11),'thigh',s)
    g.joint(base+1,'Shin '+str(side),(0,21*s,92))
    long_shell(g,(8.55,11.38,1.16),(-69,-12.27),'shank',s)
    g.joint(25+side,'Sliding knee '+str(side),(0,21*s,92))
    def bowl(u,v,h):
        a=(u-.5)*4.3
        b=(v-.5)*2.56
        r=14.57+h+3.9*bell(a,.21)*v+1.37*v*sin(5*a)
        return r*cos(a)*cos(b),r*sin(a)*cos(b),r*sin(b)+8*v*v*cos(a)
    g.shell(bowl,24,12,BLUE,1.03,feature=11,rim=BRONZE)
    g.roll(lambda u:bowl(u,.877,.09),.55,BRASS,21)
    for j in (-1,1):
        g.relief(bowl,.5,.288,.5+.202*j,.84,
                 lambda t:.14+.39*sin(t*pi),BRONZE,14,.037*j)
    g.stud(bowl(.5,.68,.21),(1,0,.25),1.4,ABRADE)
    # A shoe on the kneeling side takes compression on a short, flat
    # patch. This cut normal is fitted to the opening hinge.
    if side:
        def shoe(u,v,h):
            r=16.38723+h
            q=9.6*(v-.5)
            return (.66202925*r+.749478*q,13*(u-.5),-.749478*r+.66202925*q)
        g.shell(shoe,10,4,ABRADE,2.73,feature=10,rim=SMOKE)

def boots(g,side):
    s=side*2-1
    for tip in (0,1):
        index=27+side if tip else 21+side*3
        g.joint(index,('Articulated toe ' if tip else 'Boot ')+str(side),(16*tip,s*21,0 if tip else 14))
        base=0 if tip else -14
        def width(t):
            if tip:return 11.93-5.19*t**2
            return 8.74+3*t+.67*sin(3*t)
        def length(t):
            if tip:return .42+21.67*t
            return -14.12+29.91*t
        def sole(u,v,h):
            f=u*2-1
            x=length(v)
            return (x-(v*5.26 if tip else -(1-v)*4.17)*f*f,width(v)*f,base-h)
        g.shell(sole,10,11,SMOKE,3.22,feature=5,rim=BRONZE,inside=SMOKE)
        def shoe(u,v,h):
            a=(u-.5)*pi
            z=(12.36-8.14*v if tip else 10.07+10.83*sin(pi*v)**.7+2.3*v)
            x=length(v)-(v*5.26 if tip else -(1-v)*4.17)*sin(a)**2
            return (x,(width(v)+h)*sin(a),base+2.92+(z+h)*cos(a))
        g.shell(shoe,23,12,BLUE,1.04,True,rim=ABRADE)
        for n in range(3):
            v=.136+.283*n
            g.roll(lambda t:shoe(t,v,.08),.41,BRONZE if n==0 else ABRADE,24,5)
            for u in (.146,.869):
                p=shoe(u,v+.113,.06)
                g.stud(p,(0,p[1],p[2]-base),.604,BRASS)
        for u in (.334,.657):
            g.relief(shoe,u,.06,u+.05*s,.935,.326,ABRADE if tip else BRASS,16)
        # Turn down a folded front and rear edge. Keep the ankle throat open.
        v=1 if tip else 0
        def end(u,w,h):
            a=(u-.5)*pi
            p=shoe(u,v,0)
            return (p[0]+(h if tip else -h),p[1],base+2.29+(p[2]-base-2.29)*w)
        g.shell(end,22,4,IRON,.674,not tip,rim=BRONZE)

def web(g):
    # x points out of the chest, y crosses the web and z runs along it.
    # Each stitch crosses 2 cm of material between the attachment rows.
    g.joint(30,'Straps and saddle stitches',(26,-17,213))
    for strip in (0,1):
        y0,y1=(.057,2.5) if strip else (-6.7,.022)
        def panel(u,v,h):
            y=y0+(y1-y0)*u
            x=(.448 if strip else .29)+h+.074*sin(9*v+2.3*u)+.13*sin(pi*u)**2
            x+=.157*bell(u-.926,.071)+.097*bell(u-.081,.054)
            return (x,y,64*v)
        thickness=.095 if strip else .441
        f=7 if strip else 6
        mat=SILK if strip else HIDE
        g.grid(lambda u,v:panel(u,v,0),8,67,mat,f,phase=strip)
        g.grid(lambda u,v:panel(u,v,-thickness),8,67,mat,f,True,strip)
        for i in [0,1]:
            g.grid(lambda u,v:panel(i,u,-thickness*v),67,1,mat,f,bool(i),strip)
            g.grid(lambda u,v:panel(u,i,-thickness*v),8,1,mat,f,not i,strip)
    for i in range(79):
        z=.37+.793*i
        sign=1 if i%2 else -1
        curve=bez((.12,-sign,z),(.827,-.911*sign,z+.246),
                  (.876,.825*sign,z+.445),(.17,sign,z+.647))
        g.roll(curve,.068 if i%7 else .075,THREAD,6,5,feature=8,
               phase=lambda p:max(0.,min(1.,.5+.5*p[1])))

def build():
    g=Foundry()
    cuirass(g)
    helm(g)
    for i in (0,1):
        shoulder(g,i)
        arms(g,i)
        hands(g,i)
        legs(g,i)
        boots(g,i)
    web(g)
    return g

def studio(g,path):
    """Optional native Blender inspection assembly. No pose keys or engine fallback."""
    import bpy
    from mathutils import Vector
    if not bpy.app.background or '--factory-startup' not in sys.argv:
        raise RuntimeError('Use Blender --background --factory-startup for the inspection assembly')
    if path.suffix.lower()!='.blend':
        raise ValueError('The inspection assembly needs a .blend path')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.name='Broken Pillar · casting inspection'
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    scene.unit_settings.length_unit='CENTIMETERS'
    scene['artist_note']='Rigid inspection pose. Gameplay uses the 30 links and suspended web in PillarRig.'
    mats=[]
    for name,metal in (('Blued iron',.71),('Worn brass',.82),('Vitreous inlay',.11),('Web and stitching',0.)):
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        nodes=mat.node_tree.nodes
        nodes.clear()
        colour=nodes.new('ShaderNodeAttribute')
        colour.attribute_name='Pigment'
        colour.location=(-430,110)
        rough=nodes.new('ShaderNodeAttribute')
        rough.attribute_name='Roughness'
        rough.location=(-430,-170)
        bsdf=nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Metallic'].default_value=metal
        end=nodes.new('ShaderNodeOutputMaterial')
        end.location=(328,0)
        connect=mat.node_tree.links.new
        connect(colour.outputs['Color'],bsdf.inputs['Base Color'])
        connect(rough.outputs['Fac'],bsdf.inputs['Roughness'])
        connect(bsdf.outputs['BSDF'],end.inputs['Surface'])
        mats.append(mat)
    rows=g.rows
    last=(None,None,None,len(rows)//16,len(g.draw))
    for record,next_record in zip(g.names,g.names[1:]+[last]):
        k,label,place,first,start=record
        stop=next_record[3]
        mesh=bpy.data.meshes.new(label)
        points=[tuple(rows[u:u+3]) for u in range(first*16,stop*16,16)]
        faces=[tuple(int(v)-first for v in g.draw[o:o+3]) for o in range(start,next_record[4],3)]
        mesh.from_pydata(points,[],faces)
        if mesh.validate(verbose=True):raise ValueError('Topology changed in '+label)
        mesh.update()
        colour=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
        for j in range(stop-first):
            u=16*(j+first)
            colour.data[j].color=(*rows[u+8:u+11],1.)
        for tag,index in (('Roughness',7),('Finish',3),('Feature',12),('Along',13),('Binding',14),('Joint',15)):
            data=mesh.attributes.new(name=tag,type='FLOAT',domain='POINT')
            data.data.foreach_set('value',rows[16*first+index:16*stop:16])
        for mat in mats:mesh.materials.append(mat)
        for f in mesh.polygons:
            f.material_index=int(rows[16*(first+f.vertices[0])+3])-63
            f.use_smooth=True
        mesh.normals_split_custom_set_from_vertices(
            [tuple(rows[u+4:u+7]) for u in range(first*16,stop*16,16)])
        obj=bpy.data.objects.new('%02d · %s'%(k,label),mesh)
        scene.collection.objects.link(obj)
        obj['effigy_link']=k
        obj.location=place
        # Separate the left and right hands in this neutral assembly.
        if 9<=k<=12 or 15<=k<=18:
            side=1 if k>=15 else -1
            origin=Vector((0,46*side,117 if side>0 else 122))
            obj.rotation_euler.x=pi
            obj.location=origin+obj.rotation_euler.to_matrix()@(Vector(place)-origin)
            if k in (12,18):obj.location.x-=1
        if k==30:
            a,b=Vector((24,-21,263)),Vector((23,20,216))
            z=(b-a).normalized()
            y=z.cross(Vector((1,0,0))).normalized()
            from mathutils import Matrix
            obj.location=a
            obj.rotation_euler=Matrix((y.cross(z),y,z)).transposed().to_euler()
            obj.scale.z=(b-a).length/64
    scene.world=bpy.data.worlds.new('Slate')
    scene.world.color=(.029,.038,.047)
    aim=Vector((0,0,168))
    def mount(name,data,where):
        o=bpy.data.objects.new(name,data)
        scene.collection.objects.link(o)
        o.location=where
        o.rotation_euler=(aim-o.location).to_track_quat('-Z','Y').to_euler()
        return o
    for label,where,energy,rgb in (
            ('Pane',(327,-141,410),860000,(.93,.84,.74)),
            ('Clerestory',(-172,293,351),1020000,(.57,.72,.96)),
            ('Bounce',(181,113,66),152000,(.82,.63,.53))):
        lamp=bpy.data.lights.new(label,'AREA')
        lamp.size=163.
        lamp.energy=energy
        lamp.color=rgb
        mount(label,lamp,where)
    cam=bpy.data.cameras.new('Inspection')
    cam.type='ORTHO'
    cam.ortho_scale=382
    cam.clip_end=4500
    scene.camera=mount('Inspection',cam,(682,-296,261))
    scene.render.resolution_percentage=100
    scene.render.resolution_x=1056
    scene.render.resolution_y=1520
    path.parent.mkdir(exist_ok=True,parents=True)
    result=bpy.ops.wm.save_as_mainfile(filepath=str(path.resolve()),compress=True)
    if 'FINISHED' not in result:raise OSError('Could not write '+str(path))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--surface',type=Path,default=Path('Art/Anatomy/Pillar/Effigy.orra'))
    parser.add_argument('--blend',type=Path,help='optional native Blender inspection scene')
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else None)
    g=build()
    g.save(args.surface)
    if args.blend:studio(g,args.blend)
if __name__=='__main__':
    main()
