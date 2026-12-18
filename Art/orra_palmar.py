"""Volar skin of Last Applause. Measurements in cm on the human cage.
A moving bank is part of the Blender mesh. The renderer receives evaluated
rest and loaded normals and the shortening response of its own moving ray.
"""
from functools import lru_cache
import numpy as np


def bell(x, center, scale):
    return np.exp(-np.square((x-center)/scale))


def ease(x, a, b):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


# The horizontal coordinate runs toward the thumb. The longitudinal
# coordinate runs from wrist to fingertips. Each row is a curved path
# through the posed pad boundaries, never a line through the whole shell.
# Bass has an open root and a small fork. Treble has a common root.
PATHS = (
    (
        ((.82,.46),(.04,1.97),(-.08,3.18),(.27,4.83),(1.24,6.47),(2.51,7.53),(3.96,7.89)),
        ((4.56,8.35),(3.1,8.14),(1.34,7.56),(.29,7.04),(-1.19,6.),(-2.7,4.84)),
        ((-4.6,7.38),(-3.4,7.39),(-2.06,7.58),(-.6,7.95),(.93,8.64),(2.,9.47)),
    ), (
        ((.49,.32),(-.44,2.04),(-.45,3.57),(.19,5.48),(1.71,7.3),(2.65,7.84),(4.54,8.15)),
        ((3.03,7.93),(1.75,7.35),(.46,6.92),(-1.13,6.26),(-2.56,5.71),(-3.39,5.36)),
        ((-4.66,7.29),(-3.39,7.45),(-2.36,7.86),(-1.7,8.03),(-.48,8.29),(.82,8.84),(1.65,9.87)),
    )
)


def footpoint(x, z, knots):
    """Signed distance and arc coordinate on an interpolating cubic."""
    p = np.array((knots[0], *knots, knots[-1]))
    s = np.linspace(0., 1., 16, endpoint=False)[:, None]
    strips = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        strips.append(b + .5*s*((c-a)+s*((2*a-5*b+4*c-d)+s*(-a+3*b-3*c+d))))
    q = np.concatenate([*strips, p[-1:]])
    length = np.linalg.norm(np.diff(q, axis=0), axis=1)
    arc = np.r_[0., np.cumsum(length)]
    best = np.full_like(x, 1.e6)
    lane = np.zeros_like(x)
    along = np.zeros_like(x)
    for i, ((a,b),(u,v)) in enumerate(zip(q, np.diff(q, axis=0))):
        local = (abs(x-a)<1.1)&(abs(z-b)<1.1)
        at = np.flatnonzero(local)
        dx, dz = x[local]-a, z[local]-b
        t = np.clip((u*dx+v*dz)/(u*u+v*v),0,1)
        d = (dx-t*u)**2+(dz-t*v)**2
        closer = d < best[local]
        where = at[closer]
        best[where] = d[closer]
        lane[where] = np.copysign(np.sqrt(d[closer]), (u*dz-v*dx)[closer])
        along[where] = arc[i]+t[closer]*length[i]
    lane[best>1.] = 3.
    return lane, along/arc[-1]


@lru_cache(maxsize=1)
def strip():
    """Relax two states of skin across a fascial attachment.

    Shorten between fixed ends with the same reference arc lengths.
    Tether the trough. Compliant banks can move above the fat bed. An
    asymmetric anchor slope leaves a shallow and a steep side. These
    are art controls, not measured human material constants.
    """
    x = np.linspace(-.79,.79,129)
    dx = x[1]-x[0]
    fade = ease(abs(x), .77,.42)
    base = (.021*bell(x,-.17,.126)+.009*bell(x,.22,.205)-.036*bell(x,.001,.083))*fade
    tether = .009+.57*bell(x,0,.069)+.39*(1.-fade)
    rest = np.hypot(dx,np.diff(base))
    step = dx*(1.-np.array([.016,.118])[:,None]*bell(x[:-1],-.074,.32))
    h = np.stack((base,base))
    v = np.zeros_like(h)
    for _ in range(280):
        dh = np.diff(h)
        spring = (1.-rest/np.hypot(step,dh))*dh
        force = tether*(base-h)
        force[:,:-1] += spring
        force[:,1:] -= spring
        # Curvature energy and a soft, one-sided pad foundation.
        bend = .102*np.diff(h,n=2)
        force[:,:-2] -= bend
        force[:,1:-1] += 2.*bend
        force[:,2:] -= bend
        force += .073*np.maximum(0.,base-h-.001)
        v = .837*v+.223*force
        h += v*fade
    if not np.isfinite(h).all() or np.ptp(h[1]) <= np.ptp(h[0]):
        raise ValueError("The anchored strip lost its shortening response")
    return x, h[0], h[1]-h[0]


