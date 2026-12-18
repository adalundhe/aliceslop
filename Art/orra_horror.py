"""The inquest's witnesses. Anatomy, wear and posture for cast.py."""
from math import pi, tau, sin, cos, sqrt, exp
from mathutils import Vector as V, Euler
from random import Random
from nell import shade, curve

sides=(-1,1)
bone='D0B38C'
ivory='E4D7C2'
flesh='AD796E'
ash='9F8A7E'
scar='863B39'
fat='C79879'
skin='BBA390'
paper='CAB794'
gold='B5783F'
iron='58667B'
brass='A67543'
velvet='4A192A'
bruise='47323D'
rust='70392B'
black='0B0911'
pit='190811'
dry='471320'
blood='751325'
wet='AE2E36'
sinew='B06757'
teal='33555B'
sea='678A84'
verdigris='354249'

def cord(c,pts,r,n=7,k=3):
    p=list(map(V,pts))
    ct=(len(p)-1)*k
    rr=[curve(r,i/ct) for i in range(ct+1)] if isinstance(r,list) else r
    m.tube(c,[curve(p,i/ct) for i in range(ct+1)],rr,n)

def drip(p,h,r,c=blood):
    p=V(p)
    end=p+V((.112*r,.84*r,-h))
    cord(c,[p,p+V((.6*r,.5*r,-h*.3)),end],[r,.56*r,.064*r],5,2)
    m.ball(c,end,(.51*r,.46*r,.86*r),7,4)

def mark(p,axis,slope,r,n=7,c=scar):
    p=V(p); a=V(axis); u=V(slope)
    path=[p+a*(i/n)+u*rng.uniform(-.24,.24) for i in range(n+1)]
    m.tube(c,path,r,5)
    for j,b in enumerate(path[1:-1]):
        m.rod('382329' if j%2 else '604438',b-u*.63,b+u*.57+a*.019,.67*r,5)

def mortify(part,q=1.):
    # Make the raw edge of a silhouette catch the light before the raised seams.
    g=m.parts[part]
    for p in g.v:
        x,y,z=p
        p.x+=q*(.003*cos(37*z+13*x+22*y)+.003*sin(48*y-8*z))
        p.y+=q*(.002*sin(57*x+27*y+8*z))
        p.z+=q*.003*sin(54*y+12*x-18*z)

def rotate(key,around,angles):
    p=V(around)
    q=Euler(angles).to_matrix()
    g=m.parts[key]
    g.v=[p+q@(v-p) for v in g.v]

def jaw(api,p,w,h,fish=False,torso=False):
    global m
    m=api
    # Unequal broken arcs of rooted enamel, pulling one side of the lip free.
    x,y,z=p
    c=sea if fish else wet
    m.ball(pit,p,(.36*w,w,h),24,16)
    def lip(a):
        r=1+.141*sin(3*a+.42)+.054*cos(5*a)
        return V((x+w*(.083+.121*cos(4*a+.3)),y+w*r*cos(a),z+h*r*sin(a)))
    m.tube(teal if fish else scar,[lip(tau*j/42) for j in range(43)],
           [(.16+.056*cos(j*.7))*w for j in range(43)],12)
    for s in sides:
        t=pi*.5 if not torso else .0
        band=[lip(t+s*.53+.062*i) for i in range(-9,14)]
        m.tube(c,band,.069*w,7)
    r=Random(825 if not fish else 393)
    for j in range(24 if fish else 16):
        a=tau*(j+r.uniform(-.14,.14))/(24 if fish else 16)
        if cos(a)<-.45 and sin(a)<-.112: continue
        u=lip(a)
        d=V((w*.48,-w*cos(a+.16),-h*sin(a+.03)))
        l=r.uniform(.136,.551)
        if torso: l*=.62
        base=w*r.uniform(.046,.117)
        m.ball(c,u,(.121*w,.127*w,.137*w),9,5)
        cord(bone if j%4 else ash,[u,u+V((.21*w,0,0))+d*l*.32,u+d*l+V((.263*w,0,0))],
             [base,base*.79,base*.16],8)
    for j in range(6):
        a=.62+.193*j
        u=lip(a); v=lip(-a)
        cord(ash if fish else sinew,[u,u.lerp(v,.5)+V((.484*w,.052*w,0)),v],[w*.038,w*.013,w*.044],5)
    if not torso:
        cord('35545A' if fish else '73333A',[(x+.12*w,y,z-h*.5),
              (x+.62*w,y+w*.11,z-h*.43),(x+w*.97,y-w*.22,z-h*.809),
              (x+1.01*w,y-w*.53,z-h*1.242),(x+w*.938,y-w*.681,z-h*1.23)],
             [w*.234,w*.214,w*.195,w*.104,w*.002],11)

