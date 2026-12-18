"""Nell's face. Controls in mm, +X forward. Lid margins, tear ducts and
cheek folds share the curvature of the orbital socket under the brow."""
from math import cos,sin,pi,tau,sqrt,exp
from random import Random
from mathutils import Vector as V
from nell import curve,axis_profile,shade,line,pendant

sides=(-1,1)
ivory='BD8773'
sienna='9A5C50'
umber='351B20'
garnet='8E3542'
ochre='AC6455'
lash='301921'
peach='E89D88'
# Millimetres in head space. The drawing has 1.67 pupil spacings between
# the eye line and the chin. Preserve that length in the unposed mandible.
# Skull radius, half-width and centre. Shape the dental arch separately
# from the ramus so the jaw turns up behind the lips, below the ear.
skull=list(map(V,[
 (1475,4,6,60),(1476.6,11,13,57),(1479,18,19,53.9),
 (1484,26,26,49.4),(1491,37,34,40.5),(1499,51,42,27.4),
 (1507,66,50,14.1),(1516,78,53.4,4.3),(1526,87,55.7,-3.6),
 (1536,93,58.8,-8.6),(1546,97,61.1,-11.7),(1556,99.6,63.4,-13.4),
 (1566,101,65.1,-14.1),(1576,102,66.1,-14.4),(1586,103,66.7,-14.3),
 (1596,104.5,67.5,-14),(1606,105.1,68.8,-13.8),(1616,105,70.2,-13.9),
 (1626,104.4,71.1,-14.4),(1636,102.9,71.4,-15.4),(1646,99.5,70.5,-16),
 (1656,94.1,68.2,-16.8),(1666,86.9,64,-17),(1676,77,57.2,-17),
 (1685,64.3,49.4,-16.8),(1692,51.5,40.3,-16.6),(1698,35.7,28.8,-16.3),
 (1701.5,21.7,17.4,-16.1),(1703,4,5,-16)]))

def gauss(d):return exp(-d*d)

def smile(y):
    return 1517.2-1.73*(y/22)**2+.24*sin(y*.21)+.27*gauss(y/4)

