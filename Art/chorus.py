"""Second company. Generate with Blender --background --factory-startup --python Art/chorus.py."""
from pathlib import Path
import sys
from math import cos, sin, pi, tau
import bpy
from mathutils import Vector as V

ART=Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from cast import (
    make, reset_scene, ball, rod, block, panel, tube, hoop, bell, shell,
    studs, gem, part, armkey, fingers, glove, legs, sides, ink, brass,
    gold, copper, black, cream, white, wet, navy, leather, amber, flame,
    plum, red, wine, blue, steel, silver, jade, teal, boot, bruise, violet,
    pink, ruby, old, tan, ochre,
)
from export_meshes import export_meshes
from lastcall import polish, bake_tint, bent_arm

alabaster='E4DCCD'
bone='BDAF9F'
pearl='C0CBD5'
iron='454450'
blood='821421'
velvet='482142'
ashen='B39694'

import random
from mathutils import Euler

rng=random.Random(1847)
blot='30171F'
graft='782032'
flay='90453C'
offal='4B1623'
bark='634643'
clot='5F1B28'
gris='574045'
tendon='B97D6F'
uncut='CBB2A1'
grease='A58E76'
sallow='A28176'
grave='686454'
verdigris='355052'
pitch='1E141D'
spoil='937661'
rust='8C4C31'
pallor='E2C7A8'
damask='4B2538'
scar='985854'
veins=[offal,blot,flay,graft,scar]
mucosa=[clot,offal,graft,tendon,flay,blood]
tissue=[graft,gris,bark,tendon,grease,scar,clot]


def strand(c,path,r,n=6):
    # Uneven, desiccated strips of tendon.
    tube(c,path,[r*v for v in (1,.84,.62,.035)],n)


def drape(c,p,w,d,q,twist=.41):
    # A slashed scrap of fabric. Both sides catch the light.
    rows=[]
    for i in range(6):
        u=i*.2
        row=[]
        for j in (-1,0,1):
            v=(1.-u**1.6)*j*w
            row.append(V(p)+V(d)*u+V((.021*cos(9*u+j)+v*sin(twist+u),
                              q*sin(4*u)+v*cos(twist+u),.025*j*cos(u*4))))
        rows.append(row)
    shell(rows,c,False,False)
    shell(rows[::-1],c,False,False)


def remains(center,k,turn=(0,0,0),jaw=.71,tone=uncut,grief=False):
    """A sunken skull assembled around its sockets, cheekbones and torn temporalis."""
    rot=Euler(turn).to_matrix()
    def p(x,y,z): return V(center)+k*(rot@V((x,y,z)))
    def bulb(c,xyz,r,n=9,m=6):
        ball(c,p(*xyz),[k*t for t in r],n,m,turn)
    def sinew(c,pts,r,n=6):
        tube(c,[p(*v) for v in pts],[k*t for t in r],n)
    # The upper skull is one changing surface. Its brow, temples, orbital
    # floors and nasal opening deform together under the stretched skin.
    from math import exp, sqrt
    def hill(t,width):
        return exp(-(t/width)**2)
    def form(t,z):
        s=sin(t)
        f=cos(t)
        front=max(0,f)
        cranial=sqrt(max(.012,1-((z-.052)/.152)**2))
        lower=hill(z+.078,.044)
        y=.138*s*cranial*(1-.193*lower)
        x=-.023+.157*cranial*f
        u=abs(y)
        orbit=hill(u-.061,.035)*hill(z-.022,.031)
        cheek=hill(z+.024,.017)*hill(u-.086,.038)
        bridge=hill(u,.019)*hill(z-.011,.054)
        cheekfold=hill(u-.071,.027)*hill(z+.064,.028)
        rim=hill(u-.058,.053)*hill(z-.071+.171*y,.016)
        tip=hill(u,.028)*hill(z+.038,.024)
        nostril=hill(u,.016)*hill(z+.041,.011)
        x+=front*(.036*bridge+.033*cheek-.063*orbit-.036*cheekfold+
                  .024*rim+.041*tip-.032*nostril+.085*lower)
        # Off-centre upper teeth and one collapsed temple.
        x-=.018*hill(y-.114,.037)*hill(z-.039,.057)
        y+=.011*lower-.004*sin(37*z)
        z+=.011*front*sin(18*y)
        shade=tone
        if front>.2:
            if orbit>.36: shade=blot
            elif orbit>.18 or cheekfold>.54: shade=bark
            elif nostril>.18: shade=pitch
            elif cheek>.58 or rim>.55: shade=pallor
            elif cheekfold>.22 or tip>.27: shade=sallow
        return p(x,y,z),shade
    verts=[]
    paint=[]
    n=34 if grief else 20
    for i in range(22 if grief else 14):
        z=-.088+.291*i/(21 if grief else 13)
        v,c=zip(*(form(j*tau/n,z) for j in range(n)))
        verts.append(v)
        paint.append(c.__getitem__)
    shell(verts,paint)
    # A long hooked jaw and flayed connective tissue, drawn back at one side.
    for s in sides:
        bulb(pitch,(.157,.012*s,-.041),(.007,.009,.015),7,4)
        bulb(black,(.093,.06*s,.022),(.018,.034,.019),9,5)
        if grief and s<0:
            bulb(uncut,(.112,.056*s,.017),(.004,.023,.004))
        sinew(grease,[(.137,.022*s,.044),(.126,.047*s,.058),
                  (.098,.092*s,.059),(.061,.116*s,.033)],[.009,.013,.012,.004])
        sinew(tone,[(.049,.112*s,-.027),(.066,.098*s,-.079),(.058,.084*s,-.121),
                    (.079,.056*s,-.149-.022*jaw),(.119,.018*s,-.153-.036*jaw),
                    (.126,.003,-.151-.039*jaw)],[.016,.017,.023,.013,.019,.02])
        for i in range(4 if grief else 1):
            x=.036+i*.017
            sinew(rng.choice(veins),[(x,.104*s,-.024),(x+.006,.095*s,-.062),
                    (x-.008,.071*s,-.108),(x-.013,.063*s,-.139-.019*jaw)],
                    [.009,.007,.005,.003],5)
        for j in range(4):
            y=(.007+.013*j)*s+.007
            x=.129-.003*j*j
            l=rng.uniform(.009,.023)
            if rng.random()<.82:
                rod(rng.choice((grease,bone,pallor)),p(x,y,-.076),p(x+.004,y,-.089-l),(.01*k,.006*k),5)
            if grief and rng.random()<.76:
                z=-.132-.042*jaw
                rod(tone,p(x-.01,y,z-.009),p(x-.01,y,z+l),(.009*k,.005*k),4)
    bulb(blot,(.065,0,-.104-.014*jaw),(.032,.056,.047))
    if grief:
        # Emaciated skin folding over the exposed lower jaw.
        for s in sides:
            sinew(scar,[(.134,.018*s,-.067),(.146,.018*s,-.081),(.122,.057*s,-.084),
                 (.095,.071*s,-.103),(.091,.069*s,-.137)],[.009,.008,.006,.004,.001])
            sinew(tone,[(.022,.116*s,-.003),(.013,.152*s,.014),(-.017,.165*s,-.019),
                  (.001,.132*s,-.062),(.021,.114*s,-.051)],[.013,.018,.016,.019,.009])


