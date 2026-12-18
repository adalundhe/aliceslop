"""A study of a living face. Sculpt in millimetres, skinning the orbital
folds, bridge, cheek fat, philtrum and jaw on one continuous surface."""
from math import *
from mathutils import Vector as V
from nell import curve,axis_profile,shade
from random import Random
skin='DFCEC1'
flush='BD8982'
grey='987375'
black='100E13'
lip='BD7372'
sides=(-1,1)
outline=list(map(V,[
 (1463,10,18,110),(1471,35,34,101),(1483,54,48,85),
 (1501,76,62,61),(1524,92,73,46),(1557,103,79,32),
 (1587,113,96,22),(1606,117,99,17),(1634,116,98,17),
 (1652,120,97,18),(1695,120,98,12),(1736,111,92,4),
 (1760,96,84,-1),(1784,64,60,-7),(1794,30,31,-11),(1797,6,6,-11)]))
def G(x): return exp(-x*x)
def smile(y):
    return 1521+13*(y/48)**2+3.1*sin(y/23)-1.35*cos(y/9)
def relief(y,z):
    w=abs(y)
    d=z-1621-.047*y
    l=smile(y)
    # High arched orbits and deep asymmetric tear troughs
    x=11*G((w-44)/34)*G((d-27-6*sin(w/28))/15)
    x-=12*G((w-43)/28)*G(d/15)
    x+=5*G((w-46)/27)*G((d+13)/8)
    x-=3.1*G((w-42)/23)*G((d+22-.019*(w-37)**2)/5)
    x+=14*G((w-66)/23)*G((z-1592-.4*(w-68))/19)
    x-=11*G((w-55)/16)*G((z-1554-.65*(w-52))/21)
    # Thin, deviated bridge, cartilage and flared alae
    u=y-2.4*sin((z-1555)/25)
    x+=32*G(u/12)*G((z-1598)/43)+29*G(u/13)*G((z-1572)/16)
    x+=14*G((w-15)/7)*G((z-1566)/9)+9*G(y/5)*G((z-1559)/9)
    x-=5*G((w-10)/5)*G((z-1560)/4)
    x+=3.4*G((w-5)/3.6)*G((z-1547)/9)
    x-=4*G((w-26+.63*(z-1555))/4)*G((z-1543)/20)
    x+=6*G((w-14)/22)*G((z-1536)/22)
    x-=3*G((z-l)/4)*G(w/38)
    x+=7*G((z-1487)/14)*G(w/25)-4*G(y/5)*G((z-1486)/11)
    x-=3*G((z-1504)/5)*G(w/21)
    for i in range(3):
        x-=1.1*G((z-1671-10*i-2*sin(.07*y+.4*i))/1.8)*G(y/53)
    return x
def point(y,z,extra=0):
    _,rx,ry,c=axis_profile(outline,z)
    f=sqrt(max(0,1-(y/ry)**2))
    return V((c+rx*f+relief(y,z)*min(1,2.8*f)+extra,y,z))*.001
def spline(col,pts,rad,n=6,k=3):
    pts=list(map(V,pts))
    ct=(len(pts)-1)*k
    m.tube(col,[curve(pts,i/ct) for i in range(ct+1)],
           [curve(rad,i/ct)*.001 for i in range(ct+1)],n)
def crease(col,coords,rad,n=5):
    spline(col,[point(y,z,e) for y,z,e in coords],rad,n,2)
def skin_tone(y,z):
    w=abs(y)
    d=z-1621-.047*y
    tired=G((w-43)/31)*G((d+4)/23)+.5*G((w-55)/14)*G((z-1554)/28)
    red=.55*G((w-9)/20)*G((z-1566)/17)+.23*G((w-66)/25)*G((z-1584)/23)
    return shade(shade(skin,'623941',round(14*tired)/16),flush,round(10*red)/10)
