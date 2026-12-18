#!/usr/bin/env python3
"""The Lost Ferry, Lily Quay. Build a deterministic OSS1 crossing.
Run python3 -B Art/orra_ferry.py Art/Anatomy/Ferry Art/Anatomy/Ferry/Crossing.orra
The three CC0 male cages supply the head and eyes only. No recorded pose,
materials or movement. The 30 joint placements agree with FerryRig.hpp.
"""
from math import sin,cos,tau,pi,sqrt,exp,atan2,hypot,isfinite
from pathlib import Path
import hashlib,json,struct,sys

if len(sys.argv)!=3:
    raise SystemExit(__doc__)
CAGES,OUTPUT=map(Path,sys.argv[1:])
INPUTS={
    'body':'12720298eeb03f79963c896ee3c199e28a4bdf54b30d670c72b6feb6a33b3928',
    'body.eye.L':'bb26110c31236b99d91d9447108a7e6795cf3b652915571d4b58322f89b0eed6',
    'body.eye.R':'aab475ecf31e27be519b8719947e41ad371d4cffdd5076358ef24299ae232ac0'
}
X,Y,Z=(1,0,0),(0,1,0),(0,0,1)
ink=(.025,.030,.032)
lampblack=(.044,.044,.045)
jet=(.038,.061,.066)
umber=(.104,.060,.038)
nut=(.179,.109,.063)
honey=(.399,.257,.117)
ivory=(.669,.539,.327)
ash=(.427,.40,.335)
gold=(.635,.376,.134)
brass=(.371,.212,.073)
brine=(.111,.223,.184)
salt=(.594,.59,.488)
red=(.212,.037,.026)
burgundy=(.149,.026,.029)
aubergine=(.091,.026,.031)
forest=(.053,.114,.107)
blue=(.052,.099,.118)
linen=(.244,.267,.222)
hide=(.284,.174,.101)
skin=(.324,.222,.155)
flush=(.339,.131,.079)
flesh=(.466,.302,.221)
grey=(.206,.217,.177)
deep=(.017,.114,.127)
foam=(.544,.711,.654)
edge=(.132,.339,.321)
def add(a,b):return (a[0]+b[0],a[1]+b[1],a[2]+b[2])
def sub(a,b):return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def mul(a,w):return (a[0]*w,a[1]*w,a[2]*w)
def mix(a,b,w):return add(a,mul(sub(b,a),w))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):
    length=sqrt(dot(a,a))
    if length<1e-10:raise ValueError(('Collapsed tangent',a,len(indices)))
    return mul(a,1/length)
def avg(ps):return tuple(sum(v)/len(v) for v in zip(*ps))
def sat(x):return min(1,max(0,x))
def ramp(a,b,x):
    v=sat((x-a)/(b-a))
    return v*v*(3-2*v)
def buzz(x):return .5+.5*sin(x)
def bell(x):return exp(-x*x)
def signed(x,p):return abs(x)**p*(1 if x>=0 else -1)
def curve(a,b,c,t):return mix(mix(a,b,t),mix(b,c,t),t)
def sample(points,t):
    # Shape-preserving smoothed interpolation between unequal stations.
    if t<=points[0][0]:return points[0][1:]
    for a,b in zip(points,points[1:]):
        if t<=b[0]:
            f=(t-a[0])/(b[0]-a[0])
            u=f*(.52+.48*f*(3-2*f))
            return tuple(x+(y-x)*u for x,y in zip(a[1:],b[1:]))
    return points[-1][1:]
def link(n):return n,n,0,0
def blend(a,b,f):return (a,b,sat(f),0)
def joints(z,*spans):
    key=spans[0]
    for k,h,w in spans[1:]:
        if z<h+w:return blend(key,k,ramp(h-w,h+w,z))
        key=k
    return link(key)
def trunk(p,t,a):
    return joints(p[2],1,(2,165,8),(3,186,13),(4,242,6),(5,258,4))
def noise(p,t,a):return buzz(2.11*p[0]+.93*p[1]+1.17*p[2]+.81*sin(5*a))
def dye(a,b,contrast=1):
    return lambda p,t,v:mix(a,b,contrast*(.4*buzz(.155*p[0]+.331*p[1]+.31*p[2])+.6*noise(p,t,v)))
def tagged(v,p,t,a):return v(p,t,a) if callable(v) else v
records=bytearray()
indices=[]
packet=struct.Struct('<16f')
def count():return len(records)//64
def put(p,n,m,c,r,tag,g=0.):
    if not all(isfinite(f) for f in (*p,*n,*c,*tag,r,g)):raise ValueError('Non-finite ferry surface')
    records.extend(packet.pack(*p,m,*n,r,*c,g,*tag))
def surface(rows,sides,fn,mat,col,rough,bone,shine=0.,caps=True):
    start=count()
    grid=[[fn(i/rows,tau*j/sides) for j in range(sides)] for i in range(rows+1)]
    tag=link(bone) if type(bone)==int else bone
    for i,row in enumerate(grid):
        t=i/rows
        for j,p in enumerate(row):
            a=tau*j/sides
            across=sub(row[(j+1)%sides],row[j-1])
            along=sub(grid[min(rows,i+1)][j],grid[max(0,i-1)][j])
            n=unit(cross(across,along))
            put(p,n,mat,tagged(col,p,t,a),tagged(rough,p,t,a),tagged(tag,p,t,a),tagged(shine,p,t,a))
            if i:
                v=start+(i-1)*sides+j
                w=start+(i-1)*sides+(j+1)%sides
                indices.extend((v,w,v+sides,w,w+sides,v+sides))
    if caps:
        for i,sign in ((0,-1),(rows,1)):
            k=count()
            p=avg(grid[i]);t=i/rows
            n=unit(sub(p,avg(grid[i-sign])))
            put(p,n,mat,tagged(col,p,t,0),tagged(rough,p,t,0),tagged(tag,p,t,0),tagged(shine,p,t,0))
            for j in range(sides):
                a=start+i*sides+j;b=start+i*sides+(j+1)%sides
                indices.extend((k,b,a) if i==0 else (k,a,b))