def carrion_hand(p,s,k,twist=0):
    """Tapered articulated fingers with an offset thumb and cracked nails."""
    rot=Euler((.23*s,twist,.46*s)).to_matrix()
    def a(x,y,z): return V(p)+k*(rot@V((x,y,z)))
    rows=[]
    for z,u,w in ((-.066,.048,.012),(-.051,.062,.022),
                  (-.021,.059,.028),(.006,.051,.033),
                  (.032,.039,.029),(.067,.034,.019)):
        rows.append([a(u*cos(tau*j/14),w*sin(tau*j/14),z+.009*cos(tau*j/14))
                     for j in range(14)])
    shell(rows,sallow)
    for j in range(4):
        x=.052-.032*j
        l=rng.uniform(.124,.17)*(1.-.089*abs(j-1))
        v=[a(x*.76,0,.024),a(x,-.003*s,-.065),a(x*1.24,.013*s,-l),
           a(x*1.47,-.03*s,-l-.058),a(x*1.67,-.082*s,-l-.089)]
        tube(rng.choice((bone,sallow,grease,uncut)),v,[k*r for r in (.017,.014,.011,.009,.006)],7)
        for t in (1,2):
            ball(scar,v[t],.015*k,6,4)
        rod(pitch,v[-1],a(x*1.67,-.121*s,-l-.091),(.009*k,.0008*k),5)
        strand(flay,[a(x*.86,s*.023,.102),a(x*.76,s*.031,.017),a(x,s*.011,-.063),
                a(x*1.24,s*.023,-l)],.005*k,4)
    tube(uncut,[a(.041,0,.019),a(.087,-.029*s,-.051),a(.111,-.089*s,-.084),
         a(.103,-.12*s,-.061)],[k*r for r in (.022,.018,.013,.003)],7)


def reliquary():
    part('head')
    # Her throat has become the mouth of a cracked church bell. The
    # clapper bears the remains of her face, visible only from below.
    remains((.181,-.018,1.782),1.04,(.21,.028,-.154),1.04,uncut,True)
    ball(black,(-.031,.021,1.796),(.209,.181,.214),14,9)
    for s in sides:
        for j in range(10):
            x=.042+j*.014
            y=s*(.134+.037*cos(j*1.2))
            u=rng.uniform(.021,.094)
            l=rng.uniform(.162,.628)
            strand(rng.choice((ink,black,boot,blot)),
                   [(x,y,1.963),(x+.013,y+s*.046,1.833),(x+.038,
                   y+s*u,1.726-.42*l),(x+.094,y+s*u,1.737-l)],rng.uniform(.007,.028))
    # Torn crepe mourning bonnet with a tarnished brass inner rim.
    rows=[]
    for j in range(8):
        row=[]
        for i in range(51):
            a=-.74+4.59*i/50
            t=j/7
            w=.187+.128*t**2+.019*cos(a*16)
            row.append((-.187+.467*t+.059*sin(a*.8)+.018*cos(a*12),
                        cos(a)*w,1.841+sin(a)*w-.051*t))
        rows.append(row)
    shell(rows,[black,bruise,ink,black,damask,blot,black],False,False)
    shell(rows[::-1],boot,False,False)
    tube(rust,rows[-1],.012)
    for i in range(0,51,5):
        strand(velvet,[rows[0][i],rows[4][i],rows[6][i],rows[7][i]],.019)
    for s in sides:
        for i in range(8):
            a=(i-3.5)*.043
            tube(iron,[(.331,a+.047*s,2.068),(.364,a,1.93),(.373,a-.041*s,1.861),
                    (.361,a-.063*s,1.826)], [.004,.003,.003,.002],4)
        for i in range(5):
            drape(rng.choice((black,ink,velvet)),(-.144,.112*s,1.98),rng.uniform(.042,.127),
                  (rng.uniform(-.779,-.277),s*rng.uniform(.103,.433),rng.uniform(-1.145,-.356)),.095)
    # Ruptured throat and brass clapper hanging in place of the larynx.
    tube(graft,[(.094,0,1.813),(.221,0,1.686),(.27,0,1.577),(.259,0,1.403)],
        [.098,.059,.025,.023],9)
    ball(rust,(.259,0,1.39),(.052,.047,.059))
    for s in sides:
        for j in range(3):
            y=(.038+.049*j)*s
            strand(rng.choice(tissue),[(.257,.064*s,1.72),(.18+.028*j,y,1.588),
                   (.216,y+.039*s,1.533),(.174,y+.069*s,1.393)],.018)
    part('skirt')
    for j in range(26):
        a=tau*j/26
        t=rng.uniform(.64,.994)
        x=cos(a)
        y=sin(a)
        # Suspended whalebone crinoline whose struts have grown through the crepe.
        strand(rng.choice((boot,tendon,gris,bark,blot)),
            [(-.011+.172*x,.213*y,1.016),(-.112+.371*x,.379*y,.609),
            (-.141+.474*x,.463*y,.27),(-.188+.551*x,.486*y,1.-t)],rng.uniform(.009,.022))
        if x<.76:
            drape(rng.choice((bruise,ink,black,damask)),(-.064+.235*x,.251*y,.974),.098,
                 (-.247+.326*x,.334*y,-t),.064,a*-.85)
    for z,r in ((.238,.47),(.524,.39)):
        hoop(bark,(-.148,0,z),r,r*.987,.012,n=35)
    part('body')
    for s in sides:
        for i in range(5):
            z=1.138+i*.063
            w=.17+i*.016
            strand(tendon if i%3==1 else grease,[(-.108,w*s,z+.099),(.077,w*s,z+.036),
                (.183,(w-.088)*s,z),(.197,.019*s,z+.025)],.016+i*.002)
        part(armkey('arm',s))
        p=(.306,.299*s,1.374) if s>0 else (.231,-.393,1.054)
        elbow=V((-.04,.324*s,1.194))
        for j in range(4):
            a=j*.033
            strand(rng.choice(tissue),[(.045-a,.264*s,1.462),elbow+V((a-.059,.049*s,0)),
                   V(p).lerp(elbow,.368)+V((0,s*a-.036*s,.017)),p],.023)
        if s<0:
            carrion_hand(p,s,1.383,-.29)
        else:
            for j in range(4):
                z=1.302+j*.036
                tube(uncut,[(.301,.321,z+.064),(.381,.34,z+.008),(.414,.297,z),
                    (.387,.262,z-.012)],[.018,.016,.012,.007],6)
            hoop(old,(.362,.291,.921),.182,.182,.013)
            for i in range(7):
                a=tau*i/7
                x=.362+.126*cos(a)
                y=.291+.126*sin(a)
                strand(rng.choice(tissue),[(x,y,.912),(x,y,.873),(x+.028,y,.819),
                          (x+.041,y,.693+rng.uniform(-.08,.078))],.012)