def sculpt(y,z):
    g=gauss
    w=abs(y)
    eye=z-1580-.012*y
    # Supraorbital arch, recessed socket, inner tear trough. Keep the lid
    # opening on the orb rather than extruding it along the nasal bridge.
    orbit=g((w-30.3)/19)
    x=2.56*g((w-27)/23)*g((eye-14)/7.7)-7.4*orbit*g(eye/11.2)
    x-=2.77*g((z-1604)/28)*g(w/56)
    x+=2.14*g((w-46)/10.4)*g((eye-6)/14.1)
    x+=.71*g((w-35)/15)*g((eye+9-.007*(w-32)**2)/2.65)
    x+=1.4*orbit*g((eye+8.5)/6.7)
    x-=1.07*g((w-23)/16)*g((eye+11.8+.32*(w-24))/3.9)
    # The malar ridge runs diagonally into the zygomatic arch. Recess
    # the temple and buccal plane, keeping volume by the nose and lip.
    x+=7.6*g((w-38)/24)*g((z-1558-.32*(w-37))/19)
    x+=5.14*g((w-27)/21)*g((z-1541)/21)
    x-=1.16*g((w-47)/14)*g((z-1533-.39*(w-46))/15)
    nasolabial=w-20+.32*(z-1535)+.006*(z-1535)**2
    x-=.76*g(nasolabial/4.1)*g((z-1533)/13)
    x+=1.93*g((nasolabial-6)/7.2)*g((z-1532)/16)
    x+=1.47*g((w-32)/15)*g((z-1514-.29*(w-32))/12)
    x-=1.7*g((w-60)/12)*g((z-1590)/24)
    # Shallow nasion, paired lateral cartilages, round lobule, alar wings.
    u=y-.48*sin((z-1540)*.091)
    x-=2.21*g(u/12)*g((z-1586)/7)
    x+=10.69*g(u/(7.49+1.44*g((z-1579)/11)))*g((z-1562)/23.6)
    x+=14.28*g(u/10.46)*g((z-1548.3)/10.4)
    x+=1.12*g((w-3.7)/3.7)*g((z-1546)/5.3)
    x+=9.12*g((w-10.48)/4.73)*g((z-1543.6)/6.4)
    x-=1.9*g((w-11.7+.44*(z-1548))/2.1)*g((z-1549)/5.1)
    x+=1.26*g((w-13.4)/2.11)*g((z-1543)/3.5)
    x+=5.45*g(y/3.35)*g((z-1539.8)/5.1)
    x-=5.79*g((w-7.65)/2.8)*g((z-1540.25-.21*(w-8))/2.2)
    x-=1.4*g((w-15.15+.49*(z-1542))/2.8)*g((z-1541)/8.4)
    # Philtrum columns and upper lip tubercle. Gentle compression along
    # the modiolus and a soft pad over the receding chin.
    x+=1.04*g((w-4.3)/2.1)*g((z-1530)/6.6)
    x+=5.15*g(u/23.9)*g((z-1521)/15.7)
    x-=2.01*g((z-smile(y))/2.6)*g(w/25)
    x-=1.56*g((z-1504.1)/3.5)*g(w/16.5)
    x+=3.94*g((z-1490.4)/9.4)*g(w/16.5)
    x-=.62*g(y/4)*g((z-1493)/6)
    x-=1.26*g((w-22.4)/4.3)*g((z-1516)/4.8)
    x+=1.65*g((w-14)/8.3)*g((z-1522+.44*(w-13))/7.4)
    x+=1.98*g((w-15)/9.7)*g((z-1510-.36*(w-13))/7.3)
    x-=.96*g((w-21+.29*(z-1506))/3.74)*g((z-1506)/10)
    x+=1.8*g((w-24)/16)*g((z-1505-.28*(w-18))/13)
    x+=1.31*g((w-8)/5.6)*g((z-1598)/11)
    x-=0.62*g((w-5-.11*(z-1598))/1.26)*g((z-1598)/8)
    for seam,dy,amplitude in ((1608.4,.048,.355),(1616.3,.023,.29),(1621.9,-.017,.136)):
        f=z-seam-dy*y-1.26*sin(.085*y+.3*seam)-.21*sin(.56*y)
        x-=amplitude*g(f/1.14)*g(y/24)
        x+=amplitude*.73*g((f-1.12)/1.22)*g(y/22)
    x-=.25*g((w-4.7-.12*(z-1596)-.55*sin(y))/1.09)*g((z-1596)/6.8)
    x-=.47*g((z-1569+.29*(w-20)+.74*sin(w*.32))/1.28)*g((w-24)/8.6)
    x+=.62*g((y+37)/15)*g((z-1550)/26)-.37*g((y-18)/19)*g((z-1526)/11)
    return x

def contour(y,z,c,rx,f):
    # The front of the face is flatter across the cheeks than an ellipse.
    # Fade behind the cheekbones before the ear rather than pinching the jaw.
    if f<=0:return c+rx*f
    broad=.089*gauss((z-1550)/62)
    return c+rx*f*(1+broad*(1-f*f))+sculpt(y,z)*min(1,1.93*f)

def face(y,z,raise_mm=0):
    _,rx,ry,c=axis_profile(skull,z)
    f=sqrt(max(0,1-(y/ry)**2))
    return V((contour(y,z,c,rx,f)+raise_mm,y,z))*.001