def cord(path,r,mat,col,bone,rows=12,sides=7,rough=.4,guide=Z,ratio=1,flat=1,shine=0,fray=0):
    axes=[]
    old=guide
    for i in range(rows+1):
        t=i/rows
        axis=unit(sub(path(min(1,t+.001)),path(max(0,t-.001))))
        side=cross(axis,old)
        if dot(side,side)<1.e-6:side=cross(axis,Y if abs(axis[1])<.7 else X)
        side=unit(side); old=cross(side,axis)
        radius=r(t) if callable(r) else r
        axes.append((path(t),mul(old,radius),mul(side,radius*ratio)))
    def locus(t,a):
        q,u,v=axes[round(t*rows)]
        w=1+fray*(sin(3*a+7*t)+.57*cos(5*a-15*t))
        return add(q,mul(add(mul(u,signed(cos(a),flat)),mul(v,signed(sin(a),flat))),w))
    surface(rows,sides,locus,mat,col,rough,bone,shine)
def bar(a,b,r,mat,col,bone,**args):cord(lambda t:mix(a,b,t),r,mat,col,bone,**args)
def oval(o,scale,mat,col,bone,rows=9,sides=14,rough=.4,shine=0,exponent=1,turn=0,tilt=0):
    def samplePoint(t,v):
        angle=(t-.5)*(pi-.047)
        f=cos(angle)**exponent
        x=scale[0]*signed(cos(v),exponent)*f
        y=scale[1]*signed(sin(v),exponent)*f
        z=scale[2]*signed(sin(angle),exponent)
        x,z=cos(tilt)*x+sin(tilt)*z,cos(tilt)*z-sin(tilt)*x
        return add(o,(cos(turn)*x-sin(turn)*y,sin(turn)*x+cos(turn)*y,z))
    surface(rows,sides,samplePoint,mat,col,rough,bone,shine)
def bead(p,r,col,bone=0):oval(p,(r,r,r),33,col,bone,4,7,.32)
def seam(fn,r,c,b=0,rows=30,mat=37):cord(fn,r,mat,c,b,rows,6,.34,fray=.041)
def stud(p,d,r,col,bone):
    bar(p,add(p,mul(d,r*.46)),lambda t:r*(1.02-.3*t*t),33,col,bone,rows=3,sides=9,rough=.29)

# The keel narrows into unequal rising stems. Strakes have actual
# thickness, separate landing edges, exposed end grain and tar seams.
def beam(s):
    u=abs(s)/(345 if s>=0 else 324)
    return 3.1+70.4*(max(0,1-u**2.31)**1.18)
def sheer(s):
    u=abs(s)/(345 if s>=0 else 324)
    return 39.7+(51 if s>=0 else 33)*u**3.15+9.6*u**10+1.33*sin(s*.018)
def board(s,side,q):
    w=beam(s)*(.306+.699*(1-(1-q)**2))+.41*sin(.052*s+q*2)+.51*cos(.018*s)
    h=-18+14*(abs(s)/345)**3+(16+sheer(s))*q
    return (s,side*w,h)