def sepulchre():
    # The bearer is protecting a glass-fronted tomb. Bone and iron
    # have grown together along its leaded border.
    part('armL')
    for s in sides:
        for j in range(7):
            z=.716+.173*j
            a=.563+j*.006
            x=.569
            y=.168+s*a
            strand(rng.choice((bark,rust,offal,grease)),
                   [(x-.029,y,z+.095),(x+.016,y+.087*s,z+.044),
                    (x+.081,y+.043*s,z-.039),(x+.136,y-.067*s,z-.107)],.042)
        strand(verdigris,[(.675,.174,2.098),(.594,.519*s+.168,2.021),
                (.523,.681*s+.168,2.083),(.511,.751*s+.168,2.217)],.079)
        for i in range(5):
            a=(.386+i*.047)*s+.168
            z=1.99-.046*i
            drape(rng.choice((leather,blot,offal)),(.647,a,z),.083,(.097,-.129*s,-rng.uniform(.383,.831)),.041)
        # Broken remains held flat by the framework.
        tube(grease,[(.791,.168+s*.062,1.047),(.799,.168+.133*s,.82),(.766,.168+.048*s,.477)],
             [.069,.049,.022],8)
        strand(scar,[(.794,.168+s*.106,1.018),(.872,.168+.177*s,.804),
                 (.812,.168+.109*s,.594),(.773,.168+.056*s,.528)],.032)
        p=(.774,.168+.444*s,1.642)
        tube(sallow,[(.799,.168+s*.079,1.508),(.76,.168+s*.293,1.452),p],[.067,.037,.027],8)
        carrion_hand(p,s,.687,-2.914)
        for z in (.613,1.484):
            strand(rust,[(.608,.168+s*.477,z+.107),(.746,.168+s*.326,z+.018),
                    (.877,.168+s*.135,z-.041),(.89,.168,z-.064)],.022)
    remains((.786,.152,1.714),1.084,(.431,.626,-.161),.81,grease,True)
    tube(offal,[(.779,.168,1.016),(.774,.189,1.356),(.772,.168,1.524),(.777,.133,1.655)],
         [.114,.107,.149,.064],11)
    for j in range(6):
        z=1.167+j*.066
        for s in sides:
            y=.143*sin(j*.323+.77)*s
            strand(rng.choice((bone,sallow,grease,scar)),[(.749,.168,z),
                  (.802,.168+y,z+.047),(.923,.168+y*.617,z-.019),
                  (.933,.168,z+.006)],.024)
        ball(uncut,(.904,.168,z+.01),(.024,.027,.042),7,4)
    # The bearer's own neck is a bundle of exposed vertebrae.
    part('head')
    tube(boot,[(-.116,0,1.992),(-.091,-.081,2.346),(.036,-.178,2.543),(.219,-.282,2.517)],
          [.279,.204,.161,.134],11)
    remains((.241,-.278,2.467),1.681,(-.352,.31,-.441),1.18,grease,True)
    for i in range(13):
        y=-.381+.028*i
        x=.138+.062*cos(i*.43)
        z=2.558+.067*sin(i*.851)
        strand(rng.choice((ink,blot,offal,gris)),[(x,y,z),(x-.192,y-.091,2.465),
              (x-.181,y-.172,2.209),(x-.095,y-.261,1.664+.202*cos(i*.919))],.067)
    # Splintered halo, fan of long funerary pins.
    for i in range(18):
        t=.132+i*.164
        a=rng.uniform(.389,.672)
        c,s=cos(t),sin(t)
        strand(rng.choice((grease,rust,bark,verdigris)),[(-.051,-.195,2.365),
                (-.113,-.195+.134*c,2.39+.173*s),(-.194,-.195+.286*c,2.39+.318*s),
                (-.311,-.195+a*c,2.411+a*s)],.036)
    for s in sides:
        part(armkey('arm',s))
        for j in range(9 if s<0 else 5):
            a=.11+j*.713
            h=rng.uniform(.229,.563)
            u=.146*cos(a)
            y=(.484+.111*sin(a))*s
            strand(rng.choice((sallow,bark,grease,gris,offal)),[(u,y,1.949),(.049+u,y+s*.092,2.091),
                  (u,y+h*.737*s,2.179),(-.201+u,y+(h+.01)*s,2.199+.126*sin(j))],.066)
        if s<0:
            carrion_hand((.32,-.59,.976),s,1.893,-.068)
            for j in range(8):
                x=j*.041-.104
                strand(rng.choice(tissue),[(x,-.572,1.994),(x-.023,-.692,1.554),
                         (x+.149,-.69,1.266),(.32,-.607,.948)],.026)
        part('body')
        for j in range(7):
            drape(rng.choice((offal,verdigris,blot,leather,boot)),
                  (-.158+j*.045,.271*s,1.567),.139,
                  (-.514+.102*j,.225*s,-rng.uniform(.611,1.511)),.079)
        for j in range(6):
            z=1.977-j*.089
            strand(rng.choice((tendon,bark,grease,scar)),[(-.055,.306*s,z),
              (.227,.393*s,z-.125),(.361,.177*s,z-.168),(.375,.061*s,z-.132)],.036)


