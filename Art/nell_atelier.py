"""Nell's travelling dress below the waist. All dimensions are in metres.

The dressmaker's coordinates are angle about the centre front and fractional
drop from the waist. Trim, patterned selvages and the inner layers share these
coordinates even where the cloth is gathered up over the right hip.
"""
from math import cos, sin, exp, pi, tau
from random import Random
from mathutils import Vector as V
from nell import curve, shade, WAIST_RING
from garment_form import bias_fold, cord_rows, release

SIDES = (-1, 1)
DARK, RUSSET, COPPER, BRASS = '1B1319', '512C29', '926047', 'B5783F'


def ramp(cold, warm, strength):
    return shade(cold, warm, round(strength * 9) / 9)


def section(count):
    return [i / count for i in range(count + 1)]


def cord(m, color, path, radius, steps, width=5):
    ts = section(steps)
    sizes = [radius(t) for t in ts] if callable(radius) else radius
    m.tube(color, [path(t) for t in ts], sizes, width)


def plate(m, surface, counts, bands, colors, turn=False, close=False):
    # All rows run counterclockwise when viewed from overhead. Return rows
    # just inside the hem and edges keep the folded cloth visibly thick.
    us = section(counts)
    if close:
        us.pop()
    if turn:
        us.reverse()
    rows = [[surface(u, v) for u in us] for v in bands]
    m.shell(rows, colors, closed=close, caps=False)


