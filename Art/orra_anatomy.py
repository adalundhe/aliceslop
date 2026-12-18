"""Soft-tissue and cut-cloth profiles for the witnesses, in metres."""
from math import sin, cos, tau, pi, exp
from mathutils import Vector as V
from nell import curve

def line(m,c,points,width,n=10,k=3):
    p=list(map(V,points)); count=k*(len(p)-1)
    radii=[curve(width,i/count) for i in range(count+1)] if isinstance(width,list) else width
    m.tube(c,[curve(p,i/count) for i in range(count+1)],radii,n)

def loft(m,c,keys,n=26,k=3,fold=None,transform=lambda p:p):
    # Upright cross sections, each with an independent bias and two radii.
    profiles=list(map(V,[key[:3] for key in keys]))
    offsets=list(map(V,[key[3:5] for key in keys]))
    count=(len(keys)-1)*k
    rows=[]
    for i in range(count+1):
        t=i/count
        z,a,b=curve(profiles,t)
        x,y=curve(offsets,t)
        ring=[]
        for j in range(n):
            u=tau*j/n
            r=1+(fold(u,z,t) if fold else 0)
            ring.append(transform((x+r*a*cos(u),y+r*b*sin(u),z)))
        rows.append(ring)
    m.shell(rows,c)

def sleeve(m,c,s,shoulder,elbow,wrist,r=.07):
    # An oblique deltoid blends into the sleeve head. The inside elbow
    # compresses first, with excess cloth gathering behind the olecranon.
    a,b,w=map(V,(shoulder,elbow,wrist))
    def cut(t,dx,dy,l,v):
        p=b.lerp(a,t)+V((dx*r,dy*s*r,0))
        return (p.z,l*r,v*r,p.x,p.y)
    loft(m,c,[cut(-.17,-.06,0,.25,.22),cut(-.105,-.12,0,.71,.67),
       cut(.01,-.05,0,.87,.79),cut(.095,.05,0,.82,.83),
       cut(.165,.04,0,.94,.89),cut(.26,.01,-.03,.87,.88),
       cut(.46,.035,.01,1,.94),cut(.69,.07,.02,1.095,1.01),
       cut(.84,.01,.04,1.17,1.11),cut(.98,-.045,-.09,1.13,1.09),
       cut(1.09,-.09,-.21,.97,.91),cut(1.161,-.12,-.37,.66,.61),
       cut(1.188,-.12,-.39,.14,.12)],24,2,
       lambda u,z,t:.028*sin(7*u+5*t)+.045*sin(57*t+3*cos(u))*exp(-((t-.26)*6)**2))
    # Bespoke taper from radius and ulna to shirt cuff with a sewn ridge.
    d=(w-b).normalized()
    v=d.cross(V((0,s,0))).normalized()
    u=v.cross(d)
    def path(t):
        return b.lerp(w,t)+v*(s*r*.115*sin(t*pi))
    def section(col,start,end,f,n):
        rows=[]
        for i in range(n+1):
            t=start+(end-start)*i/n
            q=path(t)
            row=[]
            for j in range(24):
                a=tau*j/24
                pleat=.021*sin(a*6+2*t)+.038*sin(52*t+3*cos(a))*exp(-((t-.24)*4.2)**2)
                row.append(q+(u*cos(a)*.91+v*sin(a))*r*f(i/n)*(1+pleat))
            rows.append(row)
        m.shell(rows,col)
    section(c,-.09,.88,lambda t:curve([.61,.87,.92,1.015,.96,.846,.799,.71,.78,.81],t),22)
    section('383041',.806,.849,lambda t:.818+.023*sin(t*pi),4)
    section(m.white,.852,1.037,lambda t:.69+.065*t+.035*sin(2*t*pi),6)
    m.ball(m.brass,path(.937)+u*(r*.675),r*.127,12,7)
    for i in range(3):
        m.ball('372E3B',path(.74-i*.073)+u*(r*(.679+i*.021)),r*.09,9,6)