def hull():
    # A tarred black coach black on the sheer, with pinstripes visible
    # on both banks. Broad quiet stretches separate the two carvings.
    for side in (-1,1):
        for j in range(6):
            def plank(t,a):
                s=-323+667*t
                q=(j+.5+.53*signed(sin(a),.39))/6
                p=board(s,side,q)
                worn=sin(.19*s+3.2*j)+.42*sin(.47*s-2.9*j)
                bite=bell((s+162-41*j)*.023)*max(0,worn)
                return add(p,(0,1.72*signed(cos(a),.41)+side*(.36*worn-.47*sin(a)),.21*worn-.71*bite))
            surface(127,16,plank,41,dye(ink,jet if j>1 else umber,.65),.278+.035*(j%3),0)
            def land(t):
                s=-322+665*t
                return add(board(s,side,j/6),(0,side*1.53,-.07))
            cord(land,.67 if j<5 else .91,35,ink,0,108,6,.32,ratio=.84,fray=.045)
            if j in (2,4):
                for k in range(16):
                    if (k+3*j+side)%8==0:continue
                    q=add(board(-301+40*k+1.6*sin(k+side),side,(j+.32)/6),(0,side*1.6,.2))
                    stud(q,(0,side,0),.87,dye(brine,brass),0)
        def gun(t):
            s=-324+669*t
            return add(board(s,side,1),(0,0,2.45))
        cord(gun,3.75,41,dye(ink,umber,.38),0,133,16,.238,ratio=1.27,flat=.49)
        for dz,r in ((2.7,.61),(-4.1,.81),(-13.9,.46)):
            cord(lambda t:add(gun(t),(0,side*(4.24 if dz>0 else 2.8),dz)),r,33,
                 dye(brass,ivory,.67),0,122,7,.27,fray=.021)
        # Fine long scores parallel to a rubbing strip. A few turn
        # down at the split grain. Leave the light-catching rim intact.
        for j in range(24):
            s=-309+546*buzz(j*1.323+side)
            d=13+43*buzz(4.55*j-.8*side)
            q=.17+.59*buzz(3.21*j+side)
            seam(lambda t:add(board(s+d*t,side,q+.009*sin(5*t+2*j)),
                (0,side*(1.83+.37*sin(7*t)),.55*t*t)),lambda t:.049+(.14+.22*buzz(j))*sin(pi*t),
                dye(ink,honey,.51),0,11,41)
        for j in range(5):
            s=-271+j*116
            cord(lambda t:add(board(s,side,.028+.942*t),(0,-side*4.9,0)),
                 2.54,41,nut,0,14,9,.44,guide=X,flat=.46)
    bar((-324,0,-11),(345,0,-10),5.5,41,ink,0,rows=42,sides=12,ratio=.91,flat=.47)
    # Actual bottom and sole boards. The ferryman stands on the raised
    # after-platform and the passenger's feet would rest lower.
    for j in range(-6,7):
        n=9.24*j
        a=-288+abs(j)*17;b=306-abs(j)*19
        cord(lambda t:(a+(b-a)*t,n,8.1+2.1*abs(2*t-1)**3),
             2.02,41,dye(ink,nut,.6),0,36,12,.31,ratio=2.22,flat=.31)
    for j in range(-5,6):
        s=-132+j*13.9
        w=beam(s)-5
        bar((s,-w,30.8),(s,w,30.8),2.2,41,dye(ink,nut,.55),0,rows=12,sides=14,ratio=3.09,flat=.32)
        for side in (-1,1):stud((s,side*(w-7),32.92),Z,.85,brass,0)
    for side in (-1,1):
        # Low bevelled decks preserve the long central opening.
        a,b=(-323,-208) if side<0 else (177,344)
        surface(55,24,lambda t,v:(a+(b-a)*t,(beam(a+(b-a)*t)-1)*signed(cos(v),.45),
             sheer(a+(b-a)*t)-1.1+3.16*signed(sin(v),.52)+1.15*(1-cos(v)**2)),41,
             dye(ink,jet),.251,0)
        for s in (-1,1):
            seam(lambda t:(a+(b-a)*t,s*(beam(a+(b-a)*t)-5),
                sheer(a+(b-a)*t)+2.85),.53,brass,0,56,33)
    for s in (-56,165):
        bar((s,-beam(s)+3,19),(s,beam(s)-3,19),5.1,41,umber,0,rows=14,ratio=.71,flat=.53)
    # The raised stem forms a pale inward hook, like the cutwater on
    # a city lighter. Narrow irregular casting marks interrupt its edge.
    for side in (-1,1):
        def end(t):
            return ((345 if side==1 else -324)+side*(21*sin(1.14*pi*t)-13*t**5),
                    .86*sin(7*t),-11+(160 if side>0 else 121)*t)
        cord(end,lambda t:6.1+3.11*sin(pi*t)-3.2*t,41,dye(ink,nut,.47),0,41,15,.31,guide=Y,ratio=1.33,flat=.59)
        cord(lambda t:add(end(t),(side*(7.5+3*sin(pi*t)-4*t),0,0)),
             lambda t:3.1+2.45*t,33,dye(brine,brass,.8),0,42,12,.31,guide=Y,ratio=.47)
        for j in range(4):
            e=end(.63+j*.086)
            bar(add(e,(0,-7.8,0)),add(e,(0,7.8,0)),1.55,33,dye(ink,brass),0,rows=5,sides=9)
        for flip in (-1,1):
            # Swept black cheek encloses the sheer-to-stem joint.
            def scroll(t):
                s=side*((266+78*t) if side>0 else (265+58*t))
                return (s,flip*beam(s),sheer(s)+2+ (44 if side>0 else 25)*t**4)
            cord(scroll,lambda t:1.3+2.7*t,41,ink,0,27,10,.29,ratio=1.22)
            seam(lambda t:add(scroll(t),(0,2.71*flip,.29)),.59,honey,0,27,33)
    for s in (-236,211):
        top=sheer(s)+16
        bar((s,0,sheer(s)-1),(s,0,top),5,33,dye(jet,brass),0,rows=7,sides=12)
        bar((s,-15,top-4),(s,15,top-4),2.86,33,dye(ink,brass),0,rows=7,sides=11)
    for j in range(4):
        s=-236
        cord(lambda t:(s+(7+2.66*t)*cos(tau*t), (7+2.66*t)*sin(tau*t),sheer(s)+4+1.86*j+1.8*t),
             1.32,37,dye(umber,honey),0,21,7,.59,fray=.09)
    cord(lambda t:curve((-229,0,sheer(-236)+9),(-201,-17,84),(-194,-29,33),t),
         1.44,37,dye(ink,nut),0,26,8,.47,fray=.087)