def color(y,z):
    w=abs(y);g=gauss
    orbit=g((w-31)/21)*g((z-1580)/13.2)
    # The cheek colour follows the slope of the zygoma. Subtle,
    # irregular warm patches break up the bridge and the temples.
    pigment=.44*g((w-44)/19)*g((z-1556-.29*(w-40))/13)
    pigment+=.31*g(y/18)*g((z-1546)/11)+.21*g(y/22)*g((z-1520)/10)
    pigment+=.12*g((w-59)/10)*g((z-1600)/28)
    pigment*=1+.13*sin(.26*y+.28*z)*cos(.49*y-.17*z)+.12*sin(y*.7+z*.42)
    cool=g((w-31)/18)*g((z-1569)/5.6)
    dye=shade(ivory,'AB6457',round(orbit*10)/19)
    if cool>.18: dye=shade(dye,'996C7C',round(cool*3)/17)
    return shade(dye,'DB625F',round(pigment*19)/19)

def trace(c,pts,rad,k=3):
    line(c,[face(*p) for p in pts],[r*.001 for r in rad],6,k)

def eyes(s):
    m.finish("eye")
    # The exposed globe has a spherical sclera and a steeper corneal dome.
    # Fade into the canthi only at the edges, keeping the iris convex.
    def globe(w,z):
        orbital=64.73+sqrt(max(0,14.25**2-(w-28.95)**2-(z-1580.22)**2))
        cornea=1.11*gauss(((s*w-30.7*s+2.18)**2+(z-1581.79)**2)/31)
        return orbital+cornea
    def surface(t,v):
        a=max(0,1-t*t)**.84
        y=s*(30.65+t*14.48)
        z=1579.45+.36*s+.88*t+(v*(10.68-.29*s)-4.48)*a
        p=face(y,z,.24)
        edge=min(1,(1-abs(t))/.37)
        p.x+=edge*edge*(3-2*edge)*(globe(abs(y),z)*.001-p.x)
        return p
    rows=[]; colors=[]
    for j in range(37):
        v=j/36
        row=[]; cols=[]
        for i in range(121):
            t=(i-60)/60
            p=surface(t,v)
            y=1000*p.y-30.7*s+2.18
            z=1000*p.z-1581.79-.36*s
            d=sqrt(y*y+z*z)
            c=shade('755453','AD9E99',max(0.,1.-.91*abs(t)**1.66-.76*v**3))
            if abs(t)>.797:c='705050' 
            if t<-.75 or j==0: c='965B51'
            if j>28:c='7A6158'
            if d<6.41:c='213337'
            if d<5.78:
                # Radial striae, amber collarette and reflected skylight.
                spokes=sin(24*y/max(d,.15)+3*z/max(d,.15))
                c=shade('252321','898858',round((.54-z*.077+.13*spokes)*12)/12)
            if 2.7<d<3.46:c='967136' if z<0 else '766445'
            if d<=2.68:c='11151B'
            row.append(p);cols.append(c)
        rows.append(row[::s]);colors.append(cols[::s].__getitem__)
    m.shell(rows,colors,False,False)
    for t,v,r in [(-.05-.233*s,.74,.00064),(-.084+.10*s,.31,.00023)]:
        p=surface(t,v)
        m.finish('gem')
        m.ball('EEE3CA' if v>.5 else 'CCB8A7',p+V((.00044,0,0)),(r*.67,r,r*.84),12,8)
    # Wet lower lid, ending in a tiny meniscus near the tear duct.
    m.finish('skin')
    line('BC8177',[surface(i/20-1,.062)+V((.00042,0,0)) for i in (4,9,15,21,28,33)],
         [.00009,.00031,.00041,.00036,.0002,.00006],5,3)
    for upper in (0,1):
        m.finish("face")
        edge=[surface(k/20-1,upper) for k in range(41)]
        outer=[]
        for k,p in enumerate(edge):
            a=sin(k*pi/40)
            z=p.z*1000+(1 if upper else -1)*(1+(8.8 if upper else 9.8)*a)
            outer.append(face(1000*p.y,z,-.062))
        lid=[]
        for j in range(25):
            t=j/24
            row=[]
            for k,(p,q) in enumerate(zip(edge,outer)):
                f=sin(pi*k/40)**.86
                v=p.lerp(q,t)
                # Wrap the tarsal plate over the sphere and roll back under
                # the orbital rim. The lid crease has an actual overhang.
                if upper:
                    height=1.04*sin(pi*t)+.76*sin(2*pi*t)-.82*gauss((t-.565)/.107)
                    v.z+=.00028*f*sin(2*pi*t)
                else:
                    height=.62*sin(pi*t)+.41*sin(2*pi*t)-.24*gauss((t-.68)/.151)
                v.x+=.001*f*height
                skin=face(v.y*1000,v.z*1000,-.053)
                v=v.lerp(skin,t**2*(3-2*t))
                row.append(v)
            lid.append(row if (s>0)==bool(upper) else row[::-1])
        colors=['B96F60','D7907E','DEA28D','E7B39B','B97C69','C78371','B57366','B77C69'] if upper else [
            'B86660','DE9283','E7AA96','E8AF98','E5AF98','DEA590','D69D87','CF957F']
        m.shell(lid,[color for color in colors for _ in range(3)],False,False)
        m.finish("brow")
        thickness=[.00006+(.00061 if upper else .00018)*sin(k*pi/40)**.52 for k in range(41)]
        m.tube(lash if upper else '9F7460',edge,thickness,8)
        for k in range(8,41,1 if upper else 2):
            p=edge[k];u=k/40*(.87+.19*sin(k*11.2))
            v=1 if upper else -.49
            line(lash if upper else '845046',[p,p+V((.0016,s*u*.001,.0007*v)),
              p+V((.00195,.0039*u*s,.0034*u*v))],[.000138,.000108,.00002],5,2)
    # Individual hairs fan up at the glabella and out towards the temple.
    r=Random(125+s)
    for i in range(113):
        w=r.uniform(10,53)
        sweep=2.3+3.3*min(1,(w-10)/15)
        height=1591.86+5.11*gauss((w-40)/15.4)-1.85*gauss((w-54)/6)+s*.21
        a=r.uniform(-1.93,1.49)
        d=3.2-5.6*(w-10)/43
        trace(r.choice(('4A291F','54322A','37221C')),
              [(s*w,height+a,.18),(s*(w+.49*sweep),height+a*.87+d*.74,.28),
               (s*(w+sweep),height+a*.58+d,.23)],[.074,.092,.012],2)