def boot(m, side):
    m.part(m.armkey('leg', side))
    y = side * .088

    def skin(samples, colors, radial=32):
        m.shell([[f(tau*j/radial) for j in range(radial)] for f in samples], colors)

    def ring(row):
        z, x, w, b = row
        return lambda a: V((b+x*cos(a), y+w*sin(a), z))

    # Calf muscle, patella and taper of the knitted stocking under the skirt.
    m.finish('wool')
    stocking=list(map(V, [(.202,.045,.038,-.009),(.282,.059,.046,-.016),
        (.348,.066,.055,-.013),(.412,.059,.05,-.006),(.466,.054,.049,.008),
        (.493,.056,.052,.012),(.542,.064,.057,.009),(.646,.08,.068,-.004),
        (.76,.09,.079,-.011),(.839,.095,.084,-.014),(.917,.082,.077,-.004)]))
    skin([ring(curve(stocking,t)) for t in section(16)], '302533', 19)

    # Stacked heel, cut-away waist, bevelled rubber tread and a raised welt.
    m.finish('hide')
    heel=[(.001,.036,.031,-.039),(.005,.037,.032,-.039),
          (.012,.037,.032,-.039),(.014,.035,.031,-.039),
          (.026,.034,.031,-.038),(.032,.035,.032,-.037),
          (.039,.036,.033,-.036),(.044,.037,.033,-.035),
          (.052,.04,.035,-.034),(.061,.047,.038,-.029)]
    skin([ring(row) for row in heel],[DARK,'261B1D','624536','34211D','553427',
                                      '322122','5F3F2E','3B2925','2C1B1C'])
    foot=list(map(V,[(0.,.136,.052,.065),(.004,.138,.053,.065),
        (.012,.139,.054,.065),(.014,.14,.055,.065),(.017,.139,.055,.065),
        (.019,.133,.051,.066),(.027,.132,.052,.066),(.039,.131,.052,.065),
        (.051,.124,.051,.059),(.061,.111,.049,.049),(.068,.097,.048,.037),
        (.082,.077,.047,.017),(.1,.061,.045,.001),(.12,.054,.043,-.007),
        (.139,.05,.042,-.008)]))

    def vamp(a,t,d=0):
        z, rx, ry, bx = curve(foot,t)
        x = bx+(rx+d)*cos(a)
        arch = exp(-((x-.014)/.044)**2)
        toe = max(0,cos(a))**6
        w = ry*(1+.116*cos(a)-.21*arch)+d
        lift = .041/(1+exp((x-.047)*62))+.009*toe
        return V((x,y+w*sin(a)-.0055*side*toe,z+.0015+lift*min(1,1.65*(1-t))))

    dyes=[DARK, '281B1D', '53352B', '634437', '2C181C', '211419', '311E21',
          '382527', '392529', '362327', '322024', '342020', '2D1C21', '291C20']
    skin([lambda a,t=t:vamp(a,t) for t in section(28)],
         [c for c in dyes for _ in range(2)], 52)
    for t,c,r in ((.237,RUSSET,.00145),(.29,'977457',.00095)):
        cord(m,c,lambda u:vamp(u*tau,t,.0007),r,56)
    # Medallion toe cap. Welt stitches follow the last, including toe spring.
    for i in range(40):
        cord(m, '9A7552', lambda u:vamp((i+.58*u)*tau/40,.249,.0017),.00057,1,4)
    for k in range(2):
        cord(m,'67453A' if k else DARK,lambda u:vamp((2*u-1)*(.97-u*.025),
             .33+.327*sin(pi*u)**.78+.022*k,.001),.0011,28)
    for i in range(15):
        u=(i+.5)/15
        m.ball('170E14',vamp((2*u-1)*.97,.372+.325*sin(pi*u)**.78,.0014),.00122,6,4)

    # Wrinkles change direction around the ankle and relax up the shank.
    shaft_profile=list(map(V,[(.067,.066,.045,-.005),(.092,.063,.046,-.006),
        (.124,.055,.045,-.008),(.148,.056,.046,-.01),(.176,.05,.042,-.009),
        (.201,.052,.045,-.011),(.246,.061,.051,-.016),(.284,.069,.057,-.017),
        (.304,.07,.058,-.017)]))

    def shaft(a,t,d=0):
        z,rx,ry,bx=curve(shaft_profile,t)
        wrinkled=exp(-((t-.46)/.24)**2)
        rad=d+wrinkled*(.0032*sin(48*t+3*a+side)+.0021*sin(35*t-5*a))
        rad+=.0016*cos(4*a+2.2*t)*sin(pi*t)
        return V((bx+(rx+rad)*cos(a),y+(ry+rad)*sin(a),
                  z+.014*t**4*cos(a)-.009*(1-t)**3*cos(a)))
    skin([lambda a,t=t:shaft(a,t) for t in section(32)],'322125',32)
    plate(m,lambda u,t:shaft(-.63+1.26*u,t,.0034),14,section(25),'3B2527')
    for s in SIDES:
        plate(m,lambda u,t:shaft(s*(.39+1.48*u+.16*(1-t)),t,.005),
              12,section(24),'3E2829',s<0)
        for a,r,c in ((.392,.0015,RUSSET),(.47,.00072,'976850'),
                      (1.87,.0012,'734F45'),(2.94,.0011,RUSSET)):
            cord(m,c,lambda t:shaft(s*(a+.16*(1-t)),t,.0058),r,27)
    for t,d,c in ((.925,.0055,RUSSET),(.947,.0055,'986C50'),(1,.0055,'633C30')):
        cord(m,c,lambda u:shaft(u*tau,t,d),.0017,48)
    plate(m,lambda u,t:shaft(u*tau,t,.006),48,[.926,.94,.97,.99,1],
          [DARK,'532F2C','53332F','301E23'],close=True)

    # Eight facing pairs of rolled brass eyelets, leather tongues, crossed
    # laces. The overpass rises one cord thickness at each intersection.
    levels=[.253+i*.091 for i in range(8)]
    m.finish('metal')
    def eye(s,t):
        return shaft(s*(.576+.16*(1-t)),t,.0065)
    for s in SIDES:
        for t in levels:
            p=eye(s,t)
            a=s*(.576+.16*(1-t))
            cross=V((-sin(a),cos(a),0))
            cord(m,BRASS,lambda f:p+.00386*cos(f*tau)*cross+V((0,0,.004*sin(tau*f))),
                 .00118,10,4)
    m.finish('cotton')
    for s in SIDES:
        for a,b in zip(levels,levels[1:]):
            def lace(u):
                t=a+(b-a)*u
                angle=s*(1-2*u)*(.576+.16*(1-t))
                return shaft(angle,t,.0065+(.003+.0016*s)*sin(pi*u))
            cord(m,'281819' if s<0 else '412823',lace,.00165,10)
        eyelet=eye(s,levels[-1])
        knot=V((.064,y,.281))
        m.rod('24171B',eyelet,knot,.0019)
        arc=[knot,knot+V((.01,s*.024,.009)),knot+V((.012,s*.04,-.008)),
             knot+V((.01,s*.029,-.012)),knot]
        cord(m,'452A26',lambda u:curve(arc,u),.002,14)
        end=[knot,knot+V((.017,s*.011,-.014)),knot+V((.021,s*.024,-.051)),
             knot+V((.016,s*.021,-.074-.009*s))]
        cord(m,'312126',lambda u:curve(end,u),.00166,10)
        m.finish('metal')
        m.rod(COPPER,end[-1],end[-1]+V((-.002,.001,-.008)),.00176,6)
        m.finish('cotton')
    m.ball('29181B',knot,(.006,.008,.005))