def chained(p,q,drop,count,r,c):
    a,b=V(p),V(q)
    for j in range(count):
        t=j/(count-1)
        ball(c,a.lerp(b,t)-V((0,0,4*t*(1-t)*drop)),r,6,4)

def caller():
    """The bell ringer. Her veil ends in the same knotted cords as her bell."""
    for s in sides:
        legs('nell',s)
    part('skirt')
    for j in range(3):
        r=.442-j*.029
        z=.094+j*.142
        bell([violet if j==1 else iron,plum if j==1 else ink,black,bruise],
            [(z,r,r*.925,-.131),(z+.025,r*.985,r*.911,-.121),
             (z+.196,r*.892,r*.852,-.108),(.889,.219,.211,-.047),(1.115,.139,.167)],
            56,folds=14,depth=.092,wave=.025,tilt=.051+.082*j)
    part('body')
    bell([black,velvet,ink,black,bruise],[(.886,.211,.251),(1.018,.168,.203),
            (1.172,.111,.139),(1.376,.167,.203,.015),
            (1.538,.147,.244,.003),(1.643,.091,.113)],24)
    for s in sides:
        tube(silver,[(.164,.101*s,1.006),(.113,.062*s,1.164),(.169,.111*s,1.357),
                     (.148,.11*s,1.527)],.006)
        chained((.123,.174*s,1.529),(.206,0,1.421),.067,13,.012,alabaster)
        for j in range(4):
            rod(violet,(.138+j*.011,-.037*s,1.212+.037*j),
                       (.155+j*.011,.037*s,1.247+.037*j),.006,5)
    for s in sides:
        part(armkey('arm',s))
        p=(.306,.299*s,1.374) if s>0 else (.231,-.393,1.054)
        bent_arm(black,(0,.218*s,1.521),(-.04,.324*s,1.194),p,.106,True)
        ball(ink,(0,.253*s,1.436),(.119,.113,.168),14,9,(.32*s,0,0))
        rod(velvet,V(p)-V((.073,0,0)),p,(.071,.09))
        ball(bark,p,(.069,.051,.081))
        if s>0:
            rod(boot,(.362,.291,1.219),(.362,.291,1.502),.032)
            ball(gold,(.362,.291,1.52),.053)
            bell([gold,brass,old,brass,gold],[(.892,.176,.176),(.927,.179,.179),
                (1.001,.124,.124),(1.183,.088,.088),(1.218,.067,.067),(1.229,.043,.043)],
                24,x=.362,y=.291)
            hoop(gold,(.362,.291,1.093),.109,.109,.008)
            ball(copper,(.362,.291,.866),.048)
            rod(iron,(.362,.291,.861),(.362,.291,.932),.018)
    reliquary()


def mimic():
    """An upholstery seam has split open into an anatomy of its own."""
    part('body')
    shape=[(-.241,.041),(.241,.041),(.51,1.474),(.296,1.985),(-.296,1.985),(-.51,1.474)]
    panel(leather,[(-.285,y,z) for y,z in shape],(.491,0,0))
    panel(blot,[(.203,y*.955,1+(z-1)*.963) for y,z in shape],(.038,0,0))
    for x,c,r in [(-.269,brass,.024),(.206,black,.042),(.242,gold,.013)]:
        tube(c,[(x,y,z) for y,z in shape+shape[:1]],r)
    for j,(a,b) in enumerate(zip(shape,shape[1:]+shape[:1])):
        if j==0: continue
        rod(old,(.236,*a),(.236,*b),.025,8)
        studs(gold,(.251,*a),(.251,*b),14,.019)
    for s in sides:
        for j in range(3):
            y=(.298+.084*j)*s
            z=.339+.493*j
            hoop(brass,(0,y+s*.056,z),.171,.064,.021,'Y',16)
            for x in sides:
                rod(old,(.156*x,y-.04*s,z),(.156*x,y+.055*s,z),.027)
    # A broken coffin with a desiccated torso still inside. Rib bones
    # unfurl into a second, asymmetric skeletal embrace.
    part('head')
    ball(blot,(.251,0,1.072),(.111,.36,.693),17,11)
    bell([clot,offal,flay,gris,offal,graft],[(.437,.061,.053),
          (.597,.151,.193,.028),(.854,.124,.142,.067),(1.039,.129,.172,.041),
          (1.356,.181,.234,.086),(1.507,.109,.266,.067),(1.57,.055,.128,.049)],17,x=.241)
    remains((.479,.03,1.601),1.237,(-.508,.514,.244),1.134,grease,True)
    tube(bark,[(.296,-.081,1.374),(.368,.015,1.552),(.514,.054,1.639)],
         [.156,.106,.082],9)
    for i in range(9):
        z=.771+i*.081
        y=.039*sin(i*.615)
        ball(rng.choice((grease,sallow,bark)),(.481+.006*i,y,z),
             (.056,.041,.061),7,5,(0,.18,.23*sin(i)))
    for s in sides:
        for j in range(8):
            t=j/7
            z=.849+t*.543
            reach=rng.uniform(.232,.517)
            y=(.157+.144*t)*s
            p=[(.351,.083*s,z),(.358,y,z+.026),(.541,y+.043*s,z-.024),
               (.514+reach*.59,y-.004*s,z-.051),(.534+reach*.797,y-.067*s,z-.112),
               (.485+reach,y-.114*s,z-.214+rng.uniform(-.062,.069))]
            tube([offal,flay,grease,uncut,sallow],p,[.049,.046,.039,.024,.014,.001],7)
            if j%2:
                q=V(p[4])
                strand(clot,[q,q-V((.011,0,.059)),q-V((.023,.012,.12)),q-V((.023,.019,.206))],.016)
            # Stretched fascia tears apart between adjacent ribs.
            strand(rng.choice(veins),[p[1],p[2],V(p[3])-V((.04,0,.061)),
                    V(p[3])-V((.07,0,.149))],.026)
        for j in range(8):
            u=j*.047
            v=.023+j*.016
            strand(rng.choice(tissue),[(.359,s*.038,1.516),(.426,(.047+u)*s,1.501),
                 (.412,(.14+u*.513)*s,1.226),(.388,(.116+u*.571)*s,.654+v)],.033)
        # Folded shins disappearing back into the lining.
        tube(grease,[(.371,.066*s,.643),(.592,.251*s,.992),(.663,.178*s,.617),(.716,.126*s,.462)],
                 [.071,.068,.031,.022],9)
        ball(uncut,(.592,.251*s,.988),(.061,.053,.085))
        strand(flay,[(.375,.086*s,.656),(.544,.286*s,.93),(.649,.217*s,.607),
                (.689,.12*s,.422)],.041)
    # The hanging cluster is a knot of prolapsed embalming cords.
    for j in range(13):
        u=j*.032-.185
        z=.127+abs(u)*1.031+rng.uniform(-.033,.046)
        v=.047*cos(j*2)
        x=.637+.078*sin(j*1.536)
        tube(rng.choice(mucosa),[(.503,u,.888),(.558,u-.026,.631),
             (x,u+v,z+.105),(x-.077,u+v*.83,z),(x-.14,u-.056,z+.028),
             (.427,u-.036,.517),(.337,u+.038,.714)],
             [.038,.039,.034,.03,.025,.022,.016],6)
    part('body')
    block(old,(.26,0,1.846),(.04,.331,.111))
    block(gold,(.285,0,1.847),(.021,.304,.088))
    for i in range(7):
        block(black,(.3,.033*(i-3),1.847),(.013,.014,.035+.013*(i%2)))
    for s in sides:
        part(armkey('arm',s))
        # The lid halves spread like beetle wings.
        def wing(y,z): return (.265+y*.644,(.399+y*.763)*s,z)
        poly=[wing(.005,.27),wing(.223,.206),wing(.433,1.551),wing(.188,1.926),wing(-.061,1.602)]
        panel(leather,poly,(-.084,.068*s,0))
        tube(brass,poly+poly[:1],.021,6)
        for i in range(6):
            z=.451+i*.196
            ball(copper,wing(.122,z),.025,7,5)
        for j in range(7):
            z=.371+j*.207
            a=rng.uniform(.034,.149)
            b=a+rng.uniform(.14,.231)
            panel(rng.choice((bark,old,leather,blot)),[wing(a,z-.07),
                  wing(b,z+.059),wing(a*.52,z+.263),wing(a*.47,z+.097)],(.027,0,0))
            strand(rng.choice(veins),[wing(a,z),V(wing(b,z+.071))+V((.134,0,0)),
                   V(wing(a,z-.071))+V((.053,0,0)),wing(a,z-.246)],.026)
        for j in range(6):
            p=V(wing(.066+j*.036,1.467+.041*cos(j)))
            v=rng.uniform(.017,.158)
            strand(rng.choice((grease,bone,sallow,scar)),[p,p+V((.076,.089*s,.111)),
                    p+V((.103,.193*s,.216+v)),p+V((.124,.247*s,.426+v))],.043)
        for i in range(2):
            z=.84+.608*i
            p=(.843-.173*i,s*(.446+.236*i),z-.136)
            bent_arm(bark,(.268,.29*s,z),(.617,.224*s,z+.096),p,.112)
            ball(bone,(.616,.229*s,z+.088),.076)
            carrion_hand(p,s,1.216,-.296)
            hoop(iron,(p[0]-.018,p[1],p[2]+.036),.082,.082,.012,'X',14)
    part('extra')
    for j in range(5):
        p=V((.271,(j-2)*.093,.278+.027*cos(j)))
        strand(rng.choice(tissue),[p,p+V((.163,.028,.013)),p+V((.326,.066,-.076)),
                    p+V((.419,.088,-.223))],.039)