def sculpt(raw, normal, n):
    x, z = raw[:,1], -raw[:,2]
    volar = ease(-normal[:,0], .02,.76)*ease(z,.19,1.47)*ease(z,11.57,9.78)
    select = volar>.00001
    x, z, weight = x[select], z[select], volar[select]
    # Thenar fan, oblique hypothenar pad, cup and adductor web. Bring
    # the heel lobes together at the wrist and separate under the arch.
    thenar = bell(x,1.89+.30*(z-3.),1.87)*bell(z,3.72,2.7)
    ulnar = bell(x,-2.43-.24*(z-3.),1.34)*bell(z,4.27,3.32)
    cup = bell(x,-.64,1.91)*bell(z,5.48,2.21)
    web = bell(x,3.60,1.51)*bell(z,7.15,1.05)
    shape = (2.48+.35*n)*thenar+(2.03-.22*n)*ulnar-1.58*cup+.59*web
    flush = .42*thenar+.37*ulnar+.23*web
    callus = np.zeros_like(shape)
    for i,(cx,cy) in enumerate(((3.13,9.57),(1.13,9.79),(-.97,9.41),(-2.93,8.91))):
        p = bell(x,cx+.19*(z-cy),.84+.05*i)*bell(z,cy,.85+.1*i)
        shape += (1.26-.10*i)*p
        flush += .41*p
        callus += p*(.63+.19*np.cos(2.4*x+z+1.7*n))
    channel = np.full_like(x,30+n,dtype=np.int32)
    motion = .37*(thenar+ulnar)-.49*cup
    r,h,extra = strip()
    for i, path in enumerate(PATHS[n]):
        d, t = footpoint(x,z,path)
        rhythm = 1.63*n+1.16*i
        # The two ends do not fade together. Offset and split a fold
        # toward the weak end. No global dark stroke in the albedo.
        run = ease(t,0.,(.16,.08,.029)[i])*ease(t,1.,(.84,.71,.67)[i])
        run *= .78+.15*np.sin(15*t+rhythm)+.11*np.sin(31*t-.84*rhythm)
        width = (.96,1.03,1.16)[i]+.14*np.sin(11.*t+rhythm)
        if n and i==2:
            run *= 1.-.72*bell(t,.46,.04)
        y = (d+.012*np.sin(26*t+rhythm)+.007*np.cos(64*t+rhythm))/width
        ridge = np.interp(y,r,h)
        # A slightly buried material root and a broad lip on just one
        # bank. Evaluate displacement in giant cm along the cage normal.
        shape += run*(6.05*ridge-.113*bell(y,0.,.18)+.108*bell(y,-.34,.24))
        carry = run*(10.87*np.interp(y,r,extra)-.117*bell(y,.014,.124)+.194*bell(y,-.158,.178))
        zone = (abs(y)<.69)&(run>.07)
        channel[zone] = (32+n if i==0 else 34+n if i==2 else 30+n)
        motion += carry
    # The fine oblique folds have their own endpoints and interruptions.
    # Some branch at a major crease. Others cross in the hollow.
    forks = [
        ((-3.89,6.78),(-2.82,7.36),(-1.23,7.74)),
        ((-.74,8.04),(.62,9.11),(.99,9.78)),
        ((.22,7.91),(.97,8.29),(2.32,9.36)),
        ((-3.71,4.38),(-2.49,5.89),(-.98,7.58),(-.78,9.11)),
        ((-2.51,3.81),(-.66,5.36),(.34,7.53)),
        ((-.18,1.42),(.64,3.44),(1.28,5.72),(2.23,6.93)),
        ((-3.34,3.22),(-2.18,4.94),(-1.11,5.97)),
        ((2.4,6.02),(3.24,6.97),(4.34,7.48)),
        ((-2.66,7.82),(-2.96,8.8),(-2.36,9.84)),
        ((1.55,9.78),(2.08,8.63),(3.42,7.77)),
        ((-1.89,6.67),(-.16,6.88),(1.11,7.44)),
    ]
    if n:
        forks[1]=((-1.8,8.02),(-.66,8.98),(-.16,9.73))
        forks[3]=((-3.14,2.06),(-1.59,4.92),(-1.49,6.17),(-.03,8.63))
        forks[7]=((-.18,4.63),(1.26,5.92),(1.72,7.38))
    for k, path in enumerate(forks):
        d,t = footpoint(x,z,path)
        y = d+.016*np.sin(14*t+k)+.023*n*np.cos(8*t+k)
        run=ease(t,.0,.24)*ease(t,1.,.66)*(.58+.26*np.sin(k*2.4+12*t)+.16*np.cos(t*26))
        relief=run*(.096*bell(y,-.103,.107)-.181*bell(y,0,.071))
        shape += relief
        motion += .7*relief
    # Shallow rakes in the padded thumb fan with a different direction
    # and shorter cross folds at the heel. Taper into untouched skin.
    for side, count in ((1,7),(-1,5)):
        for k in range(count):
            across=side*x
            distance=z-(1.87+.447*k+.48*across+.17*np.cos(2.34*k+n)-.067*(across-1.)**2)
            envelope=bell(across,2.+.47*np.sin(k+1.7*n),1.59+.35*np.sin(1.86*k))
            envelope*=thenar if side==1 else ulnar
            shape += envelope*(.082*bell(distance,.139,.114)-.147*bell(distance,.0,.068))
    spread = np.zeros((len(raw),5))
    spread[:,4]=-1
    spread[select,:4]=np.stack((shape,flush,callus,motion),axis=1)*weight[:,None]
    spread[select,4]=channel
    return spread.T