def face(p,q,colour=skin,scream=False,blind=False,turn=(0,0,0)):
    # Desiccated socket, tear duct and cracked lower lids. The mouth hangs
    # from the cheek rather than cutting the face in half.
    start=len(m.g.v)
    m.bell(colour,[(-.17,.038,.039,.061),(-.152,.063,.058,.039),
              (-.096,.081,.074,.026),(-.052,.094,.086,.018),
              (-.019,.117,.109,.004),(.024,.106,.098,.002),(.065,.118,.104,0),
              (.114,.096,.089,-.008),(.15,.069,.055,-.012),(.156,.021,.026,-.021)],28)
    for s in sides:
        m.ball(bruise,(.106,.045*s,.032),(.025,.043,.034),12,8)
        m.ball(black,(.121,.042*s,.035),(.019,.037,.026),13,7)
        if not blind and s<0:
            m.ball(ivory,(.133,.042*s,.039),(.014,.022,.015),13,8)
            m.ball(pit,(.147,.04*s,.039),(.004,.006,.007),8,5)
        elif not blind: m.ball(ash,(.132,.044*s,.033),(.011,.015,.009),9,5)
        cord(colour,[(.13,.01*s,.058),(.121,.043*s,.069),(.067,.087*s,.067)],
             [.007,.014,.003])
        cord(ash,[(.124,.019*s,.017),(.127,.046*s,.011),(.102,.077*s,.018)],
             [.003,.005,.002])
        cord(dry,[(.121,.042*s,.009),(.102,.043*s,-.042),(.09,.057*s,-.079),
                (.073,.051*s,-.136)],[.009,.005,.003,.001])
        m.ball(colour,(.012,.093*s,-.011),(.013,.013,.029))
    cord(colour,[(.111,0,.052),(.132,0,-.012),(.141,0,-.028),(.108,0,-.032)],
         [.011,.015,.014,.012],10)
    if scream:
        m.ball(dry,(.101,-.005,-.095),(.017,.041,.062),16,9)
        m.ball(black,(.111,-.006,-.096),(.016,.032,.052),14,8)
        for j in range(6):
            y=(j-2.5)*.008
            m.ball(bone,(.125,y,-.056-.007*(j%2)),(.004,.004,.007))
    else:
        cord(pit,[(.079,-.064,-.077),(.108,-.028,-.068),(.113,0,-.071),
            (.102,.029,-.066),(.084,.054,-.05)],[.002,.007,.008,.005,.001])
    for i in range(start,len(m.g.v)):
        m.g.v[i]=V(p)+(Euler(turn).to_matrix()@m.g.v[i])*q


def vale():
    # Something is lacing the dress from the inside. Empty sleeves have
    # continued to grow through the old cage where a wearer should have been.
    m.part('skirt')
    for j in range(7):
        s=(-1)**j
        x=.36+1.4*sin(j*.53+1.61)
        z=.49+j*.227
        y=1.22*cos(j*1.9+.23)
        x=1.76*sqrt(1-(y/2.)**2)*(.994-.049*j)
        end=V((x+.431,y,z-.01))
        cord(['6D3B3B',ash,flesh][j%3],[(0,.38*s,2.542),(.23+.127*j,.77*s,z+.519),
            (x-.18,y+.06,z-.14),end],[.19,.107,.091,.067],11,5)
        m.ball(skin,end,(.144,.127,.096),12,7)
        for k in range(4):
            u=end+V((.048,(k-1.5)*.052,.021))
            v=V((.035,.119*s,.096*cos(j)))
            cord(ash,[u,u+V((.15,0,.086-.023*k)),u+V((.218,.031*s,.052-.02*k)),u+v+V((.25,-.05,-.06))],
               [.032,.023,.019,.006],6)
        drip(end,.126+.273*rng.random(),.02)
    # Spine joins the torn lower bodice at the back of the cage.
    cord(dry,[(0,0,3.099),(-.29,0,2.378),(.281,0,1.648),(.002,0,.874),(.265,.17,.21)],
         [.518,.536,.351,.23,.078],17,5)
    for j in range(12):
        z=.921+.13*j
        x=.753-.198*(z-1.816)**2
        m.ball(bruise,(x-.342,.114*cos(z*6),z),(.225,.221,.144),12,8)
        cord(rust,[(x-.24,-.28,z-.112),(x-.091,-.04,z),(x-.174,.315,z+.084)],
             [.039,.063,.004],8)
    for i in range(32):
        a=tau*i/32
        x=1.361*cos(a); y=1.401*sin(a)
        fall=.873+.48*cos(a*7)+.367*sin(5*a)
        cord([black,velvet,bruise,dry][i%4],[(.69*x,.7*y,3.076),(.96*x,y,2.55+.346*cos(a)),
            (x*1.189,y*1.149,2.379+.231*cos(a)),(x*1.211,y*1.224,2.299-fall)],
             [.119,.104,.07,.003],7)
    m.part('body')
    # The split in the velvet is sewn together under strain.
    cord(dry,[(.47,0,3.618),(.588,.04,3.91),(.783,-.03,4.384),
        (.776,.071,4.701),(.412,.016,5.111)],[.03,.12,.101,.147,.083],14,6)
    for s in sides:
        for j in range(8):
            z=3.759+.132*j
            x=.823-.435*(z-4.59)**2
            cord(brass,[(x-.172,.484*s,z-.046),(x-.016,.181*s,z+.026),
                  (x+.112,-.143*s,z+.105)],[.024,.018,.006],6)
    m.part('head')
    for j in range(14):
        a=tau*j/14
        p=V((.376*cos(a),.389*sin(a),5.134))
        d=V((cos(a),sin(a),0))
        end=p+d*.28+V((0,0,.21+.206*sin(7.39*j)))
        cord(dry if j%2 else scar,[p,p+d*.102+V((0,0,.261)),end],[.061,.038,.004])
        if j%3==0: drip(end,.136,.017)
    for s in sides:
        m.part(m.armkey('arm',s))
        for j in range(12):
            a=tau*j/12
            d=V((.122*cos(a),.263*sin(a),.22*cos(a)))
            cord([bruise,scar,ash,dry][j%4],[V((-.072,1.649*s,3.53))+d,
                 V((.54,1.968*s,3.211))+d*1.33,V((.981,2.02*s,3.043))+d*1.22,
                 V((1.374,2.011*s,2.967))+d*.88],[.045,.091,.052,.006],8)
        for j,p in enumerate(m.g.tips):
            drip(p,.23+.426*rng.random(),.019)
        for j in range(9):
            p=V((.67,s*(1.074+.151*sin(j*3.1)),4.667+.344*cos(j)))
            cord(dry,[p,p+V((.053,.15*s,-.046)),p+V((-.041,.371*s,-.218))],
                 [.049,.016,.006])
        rotate(m.armkey('arm',s),(0,1.1*s,4.56),(.037*s,-.22 if s>0 else .145,.058*s))