def warden():
    """A funeral monument that still protects its charge."""
    part('body')
    bell([rust,iron,boot,old,grave,bark,verdigris],[(.797,.333,.435),(.844,.331,.423),
        (1.256,.245,.309),(1.398,.239,.313),(1.439,.246,.339),(1.691,.304,.394,.03),
        (1.968,.31,.414,.044),(2.134,.164,.211)],24)
    for i in range(4):
        z=1.417+i*.084
        hoop(old,(.008*i,0,z),.243+i*.025,.343+i*.028,.021)
    for s in sides:
        chained((.317,.297*s,1.973),(.369,0,1.897),.066,14,.019,rust)
        panel(wine,[(-.294,.031*s,1.976),(-.219,.407*s,2.115),(-.584,.513*s,.423),
                   (-.682,.161*s,.164),(-.542,.002*s,.315)],(-.018,0,0))
        part(armkey('leg',s))
        y=.219*s
        bell([black,iron,boot,bark,iron,steel,boot],[(.003,.24,.12,.118),(.065,.244,.134,.118),
            (.167,.193,.119,.072),(.214,.114,.12),(.598,.142,.134,-.012),(.68,.124,.127),
            (.824,.139,.138), (1.303,.189,.157)],16,y=y)
        ball(grave,(.121,y,.713),(.124,.132,.166),14,8)
        gem(rust,.236,y,.717,.064)
        for j in range(3):
            hoop(old,(.041 if j==0 else 0,y,[.18,.544,.631][j]),.137,.129,.014,n=14)
        part(armkey('arm',s))
        elbow=(.04,.548*s,1.519)
        wrist=(.498,.342,1.414) if s>0 else (.256,-.586,1.024)
        bent_arm(iron,(0,.374*s,2.048),elbow,wrist,.203)
        ball(grave,(.001,.421*s,1.972),(.281,.241,.239),16,10)
        for j in range(3):
            hoop(rust if j==0 else bark,(-.014,s*(.427+.026*j),1.969-.079*j),
                 .273-.022*j,.238-.019*j,.029,n=16)
        tube(verdigris,[elbow,V(elbow).lerp(V(wrist),.228),wrist],[.123,.161,.098],14)
        ball(bark,V(wrist)+V((.063,0,-.092)),(.098,.076,.132))
        part('body')
    part('armL')
    # A leaded window with a sunburst boss and twelve inlaid rays.
    def shield(y,z): return (.686-.188*abs(y),.168+y,z)
    for s in sides:
        pts=[shield(0,.187),shield(.594*s,.571),shield(.631*s,1.804),
             shield(.327*s,2.066),shield(0,2.144)]
        panel(boot,pts,(-.114,0,0))
        tube(rust,pts,.046,9)
        for i in range(len(pts)-1):
            rod(rust,pts[i],pts[i+1],.032)
            studs(old,pts[i],pts[i+1],8,.032)
        for i in range(8):
            a=(i+.5)*pi/8
            p=shield(.113*s*sin(a),1.254+.113*cos(a))
            tip=shield(.546*s*sin(a),1.254+.742*cos(a))
            rod(rust,p,tip,(.059,.005),6)
        for z in (.754,1.77):
            hoop(old,shield(.301*s,z),.129,.131,.02,'X',14)
    rod(old,shield(0,.267),shield(0,2.092),.031)
    sepulchre()