# The waist follows the lower edge of Nell's asymmetric corset belt.
PROFILE = list(map(V,[WAIST_RING,(.949,.136,.167,-.009),
    (.878,.168,.211,-.018),(.798,.184,.229,-.025),(.711,.21,.246,-.034),
    (.626,.236,.265,-.041),(.536,.261,.286,-.053),(.45,.291,.31,-.066),
    (.366,.318,.337,-.075),(.283,.345,.365,-.082)]))


def fold(a,t):
    # Bias in the warp widens one gore as it pinches its neighbour shut.
    return (15*a+1.72*sin(3*a+1.9*t)+.84*sin(7*a-2.4*t)
            +1.16*sin(2*a+.4)*t-.73*sin(5*t+4*a)+.35*cos(8*a+4.2*t))


def bell(x):
    return exp(-x*x)


def sweep(a,t):
    # The free edge falls diagonally across the advancing leg. The back is
    # caught higher under the bow and opens later, in a different direction.
    drag=(.5+.5*cos(a-.03))**2
    shear=.13*t+.63*t*t
    return (a-drag*shear+.11*sin(2*a-.83)*t*t+.025*sin(6*a+4*t)*t
            +.026*sin(9*a-3*t)*sin(pi*t))


def dress(a,t,d=0):
    z,x,y,b=curve(PROFILE,t)
    phase=fold(a,t)
    q=sweep(a,t)
    released=1-exp(-t*t*41)
    # Broad banks of wool with narrow, shaded troughs rather than identical
    # pleats. Secondary creases form part way down and fade before the hem.
    bight=cos(phase)-.33*cos(2*phase-.54)+.095*sin(3*phase+.2)
    fall=.83+.31*sin(4*a-2*t)+.16*cos(8*a+3.51*t)
    split=sin(24*a+1.1*sin(5*a+3*t)-5.1*t+1.3*sin(3*a+7*t))
    radial=d+(.004*(1-exp(-t*18))+.032*t**1.15)*bight*fall
    radial+=t*(.016*sin(6*a+3*t)+.019*cos(3*a-3.5*t)+.008*sin(9*a-1.7*t))
    radial+=released*(.011*split*(.59+.41*cos(7*a+8*t))+.0047*sin(32*a+4*sin(4*a)+9*t))
    # The right hip catches the dress. A fan of compression wrinkles runs
    # from its fastening to the released, heavier cloth below the knee.
    hip=bell((t-.41+.105*sin(a*3+.27))/.184)*(.56+.44*cos(2*a+1.8))
    radial+=hip*(.0067*sin(62*t+9*a+4.6*sin(a*3+6*t))+.0043*cos(37*t-14*a))
    radial+=.0055*sin(33*a-8*t+sin(17*t))*bell((t-.17)/.14)*sin(pi*min(t/.34,1))
    lift=bell((sin((a+.575)*.5))/.142)
    z+=t**1.44*(.036*cos(q)+.021*sin(3*a+1.1)+.015*sin(phase+.51)+.012*cos(7*a)+.046*lift)
    # A turned-under edge puckers and frays at different rates on each fold.
    hem=t**7
    radial+=hem*(.005*sin(35*a+24*t)+.003*sin(59*a-15*t)+.009*cos(18*t+6*a))
    z+=hem*(.0059*cos(29*a+6*t)+.0041*sin(43*a+2.5*cos(7*a))+.0029*sin(67*a))
    z+=t**32*(.0022*sin(83*a)+.0018*sin(121*a-.3))
    # Tuck the overskirt into the belt. Match its side-to-side slope and dip.
    dip=.027*max(0,cos(a))**6-.0027*sin(a+.7)
    z-=dip*exp(-t*14)
    radial+=(.001+.31*dip)*exp(-t*12)
    return V((b+(x+radial)*cos(q), (y+radial)*sin(q)+.005*t*t,z))