def lips():
    # Keep upper and lower vermilion, aperture and upper incisors separate.
    # Lip corners meet on the face. Nell is breathing through parted lips.
    def seam(y):
        q=max(0.,1-(y/22.45)**2)
        return smile(y),q
    for upper in (-1,1):
        rows=[]
        for j in range(25):
            t=j/24
            row=[]
            for i in range(121):
                y=(i-60)*.3736
                z,q=seam(y)
                gap=(1.57+.54*gauss(y/7))*q**1.45
                rim=9.83-2.24*gauss(y/3.75)+.83*gauss((abs(y)-6)/3.3) if upper>0 else 10.22
                z+=upper*(gap*(1-t)+t*rim*q**.93)
                lobe=gauss(y/6) if upper>0 else gauss((abs(y)-7)/7)
                depth=-.032+q**1.5*(2.57*(1-t)+(.81*lobe+1.9)*sin(pi*t)**.95)*(1-t*t*.39)
                depth+=.088*sin(2.6*y+.37*sin(4*t+y))*sin(pi*t)
                row.append(face(y,z,depth))
            rows.append(row[::upper])
        m.finish("lip")
        m.shell(rows,'713139' if upper>0 else 'B86960',False,False)
    m.finish('skin')
    rows=[]
    for j in range(9):
        row=[]
        for i in range(81):
            y=(i-40)*.554
            z,q=seam(y)
            row.append(face(y,z+(j-4)*.59*q,.33*q+.16))
        rows.append(row)
    m.shell(rows,'321A1C',False,False)
    for s in sides:
        for k in range(2):
            rows=[]
            for j in range(5):
                row=[]
                for i in range(11):
                    t=i/10
                    y=s*(.14+k*5.1+4.95*t)
                    z,q=seam(y)
                    row.append(face(y,z-.39+.49*k+.19*(2*t-1)**4+.49*j,1.36*q))
                rows.append(row[::s])
            m.shell(rows,'AE9789' if k==0 else '80675C',False,False)