def coach():
    # One passenger. The worn wine velvet faces across the water and
    # forward, beneath a canted moulding and two high arm rests.
    def seat(x,y,h):return (78+.722*x+.6919*y,-.6919*x+.722*y,h)
    def top(y):return 125+9*cos(.052*y)+9.5*bell((abs(y)-41)*.114)-.00086*y*y
    def knot(u,h):
        line=round(h/15)
        k=round((u-(line%2)*8)/16)
        du=u-16*k-8*(line%2)
        return bell(du*.217)*bell((h-15*line)*.236)
    def back(t,a):
        f=signed(cos(a),.48); y=51*signed(sin(a),.52)*(.85+.145*sin(pi*t)+.097*t)
        h=39+(top(y)-39)*t
        crease=1.55*bell(6.9*sin(.203*y+.203*h))+.94*bell(6.11*sin(.203*y-.203*h))
        d=9.5+2.68*sin(pi*t)-3.33*knot(y,h)-crease
        return seat(-27-12*t+f*d+3*(y/50)**2,y,h)
    def cushion(t,a):
        x=-26+69*t
        y=48*signed(cos(a),.53)*(.9+.103*sin(pi*t))
        h=42+9.5*signed(sin(a),.57)-4*bell((x-6)/24)*bell((y-7)/27)-2.73*knot(y,x)
        return seat(x,y,h)
    velvet=lambda p,t,a:mix(aubergine,(.364,.082,.05),.09+.62*noise(p,t,a)+.14*sin(18*t))
    surface(71,78,back,44,velvet,.559,0)
    surface(46,62,cushion,44,velvet,.43,0)
    for j in range(4,9):
        for k in range(-3,4):
            y=k*16+8*(j%2);h=15*j
            if abs(y)>43 or top(y)<h+3 or (j==5 and k==1):continue
            t=(h-39)/(top(y)-39)
            a=(max(-.99,min(.99,y/(51*(.85+.145*sin(pi*t)+.097*t)))))
            a=atan2(signed(a,1/.52),sqrt(max(.0001,1-abs(a)**(2/.52))))
            bead(add(back(t,a),(.3,-.3,0)),1.23,dye(umber,honey))
    for j in range(4):
        x=-15+15*j
        for k in range(-2,3):
            y=k*16+8*((j+1)%2)
            bead(seat(x,y,48.1-4*bell((x-6)/24)*bell((y-7)/27)-2.73),1.16,brass)
    for side in (-1,1):
        def upright(t):return seat(-31-11*t,side*(44.5+5*sin(pi*t)+5*t),22+(top(44)-22)*t)
        cord(upright,5.55,41,dye(ink,jet),0,26,12,.26)
        seam(lambda t:add(upright(t),(3.71,-3.95,0)),.97,brass,0,27,33)
        for x in (-24,30):
            bar(seat(x,side*39,9.2),seat(x,side*44,66.5),3.55,41,jet,0,sides=11)
            bead(seat(x,side*44,66.5),4.36,brass)
            for h in (17,28,59):
                bar(seat(x,side*44,h),seat(x,side*44,h+1.8),4.41,33,dye(ink,brass),0,rows=3,sides=11)
        cord(lambda t:seat(-29+65*t,side*(47+4*sin(pi*t)),70-6*sin(pi*t)),5.59,
             44,dye(red,burgundy),0,23,13,.44,ratio=.8)
        cord(lambda t:seat(-32+71*t,side*47,31-1.33*sin(pi*t)),5.79,41,ink,0,16,10,.304,flat=.57)
        seam(lambda t:seat(-28+68*t,side*48,49+1.4*sin(pi*t)),.76,brass)
    for h,r,c in ((0,6,jet),(3.4,1.16,brass),(-4.4,.88,honey)):
        cord(lambda t:seat(-38,-50+100*t,top(-50+100*t)+h),r,41 if r>2 else 33,c,0,
             rows=49,sides=11,guide=(.722,-.6919,0))
    # Cast leaves around a shipyard's brass fare socket. The only
    # unoccupied place is aligned with the incoming piece of silver.
    for side in (-1,1):
        cord(lambda t:seat(-38,side*(1+43*t),top(1+43*t)+5+8*sin(pi*t)),
             lambda t:1.36+1.31*sin(pi*t),33,dye(brass,ivory),0,17,9,.25)
        for j in range(3):
            y=4+j*9
            cord(lambda t:seat(-34,side*(y+12*t),top(y+12*t)+8+10*sin(pi*t)),
                 lambda t:.28+2.5*sin(pi*t),33,dye(ink,gold),0,10,7,.34,ratio=.43)
    bead(seat(-35,0,top(0)+8),4.9,gold)
    # Suspended lantern in two enclosing iron hoops with a swivel pin.
    anchor=(237,0,143)
    for side in (-1,1):
        cord(lambda t:curve((253,side*26,64),(249,side*35,144),anchor,t),2.4,33,
             dye(ink,brass),0,23,8,.28)
    bar((237,-7,143),(237,7,143),2.51,33,brass,0,sides=12)
    cord(lambda t:(237,6*cos(pi*t),143-11*sin(pi*t)),1.05,33,brass,28,16,8)
    for a,b,ra,rb in ((91,96,9,12),(96,99,12,10),(119,122,10,14),(122,131,14,4),(131,134,4,4)):
        cord(lambda t:(237,0,a+(b-a)*t),lambda t:ra+(rb-ra)*t,33,dye(ink,brass),28,5,10,.286)
    surface(16,10,lambda t,a:(237+10.4*cos(a),10.4*sin(a),98+22*t),46,
          dye((.689,.267,.06),(.998,.744,.248)),.196,28,lambda p,t,a:.181+1.62*bell((t-.43)*2.9))
    for k in range(5):
        a=tau*k/5
        bar((237+10.37*cos(a),10.37*sin(a),97),(237+10.37*cos(a),10.37*sin(a),121),
            .84,33,umber,28,rows=5,sides=6)

def profile(stations,mat,col,bone,rows=36,sides=45,rough=.5,fold=.02,ex=.89):
    def section(t,a):
        h=stations[0][0]+t*(stations[-1][0]-stations[0][0])
        x,y,rx,ry=sample(stations,h)
        ridge=sin(9*a+1.91*t+.71*sin(3*a-9*t))+.48*sin(17*a+7*t+cos(5*a))
        b=1+fold*ridge
        return x+rx*signed(cos(a),ex)*b,y+ry*signed(sin(a),ex)*b,h
    surface(rows,sides,section,mat,col,rough,bone)
    return section