def widow():
    m.part('head')
    face((.346,-.025,2.979),1.916,'B6BAB4',True,False,(.26,-.15,-.11))
    # A woman has pressed both palms to the inside of the glass.
    for s in sides:
        v=V((.523,.256*s,2.942+.135*s))
        cord(ash,[(.135,.173*s,2.418),(.343,.348*s,2.552),v],[.069,.045,.046],10)
        m.ball(skin,v,(.052,.078,.106),12,8)
        for i in range(4):
            p=v+V((.004,(i-1.5)*.033,.049))
            cord(skin,[p,p+V((.036,.015*s,.104)),p+V((.044,(i-1)*.031,.189-.021*abs(1-i)))],
                 [.019,.017,.009])
        for j in range(16):
            y=s*rng.uniform(.17,.424)
            x=.34+rng.uniform(-.22,.075)
            h=rng.uniform(.932,2.086)
            cord([black,'1C1823','2C2333'][j%3],[(.107,.11*s,3.377),(x,y,3.144),
                (x+.054,y*1.136,2.812),(x+.09,y+.117*s,2.351),(x-.171,y+.19*s,h)],
                 [.039,.035,.025,.02,.001],6,4)
    for i in range(10):
        a=tau*i/10
        q=V((.104+.615*cos(a),.616*sin(a),2.478))
        m.panel(sea,[q,q+V((-.085*sin(a),.087*cos(a),-.007)),q+V((.031,.065,-rng.uniform(.09,.367)))],
                (.017*cos(a),.017*sin(a),0))
        drip(q,.052+.271*rng.random(),.017,'7AA39A' if i%2 else dry)
    m.part('body')
    for i in range(14):
        u=.053*i
        v=V((-.081+u*.59,.026*sin(8*i),1.611+u))
        for s in sides:
            q=v+V((.237,.243*s,-.111))
            cord(bone,[v+V((-.211,.144*s,.017)),v+V((.113,.339*s,.016)),q,
                  v+V((.355,.143*s,-.173))],[.027,.032,.026,.003],7)
        if i%4==0: drip(v+V((.238,.242,-.073)),.276,.029)
    for s in sides:
        for name in ('arm','leg'):
            key=m.armkey(name,s)
            m.part(key)
            front=name=='arm'
            sign=1 if front else -1
            p=V((sign*1.188,1.211*s,3.108 if front else 2.511))
            q=V((sign*.876,1.482*s,.679))
            for j in range(12):
                u=(j+.1)/13
                start=p.lerp(q,u)
                d=V((.221*sign,.256*s,.183 if j%2 else -.16))*(.7+.27*cos(j*7))
                cord([sea,verdigris,sinew][j%3],[start,start+d*.48,start+d],[.053,.034,.002],6)
            for j in range(4):
                a=tau*j/4
                d=V((.181*cos(a),.137*sin(a),.187))
                cord(bruise,[p,p+d,p+d*1.8+V((0,.016,-.37)),p+d+V((0,0,-.84))],
                         [.028,.039,.018,.003],6,5)
            if s<0 and front: rotate(key,(.092,.281*s,2.369),(.041,.102,.16))