def curled_hand(m,x,y,z,s,k,c,pale=False):
    # A palm is a low arch with a broad metacarpal fan, an opposed thumb
    # and a narrowing carpus. The digits have distinct PIP and DIP bends.
    center=V((x,y,z))
    def p(a,b,h):
        return center+k*V((.665*a-.747*b,.747*s*a+.665*s*b,h))
    def orient(t):
        a,b,h=t
        return p(a,b*s,h)
    loft(m,c,[(-.181,.087,.059,.026,-.018*s),(-.137,.163,.074,.024,-.012*s),
         (-.092,.186,.09,.021,-.003*s),(-.014,.162,.099,.006,0),
         (.062,.145,.103,-.017,0),(.144,.122,.091,-.056,.014*s),
         (.239,.101,.073,-.093,.034*s)],22,2,transform=orient)
    tint='77453F' if pale else '593839'
    tips=[]
    for j in range(4):
        a=.143-.083*j
        length=(.392,.456,.428,.329)[j]
        bow=.035-.018*j
        spread=.062-.043*j
        tip=p(a+spread+.023,-.224+.022*j,-length-.077)
        joints=[p(a,-.013,-.087),p(a+.006,.009,-.141),
           p(a+spread*.37,bow,-length*.54),p(a+spread*.5,bow-.008,-length*.661),
           p(a+spread*.79,-.093,-length*.901),p(a+spread,-.145,-length-.022),
           tip,tip+V((.018,-s*.026,-.002))*k]
        width=[.051,.047,.035,.041,.032,.034,.029,.012]
        if j==3:width=[r*.81 for r in width]
        line(m,c,joints,[r*k for r in width],11 if pale else 9,3 if pale else 2)
        # Raised tendons converge at the wrist, away from the webbing.
        line(m,c,[p(-.047,.082,.14),p(.54*a,.086,.037),p(a,.064,-.067),p(a,.039,-.147)],
             [k*r for r in (.006,.015,.022,.013)],8)
        line(m,tint,[p(a+spread*.5-.026,bow+.023,-length*.66),
            p(a+spread*.5,bow+.032,-length*.647),p(a+spread*.5+.027,bow+.024,-length*.65)],.004*k,6,2)
        nail=V((.062,-.101*s,-.053+.048*sin(j*4.78)))
        line(m,'39242C',[joints[-3],tip,tip+nail*k,tip+V((.091,-s*.215,-.087+.058*cos(4*j)))*k],
             [k*r for r in (.027,.032,.019,.001)],9)
        tips.append(tip)
    line(m,c,[p(.043,-.008,.118),p(.12,-.041,.021),p(.181,-.071,-.018),
       p(.225,-.102,-.058),p(.263,-.158,-.133),p(.248,-.227,-.193),p(.216,-.262,-.21)],
       [k*r for r in (.065,.082,.067,.059,.047,.038,.013)],14,3)
    line(m,'51313A',[p(.276,-.17,-.128),p(.256,-.239,-.185),p(.202,-.301,-.215)],
         [k*.028,k*.024,k*.002],9)
    return tips

def bearing_hand(m,x,s,j):
    skin='C4B6B7'
    def p(a,b,z):
        return V((x+a,s*(1.861+b),z))
    loft(m,skin,[(.231,.087,.142,x+.54,s*1.871),(.312,.15,.238,x+.56,s*1.859),
       (.413,.174,.276,x+.54,s*1.846),(.506,.162,.246,x+.487,s*1.852),
       (.596,.167,.202,x+.454,s*1.869),(.717,.156,.177,x+.375,s*1.885),
       (.803,.141,.152,x+.341,s*1.881)],18,2)
    for i in range(4):
        a=(i-1.5)*.127
        h=.052*sin(4*i+3*j)
        length=(1.105,1.174,1.073,.986)[i]+h
        knuckle=p(.682+h,a,.391+.021*sin(i+3*j))
        end=p(length,a*1.31,.054)
        line(m,skin,[p(.558,a,.376),knuckle,p(.791+h,1.15*a,.297+h),
           p(.857+h,a*1.22,.238+h),p(.897+h,a*1.28,.141),
           p(.953+h,a*1.31,.081),end,end+V((.03,0,-.011))],
           [.081,.081,.061,.065,.047,.055,.041,.019],10,2)
        line(m,'4D2529',[p(.977+h,a*1.31,.109),end+V((-.012,0,.04)),end+V((.061,0,-.01))],
              [.029,.033,.003],7,2)
        line(m,'A98E8D',[p(.522,a*.58,.661),p(.636,a*.79,.514),knuckle+V((.069,0,.016))],
             [.012,.024,.026],7,2)
    line(m,skin,[p(.421,-.074,.49),p(.51,-.19,.416),p(.516,-.295,.29),
        p(.553,-.379,.187),p(.661,-.442,.113),p(.759,-.444,.059)],
        [.134,.124,.096,.086,.062,.03],11,3)