def uniform():
    # Salt-dark reefer lining. Folds run from the fastened shoulder
    # toward the free hip. The open corner exposes the cuffed shirt.
    shroud=dye((.033,.064,.059),(.149,.216,.188),.86)
    cloth=dye((.088,.098,.087),(.229,.222,.15))
    body=profile([(134,-2,0,22,28),(156,0,0,24,30),(173,-1,0,19,23),
        (198,0,0,20,26),(218,2,0,23,33),(230,0,0,21.5,35),(236,0,0,18,31),
        (242,0,0,14,20),(246,0,0,10,14)],36,shroud,trunk,76,76,.623,.038)
    # Standing frayed collar. The shirt peeks through the near side.
    profile([(238,1,0,12,13),(248,1,0,11.9,11.8),(258,2,0,10,11)],39,
          dye(hide,skin),trunk,19,34,.413,.005)
    for side in (-1,1):
        cord(lambda t:(-11+25*t,side*(6+8.9*sin(pi*t)),242+9*(1-t)+1.2*sin(7*t)),
             lambda t:2.1+3.6*sin(pi*t),36,dye(ink,forest),trunk,22,10,.44,ratio=.46)
        seam(lambda t:(-11+25*t,side*(6+8.9*sin(pi*t)),244+9*(1-t)+1.2*sin(7*t)),.59,honey,trunk,20)
    for j in range(3):
        def diagonal(t):
            h=174+57*t+3.9*j
            a=-.97+1.64*t-.167*j
            return add(body((h-134)/112,a),(1.42*cos(a),1.42*sin(a),0))
        cord(diagonal,lambda t:2.5+1.54*sin(pi*t),35 if j==1 else 36,
             dye(umber,honey,.68) if j==1 else dye(ink,blue),trunk,29,11,.383,
             guide=(0,1,-.5),ratio=.55)
    for j in range(6):
        h=190+7*j
        stud(body((h-134)/112,.49),(1,.2,0),1.52,dye(brass,ivory),trunk)
    # Layered material gathered into the sash.
    for j in range(4):
        def wrap(t):
            a=t*tau
            return (21*cos(a)+.21*sin(11*a),26.8*sin(a),164+4.26*j+1.98*cos(2*a+.65*j)-1.71*cos(a))
        cord(wrap,3.7,37,dye(burgundy,red),1,64,10,.544,ratio=.56,fray=.093)
    for h in (161,170):
        cord(lambda t:(22.5*cos(t*tau),28.4*sin(t*tau),h+2.4*sin(t*tau+.21)),1.34,35,umber,1,55,7,.37)
    oval((22,-6.3,167),(2.5,7.2,6.9),33,dye(brine,brass),1,11,19,.24,exponent=.57)
    def skirt(t,a):
        h=64+111*t+(8*sin(4*a+1.37)+9*cos(a)+2.1*sin(15*a))*(1-t)**3
        n=1.8+1.34*sin(6*a+2.6*t)+1.12*sin(11*a+4.7*t)+.78*sin(19*a-3.1*t)
        return (-8*(1-t)+(23+18*(1-t)+n)*cos(a),(25+21*(1-t)+n)*sin(a),h)
    def hanging(p,t,a):
        # Keep a rear panel and a separate knee section on each side.
        target=29 if cos(a)<-.63 else 24 if sin(a)>0 else 25
        w=1-ramp(.06,.934,t)
        if cos(a)<-.39 and cos(a)>-.86 and t<.18:
            return blend(24 if sin(a)>0 else 25,29,ramp(-.39,-.86,cos(a)))
        return blend(1,target,w)
    surface(44,83,skirt,36,dye(ink,forest,.83),.514,hanging,caps=False)
    for tt,r,c in ((.009,1.18,ink),(.038,.63,honey)):
        seam(lambda t:skirt(tt,t*tau),r,c,lambda p,t,a:hanging(p,tt,t*tau),99,37)
    for side in (1,-1):
        j=0 if side>0 else 1
        k=6+j*3
        y=18*side
        # Trousers and fitted boots. Heels, soles, welt and toe bend
        # are made on the same deck plane used by the rig.
        def leg(p,t,a):
            return blend(k,k+1,1-ramp(74,100,p[2]))
        profile([(48,0,y,9.1,10),(81,0,y,13,12),(91,0,y,14,13),(110,0,y,16,14),
                 (142,0,y,17,16),(161,0,y,15,14)],36,dye(ink,jet,.9),leg,39,33,.55,.036)
        boot=dye(ink,umber,.63)
        profile([(11,0,y,10,8.6),(21,-1,y,9.69,8.35),(36,-2,y,10.16,10.3),
                 (56,-2,y,13.6,12.5),(72,-1,y,13.7,12.9),(76,-1,y,14.5,13.1)],
                 35,boot,k+1,34,33,.376,.029)
        for h in (31,68,74):
            seam(lambda t:(-1+(11.97 if h==31 else 14.81)*cos(tau*t),
                 y+(10.21 if h==31 else 13.54)*sin(tau*t),h+1.21*sin(4*t)),1.31,umber,k+1,30,35)
        for h,c,r in ((2,ink,2),(5,umber,1.66),(9,jet,4.7)):
            bar((-9,y,h),(32,y,h),r,35,c,k+2,rows=13,sides=19,guide=Z,ratio=8.25/r,flat=.57)
        oval((6,y,13.8),(16.82,8.49,8.7),35,boot,k+2,10,19,.32)
        # Rolled sailor sleeves, heavy elbow and taper down to the
        # pronator. The two hands leave the cuffs on different planes.
        m=12+3*j;y=31*side
        upper=profile([(179,0,y,10,9),(187,0,y,11.5,11.9),(199,0,y,12.3,13.1),
                     (216,1,y,13,14.4),(230,0,y,16.74,15.63),(237,0,y,15,13.4),
                     (244,0,y,8.95,8.6),(247,0,y,2,2)],36,shroud,m,41,41,.58,.053)
        for h in (185,190,195):
            seam(lambda t:add(upper((h-179)/68,t*tau),(1.3*cos(t*tau),1.33*sin(t*tau),2*sin(t*tau+.45*h))),
                  1.45,cloth,m,38,36)
        arm=profile([(135,0,y,6.7,6),(145,-1,y,6.1,5.74),(155,-.6,y,7.03,6.4),(168,1,y,9.7,8.9),
                    (177,.7,y,10.15,9.53),(184,0,y,8.3,8.7),(191,0,y,5,5)],
                    39,dye(hide,flesh,.7),m+1,41,31,.397,.009)
        for a in (.23,1.37,4.7):
            cord(lambda t:arm(.111+t*.63,a+.44*sin(4*t+a)),
                 lambda t:.16+.58*sin(pi*t),39,dye(grey,hide,.4),m+1,19,6,.38)
        for h in (141,145):
            seam(lambda t:add(arm((h-135)/56,t*tau),(.43*cos(t*tau),.43*sin(t*tau),.47*sin(4*t))),1.38,
                 umber,m+1,32,35)

def adult(name):
    raw=(CAGES/(name+'.json')).read_bytes()
    if hashlib.sha256(raw).hexdigest()!=INPUTS[name]:
        raise ValueError('Unexpected adult source cage '+name)
    d=json.loads(raw)
    if d['source']!='Blender Studio Human Base Meshes 1.4.1 CC0':
        raise ValueError('Check male cage units and provenance')
    p=d['vertices']
    f=[q for q in d['faces'] if all(p[i][2]>142.35 and abs(p[i][1])<10.14 for i in q)]
    used=sorted({i for face in f for i in face})
    keys={v:j for j,v in enumerate(used)}
    return [tuple(p[i]) for i in used],[[keys[i] for i in q] for q in f]