def hearse():
    m.part('body')
    # The windows are opaque until something presses outward from within.
    for s in sides:
        for i in range(6):
            x=-3.775+1.51*i
            z=4.051+.156*sin(7*i)
            if i!=1:
                face((x,1.759*s,z),2.41+.21*sin(i*3),ash,i%2==0,i%3==0,
                     (.41*cos(7*i),-.31*cos(4*i),s*(pi/2+.42*sin(i))))
            for j in range(2):
                p=V((x+(-.392 if j==0 else .382),s*1.791,z-.29+.286*sin(4*j+i)))
                m.ball(bruise,p,(.103,.036,.17),12,9)
                for k in range(4):
                    b=p+V(((k-1.5)*.052,0,.092))
                    cord(bruise,[b,b+V((.035,.069*s,.121)),b+V(((k-1.2)*.086,.007,.273-.056*abs(k-1)))],
                           [.027,.023,.008],6)
                drip(p,.341+.286*rng.random(),.03,dry)
            for j in range(3):
                u=x-.743+.067*j
                v=u+.226*sin(i*3+j)
                cord([black,'211827',dry][j],[(u,s*1.847,5.103),(v,s*1.944,4.621),
                      (u+.114,s*2.064,3.513),(v-.241,s*2.139,rng.uniform(1.43,3.12))],
                     [.123,.115,.094,.006],8,4)
            sag=.38+.23*cos(i*3)
            cord('372731',[(x-.748,s*1.821,5.031),(x-.397,s*2.033,4.943-.73*sag),
                 (x+.057,s*2.031,4.931-sag),(x+.723,s*1.822,4.981)],
                 [.124,.117,.082,.125],9,5)
        for j in range(5):
            key=m.armkey('arm' if j>1 else 'leg',s)
            m.part(key)
            x=3.762-j*1.88
            for n in range(4):
                delta=(n-1.4)*.092
                cord([dry,blood,bruise,'6E4B53'][n],
                   [(x-.654+delta,s*1.57,2.181),(x-.527+delta,s*1.937,1.667),
                    (x+.003+delta,s*2.156,1.292),(x+.374+delta,s*2.082,.869)],
                   [.057,.069,.036,.019],6)
            mark((x+.431,2.103*s,.558),(.239,-.094*s,-.276),(.082,.002,.033),.016,5,dry)
            # Uneven hand positions, knuckles buckling under the weight.
            if j%2==(1 if s<0 else 0):
                for v in m.g.v:
                    if abs(v.x-x-.32)<.926 and v.z<1.92:
                        v.y+=s*.183*(1.92-v.z)
                        v.x-=.128*(1.92-v.z)
        m.part('body')
    # Lamp shutter and tattered black crepe pull away from the chassis.
    m.part('head')
    m.ball(black,(5.099,0,3.582),(.061,.283,.487),20,13)
    m.ball('702F29',(5.139,0,3.585),(.038,.236,.376),14,10)
    m.ball(pit,(5.163,0,3.584),(.039,.118,.291),13,9)
    m.ball(ivory,(5.192,-.052,3.756),.051)
    for s in sides:
        for j in range(9):
            u=j/8
            cord([black,bruise,dry][j%3],
                 [(4.942,1.27*s,5.132),(5.018,s*(1.297+.421*u),4.574),
                  (5.063,s*(1.137+.511*u),3.611),(5.281,s*(1.226+.583*u),2.24),
                  (5.029,s*(1.434+.564*u),.697+1.194*rng.random())],
                  [.105,.14,.088,.096,.006],7,5)
        cord(dry,[(5.131,0,3.112),(5.126,.491*s,2.745),(5.332,1.05*s,2.129),
                   (5.206,.482*s,.861)],[.093,.097,.044,.002],8)
    m.part('body')
    for i in range(8):
        x=-4.1+1.065*i
        cord(dry,[(x,.14,2.32),(x-.034,-.48,1.307),(x+.398,-.082,1.469),(x+.767,.094,2.244)],
                [.117,.083,.139,.086],9)