# These four injuries belong to the two original hand sculpts. Runtime
# contacts are independent. A later hit can still mark the repaired pad.
HEALED = (
    ((3.95,3.02),(3.24,3.46),(2.74,4.18),(2.31,4.26),(1.71,4.80),(.93,5.89),(.36,6.30)),
    ((2.06,8.93),(2.79,9.17),(3.16,9.76),(3.64,9.91)),
)
TORN = (
    ((-2.63,8.51),(-2.02,8.94),(-1.67,8.92),(-1.34,9.23),(-.61,9.28)),
    ((-2.98,6.39),(-2.75,5.73),(-2.3,5.2),(-2.27,4.85),
     (-1.53,4.25),(-1.33,3.83),(-.88,3.53),(-.497,2.92)),
)


def mottling(x,z,n):
    # Work on the original skin coordinates. Subtle changes of hue need
    # independent scales. Intersecting sine waves produced a visible grid.
    rng=np.random.default_rng(8217+n)
    tile=rng.uniform(-1.,1.,(197,197))
    value=np.zeros_like(x)
    for pitch,gain in ((2.68,.52),(6.18,.38),(12.3,.253),(23.75,.131)):
        u,v=pitch*(.82*x+.572*z),pitch*(.82*z-.572*x)
        i,j=np.floor(u).astype(int),np.floor(v).astype(int)
        def sample(di,dj):
            return tile[(i+di)%197,(j+dj)%197]
        a,b=ease(u-i,0.,1.),ease(v-j,0.,1.)
        value+=gain*((1-b)*((1-a)*sample(0,0)+a*sample(1,0))+
                     b*((1-a)*sample(0,1)+a*sample(1,1)))
    return np.clip(1.53*value,-1.,1.)