def scalp(asset):
    if asset=='caller':
        # Left side of the veil is sewn to her scalp.
        part('head')
        for i in range(13):
            z=1.959-i*.026
            h=rng.uniform(.057,.121)
            a=V((.281,.069,z))
            strand(rng.choice((black,ink,damask,velvet,bruise)),
                  [a,a+V((.054,.018,-.083)),a+V((.079,h,-.216)),
                   a+V((.021,h+.061,-.19-.049*i))],.017)
        part('armL')
        for i in range(18):
            t=tau*i/18
            def note(r,z): return (.362+r*cos(t),.291+r*sin(t),z)
            rod(old,note(.15,.97),note(.112,1.082),(.011,.004),5)
            rod(rust,note(.179,.907),note(.191,.882-.028*(i%3)),(.019,.001),5)
        part('body')
        for s in sides:
            for i in range(6):
                p=V((-.047,.249*s,1.487))
                drape(rng.choice((boot,black,ink,damask)),p,.078,
                       (-.192,s*(.097+.028*i),-.41-.047*i),.039)
    if asset=='mimic':
        # Stitches split along both elbows. A tarred shroud still sticks to the skull.
        part('head')
        for i in range(22):
            a=i*2.4
            p=V((.475,.068,1.731))
            q=V((.483+.152*cos(a),.076+.149*sin(a),1.689))
            h=rng.uniform(.157,.643)
            strand(rng.choice((black,pitch,bark,blot,offal)),[p,q,
                 q+V((.023,.043,-.128)),q+V((.11,.151,-h))],.042)
        for s in sides:
            part(armkey('arm',s))
            for i in range(2):
                z=.84+.608*i
                p=V((.843-.173*i,s*(.446+.236*i),z-.136))
                elbow=V((.617,.224*s,z+.096))
                for j in range(9):
                    t=j*tau/9
                    v=V((.067*cos(t),.009*s,.068*sin(t)))
                    strand(rng.choice(tissue),[V((.334,.281*s,z))+v,elbow+v,
                           elbow.lerp(p,.463)+v,p+v*.55],.023)
                for j in range(4):
                    v=V((.076*cos(tau*j/4),.036*s,.048*sin(tau*j/4)))
                    strand(rng.choice(veins),[elbow+v,elbow+v+V((.024,.011,-.082)),
                        elbow+v+V((.039,.014,-.151)),
                        elbow+v+V((.057,.019,-rng.uniform(.173,.429)))],.014)
    if asset=='warden':
        part('head')
        # An ossuary crest overgrown with ossified fungus and bare sutures.
        for i in range(29):
            u=i*.044
            t=i*2.4
            x=.208+.203*cos(t)*sin(u)
            y=-.212+.195*sin(t)*sin(u)
            z=2.458+.266*cos(u)
            ball(rng.choice((rust,graft,bark,gris,grease,blot)),(x,y,z),(.093,.052,.083),8,5,(t,u,.112*i))
            v=V((x,y,z))
            strand(rng.choice((grease,tendon,bark)),[v,v+V((-.024,.031,.073)),
                   v+V((-.086,.061,.111)),v+V((-.183,.097,.198+.099*cos(i)))],.031)
        for i in range(9):
            p=V((.437,-.321-i*.013,2.528+.055*sin(i)))
            strand(rng.choice((scar,bark,graft,gris)),
                  [p,p+V((.019,-.026,-.108)),p+V((-.027,-.044,-.237)),
                   p+V((-.057,.012,-.257-.045*i))],.024)
        part('armL')
        for j in range(9):
            p=V((.866,.166,1.815))
            strand(rng.choice((pitch,blot,offal)),[p,p+V((-.029,.133,.009)),
                        p+V((-.039,.151,-.187)),p+V((-.091,.143+.017*j,-.246-.033*j))],.032)
        for j in range(7):
            z=1.707+.024*j
            tube(verdigris,[(.72,.041,z+.018),(.946,.078,z-.039),
                   (.96,.209,z-.016),(.743,.298,z+.031)],.009,5)


def weather(asset):
    # Crease the fabric and distort soft tissue before smoothing.
    import cast
    from mathutils.noise import noise
    for name,form in cast.parts.items():
        pts=form.v
        for p in pts:
            f=V((noise(p*7.17),noise(p*9.8),noise(p*11.46)))
            p+=f*.014
            p.y+=.028*sin(p.z*4.3)
            if name=='head' and asset in ('caller','mimic','warden'):
                p.z+=.068*p.y


def corrosion(asset):
    if asset=='choir':
        # Wax transforms a knot of old hymn ribbons into oesophagi.
        part('body')
        for j in range(41):
            a=j*2.4
            z=rng.uniform(.487,1.08)
            r=.436-.354*abs(.813-z)
            p=V((r*cos(a),r*sin(a),z))
            f=V((.057*cos(a),.057*sin(a),-.019))
            v=V((.063*sin(a),-.063*cos(a),.173))
            h=rng.uniform(.76,1.582)
            tube(rng.choice((grease,sallow,scar,offal,graft,bark,gris)),
                  [p+v*.81-f,p+v*.391,p+f,p+f*.446-v*.476,
                   p+f*.78-v*.947,p-v*h-V((0,0,.141))],[.037,.049,.041,.034,.018,.002],6)
        part('head')
        for i in range(7):
            a=i*tau/7
            strand(rng.choice((bark,tendon,grease)),[(.134*cos(a),.129*sin(a),1.11),
                   (.204*cos(a),.208*sin(a),1.261),(.247*cos(a),.248*sin(a),1.353),
                   (.319*cos(a),.338*sin(a),1.415)],.034)
    if asset=='penitent':
        part('head')
        for s in sides:
            for i in range(5):
                p=V((.376-.011*i,(.179-.008*i)*s,2.621+.018*i))
                strand(rng.choice((boot,ink,blot)),[p+V((.069,-.086*s,-.028)),p+V((.042,0,.008)),
                   p+V((-.047,.108*s,-.033)),p+V((-.217,.186*s,-.184))],.019)
            for i in range(6):
                x=.261-i*.023
                strand(rng.choice((boot,gris,pitch)),[(x,.149*s,2.547),
                      (x,.233*s,2.477),(x-.041,.286*s,2.429),
                      (x-.086,.311*s,2.309-.045*i)],.031)
        part('body')
        for i in range(5):
            z=2.023-i*.056
            hoop(rust,(-.132,0,z),.189+.016*i,.214+.009*i,.012,n=17)
    if asset=='warden':
        part('armL')
        for s in sides:
            for i in range(8):
                a=.168+s*(.076+i*.074)
                x=.713-.013*i
                z=2.122-i*.04
                strand(rust,[(x-.112,a,z-.258),(x,a,z-.111),(x,a,z),
                      (x-.076,a+.018*s,z+.108+.094*sin(i))],.022)
                ball(old,(x,a,z-.019),.033,6,4)
    if asset=='mimic':
        part('head')
        for j in range(7):
            a=j*.043
            strand(rng.choice((pitch,blot,offal,gris)),
                    [(.381,-.061+a,1.603),(.45,-.062+a,1.878-.347*a),
                    (.519,-.06+a,1.882-.369*a),(.642,-.072+a,1.777-.423*a)],.031)