def understudy():
    # A wax death mask patched with torn testimony. The under-jaw, lower
    # eyelids and fingers are all pulled up by strands of old black cotton.
    m.parts.pop('head')
    m.part('head')
    face((.066,0,1.619),1.07,'D8C59E',False,False,(0,0,0))
    m.ball('CCBB94',(-.025,0,1.646),(.101,.107,.131),18,12)
    # Project the grain, long split in the mask, and wax chips directly
    # onto the face before the marionette wires are dressed.
    from mathutils.bvhtree import BVHTree
    tree=BVHTree.FromPolygons(m.g.v,m.g.f)
    def cast(y,z,offset=0.):
        p,n,_,_=tree.ray_cast((.5,y*.001,z*.001),(-1,0,0))
        if p is None:return None
        return p+V((offset*.001,0,0))
    def trace(c,yz,r):
        pts=[cast(y,z,.13) for y,z in yz]
        if all(p is not None for p in pts):
            m.tube(c,pts,r*.001,5)
    rand=Random(431)
    # Fractures branch diagonally across the gesso. A few still carry thread.
    for side in sides:
        for j in range(26):
            y=rand.uniform(6,72)*side
            z=rand.choice([rand.uniform(1491,1571),rand.uniform(1700,1752)])
            trace(rand.choice(['AE926E','AB825E','F0D5AC','E2CEAA']),
                 [(y-.28*i+1.4*cos(i*.67),z+2*i) for i in range(8)],.48)
        for j in range(13):
            y=rand.uniform(21,66)*side
            z=rand.choice([rand.uniform(1521,1598),rand.uniform(1703,1736)])
            pts=[cast(y+a,z+b,.86) for a,b in ((0,0),(-2,1),(-.6,3.4),(2.9,5),(1.1,2))]
            if all(p is not None for p in pts):
                m.panel(rand.choice(['97704E','B99372','69432E']),pts,(.0007,0,0))
    for y,z,d in [(-62,1698,1),(68,1574,-1),(-53,1529,1)]:
        spine=[(y+d*(i*1.73+rand.uniform(-1.4,1.4)),z+2.2*i) for i in range(25)]
        trace('553832',spine,1.3)
        for i in (3,8,13,18):
            u,v=spine[i]
            a=cast(u-5,v+3*d,.5); b=cast(u+5,v-3*d,.5)
            if a is None or b is None:continue
            for p in (a,b):m.ball('381E1A',p,.0021,6,4)
            cord('794832',[a,(a+b)*.5+V((.0026,0,0)),b],.0011,5,2)
        u,v=spine[10]
        trace('71492D',[(u-1.4*i*d,v+1.24*i+sin(i)) for i in range(17)],.71)
    for s in sides:
        x=.216;y=.047*s;z=1.659
        if s<0:
            m.ball('EDE3C9',(x,y,z),(.012,.019,.015))
            m.ball(pit,(x+.011,y,z),(.005,.006,.01))
        cord(dry,[(.144,.061*s,1.549),(.17,.034*s,1.511),
             (.116,.05*s,1.461)],[.005,.005,.002])
        for i in range(3):
            y0=.037*s+.011*i*s
            m.rod('623533',(.175,y0,1.541),(.182,y0,1.565),.0025,5)
        cord(black,[(x,y,z-.012),(.154,.069*s,1.602),(.188,.109*s,1.718),
             (.143,.127*s,1.792)],[.003,.002,.002,.001],5)
        for j in range(6):
            a=.33*j
            p=V((.083-.043*j,.074*s,1.671+.041*cos(j*3)))
            m.panel([ivory,paper,bone][j%3],[p,p+V((.034,.016*s,-.093)),p+V((-.011,.076*s,-.184-.084*cos(a))),
                    p+V((-.048,.029*s,-.108))],(0,.004*s,0))
    for s in sides:
        center=(.212,.047*s,1.658)
        m.hoop('694732',center,.018,.015,.0019,'X',20,5)
        for i in range(5):
            a=.63*i
            p=V((.207,.047*s+.029*cos(a),1.658+.018*sin(a)))
            cord('492820',[p,p+V((.002,.001,.008)),p+V((-.004,.005,.014))],
                 [.0014,.0011,.0002],5)
    torn_iris()
    rotate('head',(0,0,1.482),(.285,-.083,-.088))
    m.part('body')
    for s in sides:
        for j in range(6):
            p=V((.123,.043*s,1.126+j*.041))
            cord(black,[p,p+V((.056,.047*s,.034)),p+V((.021,.076*s,.096))],
                 [.003,.002,.004],5)
        m.part(m.armkey('arm',s))
        for i in range(3):
            p=V((.141-i*.021,.309*s,.754-.008*i))
            cord(dry,[p,p+V((.057,.033*s,.171)),p+V((.015,.092*s,.544)),(.007,.221*s,1.426)],
                [.004,.002,.002,.001],5)
        m.part('body')
    m.part('skirt')
    for i in range(22):
        a=tau*i/22
        p=V((-.065+.267*cos(a),.282*sin(a),.679+.105*cos(a)))
        v=V((-.048*sin(a),.049*cos(a),0))
        rise=.193+.171*rng.random()
        u=p+V((.065*cos(a),.076*sin(a),-rise))
        m.panel([paper,bone,'A18A65'][i%3],[p-v,p+v,u+.56*v,u],
              (.004*cos(a),.004*sin(a),0))
        if i%3==0: drip(u,.107,.008,'4C332E')
    paper_record()
    rotate('armR',(0,-.22,1.33),(-.241,.133,.081))
    rotate('armL',(0,.22,1.33),(.51,-.479,.144))

def vesper():
    # The strings have drawn through the kid gloves at the last joint.
    for s in sides:
        m.part(m.armkey('arm',s))
        z=1.082 if s<0 else 1.288
        for i in range(4):
            p=V((.362-.002*i,.349*s,z+.069-.045*i))
            end=p+V((.054,-.031*s,-.004-.034*i))
            cord(scar,[p,p+V((.032,-.009*s,.019)),end],[.012,.01,.004])
            direction=(end-p).normalized()
            base=end-direction*.016
            cord('BC9283',[base+V((.004,0,.006)),end+V((.003,0,.004)),
                end+direction*.005],[.005,.004,.001],8)
            cord('D09B87',[p+V((.002,0,.011)),p+V((.029,-.005*s,.027)),
                 base+V((0,0,.007))],[.002,.002,.001],5)
            cord(dry,[end,end+V((.032,.017*s,-.127)),end+V((-.052,.049*s,-.297-.052*i)),
                 end+V((-.128,.026*s,.029))],[.0021,.0018,.002,.0029],5,4)
        mark((.183,.387*s,z+.017),(.055,.005*s,-.047),(.023,.009*s,.025),.003,5,dry)
    vestiges()
    rotate('head',(0,0,1.48),(-.118,.124,.034))
    rotate('armL',(0,.215,1.344),(.142,-.452,-.031))
    rotate('armR',(0,-.215,1.344),(-.053,.161,-.102))