def released(a,t,d=0,drop=0):
    p=dress(a,t,d)
    p.z-=drop
    # The bank at the right hip drags the free portions of the skirt.
    # Work in a plane through the measured lower bell at 89% drop.
    # Retain the contour, including the small turned-back ripples.
    weight=release(.69,.865,t)*release(.12,.48,cos(a+.18))
    if not weight:
        return p
    q0=sweep(a,.89)
    angle=q0+.03*sin(2*q0)
    centre=V((-.079,.0043,.394+.034*release(.82,.998,cos(a))))
    slope=.255*(sweep(a,.835)-sweep(a,.945))/(.11*.70)
    return bias_fold(p,centre,angle,slope,weight)


def foundation(m,form=dress):
    m.finish('wool:skirt')
    count=396
    levels=[1,.999,.996,.994,.989,.985,.978,.971,.967,.96,.951,.94,.928,.921]+[.91*(1-t) for t in section(63)]

    def color(t):
        def tint(j):
            a=(j+.5)*tau/count
            fade=.48+.175*cos(fold(a,t))+.13*cos(7*a-3*t)+.08*sin(12*a+8*t)
            fade+=.11*sin(46*a+29*t)*sin(17*a-24*t)
            stain=t**6*(.5+.4*sin(8*a+4*t)+.11*cos(51*a))
            fade-=.28*stain
            if t>.994:return '4D252D'
            if t>.963:return ramp('341723','753640',fade)
            if t>.951:return '371C2B'
            if t>.94:return ramp('401927','723440',fade)
            if t>.928:return '3B1926'
            if t>.921:return '5D3941'
            return ramp('131322','383848',fade)
        return tint

    plate(m,lambda u,t:form(tau*u,t), count,levels,
          [color((a+b)/2) for a,b in zip(levels,levels[1:])],close=True)
    # Inset guards protect the wool from grit. Bias binding returns beneath
    # the edge, above a pleated, scalloped cotton petticoat.
    m.finish('silk:skirt')
    guard=(.021,.012) if form is released else (.036,.015)
    plate(m,lambda u,p:form(u*tau,*p), count,[(.86,-guard[0]),(.965,-guard[1]),
        (.995,-.009),(1,-.003),(1,0)],['1B1220',DARK,'391A23','5B2A2A'],close=True)
    for t,c,r in ((.994,'5F3339',.00125),(.964,'492833',.0012),
                   (.95,'714737',.0011),(.926,'694639',.001)):
        cord(m,c,lambda u:form(tau*u,t,.0018),r,count,4)
    m.finish('cotton:lining')

    def cotton(a,t):
        offset=-.048+.022*t+.0078*sin(76*a+1.3*cos(9*a))*t
        drop=t**3*(.004+.014*(1-cos(38*a))*.5+.006*sin(7*a-.6))
        if form is released:
            return form(a,.717+.282*t,offset,drop)
        p=form(a,.717+.282*t,offset)
        p.z-=drop
        return p

    plate(m,lambda u,t:cotton(tau*u,t),456,[1,.945,.902,.84,.77,.68,.53,.37,.17,0],
          ['AF9377','8C705A','B3A18D','8E7660','73614E','4A3640','3C2C36',DARK,DARK],close=True)
    for i in range(38):
        def lace(t,level=1.):
            a=(i+t)*tau/38
            return cotton(a,level)-V((0,0,.005*sin(pi*t)))
        if form is dress:
            cord(m,'C7AD8C',lace,.0016,10,4)
            for s in SIDES:
                cord(m,'B39B7C',lambda t: lace(.5+.174*s*(1+sin(pi*t)))+
                     V((0,0,.012*t)),.001,4,4)
            continue
        edge=[lace(t) for t in section(10)]
        m.shell(cord_rows(edge,.0016,4,.89),'C7AD8C')
        # Sew the return through the pleat. A purely vertical lift
        # crosses folds that lean out of the plane of the scallop.
        for s in SIDES:
            # Take the third and seventh needle stations on the scallop.
            # Return through the next row of cotton, at stations 4 and 8
            # of the twelve-sample pleat. Only the span hangs free.
            def pickup(t):
                f=.5+s*(.2+.12*sin(pi*t)-t/30)
                return lace(f,1-.055*t)+V((0,0,.005*sin(pi*f)*t*t))
            path=[pickup(t) for t in section(4)]
            m.shell(cord_rows(path,.001,4,.89),'B39B7C')

    # Tonal, raised sprigs embroidered into the folds. Stems and leaves
    # project through the same cut as the base cloth, so they move with it.
    m.finish('silk:skirt')
    for i in range(19):
        a=(i+.214)*tau/19
        for j in range(3):
            v=.853-j*.143-.014*sin(7*a)
            def stem(t):
                return form(a+.033*sin(5*t+i*.6),v+.061*(1-2*t),.0015)
            cord(m,'3D3945',stem,.00064,16,4)
            for s in SIDES:
                for k in range(2):
                    def leaf(t):
                        u=.173+k*.374+t*.338
                        angle=a+.033*sin(5*u+i*.6)
                        return form(angle+s*.072*sin(t*pi*.72),v+.061*(1-2*u),.002)
                    cord(m,'413945' if k else '373348',leaf,
                         lambda t:.00025+.00084*sin(pi*t),8,4)
    for i in range(9):
        cord(m,'393648',lambda t:form(.37+i*tau/9,.2+t*.725,.0012),.0009,54,4)