def refine(v,f):
    # Preserve the free edge at the neck. Subdivide once before fitting
    # the temporal hollows, folds, weathered cheekbone and crooked bridge.
    edges={}; incident=[[] for _ in v]; near=[set() for _ in v]
    centroids=[avg([v[i] for i in q]) for q in f]
    def edge(i,j):return (i,j) if i<j else (j,i)
    for n,q in enumerate(f):
        for a,i in enumerate(q):
            j=q[a-1]
            edges.setdefault(edge(i,j),[]).append(n)
            incident[i].append(n);near[i].add(j);near[j].add(i)
    points=[]
    for i,p in enumerate(v):
        rim=[v[j] for j in near[i] if len(edges[edge(i,j)])==1]
        if rim:points.append(mix(p,avg(rim),.25));continue
        adjacent=avg([v[j] for j in near[i]])
        faces=avg([centroids[k] for k in incident[i]])
        points.append(mix(p,mix(adjacent,faces,.5),2/len(near[i])))
    lut={}
    for (i,j),cells in edges.items():
        lut[(i,j)]=len(points)
        points.append(avg([v[i],v[j]]+([centroids[k] for k in cells] if len(cells)==2 else [])))
    first=len(points)
    points.extend(centroids)
    faces=[]
    for h,q in enumerate(f):
        for k,i in enumerate(q):
            faces.append([i,lut[edge(i,q[(k+1)%len(q)])],first+h,lut[edge(i,q[k-1])]])
    return points,faces

def portrait():
    def fit(p,eye=False):
        x,y,z=p
        on=ramp(8,14,x)
        over=abs(y)
        hollow=bell((over-5.11)/1.69)*bell((z-151.73)/2.11)
        ridge=bell((over-4.15)/2.03)*bell((z-154.1)/.83)
        nasal=bell(y/1.78)*bell((z-154.2)/2.16)
        furrow=bell((over-(154-z)*.68-1.68)/.35)*bell((z-151.78)/2.76)
        age=.13*sin(6.2*z+.28*y+.51*sin(.81*y))*bell((z-161.78)/1.53)
        bridge=1.21*nasal+.84*ridge-1.37*hollow-.44*furrow+age+.31*bell((z-159.05)/.42)
        if eye:bridge=nasal=0
        return ((x-1.1)*1.83+on*bridge,1.846*y-.59*nasal+.035*(z-157),
                258+(z-146)*1.876-.58*nasal+.023*y)
    def headColor(p):
        x,y,z=p
        front=ramp(7,14,x)
        lower=bell((abs(y)-3.5)/2.5)*bell((z-156.53)/.83)
        beard=front*ramp(152.4,149,z)
        ridge=bell((abs(y)-4.2)/1.43)*bell((z-154.4)/2.3)
        flushMask=front*(.74*bell(y/1.43)*bell((z-154)/1.87)+.42*ridge)
        sun=.43+.23*sin(.61*x+.25*y+.313*z)+.16*cos(1.5*x-1.5*y+z)+.09*sin(7*x+4.3*y+8*z)
        base=mix((.235,.147,.079),(.479,.358,.256),sun)
        base=mix(base,flush,flushMask)
        base=mix(base,umber,.36*lower+.27*beard+.19*bell((z-157.8)/1.77))
        return mix(base,burgundy,front*.69*bell((z-150.18)/.54)*bell(y/2.74))
    for name in INPUTS:
        eye=name!='body'
        pts,faces=adult(name)
        if not eye:pts,faces=refine(pts,faces)
        fitted=[fit(p,eye) for p in pts]
        base=count();acc=[(0,0,0)]*len(pts)
        for q in faces:
            for j in range(1,len(q)-1):
                i,b,c=q[0],q[j],q[j+1]
                n=cross(sub(fitted[b],fitted[i]),sub(fitted[c],fitted[i]))
                for k in (i,b,c):acc[k]=add(acc[k],n)
                indices.extend((base+i,base+b,base+c))
        for q,p,n in zip(pts,fitted,acc):
            x,y,z=q
            if eye:
                d=hypot((abs(y)-3.38),z-157.23)
                col=mix((.091,.124,.086),(.426,.366,.241),ramp(.49,.67,d))
                col=mix(ink,col,ramp(.17,.27,d))
                put(p,unit(n),40,col,.144,link(5))
            else:
                wet=bell((z-153.9)*.89)*ramp(11,15,x)
                put(p,unit(n),39,headColor(q),.458-.14*wet,blend(4,5,ramp(249,262,p[2])))
    # A receding hairline, pale brows and a beard salt-clotted into
    # irregular locks. Keep the lips and high cheek planes exposed.
    for side in (-1,1):
        for i in range(27):
            u=i/26
            p=(23.35-2.2*u,side*(1.91+7.3*u),281+1.43*sin(pi*u)-1.23*u)
            q=add(p,(.43,side*(2.14+.5*sin(i)),.89*cos(2.5*u)-.64))
            cord(lambda t:curve(add(p,(-1.34,0,0)),add(p,(.61,side*1.2,1.01)),q,t),
                 lambda t:.14*(1-t)+.05,38,dye(umber,ash),5,6,4,.51)
        # Sweep coarse side hair behind the ear in descending wedges.
        for i in range(54):
            f=i/53;seed=1.65*i+side
            a=.87+1.81*f
            start=(6+11*cos(a),side*(12.3*sin(a)),289+3*sin(2*a))
            end=(2+13.61*cos(a+.39),side*(13.8*sin(a+.39)),262+9*cos(a)+1.85*sin(seed))
            elbow=(2+15*cos(a+.16),side*(17.2*sin(a+.16)),276.5+1.05*sin(2*i))
            cord(lambda t:curve(start,elbow,end,t),lambda t:(.41+.76*sin(pi*t))*(1-.88*t**4),
                 38,dye(ink,ash,.82),5,12,5,.51,ratio=.51,fray=.058)
        for j in range(34):
            s=j/33
            start=(25.87-.54*s,side*(.13+2.2*s),270.9-1.38*s)
            end=(22.42-1.46*s,side*(6.1+3.5*s),263.1-2.6*s+.8*sin(j))
            elbow=(27.1+1.12*sin(j),side*(5.4+1.48*s),269.71)
            cord(lambda t:curve(start,elbow,end,t),lambda t:.17+.34*sin(pi*t),
                 38,dye(umber,salt,.88),5,8,4,.49,fray=.041)
    for i in range(127):
        u=(i+.5)/127
        a=(2*u-1)*1.39
        y=10.86*sin(a)
        pull=sin(2.93*i)
        origin=(12.2+10.5*cos(a),y,258.21+9.11*abs(sin(a))+.45*pull)
        end=(25+8.45*cos(a)+2.4*pull,y*1.09+2.04*cos(3*i),
             233+21.2*abs(sin(a))**1.47+3.7*pull+3*cos(1.13*i))
        bend=(25.7+5.6*cos(a)+1.37*sin(5*i),1.23*y,252+6.4*abs(sin(a)))
        def tuft(t):
            return add(curve(origin,bend,end,t),(1.17*sin(8*t+3.61*i)*t,.59*sin(12*t+i),0))
        cord(tuft,lambda t:(1.57+.67*pull)*(1-.95*t**1.54),38,
             dye((.148,.133,.103),salt,.92),26,11,5,.47,fray=.077)
    # A low stiffened river cap leaves the skull, ear and jaw visible.
    def cap(t,a):
        r=(1-.95*t**4)*(1+.08*sin(3.12*t)+.019*sin(9*a+1.3*t))
        return (4.1-4.3*t+16.1*r*cos(a),15.2*r*sin(a)+2.9*t,285.47+13.42*t+2.58*cos(a)+1.1*sin(a))
    surface(23,58,cap,36,dye(ink,jet),.52,5)
    for tt,r,c in ((.013,1.51,ink),(.19,1.04,umber),(.27,.43,brass)):
        seam(lambda t:cap(tt,t*tau),r,c,5,56,35)
    oval((15.98,-9.66,290.67),(1.5,2.18,2.96),33,dye(brass,ivory),5,8,11,.29)