def portrait(api):
    global m
    m=api
    m.part('head')
    rows=[]; cols=[]
    zs=list(range(1463,1797,2))
    for z in zs:
        _,rx,ry,c=axis_profile(outline,z)
        row=[]; colors=[]
        for i in range(148):
            a=(i-56)*pi/112 if i<=112 else pi/2+(i-112)*pi/36
            y=ry*sin(a)
            row.append(V((c+rx*cos(a)+relief(y,z)*max(0,min(1,2.8*cos(a))),y,z))*.001)
            colors.append(skin_tone(y,z) if i<112 else skin)
        rows.append(row); cols.append(colors.__getitem__)
    m.shell(rows,cols)
    for s in sides:
        eye(s)
        for i in range(2):
            p=point(s*(10+i*2),1561+i,1.6)
            m.ball(['623737','3A1F23'][i],p,(.003,.0055,.0021),16,9,(.34*s,-.4,0))
        crease('AB7772',[(s*18,1576,.4),(s*22,1568,.5),(s*22,1560,.3),
               (s*30,1549,.3),(s*42,1534,.5),(s*49,1517,.2)],[.1,.69,.9,1.1,.7,.1])
        # A chain of branching veins under the temples and skin below the eyes.
        for j in range(3):
            y=s*(66+j*6); z=1628+5*j+2*s
            crease('9B8388',[(y,z,.6),(y-3*s,z+4,.6),(y+s,z+11,.5),
                   (y-5*s,z+16,.4),(y-4*s,z+29,.2)],[.1,.38,.57,.42,.1])
            crease('B3999C',[(y+s,z+11,.7),(y+6*s,z+13,.6),(y+7*s,z+17,.4)],[.48,.32,.05])
        for i in range(3):
            crease('B6978B',[(s*63,1621-i*3,.41),(s*70,1621-i*4,.6),
                 (s*77,1625-i*6,.3)],[.21,.51,.1])
        m.ball('D1ACA1',(.011,.095*s,1.588),(.025,.015,.044),22,14,(0,.21,0))
        m.ball('94615A',(.013,.107*s,1.592),(.014,.005,.029),20,12)
        spline('DCBBA7',[(.022,.11*s,1.593),(.014,.111*s,1.601),(.003,.111*s,1.607),
           (.006,.112*s,1.586),(.014,.11*s,1.572)],[1,3,3.6,3,1])
    for j in range(3):
        crease('B89D94',[(y,1671+10*j+2*sin(.07*y+.4*j),.65) for y in range(-50,51,10)],
               [.07,.12,.26,.32,.37,.36,.34,.31,.24,.14,.04])
    mouth()
    hair()

def eye(s):
    # A wet, tapering sliver of sclera bounded by the same curves as both lids.
    def shape(t,v):
        w=max(0,1-t*t)**.72
        z=1620+s*2+2*t
        z+=w*((8.1-1.7*s)*v-4.3*(1-v))
        y=s*(40+t*23)
        return point(y,z,0)+V(((3.2+w*(12+2*sin(v*pi)))*.001,0,0))
    rows=[]; cols=[]
    for j in range(15):
        v=j/14
        row=[]; colors=[]
        for i in range(61):
            t=(i-30)/30
            p=shape(t,v); row.append(p)
            d=hypot(p.y*1000-s*38,p.z*1000-1622-s*2)
            c='E9D8CA'
            if abs(t)>.71 or j in (0,13): c='C5817B'
            if d<8.3:c='342931'
            if d<7.1:c=['596564','617974','516163'][i%3]
            if d<4.1:c='0F0E12'
            colors.append(c)
        rows.append(row if s>0 else row[::-1]);cols.append((colors if s>0 else colors[::-1]).__getitem__)
    m.shell(rows,cols,closed=False,caps=False)
    for k in sides:
        for i in range(3):
            v=.22+i*.22
            pts=[shape(k*(.88-.052*j),v+.04*sin(2*j+i)+.03*j*s*k)+V((.00026,0,0)) for j in range(7)]
            m.tube('BE6D65',pts,[.00027,.00024,.00024,.00018,.00019,.00013,.00004],5)
    p=shape(-.075,.61)
    m.ball('FFF9EA',p+V((.0008,-.001,.001)),.0016,12,7)
    for v in (0,1):
        edge=[shape(i/20-1,v) for i in range(41)]
        outside=[]
        for i,p in enumerate(edge):
            y=p.y*1000
            outside.append(point(y,p.z*1000+(-1 if not v else 1)*(4+8*sin(i*pi/40)),-.65))
        rows=[]
        for j in range(7):
            t=j/6
            r=[a.lerp(b,t)+V((.0027*sin(pi*t),0,0)) for a,b in zip(edge,outside)]
            rows.append(r if (v==1)==(s>0) else r[::-1])
        m.shell(rows,
           ['79383E','995F61','B57972','AB7671','9B6F6A','895E58'],closed=False,caps=False)
        m.tube('412529' if v else 'AA5958',edge,.00096 if v else .00069,7)
        if v:
            for j in range(11):
                a=edge[13+2*j]
                m.rod('2D1A19',a,a+V((.002,.0013*s,.0012+j*.00019)),(.0004,.00006),5)
    for j in range(2):
        r=1+j*4
        crease('805456',[(s*17,1613-r,.5),(s*25,1605-r,.6),(s*39,1600-r,.4),
                (s*55,1602-r,.4),(s*67,1609-r,.6)],[.13,.83,.84,.62,.09])
    for i in range(10):
        u=i*.84
        crease(['241B20','342427','48373A'][i%3],[(s*(13+i*.27),1640+u,.8),(s*29,1644+u+2*s,1.6),
              (s*47,1650+u+2*s,1),(s*59,1653+u*.62,1),(s*76,1648+u*.22,.3)],
              [.3,1.1,1.4,1,.2])