def crawler(fish):
    m.part('head')
    # The dead face has migrated to the creature's crown. Short labial
    # feelers remain around the split where its jaw should have been.
    if fish:
        face((.474,0,.726),1.19,'81A49E',False,True,(.264,-.219,0))
        for s in sides:
            for j in range(12):
                p=V((.38-j*.051,.201*s,.713+.062*cos(j)))
                d=V((-.119,.148*s,.256+.073*cos(5*j)))
                cord(verdigris,[p,p+.73*d,p+d*.981+V((-.075,.025*s,.096))],
                   [.041,.029,.001],7)
    else:
        face((.452,-.039,.735),1.316,flesh,False,False,(.341,.218,.252))
        for j in range(11):
            p=V((.536+.078*cos(j),-.052+.019*j,.754+.023*sin(j)))
            drip(p,.146*rng.random(),.01)
    for s in sides:
        for j in range(8):
            d=V((.156,.059*s,-.264))
            p=V((.506-.041*j,.251*s,.508+.069*sin(j)))
            cord(sea if fish else wet,[p,p+V((.056,.111*s,-.046)),
                p+d,p+d+V((.086,.04*s,-.127))],[.029,.023,.015,.003],7)
    m.part('body')
    for j in range(12):
        x=.289-j*.075
        for s in sides:
            p=V((x,.317*s,.511+.06*sin(j*7.51)))
            if fish:
                cord(teal,[p,p+V((-.13,.119*s,.217)),p+V((-.28,.181*s,.23))],
                    [.07,.054,.001])
            else:
                cord(bone,[p+V((.063,-.032*s,-.109)),p+V((-.036,.016*s,.089)),
                    p+V((-.102,.086*s,.137))],[.044,.026,.001],8)
                if j%2==0:
                    mark(p,(.116,-.038*s,-.229),(.049,.002,.024),.011,6,wet)
                for k in range(3):
                    b=p+V((rng.uniform(-.051,.046),.016*s,.078*cos(k*8)))
                    m.ball([scar,dry,wet][k],b,rng.uniform(.017,.049),10,6)
    for s in sides:
        for limb in ('arm','leg'):
            m.part(m.armkey(limb,s))
            x=.218 if limb=='arm' else -.424
            p=V((x-.116,.401*s,.657))
            for j in range(4):
                d=V((.081*cos(j),.118*s,.084*sin(j)))
                cord(verdigris if fish else blood,[p+.47*d,p+d,
                   V((x+.08,.551*s,.378))+.32*d,V((x+.202,.497*s,.082))],
                   [.022,.039,.011,.002],6)
            if s>0:
                rotate(m.armkey(limb,s),(x,.225*s,.431),(.027,.036,-.191))

def usher():
    m.parts.pop('head')
    m.part('head')
    face((.139,.005,1.964),1.218,'A7887A',True,True,(.144,-.156,.084))
    m.ball(black,(.034,0,1.974),(.133,.148,.184),18,11)
    m.bell([gold,velvet,brass],[(2.067,.161,.153),(2.085,.171,.156),
       (2.204,.141,.138),(2.224,.134,.144)],25,x=.039)
    m.gem(brass,.189,0,2.138,.046)
    for s in sides:
        cord(blood,[(.288,.052*s,1.994),(.284,.072*s,1.953),
                (.244,.083*s,1.854),(.24,.131*s,1.791)],[.012,.014,.008,.002])
    rotate('head',(0,0,1.911),(.29,-.054,-.107))
    m.part('body')
    # His uniform is still buttoned. The embroidery continues right into
    # the exposed cage. The two halves gape apart with the chest.
    for s in sides:
        for j in range(8):
            z=1.758-.071*j
            p=V((.049,.367*s,z))
            q=V((.296,.223*s,z+.036))
            end=V((.396+.068*cos(j),.11*s,z-.035+.059*sin(j*7)))
            cord(ash,[p,q,end],[.032,.029,.003],8)
            cord(scar,[p,q+V((.006,.017*s,.021)),end+V((-.03,.044*s,.005))],[.027,.016,.002])
            if j%2==0: drip(q+V((.018,0,0)),.123,.011)
        m.part(m.armkey('arm',s))
        for j in range(6):
            d=V((.116*cos(j),.103*s,.109*sin(j)))
            cord([bruise,scar,dry][j%3],[V((-.098,.418*s,1.799))+d,V((-.191,.587*s,1.453))+d,
                 V((-.234,.643*s,1.163))+d,V((.201,.673*s,.821))+d],[.028,.049,.021,.007])
        rotate(m.armkey('arm',s),(-.13,.37*s,1.759),(.062*s,-.197 if s<0 else .068,-.076*s))
        m.part('body')
    cord(scar,[(.239,0,1.821),(.332,-.059,1.58),(.419,-.042,1.312),(.408,.058,1.195)],
         [.032,.038,.022,.003])
    m.ball(blood,(.285,-.031,1.456),(.083,.092,.144),18,12)
    for s in sides:
        for i in range(3):
            p=V((.367,-.04,1.377+.028*i))
            cord(dry,[p,p+V((.004,s*.071,.102)),p+V((-.05,s*.131,.218))],[.009,.012,.002],6)