def dressed(asset,builder):
    builder()
    scalp(asset)
    corrosion(asset)
    weather(asset)


def choir():
    # Voices waxed together around the last funeral candle. Some masks
    # melt off in ribbons, others straining in different directions.
    part('body')
    ball(blot,(0,0,.793),(.337,.351,.384),21,13)
    for i in range(9):
        a=i*2.4-.12
        h=.426+i*.096
        r=.419-.191*(abs(i-4)/4)**2
        x=r*cos(a)
        y=r*sin(a)
        k=rng.uniform(.814,1.392)
        tone=rng.choice((pallor,sallow,bone,grease))
        remains((x,y,h),k,(rng.uniform(-.628,.659),rng.uniform(-.44,.547),a),
             rng.uniform(.36,1.329),tone)
        for j in range(4):
            b=a-.45+j*.312
            w=rng.uniform(.047,.138)
            f=V((cos(b),sin(b),0))
            p=V((x,y,h))
            # Melted wax distorts the outer edge of each face.
            strand(rng.choice((tone,grease,bark)),[p+V((0,0,k*.14)),
                  p+.058*k*f+V((0,0,.116)),p+f*w+V((0,0,.072)),
                  p+f*w+V((0,0,-rng.uniform(.051,.334)))],.043)
            strand(rng.choice((bark,grease,offal)),[p,p+f*.031-V((0,0,.181)),
                     p+f*.027-V((0,0,.278)),p+f*.023-V((0,0,.382))],.029)
    part('extra')
    hoop(rust,(0,0,1.395),.353,.368,.021,n=32)
    for i in range(11):
        a=tau*i/11
        p=V((.317*cos(a),.317*sin(a),1.344))
        rod(brass,p,p+V((.051*cos(a),.051*sin(a),.119)),(.022,.004),6)
        p=V((.124*cos(a),.124*sin(a),.361))
        tube(rng.choice(tissue),[p,p+V((.12*cos(a+1),.113*sin(a+1),-.159)),
            p+V((.099*cos(a+2),.086*sin(a+2),-.306+.044*cos(i)))],[.036,.018,.001],7)
    part('head')
    for i in range(5):
        a=2.399*i
        x=.129*cos(a)
        y=.129*sin(a)
        z=rng.uniform(1.388,1.622)
        bell([grease,pallor,cream],[(1.147,.089,.086),(1.323,.069,.061),(z,.051,.058),
                        (z+.019,.024,.019)],9,x=x,y=y,folds=4,depth=.191,wave=.047)
        p=V((x,y,z+.014))
        strand(amber,[p,p+V((0,0,.051)),p+V((-.023,.018,.079)),p+V((-.051,0,.133))],.032)
    for s in sides:
        part(armkey('arm',s))
        tube(graft,[(-.079,.261*s,.793),(-.161,.681*s,1.136),
                    (-.179,1.094*s,1.289),(-.261,1.553*s,1.265)],
                    [.105,.074,.047,.003],10)
        for j in range(14):
            t=j/13
            m=V((-.126,s*(.345+.817*t),.893+.427*t))
            q=V((-.22,s*(.454+1.188*t),.393+.94*t+rng.uniform(-.327,.139)))
            d=q-m
            k=V((.116,.017*s,-.056))
            # Burned quills and the long drips of a guttering candle.
            tube([graft,grease,bone,bark],[m,m+d*.293+k,m+d*.699,q,q+d*.18],
                 [.071,.078,.038,.019,.002],6)
            strand(rng.choice((pallor,bark,bone)),[m+k,m+d*.283+k,m+d*.674+k*.286,
                  q+V((.03,.018,-rng.uniform(.071,.31)))],.027)
            if j%3:
                drape(rng.choice((sallow,uncut,bark)),m,.07,d+V((0,.037,-.019)),.053)
            strand(grease,[m,m+V((.054,.056*s,.087)),m+V((0,.091*s,.146)),
              m+V((-.021,.138*s,rng.uniform(.151,.316)))],.035)