def mouth():
    row=[]
    for j in range(13):
        v=(j-6)/6
        pts=[]
        for i in range(65):
            y=(i-32)*1.49
            a=max(0,1-(y/48)**2)
            z=smile(y)+v*a*(9.1-3*G(y/6) if v>0 else 8.7)
            pts.append(point(y,z,.8+a*(1+4.6*sin(abs(v)*pi))))
        row.append(pts)
    m.shell(row,['CA9486','C98480','CB8C8A','B37270','85444B','351921','2A1318',
         '773C44','995056','A76460','C37B73','C3887A'],closed=False,caps=False)
    for s in sides:
        for i in range(8):
            crease('432F2C' if i%2 else '281D1C',[(2*s,1541+i*.7,.3),
                (15*s,1539+i*.68,1),(26*s,1540+i*.55,1.2),(39*s,1544+i*.3,.8),
                (46*s,1548,.4)],[.3,.7,.71,.55,.1])
        z=smile(47*s)
        crease('793F3F',[(43*s,z-2,1),(48*s,z,.8),(51*s,z+6,.42)],[.44,1,.1])

def hair():
    rnd=Random(927)
    # Sculpted receding widow's peak over the complete cranial surface.
    def strand(a,u,k=0):
        z0=1545+204*max(0,(cos(a)+1)*.5)**1.65-15*G(a/.28)+6*sin(4*a)
        z=z0+(1797-z0)*u
        a+=.76*u+.064*cos(a*5-1)*sin(u*pi)+.022*cos(a*9)*u
        _,rx,ry,c=axis_profile(outline,z)
        h=3+3*sin(pi*u)+k
        return V((c+(rx+h)*cos(a), (ry+h)*sin(a),z+(5+k)*u))*.001
    m.shell([[strand(i*pi/56,u/28) for i in range(-56,56)] for u in range(29)],black,caps=False)
    m.ball(black,(-.009,0,1.796),(.035,.03,.008),24,9)
    for j in range(-44,44):
        a=(j+rnd.uniform(-.33,.33))*pi/44
        pts=[strand(a,u/14,1.46) for u in range(15)]
        m.tube(rnd.choice(['211C21','191519','161419','161219','322932']),
              pts,[.00025+.0016*sin(k*pi/15)**.45 for k in range(15)],5)
    for s in sides:
        for i in range(8):
            a=.0027*i
            spline('312928' if i%3==0 else black,[(.048-a,.08*s,1.697),
              (.043-a,.096*s,1.654),(.04-a*.61,.092*s,1.621),
              (.04,.088*s,1.594+i*.003)],[5,4,3,.15])
    for s in sides:
        for i in range(9):
            a=1.24+i*.062
            pts=[strand(s*a,j*.053,3.2) for j in range(14)]
            m.tube(rnd.choice(['6C5E57','39343B','332E33']),pts,
              [.00014+.00061*sin(k*pi/13) for k in range(14)],5)
    for i in range(13):
        a=i*.00115
        spline(['251C1C','140F12','0C0909','392D2F'][i%4],
           [(.044,.047+a,1.787-a),(.084,.024+a,1.777-a),
            (.106,-.031+a,1.759-a*.85),(.092,-.055+a,1.735-a),
            (.092,-.047+a,1.714-a),(.117,-.021+a,1.707-a),
            (.121,-.013+a,1.713-a)],[1.7,3.4,3.2,2.2,1.2,.69,.06],6,4)
    for i in range(9):
        t=.0014*i
        spline(['272022',black,'3C3030'][i%3],[(.075,.03-t,1.759),(.097,.025-t,1.742),
               (.112,.027-t,1.705),(.123,.039-t,1.677-i*.0018),
               (.111,.052-t,1.66-i*.002)],[3,2.7,2,1.1,.12],6,4)