def watch():
    m.part('head')
    face((.053,0,1.572),.921,'A59388',False,True,(.056,.018,-.09))
    for j in range(12):
        y=(j-5.5)*.019
        start=V((.176-.51*abs(y),y,1.632))
        cord('2C222C',[start,start+V((.038,0,-.091)),
           V((.179,y+.014,1.421)),V((.143,.119*sin(j),1.279+.093*cos(j)))],
           [.004,.003,.003,.001],5)
    rotate('head',(0,0,1.449),(-.174,-.043,.078))
    m.part('body')
    for s in sides:
        for j in range(6):
            y=s*(.138+j*.033)
            p=V((.127,y,1.297))
            cord(bruise,[p,p+V((.019,.013*s,-.118)),
                   p+V((-.011,.003*s,-rng.uniform(.192,.424)))],[.034,.023,.003],6)

def shade_ghost():
    m.part('head')
    face((.151,.002,1.561),1.383,'8F9C93',True,True,(-.265,.09,.044))
    for s in sides:
        for j in range(10):
            p=V((.129,.101*s,1.673))
            q=V((.187-.036*j,.141*s,1.483-.071*sin(j)))
            cord(black,[p,q,q+V((.062,.077*s,-.171)),
                q+V((-.238,.117*s,-.589-.271*sin(j)))],[.019,.017,.008,.001],5,4)
        m.part(m.armkey('arm',s))
        for j in range(8):
            y=(.231+j*.086)*s
            x=-.089-.052*sin(j*7)
            cord(verdigris,[(x,y,1.337),(-.016,y+.062*s,1.174),
                (-.389,y+.131*s,.64+.311*sin(j*.867)),(-.358,y+.193*s,.329+.226*sin(j))],
                 [.037,.027,.011,.002],6)
        m.part('head')
    rotate('armR',(0,-.15,1.287),(.328,-.089,.36))
    rotate('armL',(0,.15,1.287),(-.097,.114,-.421))

def stain(name):
    # Pigment driven by surface coordinates. Recesses and skirt edges pick up more silt.
    for key,g in m.parts.items():
        if name=='vesper' and key=='head': continue
        cache={}
        scale={'vale':.27,'hearse':.265,'widow':.417}.get(name,1.)
        # Flat face colours are baked into the runtime mesh. Use subtle
        # pigmentation so broad cloth and skin read as continuous surfaces.
        weather=.075 if name in ('vesper','paper') else .141
        for i,f in enumerate(g.f):
            code=g.codes[i]
            if code in ('FFCB74','FFE8AD','57C8B7'): continue
            x,y,z=g.v[f[0]]*scale
            grime=sin(x*31.1+z*3.11+y*44.6)+.6*cos(27.8*z+21.67*x)+.26*sin(63*x-36*y+55*z)
            grime+=.4*cos(z*1.88+.56)
            level=max(0,min(6,round((grime+.44)*2.52)))
            target='40232C' if name not in ('drowned','widow','shade') else '142534'
            if code in (wet,blood,dry): target='260714'
            if code in ('110F18','161625','0B0911'): target='1C1620'
            if level:
                k=(code,level)
                if k not in cache: cache[k]=shade(code,target,weather*level/6)
                g.codes[i]=cache[k]

def age(api,name):
    global m,rng
    m=api
    rng=Random('Orra-'+name)
    if name in ('crawler','drowned'): crawler(name=='drowned')
    else:
        {'usher':usher,'hearse':hearse,'vale':vale,'widow':widow,
         'paper':understudy,'vesper':vesper,'watch':watch,'shade':shade_ghost}[name]()
    for key in m.parts:
        q={'vesper':.084,'paper':.43,'vale':1.35,'hearse':1.15,'widow':.88}.get(name,.64)
        if name=='hearse' and key in ('head','body'): q=.611
        mortify(key,q)
    stain(name)