def weather(raw, normal, n, color, rough, offset, delta, attach):
    """A raised tether with old needle pits and a partly lifted skin flap.

    Positive offset is out of the cushion. Both cross sections are
    evaluated on the unbroken shell, including the base of the recess.
    The dry return and exposed bed have different loaded displacements.
    """
    mask=(raw[:,2]<-1.91)&(raw[:,2]>-10.73)&(normal[:,0]<-.08)
    x,z=raw[mask,1],-raw[mask,2]
    w=ease(-normal[mask,0],.08,.64)
    rgb=color[mask].copy()
    matte=rough[mask].copy()
    weave=mottling(x,z,n)
    def paint(shade, weight, finish):
        mix=np.clip(weight*w,0.,1.)
        rgb[:]+=mix[:,None]*(np.asarray(shade)-rgb)
        matte[:]+=mix*(finish-matte)
    def seat(region,height,load,weight):
        offset[mask]+=w*height
        take=np.flatnonzero(mask)[weight*w>.045]
        if len(take)<100:
            raise ValueError("No skin supporting injury")
        # Retain the local fold's residual travel near each rim.
        delta[mask]+=w*load
        attach[take]=region+n

    # Subdermal colour changes do not share an outline with a tear.
    # A thin crescent of fading yellow lies outside the dark pressure
    # patch. Two or three quiet finger pads remain on each hand.
    stains=(((1.56,9.14,1.15,.72,-.34),(-1.91,3.71,.89,1.18,.48)),
            ((2.68,4.27,1.22,.83,.38),(-2.78,8.49,.78,.43,-.25),(.1,6.19,.52,.78,-.3)))
    for cx,cy,rx,ry,angle in stains[n]:
        u=(x-cx+angle*(z-cy))/rx
        v=(z-cy)/ry
        field=np.hypot(u,v)+.09*np.cos(5*u+v*3)+.063*np.sin(10*v-4*u)+.18*weave
        paint((.479,.381,.179),bell(field,.99,.446)*.36,.548)
        paint((.202,.099,.197),ease(field,1.24,.07)*(.57+.13*np.sin(5*x-3*z)+.137*weave),.502)
        paint((.185,.074,.128),ease(field,.57,.12)*.47,.467)
    # Thin, nearly closed lacerations with a single light-catching edge.
    cuts=((((.62,9.7),(.67,9.27),(1.03,8.94),(1.1,8.52)),
           ((-3.48,4.72),(-2.81,4.27),(-2.59,3.91),(-1.89,3.68))),
          (((3.57,5.67),(2.66,5.06),(2.27,4.82),(1.95,4.31)),
           ((2.96,5.86),(2.87,5.7),(2.38,5.4)),
           ((-1.33,9.71),(-1.92,9.37),(-1.97,9.08))))
    for k,path in enumerate(cuts[n]):
        d,t=footpoint(x,z,path)
        d+=.014*weave+.021*np.cos(17*t+k)
        taper=ease(t,.02,.22)*ease(t,.99,.68)*(.88+.13*np.sin(33*t))
        light=taper*bell(d,.083,.055)
        line=taper*bell(d,.0,.045+.015*np.cos(7*t+k))
        edge=taper*bell(d,-.016,.15)
        relief=.096*light-.228*line
        seat(38,relief,.43*relief,edge)
        paint((.388,.119,.093),.43*edge,.468)
        paint((.142,.018,.021),line,.368)
        paint((.594,.417,.307),.44*light,.524)

    d,t=footpoint(x,z,HEALED[n])
    d+=.038*np.sin(21*t)+.024*np.sin(49*t+1.8)+.009*weave
    reach=ease(t,0,.18)*ease(t,1.,.84)
    reach*=1-.45*n
    wide=(.144+.048*np.cos(15*t)+.061*bell(t,.58,.08))*(1.+.19*weave)
    core=bell(d,0,wide)*reach
    flank=bell(d,.014,.325)*reach
    pin=bell(d,-.063,.068)*reach
    lip=bell(d,wide,.085)*reach
    pleats=np.zeros_like(t)
    holes=np.zeros_like(t)
    for j,(a,slope) in enumerate(((.19,-.05),(.28,.021),(.405,.083),(.538,.028),(.68,-.037),(.762,-.058))):
        u=t-a+slope*d+.009*np.sin(12*d+j)
        hold=bell(abs(d),.298+.087*np.sin(j+2.74*d),.074+.016*n)
        holes+=hold*bell(u,0,.019)
        pleats+=bell(d,.07*np.sin(j),.43)*(bell(u,.023,.021)-.87*bell(u,0,.016))
    # Only the old thumb repair has pairs of needle pits. The
    # short scar under the opposite index is a healed split.
    holes*=0. if n else .46
    pleats*=.19 if n else .64
    height=.636*core+.108*lip-.168*pin-.157*flank+.212*pleats-.26*holes
    loaded=-.173*core+.16*pleats+.121*lip
    seat(36,height,loaded,np.maximum.reduce((flank,holes,abs(pleats))))
    paint((.379,.099,.085),flank*.55,.53)
    paint((.675,.526,.439),core*(1.04+.25*weave),.335)
    paint((.738,.618,.514),lip*.67,.36)
    paint((.26,.094,.072),holes+.191*pin,.482)

    # A missing sliver of epidermis interrupts the ridge field. The
    # opposed edges have separate profiles. They never cut an open
    # boundary in the contact mesh.
    d,t=footpoint(x,z,TORN[n])
    d+=.047*np.sin(17*t-1.22)+.022*np.cos(53*t)+.018*weave
    reach=ease(t,0,.219)*ease(t,1.,.75)
    spread=1.-.59*bell(t,.31,.033)-.38*bell(t,.683,.05)
    size=.58+.42*n
    width=size*(.06+.21*bell(t,.54,.163)+.053*bell(t,.24,.093)+.019*weave)*spread
    flap=.12*bell(t,.492,.063)+.051*bell(t,.628,.094)
    deep=reach*ease(abs(d+.029)-width,.11,-.032)
    floor=deep*bell(d,-.048,width*.53+.047)
    welt=reach*bell(d,.01,width+.307)
    bank=reach*bell(d,width+.045+flap,.097+.04*flap)
    raw_edge=reach*bell(d,-width-.082,.084)
    curl=reach*bell(d,width+.148+flap,.136)
    fold=reach*bell(d,width+.38,.102)*bell(t,.502,.094)
    lift=1.+.43*weave+.23*np.cos(35*t)
    height=size*(.43*bank*lift+.48*curl+.38*raw_edge-.31*fold-.88*deep-.63*floor)
    loaded=size*(.25*curl+.13*raw_edge-.241*deep+.137*floor)
    seat(38,height,loaded,welt+curl+raw_edge)
    bruise=reach*bell(d,-.16,width+.63)*(.63+.28*np.cos(18*t+.72*d)+.14*weave)
    paint((.268,.138,.17),bruise*.71,.517)
    paint((.39,.104,.096),welt*(.63+.16*weave),.512)
    paint((.218,.047,.043),reach*bell(d,-.04,width+.181),.379)
    paint((.622,.358,.219),curl*(.68+.29*weave),.5)
    paint((.758,.488,.325),bank*(.74+.28*weave),.396)
    paint((.527,.191,.104),raw_edge*.68,.442)
    wet=.7+.2*np.sin(57*t+1.3*weave)+.1*np.cos(16*d)
    paint((.373,.027,.025),deep*(.94+.22*weave),.317-.097*wet)
    paint((.092,.007,.011),floor*(.742+.202*weave),.281-.081*wet)
    # Old clotted edges break up the exposed strip. The next bead sits
    # against the downhill lip, with especially small specular breadth.
    drops=np.zeros_like(t)
    for a,b,r in ((.16,.17,.071),(.21,-.12,.089),(.446,-.281,.092),(.475,-.384,.056),
                  (.65,.195,.081),(.736,-.124,.11),(.848,.021,.067),(.915,-.035,.044)):
        drops+=bell(t,a,r/(2.35+1.9*n))*bell(d,b*size,r)
    seat(38,.27*drops,.039*drops,welt+drops)
    paint((.164,.009,.012),drops,.159)
    # A little dried residue interrupted by local channels. Its
    # ends follow the lifted flakes and have no independent gloss.
    drag=(t-(.67 if n else .44))+.12*d+.016*np.sin(31*d+.2)
    residue=(bell(drag,0,.046)+.67*bell(drag,.097,.024))*bell(d,-.43,.42)
    residue*=ease(-d,.2,.51)*(.76+.27*weave)
    paint((.27,.052,.052),residue*.86,.427)
    color[mask]=np.clip(rgb,.005,.78)
    rough[mask]=np.clip(matte,.155,.795)