def hands():
    # Grip coordinates. X goes to the fingers, Y follows the pole
    # and Z is the back of the hand. The sliding hand stays closed.
    for side in (1,-1):
        left=side==1;k=14 if left else 17
        def palm(t,a):
            x=-17.46+19.3*t
            depth=3.15+.72*sin(pi*t)-1.64*t*t
            w=5.5+2.4*sin(2.3*t)-.82*t**5
            return (x,w*signed(cos(a),.83),6.13+depth*signed(sin(a),.82)+.26*sin(3*a+2*t))
        surface(26,36,palm,39,dye(hide,flesh,.81),.402,k)
        oval((-6,-4.64*side,4.7),(5.74,3.58,3.44),39,dye(hide,flesh),k,9,14,.43)
        for j,length in enumerate((13.6,14.61,13.18,11.08)):
            y=(-5.025+3.35*j)*side
            def finger(t,a):
                x=t*length
                r=(1.58-.42*t+.23*bell((t-.436)*16)+.14*bell((t-.77)*25))*(1-.92*t**18)
                n=y+r*cos(a)
                z=r*sin(a)
                if left:return (x,n,5.22+z)
                angle=x*.194
                return ((5.22+z)*sin(angle),n,(5.22+z)*cos(angle))
            def binding(p,t,a):
                return (19+j,p[2]-5.22,length*t,5) if left else link(k)
            surface(25,12,finger,39,dye(hide,flesh,.88),.384,binding)
            # Nail beds and a worn return on each fingertip.
            def nail(t,a):
                u=.71+.25*t
                angle=pi*.5+cos(a)*.638*(.13+.87*sin(pi*t)**.45)
                q=finger(u,angle);h=.059+.084*sin(a)
                out=0 if left else u*length*.194
                return add(q,(sin(out)*h,0,cos(out)*h))
            surface(9,8,nail,39,dye(hide,ash,.84),.238,
                    lambda p,t,a:binding(p,.71+.25*t,a))
            seam(lambda t:(-12+t*12,y*(.58+.42*t),9.21-.92*t+.68*sin(pi*t)-.66*abs(y)/5),
                 lambda t:.18+.38*sin(pi*t),skin,k,9,39)
        thumb=23 if left else 17
        def thumbRoot(t):return curve((-9,-4.7*side,5.5),(-5.87,-8.23*side,-1.8),(-1.25,-5.71*side,-4.62),t)
        cord(thumbRoot,lambda t:2.62-.82*t+.27*sin(3*pi*t),39,dye(hide,flesh,.84),thumb,19,12,.37,guide=Y)
        oval(thumbRoot(.989),(1.99,1.76,1.77),39,skin,thumb,7,9,.39)
        # Leather lip received under the turned-back sleeve.
        bar((-14,0,5.65),(-11.1,0,5.65),6.52,35,dye(ink,nut),k,rows=5,sides=18,ratio=.91)
    # A lacquered ash pole. The handle is banded and the lower end is shod.
    surface(96,18,lambda t,a:((3.39-.35*t+.056*sin(5*a+8*t))*cos(a),
              (3.39-.35*t+.078*sin(3*a+4*t))*sin(a),402*t),41,dye(nut,honey,.66),.286,18)
    for a,b in ((0,19),(146,148),(249,251),(345,347),(393,403)):
        bar((0,0,a),(0,0,b),3.74 if a<26 else 3.42,33,dye(ink,brass),18,rows=5,sides=14,rough=.26)
    for h in (169,257,341):
        seam(lambda t:(3.41*cos(4*tau*t),3.41*sin(4*tau*t),h+2.76*t),
             .39,umber,18,49,35)
    # Minted silver token, readable in flight and held flat in the
    # open hand. The die is an abstract crossing between two banks.
    bar((0,0,-.47),(0,0,.47),4.78,45,salt,27,rows=4,sides=36,rough=.218,shine=.28)
    for side in (-1,1):
        seam(lambda t:(4.18*cos(t*tau),4.18*sin(t*tau),side*.49),.21,
             ivory,27,41,45)
        for y in (-1.4,1.4):
            seam(lambda t:(-2.85+5.7*t,y+.51*sin(5*t),side*.51),.28,ash,27,10,45)
        bar((-.59,-2.52,.54*side),(.75,2.61,.54*side),.26,45,ivory,27,rows=5,sides=6)