def auricle(s):
    # Projecting helix, forked antihelix, deep concha and soft lobe.
    # The helix runs around the edge and folds inwards above the tragus.
    m.finish('skin')
    def pinna(a,r,d=0):
        h=26.7*r*sin(a)
        u=13.1*r*cos(a)*(1+.22*sin(a))
        x=1.4+u-.23*h
        z=1553.4+h-1.6*cos(a)*r
        pin=2.28*gauss((r-.84)/.132)+1.8*gauss((r-.55)/.135)
        hollow=2.9*gauss((u-2)/6.1)*gauss((h-1)/9.6)
        outer=70.2+5.24*(1-r*r)+pin-hollow-.28*u+.064*h
        outer+=4.5*gauss((h+21)/7.3)
        return V((x,s*(outer+d),z))*.001
    rows=[]
    for i in range(28):
        r=(i+.15)/27.15
        rows.append([pinna(s*j*tau/64,r) for j in range(64)])
    m.shell(rows,[shade('85483D','CA907D',.08+.83*(i/27)**.81) for i in range(28)],caps=False)
    rim=[pinna(.23+5.1*i/56,.885,.3) for i in range(57)]
    m.tube('C18A79',rim,[.0003+.00144*sin(pi*i/56)**.61 for i in range(57)],9)
    def ridge(pts,w,c):
        line(c,[(x*.001,s*y*.001,z*.001) for x,y,z in pts],[v*.001 for v in w],9,4)
    ridge([(7,74,1543),(-1,76,1544),(-5,78,1550),(-6,78,1559),(-9,79,1568)],
         [.2,1.22,1.63,1.22,.05],'CE9882')
    ridge([(-6,77,1558),(-1,77,1560),(4,75,1565)], [1.24,1.26,.15],'CE9882')
    ridge([(11,74,1543),(9,76,1549),(11,74,1554)],[.7,2.41,.63],'C18171')
    m.ball('BA7D69',(.006,s*.073,1.531),(.0067,.0047,.0076),28,18)

def fit_vault(points,hair=False):
    """Reshape above the orbital rim in metres, including the scalp roots."""
    def ease(v):
        t=max(0,min(1,v))
        return t*t*(3-2*t)
    for p in points:
        x,y,z=p
        if z<1.59: continue
        front=ease((x+.059)/.122)
        height=ease((z-1.596)/.111)
        temple=ease((z-1.590)/.047)
        # Keep the supraorbital rim intact. Incline the frontal bone,
        # release the temple before the parietal bulge and round back.
        p.x-=front*(.006*ease((z-1.6)/.053)+.0055*height)
        p.y*=1-temple*(.069+.053*front)*(1-.63*height)
        p.z-=.016*height+.0017*temple*front
        if hair:
            # Keep lift in the upper locks above the compressed scalp.
            p.z+=.007*ease((z-1.658)/.059)