def panel(a,t,d=0):
    # Two hip pickups expose the dark dress through the high points.
    # The extra length is gathered into deep pointed folds on the sides.
    peak=bell((a+1.264)/.264)+.51*bell((a-1.49)/.378)
    fall=.3-.058*cos(a)+.081*sin(a)**2+.198*peak
    fall+=.023*sin(7*a+.6)+.018*cos(12*a+.71)-.021*sin(3*a)
    fall-=.044*exp(-((a+.34)/.108)**2)
    phase=11*a+1.05*cos(3*a+4*t)+1.24*t
    roll=(1-cos(phase))*.009+.004*sin(18*a+.77*t)
    gathering=.0041*sin(29*a+6*t)*sin(pi*t)**2
    gathering+=.0052*cos(23*t+8*a+3.2*sin(5*a))*t*sin(pi*t)
    depth=.0016+.01*t+t**1.2*roll+gathering
    p=dress(a,t*fall,d+depth)
    p.z+=.013*t**2*sin(phase+.73)+.008*t**3*cos(17*a+.62)+.003*t**4*sin(39*a+.61)
    return p


def overskirt(m):
    m.finish('silk:panel')
    sectors=348
    levels=[1,.981,.966,.945,.922,.892,.861,.834,.796,.754,.699,.646,.589,
            .534,.47,.416,.357,.303,.249,.198,.142,.093,.053,.027,0]
    levels=sorted(levels+[(a+b)/2 for a,b in zip(levels,levels[1:])],reverse=True)
    def red(t):
        def tone(j):
            a=tau*(j+.5)/sectors-pi
            k=.42+.14*t+.131*cos(11*a-2*t)+.08*sin(7*a+5*t)+.1*cos(19*a)
            if t>.983:return '68293A'
            if t>.963:return '491727'
            return ramp('401729','872D42',k)
        return tone
    plate(m,lambda u,t:panel(tau*u-pi,t),sectors,levels,
          [red((a+b)*.5) for a,b in zip(levels,levels[1:])],close=True)
    plate(m,lambda u,p:panel(tau*u-pi,*p),sectors,[(.795,-.006),(.924,-.006),
        (.98,-.005),(1,-.004),(1,0)],['401626','361322','481420','983E47'],close=True)
    for d,c,w in ((.994,'9C4651',.0015),(.948,'AD7958',.0013)):
        cord(m,c,lambda u:panel(u*tau-pi,d,.0017),w,sectors,5)
    for s in SIDES:
        for a in (.323,.826,1.307,2.18,2.66,3.12):
            cord(m,'6C323C',lambda t:panel(s*a,t,.0011),.00107,45,4)

    # Gilt thread rises through narrow ogees to individual clove-shaped
    # finials. A second, wandering line loops beneath the apex.
    for i in range(24):
        def edge(t,h):
            return panel((i+t)*tau/24-pi,.936-h,.002)
        cord(m,'B37A50',lambda t:edge(t,.103*(1-abs(2*t-1)**.77)**1.5),
             .00124,12,4)
        for s in SIDES:
            def petal(t):
                return edge(.5+s*.109*sin(pi*t),.096+.113*t)
            cord(m,'AA704A',petal,lambda t:.0009+.00038*sin(pi*t),6,4)
            def scroll(t):
                return edge(.5+s*(.087*t+.153*sin(2.42*t)),.085+.047*sin(4.1*t))
            cord(m,'916049',scroll,lambda t:.0007+.00064*cos(pi*t*.5),6,4)
        m.ball('C79769',edge(.5,.215),.00246,6,4)