def water():
    # The dense face advances along +X. The original profile grows
    # toward +Z, which gives inward normals when crossed with +Y.
    # Traverse the rim in reverse and carry its signed angular station
    # in the *dense* chart only. Spray and cap centres never deal hits.
    def breaker(t,a):
        y=216*(t-.5)
        v=sin(a);w=cos(a)
        f=sin(14*t+1.62*sin(9*t))+ .39*sin(53*t)+.21*cos(111*t)
        chop=sin(17*t+2*a)+.51*cos(78*t-3*a)+.31*sin(141*t+a*4)
        end=1-.68*abs(2*t-1)**4
        crest=bell((a-1.15)*2.33)
        x=-59*(1-w)-19*v+crest*(31+8*f)*v+5*chop*v
        z=143+v*(111+11*f+4*chop)-42*(1-w)-30*(1-end)*v
        # The lower skin sinks beneath water at the back. Above the
        # curl, broken whitewater runs out toward the advancing face.
        if v<0:z+=v*(21+6*f)
        return x,y,z
    def code(p,t,a):return p[1],p[2],0,1
    def surge(p,t,a):
        hue=.15+.29*buzz(23*t+7*a)+.21*buzz(19*a+3.7*t)
        return mix(mix((.012,.062,.076),edge,hue),foam,
            ramp(151,224,p[2])*(.53+.41*noise(p,t,a)))
    def toward(t,a):
        return breaker(t,tau-a if a else 0.)
    def course(p,t,a):
        j=round(a*52/tau)
        # Angular station 0 belongs to the 81 points at z = 143.
        # surface() also calls this with zero for the two end caps.
        slot=(j if j<=26 else j-52) if j or (p[0]==0 and p[2]==143) else 99
        return p[1],p[2],slot,1
    surface(80,52,toward,42,surge,.156,course)
    # Rolling aerated lip. Keep dark cut-throughs between the
    # different lengths of whitewater, with long trails down the back.
    for i in range(47):
        u=.015+.898*buzz(13.22*i+.33)
        length=.051+.19*buzz(i*7.78)
        a=.71+.78*buzz(7.419*i)
        def lip(t):
            q=u*(1-length)+length*t
            x,y,z=breaker(q,a+.15*sin(7*t+i))
            return x+3,y,z+2.73+4.71*sin(4*t+i)
        cord(lip,lambda t:.62+(2.74+3.74*buzz(i))*sin(pi*t)**.46,43,dye(edge,foam,.96),
             code,13,7,.294,guide=X,ratio=1.47,fray=.147)
    for i in range(28):
        u=.037+.926*buzz(4.73*i)
        def trail(t):
            x,y,z=breaker(u+.018*sin(3*t+i),.75+t*(2.35+.52*sin(i)))
            return x-2.1*t,y,z+2.41
        cord(trail,lambda t:.218+(1.6+2.4*buzz(7.7*i))*(1-t)**.74,43,dye(edge,foam,.92),
             code,19,6,.258,guide=Y,ratio=.56,fray=.176)
    # Torn spray and a denser impact plume. A separate lift term
    # throws the finer droplets above the sheet as it hits the parapet.
    for i in range(313):
        t=.018+.96*buzz(21.693*i)
        x,y,z=breaker(t,.31+1.27*buzz(7.841*i))
        r=.26+2.78*buzz(5.182*i)**3
        x+=56*buzz(i*.218)-20
        z+=41*buzz(9.715*i)-7
        y+=8.14*sin(7.8*i)
        oval((x,y,z),(r,r*.81,r*(1.33+2.2*buzz(i))),43,mix(edge,foam,buzz(i)),
            lambda p,t,a:(p[1],p[2],0,2),3,5,.202,tilt=.6*sin(13*i))
    # Interrupted wake along both waterlines. Its width responds to
    # the boat's own speed and the energy put into the pole.
    for side in (-1,1):
        for i in range(25):
            s=-347+585*buzz(i*8.52+side*3)
            length=18+68*buzz(3.76*i)
            def wake(t):
                q=s+length*t
                w=beam(q)*.72+6.2+16.7*buzz(i)+4.78*sin(3.41*t+i)
                return (q,side*w,.33+.84*sin(6.5*t+i)+.68*sin(t*12.74))
            cord(wake,lambda t:.116+(1.34+2.4*buzz(6.7*i))*sin(pi*t)**.73,
                 43,dye(deep,foam,.79),(0,0,0,3),15,6,.238,guide=Y,ratio=.29,fray=.17)
    for i in range(7):
        def ring(t):
            a=2.81*t+2.54*i
            r=4+1.77*i+.57*sin(4*a)
            return r*cos(a),r*sin(a),.16+.62*sin(3*a)
        cord(ring,lambda t:.21+1.22*sin(pi*t),43,dye(deep,foam,.83),(0,0,0,4),16,6,.31,fray=.1)

if __name__=='__main__':
    for section in (hull,coach,uniform,portrait,hands,water):
        section()
    if count()>350000 or len(indices)>1800000:
        raise ValueError('Lost Ferry exceeded the intended surface budget')
    OUTPUT.write_bytes(struct.pack('<4sII',b'OSS1',count(),len(indices))+records+
                       struct.pack('<%dI'%len(indices),*indices))
    print('The Lost Ferry:',count(),'vertices,',len(indices)//3,'triangles')