def vestiges():
    """Only surface additions. Work in the sculpt frame before the head tilt."""
    from vesper import point, crease
    m.part('head')
    rand=Random(279)
    # A few broken capillaries, branching under one malar pad and across
    # the alar cartilage. Extend each one with a finer, paler tributary.
    for s in sides:
        for i in range(11 if s==-1 else 6):
            y=s*rand.uniform(37,62)
            z=rand.uniform(1566,1594)
            path=[(y+s*(1.23*k+.63*sin(i+k*2.83)),z-1.15*k+1.21*sin(.86*k+i),.19) for k in range(7)]
            crease(['AC7471','BD8880','995E62'][i%3],path,[.05,.24,.31,.28,.21,.14,.04],5)
            u,v,_=path[2]
            crease('B58380',[(u,v,.18),(u+s*.54,v-1.41,.2),(u-s*.43,v-3.32,.12)],
                   [.17,.14,.03],4)
        for n in range(4):
            y=s*(9+n*2.31)
            crease('B17C74',[(y,1578,.21),(y+s*1.63,1574,.23),
              (y+s*1.38,1572,.24),(y+s*2.32,1568,.14)],[.02,.22,.18,.03],4)
        # A weathered skin, broken hairs interrupting the painted arches.
        for i in range(55):
            y=s*rand.uniform(24,76)
            z=rand.choice([rand.uniform(1560,1593),rand.uniform(1660,1695)])
            r=rand.uniform(.12,.83)
            m.ball(rand.choice(['BB9287','A87569','BE958E','996F63','E5C9B1']),
                   point(y,z,.11),(.00024,r*.001,r*rand.uniform(.00065,.00121)),6,4)
        for i in range(24):
            a=i/23
            y=s*(15+53*a)
            z=1641+14*sin(a*1.64)+s*1.3+rand.uniform(-1.6,3.8)
            crease(rand.choice(['3F3029','6E5853','857167','2C2020']),
                [(y,z,1.18),(y+s*2,z+2.4,2.16),(y+s*7,z+3.1-5*a,1.86),
                 (y+s*9,z+2.8-7*a,.68)],[.14,.47,.28,.028],5)
        for i in range(13):
            y=s*(3+i*.34)
            z=1538+.39*i+1.07*s
            crease('56423C' if i%4 else '96766A',[(y,z,1.04),(y+s*13,z+.05,1.95),
                   (y+s*22,z+1.66,1.51),(y+s*(27+i*.41),z+4+i*.48,.37)],
                   [.16,.36,.32,.036],5)
        for i in range(3):
            crease('956D6C',[(s*58,1622-i*2,.35),(s*67,1624-i*4,.31),
              (s*76,1627-i*6,.12)],[.07,.46,.026],5)
    # A scarred-over thread guide at the corner of his smile.
    for i in range(3):
        y=-45-i*2.24;z=1531+i*2.21
        crease('854A4E',[(y-.73,z-2,.26),(y+.2,z,.62),(y+1.17,z+2,.18)],[.1,.52,.08],5)
        crease('DFC0AE',[(y-.19,z-2,.22),(y+.73,z,.49),(y+1.6,z+1.8,.14)],[.05,.33,.06],5)
    # Tight, irregular stubble below the otherwise immaculate upper lip.
    for i in range(105):
        y=rand.uniform(-43,43)
        z=rand.uniform(1488,1508)+.54*abs(y)
        p=point(y,z,.1)
        m.rod(rand.choice(['88665D','AD8B80','B18F82']),p,
              p+V((.00031,.00021*sin(5*i),-.00085)),(.00024,.00004),4)

def paper_record():
    # Broken cursive lines cut across garment seams. Ray projection follows
    # the folded page; each stroke is kept separate where the page tears.
    from mathutils.bvhtree import BVHTree
    rand=Random(238)
    for key in ('head','body','skirt'):
        m.part(key)
        tree=BVHTree.FromPolygons(m.g.v,m.g.f)
        def project(y,z):
            p,n,_,_=tree.ray_cast((.72,y,z),(-1,0,0))
            return p+V((.0011,0,0)) if p is not None else None
        if key=='head':
            runs=[(-.052,1.706,8),(-.042,1.724,7),(.009,1.565,5),(-.058,1.513,6)]
        elif key=='body':
            runs=[(-.090,1.073+.023*j,rand.randint(8,14)) for j in range(12)]
        else:
            runs=[(-.149,.691+.041*j,rand.randint(10,17)) for j in range(7)]
        for y,z,num in runs:
            h=.009 if key=='head' else .018
            ink=rand.choice(['714538','604440','885E42','794338'])
            for i in range(num):
                lift=rand.uniform(.36,1.17)
                width=rand.uniform(.57,1.09)*h
                if i%5!=4:
                    pts=[project(y+width*dx,z+h*(lift*dz+.037*i)) for dx,dz in
                         [(0,.06),(.43,.42),(.65,.97),(.23,.41),(.25,.09),(.75,.15),(1,.27)]]
                    if all(p is not None for p in pts) and all((p-q).length<h*1.33 for p,q in zip(pts,pts[1:])):
                        m.tube(ink,pts,[v*h for v in (.026,.061,.029,.068,.064,.049,.026)],4)
                y+=width
    m.part('head')

def torn_iris():
    # One wax iris has slid off its axis. The other eye has a stitched lid.
    m.part('head')
    for s in sides:
        if s<0:
            p=V((.227,-.047,1.659))
            m.hoop('795238',p,.0087,.011,.0014,'X',21,5)
            for i in range(16):
                a=i*tau/16
                v=V((0,.0084*cos(a),.0107*sin(a)))
                m.rod('855A37' if i%3 else 'C69953',p+v*.55,p+v,(.00071,.00026),4)
            m.ball('F5E2BA',p+V((.004,.003,.004)),.0017,7,5)
        else:
            for i in range(-3,4):
                y=.047+i*.0054
                d=.013-.00057*i*i
                cord('48211B',[(.215,y,1.658-d),(.227,y+.002,1.656),
                  (.216,y+.004,1.658+d)],[.0019,.0013,.0015],5,2)
        for i in range(3):
            v=V((.217,.047*s+.008*i,1.646))
            cord(['4B1718','721E21','723A32'][i],[v,v+V((-.006,.008*s,-.009)),
                v+V((-.036,.014*s,-.043)),v+V((-.062,.021*s,-.066-.012*i))],
                [.0021,.0031,.0018,.00031],6,3)