def portrait(api):
    global m
    m=api
    m.part('head')
    m.finish('face')
    rows=[];colors=[]
    for iz in range(347):
        z=1475+228*iz/346
        _,rx,ry,c=axis_profile(skull,z)
        row=[];cols=[]
        for i in range(352):
            a=(i-144)*pi/288 if i<288 else pi/2+(i-288)*pi/64
            y=ry*sin(a)
            x=contour(y,z,c,rx,cos(a))
            # Independent side planes. Carry the jaw back to the gonial
            # angle and fill the masseter between that angle and the arch.
            # The zygoma turns back under the temple, above the ear canal.
            if abs(y)>34:
                g=gauss
                # The ramus descends almost vertically and turns under
                # the masseter. From there the lower border of the bone
                # runs forward and down to the chin, above the throat.
                jaw=1508-.53*(x-6)
                side=2.36*g((x-15)/22)*g((z-jaw-7)/12)
                side+=3.16*g((x-10)/18)*g((z-1532)/23)
                side+=1.72*g((x-6+.19*(z-1511))/15)*g((z-1514)/13)
                side+=2.26*g((x-26)/30)*g((z-1565+.13*(x-21))/11)
                side-=1.65*g((x-34)/20)*g((z-1591)/18)
                y+=side*(1 if y>0 else -1)*min(1,(abs(y)-34)/18)**2
            if z<1538:
                g=gauss
                jaw=1508-.53*(x-6)
                outline=min(1,max(0,(abs(y)-9)/22))
                corner=g((x-8)/15)*g((z-1508)/11)
                relief=g((x-34)/28)*(1.64*g((z-jaw-2)/6.9)-1.82*g((z-jaw+7)/8.5))
                y+=outline*(1 if y>0 else -1)*(relief-.74*corner-3.74*g((x-14)/29)*g((z-1508)/15))
                x-=outline*corner*3.7
                vz=z+outline*(1.22*g((x-34)/28)*g((z-jaw+5)/8)-2.21*corner)
            else: vz=z
            row.append(V((x,y,vz))*.001)
            cols.append(color(y,z) if i<288 else ivory)
        rows.append(row);colors.append(cols.__getitem__)
    m.shell(rows,colors)
    for s in sides:
        eyes(s)
        base=len(m.g.v)
        auricle(s)
        # Carry the back edge of the ear into the mastoid so a backlight
        # never passes straight through the join under the hair.
        m.ball('AF745F',(.002,.062*s,1.551),(.013,.0108,.0215),36,26)
        m.ball('AD7562',(.006,.064*s,1.533),(.008,.0088,.0081),32,22)
        for p in m.g.v[base:]:
            p.z+=.012
            p.y-=s*.0023
            p.x-=.0065
        m.finish('face')
        # Swept alar folds and slightly upturned nostril margins.
        trace('C58470',[(s*3.9,1538.6,-.1),(s*7.3,1538.8,.26),
            (s*10.4,1539.8,.33),(s*12.45,1541.91,.18),(s*13.17,1543.2,-.14)],
            [.04,.29,.31,.22,.025],5)
        base=len(m.g.v)
        m.finish("metal")
        m.hoop('DFAD66',(.008,.078*s,1.526),.006,.009,.0014,'Y',16)
        m.rod('B5783F',(.009,.078*s,1.518),(.012,.079*s,1.504),.0012,6)
        m.finish('gem')
        pendant((.012,.079*s,1.502),.0069,1)
        for p in m.g.v[base:]:
            p.z+=.012
            p.x-=.0065
            p.y-=s*.0023
    lips()
    # The two identifying marks from the illustration, just above the
    # lifted eyebrow and below the cheekbone. Sub-millimetre raised edges.
    m.finish('skin')
    trace('8B5346',[(18,1615,.01),(16.4,1610,.21),(15.9,1606,.19),
                  (16.8,1602,.18),(18.2,1600,.08)],[.018,.27,.53,.4,.03],5)
    trace('D39179',[(17.8,1614,.01),(16.07,1610,.19),(15.32,1606,.16),
                   (16.2,1602,.18),(18,1600,.07)],[.01,.13,.27,.18,.01],5)
    m.ball('864637',face(36.5,1540,.12),(.00034,.0007,.00087),14,9)
    m.ball('98634E',face(-15.4,1494,.09),(.00028,.00052,.00058),12,7)
    fit_vault(m.g.v)