def watch_chain(m):
    # A double swag across the right hip. A raised mounting plate at
    # either end holds two chains with alternating link orientations.
    m.finish('metal:chain')
    start,end=-.734,-1.862
    def mount(u):
        a=start+(end-start)*u
        return panel(a,.426+.021*u,.008)
    for u in (0,1):
        p=mount(u)
        angle=start if u==0 else end
        v=V((cos(angle),sin(angle),.26)).normalized()
        side=V((-sin(angle),cos(angle),0))
        up=v.cross(side)
        m.ball('875437',p,(.014,.014,.014),14,8)
        cord(m,BRASS,lambda t:p+v*.004+
             .013*(cos(tau*t)*side+sin(tau*t)*up),.0018,16)
        m.finish('gem:chain')
        m.ball('592F36',p+v*.01,.0072,10,6)
        m.finish('metal:chain')
    near,far=mount(0),mount(1)
    for row in (0,1):
        def point(t):
            a=start+(end-start)*t
            bow=sin(pi*t)
            # The two curves hang over the skirt rather than sinking between
            # folds. Lift the chain out from the surface before adding sag.
            # Filter out the small fabric folds. Gravity shapes the chain
            # between two attachment points, independently of the piping.
            p=panel(a,.426+.021*t,.008)
            p.z=near.z*(1-t)+far.z*t-bow*(.083+.056*row)
            p+=V((cos(a),sin(a),0))*bow*(.041+.021*row)
            return p
        # Identify equal arc lengths to keep each hand-made link the same
        # size on the steep, rising ends and near the bottom of the drape.
        pts=[point(u) for u in section(160)]
        lengths=[0.]
        for p,q in zip(pts,pts[1:]):
            lengths.append(lengths[-1]+(q-p).length)
        n=round(lengths[-1]/.0108)
        def position(u):
            l=u*lengths[-1]
            i=next(k for k in range(1,len(pts)) if lengths[k]>=l)
            return pts[i-1].lerp(pts[i],(l-lengths[i-1])/(lengths[i]-lengths[i-1]))
        centers=[position(i/n) for i in range(n+1)]
        for i,(p,q) in enumerate(zip(centers,centers[1:])):
            tangent=(q-p).normalized()
            axis=V((cos(start+(end-start)*(i+.5)/n),sin(start+(end-start)*(i+.5)/n),0))
            axis=tangent.cross(axis).normalized()
            roll=.44 if i%2 else -.93
            cross=axis*cos(roll)+tangent.cross(axis)*sin(roll)
            cord(m,BRASS if i%3 else '977349',
                 lambda u:(p+q)*.5+tangent*.00724*cos(u*tau)+cross*.00395*sin(u*tau),
                 .00112,10,4)