def inkblot():
    # Pages, quills and tattered tar-black feathers sprouting through his coat.
    part('head')
    for s in sides:
        for j in range(11):
            x=.281-j*.034
            z=2.705-.071*sin(j*.721)
            a=.143+j*.018
            strand(rng.choice((pitch,boot,gris,blot,ink)),[(x,.117*s,z),(x-.057,.186*s,z-.061),
                   (x-.122,a*s,z-.162),(x-.314,a*1.144*s,2.395-j*.034)],rng.uniform(.031,.074))
        # Skin pulls apart beneath the mask's hooked bill.
        tube(graft,[(.238,.057*s,2.533),(.37,.087*s,2.455),(.489,.071*s,2.346),
             (.626,.024*s,2.254)],[.076,.049,.024,.006],8)
        for j in range(7):
            u=j*.039
            h=2.578-u*.627
            y=(.126-.214*u)*s
            strand(rng.choice(tissue),[(.389+u,y,h),(.416+u,y,h-.069),
                  (.407+u,y*.842,h-.121),(.356+u,y*.688,h-.188)],.016)
        for j in range(9):
            v=2.755+.033*j
            p=V((.124,.184*s,v))
            strand(rng.choice((bark,verdigris,ink)),[p,p+V((-.118,.082*s,-.018)),
                  p+V((-.271,.112*s,.054)),p+V((-.341-.031*j,.127*s,j*.018))],.022)
    for s in sides:
        part(armkey('leg',s))
        for j in range(5):
            x=.114-.049*j
            strand(rng.choice(tissue),[(x,.239*s,1.512),(x+.046,.288*s,1.103),
                  (x-.031,.31*s,.703),(x*.45,.303*s,.153)],rng.uniform(.017,.037))
            strand(rng.choice((grease,bark,boot)),[(.066,.301*s,.145),(.126,.308*s,.081),
                  (.189,.317*s,.048),(.229+.033*j,.255*s+j*.04*s,.013)],.021)
        part(armkey('arm',s))
        p=(.243,.331,1.961) if s>0 else (.507,-.459,2.238)
        carrion_hand(p,s,1.109,-.728)
        for i in range(7):
            x=.147-i*.041
            y=s*(.259+.028*i)
            drape(rng.choice((boot,ink,verdigris,bark)),(x,y,2.511),.084,
                  (-.36,.187*s,-rng.uniform(.333,.879)),.061)
        part('body')
        for i in range(6):
            z=2.353-i*.066
            strand(rng.choice((tendon,grease,bark)),[(.099,.097*s,z),(.046,.211*s,z+.056),
                  (-.156,.302*s,z+.028),(-.351,.381*s,z-.087)],.024)
            drape(rng.choice((pitch,grease,verdigris,leather,ink)),(-.182,.171*s,z),
                  rng.uniform(.047,.126),(-.631,.099*s,-rng.uniform(.591,1.298)),.061)
    part('armL')
    for j in range(11):
        z=1.923+j*.034
        x=.496
        y=.139+.04*sin(j)
        rod(brass,(x,y,z),(x,.269+.089*sin(9*j),z),.0036,4)


def penitent():
    """An accountant balancing on two folding stilts, still clutching the ledger."""
    for s in sides:
        part(armkey('leg',s))
        y=.146*s
        tube(boot,[(-.069,y,1.994),(.187,.219*s,1.641),(-.094,.237*s,1.236)],
             [.14,.106,.076],13)
        bell([black,leather,old],[(1.119,.216,.088,.044),(1.152,.201,.086,.042),
             (1.219,.193,.074,.029),(1.271,.081,.081,-.087)],13,y=.237*s)
        block(old,(.009,.231*s,1.093),(.461,.173,.058))
        ball(brass,(.184,.231*s,1.637),.129,12,8)
        ball(black,(.195,.327*s,1.637),.071)
        ball(gold,(.193,.389*s,1.637),.038)
        for d in sides:
            tube(brass,[(-.084,.291*s,1.439),(-.068+.109*d,.291*s,1.102),
                  (-.026+.101*d,.362*s,.689),(.053+.047*d,.294*s,.27),(.067,.303*s,.088)],
                  [.023,.036,.026,.023,.011],7)
        rod(boot,(.067,.303*s,.007),(.069,.305*s,.186),(.069,.039),9)
        for j in range(4):
            z=.303+.18*j
            rod(iron,(-.039,.323*s,z),(.109,.323*s,z+.111),.016,6)
        hoop(brass,(0,.338*s,.597),.122,.121,.021,'Y',17)
    part('body')
    bell([old,leather,'2D4944','233436',ink],[(1.776,.244,.247,-.108),(1.946,.201,.236,-.088),
          (2.031,.151,.213,-.087),(2.311,.221,.296,-.084),(2.49,.231,.286,-.031),(2.639,.139,.154,.056)],23)
    for s in sides:
        panel(teal,[(-.164,.016*s,2.233),(-.192,.231*s,2.11),(-.419,.286*s,1.471),
                     (-.651,.147*s,1.066),(-.489,.034*s,1.518)],(-.022,0,0))
        tube(cream,[(.139,.233*s,2.443),(.211,.108*s,2.428),(.139,.027*s,2.126)],
             [.054,.049,.009],6)
        chained((.119,.161*s,2.319),(.121,0,2.186),.089,13,.011,brass)
    gem(gold,.099,0,2.074,.058)
    part('head')
    ball(boot,(.178,0,2.609),(.224,.185,.219),18,11)
    tube(bone,[(.253,0,2.624),(.439,0,2.572),(.648,0,2.396),(.727,0,2.238)],
         [.144,.119,.062,.003],14)
    bell([ink,brass,black,teal,ink],[(2.725,.311,.296),(2.756,.309,.301),
         (2.779,.183,.19),(2.821,.191,.194),(2.997,.224,.211),(3.019,.218,.221)],24,x=.113)
    for s in sides:
        p=(.294,.129*s,2.629)
        q=(.394,.172*s,2.651)
        rod(boot,p,q,.068,12)
        ball(black,q,(.023,.061,.031))
        rod(rust,(.422,.098*s,2.654),(.394,.22*s,2.639),.008,5)
        studs(iron,(.474,.105*s,2.586),(.663,.041*s,2.416),6,.016)
        tube(brass,[(.452,.119*s,2.55),(.546,.089*s,2.462),(.667,.053*s,2.381),
                   (.726,.009*s,2.246)],[.012,.011,.01,.003])
        part(armkey('arm',s))
        p=(.243,.331,1.961) if s>0 else (.507,-.459,2.238)
        bent_arm(ink,(.041,.279*s,2.439),(-.212,.467*s,2.003),p,.134,True)
        tube(bone,[V(p)+V((-.097,0,-.019)),p],[.079,.081],11)
        ball(bark,p,(.067,.05,.084))
        if s>0:
            block(cream,(.339,.28,2.094),(.141,.319,.389))
            for x in (.248,.425):
                block(leather,(x,.28,2.094),(.038,.362,.422))
            block(wine,(.336,.439,2.094),(.211,.05,.438))
            for j in range(5):
                block(gold,(.336,.465,1.942+.081*j),(.188,.011,.019))
            gem(gold,.458,.283,2.093,.064)
        else:
            rod(copper,(.469,-.422,1.993),(.591,-.509,2.599),(.007,.024))
            ball(black,(.617,-.511,2.648),(.041,.034,.19),9,8,(0,.237,0))

    inkblot()


if __name__=='__main__':
    reset_scene()
    for i,builder in enumerate([caller,mimic,warden,choir,penitent]):
        make(builder.__name__,(0.,i*3.5,0.),lambda: dressed(builder.__name__,builder))
    polish()
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'chorus.blend'),compress=True)
    export_meshes('chorus')
    bake_tint('chorus')