def suit(m):
    # Canvas over sternum, hollow under rib cage, and a soft diagonal
    # suspension line between the clavicles and the outside of the upper arm.
    loft(m,'1B1926',[(.824,.119,.157,-.007,0),(.851,.139,.171,-.003,0),
         (.914,.142,.174,0,0),(.982,.127,.156,-.003,0),
         (1.061,.113,.143,-.007,0),(1.109,.118,.147,-.006,0),
         (1.187,.137,.17,-.011,0),(1.246,.147,.191,-.009,0),
         (1.298,.148,.218,-.01,0),(1.337,.135,.239,-.013,0),
         (1.366,.113,.243,-.016,0),(1.391,.092,.199,-.009,0),
         (1.423,.076,.116,-.003,0),(1.442,.064,.081,.002,0)],44,3,
         lambda a,z,t:.022*sin(a*9+9*z)+.024*sin(73*z+4*cos(a))*exp(-((z-1.063)*10)**2))
    for s in (-1,1):
        # Tails are cut on a bias with a rolled edge and a pleat at the vent.
        rows=[]
        for i in range(19):
            t=i/18
            row=[]
            for j in range(13):
                u=j/12
                a=.053+u*(1.47-.47*t)
                sag=.052*(1-u)+.075*cos(u*6+.4*t)
                r=.129+.055*t+.04*t*t+.012*sin(3*pi*u+t)
                row.append(V((-cos(a)*r-.081*t**2,s*sin(a)*(.174+.12*t),
                       1.099-.676*t+sag*t*t)))
            rows.append(row if s>0 else row[::-1])
        m.shell(rows,'1A1727',False,False)
        for edge in (0,-1):
            m.tube('3A3545',[row[edge] for row in rows],.004,7)
        # Overlapping rolled lapels follow the ribcage.
        lapel=[]
        for i in range(22):
            t=i/21
            width=.019+.069*sin(pi*t*.85)
            bias=curve([.009,.025,.059,.104,.114,.062],t)
            row=[]
            for j in range(8):
                u=j/7
                y=bias+.67*width*u
                x=curve([.128,.144,.161,.156,.137,.1],t)-.047*u*u*sin(pi*t)+.009*sin(pi*u)
                row.append((x,s*y,1.056+.38*t-.025*u))
            lapel.append(row if s==1 else row[::-1])
        m.shell(lapel,'363040',False,False)
        m.tube('615463',[row[-1 if s==1 else 0] for row in lapel],.0024,6)

def shirt(m):
    # The bib convexity and pin tucks follow the lapels down to the waist.
    def bib(a,t):
        width=curve([.014,.035,.066,.103,.109,.055],t)
        x=curve([.124,.139,.154,.153,.134,.093],t)
        x+=.0012*cos(a*24)-.013*a*a*sin(pi*t)
        return V((x,width*a,1.063+.37*t))
    m.shell([[bib(j/16-1,i/23) for j in range(33)] for i in range(24)],m.white,False,False)
    for j in range(4):
        b=bib(0,.216+j*.155)
        m.ball(m.boot,b+V((.003,0,0)),(.005,.008,.008),12,7)
        m.ball(m.brass,b+V((.008,0,0)),.0025,7,4)
    m.tube('DCCDB7',[bib(-.14,i/22) for i in range(23)],.0025,6)