def bustle(m):
    # Two pointed, overlapping back gores flank the central fall of the bow.
    # Main folds remain parallel to the warp as the points swing outward.
    for s in SIDES:
        m.finish('silk:panel')
        def tail(u,t,d=0):
            angle=s*(pi-.012-.084*t-(.707+.405*t)*u+.063*sin(5*t+2*u)*t)
            fall=.608+.156*sin(pi*u)+.059*cos(tau*u*2+.64)+s*.027
            fall+=.014*sin(21*u+s)+.013*sin(11*u)
            height=.006+t*fall+.054*t
            depth=.042+.010*sin(9*u-3*t)+.008*cos(15*u+t*5)+.009*t
            depth+=.015*sin(pi*t)**2*(1-u)+.007*sin(24*u+6*t+s)*t
            depth*=1-.975*u*exp(-24*t)
            return dress(angle,height,depth+d)
        levels=[1,.993,.981,.965,.95]+[.926*(1-t) for t in section(38)]
        def dye(t):
            def color(j):
                if t>.992:return '83323F'
                if t>.98:return 'A66B45'
                if t>.95:return '532036'
                return ramp('1C1929','4A4054',.37+.19*cos(14*j/66-2*t))
            return color
        plate(m,tail,66,levels,[dye((a+b)/2) for a,b in zip(levels,levels[1:])],s>0)
        for edge in (0,1):
            cord(m,COPPER,lambda t:tail(edge,t,.0015),.00166,44,5)
        for t in (1,.955):
            cord(m,'9B694D',lambda u:tail(u,t,.0018),.00154,66,5)
        # Continuous velvet loop, gathered at its throat and hollow inside.
        m.finish('silk:bow')
        def loop(u,t):
            k=sin(pi*t)
            w=u*2-1
            v=sin(t*tau)
            return V((-.176-.027*k-.034*v+.008*cos(w*5.73+1.24*t)*k,
                     s*(.015+.145*k+.014*k*w),
                     1.005+.022*k+.016*v+w*(.017+.038*k)+.007*s*k))
        def edgecolor(j):
            if j in (0,17):
                return 'A04447'
            return ramp('481428','922039',.49+.29*cos(j*.67))
        plate(m,loop,18,section(40),edgecolor,s>0)
        for u in (0,1):
            cord(m,'8D3640',lambda t:loop(u,t),.00163,36)

        m.finish('silk:ribbon')
        def streamer(u,t):
            w=u*2-1
            # Fold the tail through a half turn before the swallowtail notch.
            angle=s*(pi-.115-.359*t-.185*sin(3.6*t)+.105*w*cos(4.08*t))
            v=.025+t*(.661+.034*s)+.072*t**7*abs(w)
            depth=.056+.029*sin(pi*t)+.019*w*sin(4.08*t)+.006*cos(w*4.62+3*t)
            depth+=.02*t
            return dress(angle,v,depth)
        plate(m,streamer,18,section(42),edgecolor,s<0)
        for u in (0,1):
            cord(m,'944042',lambda t:streamer(u,t),.00171,45)
        for c in (-1,1):
            cord(m,'83353A',lambda t:streamer(.5+c*.5*t,1),.00145,12)

    m.finish('silk:bow')
    m.ball('592033',(-.175,0,1.005),(.044,.037,.032),24,12)
    for j in range(3):
        m.hoop('742538',(-.177,.014*(j-1),1.005),.042,.031,.0038,'Y',22)
    m.finish('metal:bow')
    m.ball(COPPER,(-.217,0,1.006),(.007,.019,.023),14,8)
    m.hoop(BRASS,(-.221,0,1.006),.015,.019,.00195,'X',24,6)
    m.finish('gem:bow')
    m.ball('416E70',(-.224,0,1.006),(.006,.013,.017),16,8)


def wear(m,form=dress):
    # Short broken basting stitches, frayed threads and kicked-up road
    # grit. Groups collect around the longer, lower rear of the hem.
    rng=Random(561)
    m.finish('cotton:skirt')
    for j in range(112):
        a=tau*j/112+.0024*rng.uniform(-1,1)
        if rng.random()<.13:
            continue
        cord(m,'925050',lambda t:form(a+.027*t,.986,.0022),.0007,2,4)
        if rng.random()<.64:
            p=form(a,1,.0008)
            h=rng.uniform(.004,.022)
            cord(m,'542736',lambda u:p+V((.002*sin(5*u),.002*sin(7*u),-h*u)),
                 lambda u:.00076-.00051*u,4,4)
    m.finish('wool:skirt')
    for i in range(29):
        angle=pi+2.1*rng.uniform(-1,1)
        for k in range(6):
            a=angle+rng.uniform(-.057,.057)
            t=.998-.18*rng.random()**2
            r=rng.uniform(.00065,.0027)
            m.ball(rng.choice(('55322D','543F33','604638','503531')),
                   form(a,t,.0015),(r,r,r*rng.uniform(.81,1.65)),5,3)


def make(model):
    for side in SIDES:
        boot(model,side)
    model.part('skirt')
    foundation(model)
    overskirt(model)
    watch_chain(model)
    bustle(model)
    wear(model)
    model.finish('')