def trousers(m,s):
    def fold(u,z,t):
        crease=.032*cos(2*u)+.011*sin(9*u+1.4*z)
        knee=exp(-((z-.508)*19)**2)
        ankle=exp(-((z-.179)*19)**2)
        return crease+(.046*knee+.071*ankle)*sin(116*z+2*sin(u))
    loft(m,'252434',[(.076,.078,.064,.012,.104*s),(.093,.08,.066,.008,.104*s),
        (.117,.069,.06,-.001,.103*s),(.146,.077,.064,-.012,.103*s),
        (.179,.071,.059,-.006,.101*s),(.252,.063,.055,-.002,.098*s),
        (.319,.071,.061,-.011,.097*s),(.387,.072,.061,-.009,.093*s),
        (.455,.062,.056,.009,.087*s),(.489,.067,.058,.017,.084*s),
        (.537,.077,.067,.015,.084*s),(.588,.075,.068,.008,.083*s),
        (.674,.086,.075,.005,.085*s),(.784,.107,.084,-.004,.084*s),
        (.874,.113,.087,-.007,.084*s),(.951,.094,.079,0,.082*s)],26,3,fold)
    line(m,'3D3547',[(.008,.166*s,.118),(-.009,.156*s,.358),(.01,.143*s,.478),
         (.012,.155*s,.683),(-.014,.166*s,.854)],.002,5)
    line(m,'362F3C',[(.077,.101*s,.107),(.059,.099*s,.263),(.067,.096*s,.392),
         (.088,.082*s,.518),(.091,.082*s,.697),(.108,.078*s,.845)],.002,5)
    # The feet are slightly turned out from the line of the knees.
    def out(t):
        x,y,z=t
        return x,.104*s+y+s*.127*x,z
    loft(m,'100E17',[(.004,.148,.046,.086,0),(.014,.156,.052,.086,0),
        (.029,.157,.051,.086,0),(.043,.149,.049,.084,0),
        (.057,.139,.048,.079,0),(.069,.112,.044,.061,0),
        (.102,.072,.042,.014,0),(.143,.056,.043,0,0)],26,2,transform=out)
    for i in range(4):
        x=.061+.014*i
        line(m,'493C42',[out((x,-.035,.074)),out((x,.001,.099-.007*i)),
            out((x,.035,.074))],.0024,5,2)

def puppeteer(m,s,p):
    # Thumb facing his own sternum, four bent fingers with separate proximal
    # and distal folds. The ragged openings align to the exposed flesh.
    def rotate(t):
        x,y,z=t
        return p+V((z,y,-x))
    loft(m,m.boot,[(-.028,.028,.024,-.002,0),(.019,.039,.028,-.006,0),
       (.052,.053,.028,-.011,0),(.081,.053,.023,-.01,0),
       (.104,.048,.019,-.007,0),(.117,.029,.012,-.005,0)],18,2,transform=rotate)
    for i in range(4):
        a=.049-i*.024
        h=p+V((.075,.003*s,a))
        knuckle=p+V((.114,(.015-.002*i)*s,a+.009-.003*i))
        tip=p+V((.15-.002*i,.008*s,.069-.045*i))
        line(m,m.boot,[h,knuckle,p+V((.133,.017*s,(a+.069-.045*i)*.5+.012)),tip],
             [.016,.013,.0105,.0115],10,4)
        m.hoop(m.gold,knuckle,.014,.013,.0021,'X',16,6)
        line(m,'50343F',[p+V((.014,.024*s,.009)),p+V((.065,.028*s,a*.73)),knuckle+V((0,.011*s,0))],
             [.001,.0021,.0016],6,3)
    line(m,m.boot,[p+V((.011,-.011*s,.022)),p+V((.048,-.025*s,.038)),
        p+V((.073,-.047*s,.061)),p+V((.098,-.056*s,.069)),p+V((.115,-.054*s,.061))],
        [.019,.022,.014,.012,.008],12,3)

def coachwork(m,c,size,z):
    # Rolled eaves on the lacquered coach. The broad faces of each rail
    # stay flat between quarter-round corners, even in grazing light.
    x,y,h=(a*.5 for a in size)
    bevel=min(.068,h*.52)
    rows=[]
    for i in range(8):
        bottom=i<4
        theta=(-pi*.5+i*pi/6) if bottom else (i-4)*pi/6
        height=(bevel-h if bottom else h-bevel)+bevel*sin(theta)
        r=.156+bevel*cos(theta)
        row=[]
        for k,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(8):
                a=k*pi/2+j*pi/14
                row.append((sx*(x-.156-bevel)+r*cos(a),sy*(y-.156-bevel)+r*sin(a),z+height))
        rows.append(row)
    m.shell(rows,c)
