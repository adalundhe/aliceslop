"""Fitted trunk sheets in the Night anatomical frame. Millimetres, +X anterior.

Use one continuous lateral envelope for the rib slips, obliques and back.
The lobes are closed even at thin tendinous margins. Only the half-thickness
is fitted to the measured volume. Pin the central ultrasound sample where
available. See Anatomy/TrunkLayers.md for sources and unmeasured choices.
"""
import numpy as np
import nell_myology as my

u = my.u
theta = my.theta
sin, cos = np.sin, np.cos
v = .5+.5*cos(theta)

def point(x,y,z):
    return np.stack(np.broadcast_arrays(x,y,z),axis=-1)

def ease(t):
    x = np.clip(t,0.,1.)
    return x*x*(3.-2.*x)

def blend(a,b,w):
    return a + (b-a)*w[...,None]

def profile(z,values):
    return np.interp(z,[-175,-80,0,77,140,185,232,277,319,360],values)

def flank(z,angle,coat=0.):
    # Ellipse relative to pelvis.tail at 1006 mm. The corset's 106 mm
    # waist half-width is an exterior limit for both muscular layers.
    side = profile(z,[113,123,109,94,103,115,119,112,92,66])
    front = profile(z,[78,80,82,77,80,86,90,81,66,42])
    back = profile(z,[-63,-67,-61,-57,-63,-64,-65,-64,-56,-46])
    return point(.5*(front+back)+(.5*(front-back)+coat)*cos(angle),
                 (side+coat)*sin(angle),z)

# The lateral wall is unrolled by azimuth from the linea alba. Closed
# compartments share boundaries, rather than a flat panel under the arm.
BANDS=('Transversus inferior','Transversus middle','Transversus superior')

def rib_margin(s):
    # Each tooth starts over a rib. Its complementary edge belongs to
    # serratus anterior over the upper part of this boundary.
    tip=sin(np.pi*8*s)**2
    return .61+1.74*s+.052*tip,233.-109.*s+16.*tip

def transverse(t,s):
    # Upper fibres run transversely, the lower fibres sweep down and in.
    az=2.46-1.99*t-.44*(1.-s)**4*(1.-t)
    z=-40.+214.*s-(83.*(1.-s)**2+3.)*t
    return flank(z,az,-7.8+2.6*ease((z-98.)/64.))

def sheets(group,a,b,shoulder,sign,depth,ref):
    parts=[]
    def sheet(label, surface, target, thickness, ends=(.045,.945), fixed=False):
        # One patch follows a surface parameterised by along-fibre distance
        # and distance across the sheet. Never stretch a chord through ribs.
        p=surface(u,v)
        dv=(surface(u,v+.0001)-surface(u,v-.0001))/.0002
        du=np.gradient(p,axis=0)
        normal=my.norm(np.cross(du,dv))
        margin=np.sign(sin(theta))*np.abs(sin(theta))**.32
        taper=.26+.74*ease(u/.15)*ease((1.-u)/.14)
        half=.5*margin*thickness*taper
        # Specular grooves follow fibre direction and the true sheet edges.
        half*=.98+.02*cos(2.*np.pi*(11*v+.35*u))
        if fixed:
            half*=1./(.98+.02*cos(2.*np.pi*(5.5+.35*.5)))
        def build(scale):
            gain=1.+(scale-1.)*(1.-np.exp(-((u-.5)/.094)**2)) if fixed else scale
            q=p+normal*(half*gain)[...,None]
            return q if sign>0 else q[:,::-1]*[1.,-1.,1.]
        initial=my.volume(build(1.))
        assert initial>0,(label,initial)
        scale=1.
        if target:
            for _ in range(5):
                vol=my.volume(build(scale))
                if abs(vol-target)<.0005*target: break
                scale*=target/vol
        q=build(scale)
        vol=my.volume(q)
        assert (target is None or abs(vol-target)<.002*target) and scale>0,(label,vol,target,scale)
        # At theta = pi/2, v=.5. Measure opposing surface points directly.
        k = my.M//4
        t = np.linalg.norm(q[my.N//2,k if sign>0 else k-1]-q[my.N//2,3*k if sign>0 else 3*k-1])
        if fixed:
            assert abs(t-depth*2.)<.02,(label,t,depth)
        parts.append((label,q,ends,vol,t))

    if group=='Rectus abdominis':
        def rectus(t,s):
            # Narrow paired pubic origins ascend to the wider costal margin.
            z=-172.+(390.-24.*s)*t+5.*s-9.*s**2*sin(np.pi*t)**2
            width=np.interp(t,[0.,.18,.37,.63,.81,1.],[20.,42.,52.,55.,59.,54.])
            gap=1.8+2.9*np.exp(-((z-85.)/100.)**2)
            y=gap+width*s
            angle=np.arcsin(y/profile(z,[113,123,109,94,103,115,119,112,92,66]))
            return flank(z,angle,1.+6.*ease((z-122.)/80.))
        d=2*depth*(1.+.18*np.abs(2.*u-1.))
        for knot in (.405,.605,.798):
            d=d*(1.-.48*np.exp(-((u-knot+.019*v**2)/.013)**2))
        sheet('rectus sheath',rectus,ref,d,(.018,.974),True)
    elif group=='External oblique':
        def external(t,s):
            a,h=rib_margin(s)
            # From ribs 5–12 down and forward onto the sheath and crest.
            end=np.interp(s,[0,.265,.53,.72,1],[.52,.48,.44,.85,1.84])
            low=np.interp(s,[0,.265,.53,.72,1],[154.,43.,-99.,-81.,-26.])
            az=a+(end-a)*t-.069*sin(np.pi*t)
            z=h+(low-h)*t
            return flank(z,az,5.2+6.*ease((z-72.)/98.))
        # Separate costal origins, continuous lower aponeurosis. Width
        # varies with the distance to the rectus sheath.
        for i,w in enumerate((.042,.082,.133,.173,.182,.163,.138,.087)):
            sheet('costal slip '+str(i+5),lambda t,s:external(t,(i+s)/8),
                  ref*w,2.*depth,(.035,.87+.012*i),True)
    elif group=='Internal oblique':
        def internal(t,s):
            # Upper fan climbs anteriorly. The lower fibres turn into
            # the conjoint tendon and meet the pubic crest.
            az=1.45+.99*ease(s/.53)-t*(1.12+.92*ease(s/.48)-.42*s*s)
            z=-59.+213.*s+t*(-74.+132.*ease(s/.49)-21.*s)
            return flank(z,az,-1.+4.*ease((z-76.)/78.))
        for i,label in enumerate(('inguinal','iliac','lumbar')):
            sheet(label+' fan',lambda t,s:internal(t,(i+s)/3.),None,
                  2.*depth,(.05,.875),True)
    elif group in BANDS:
        i=BANDS.index(group)
        sheet('transverse layer '+str(i+1),lambda t,s:transverse(t,(i+s)/3.),
              None,2.*depth,(.06,.835),True)
    elif group=='Pectoral':
        # One clavicular head over six adjacent sternocostal subdivisions.
        # They share a narrow insertion near the anterior humerus.
        def pec(t,s):
            z0=185.+150.*s
            z1=b[2]-19.+35.*s
            az=.105+1.25*t
            z=z0+(z1-z0)*t**1.6+6.*sin(np.pi*t)
            p=flank(z,az,6.+5.*sin(np.pi*t))
            tip=point(b[0]+14.+5.*s,b[1]-8.+3.*s,z1)
            arc=blend(p,tip,ease((t-.53)/.50))
            # The short clavicular fibres run out and down from the
            # medial clavicle. The upper margin tracks its slope.
            start=point(56.-36.*t,12.+121.*t,333.+(shoulder[2]-319.)*t)
            arch=blend(start,tip,ease((t-.43)/.57))
            return blend(arc,arch,ease((s-.73)/.32))
        # Contiguous sternocostal fibres share tissue, with faint internal
        # septa. Split the clavicular head at its real boundary only.
        septa=sum(np.exp(-((v-i/6.)/.017)**2) for i in range(1,6))
        sheet('sternocostal fan',lambda t,s:pec(t,.78*s),
              212.05*my.BODY_KG/66.22*.78,10.*(1.-.062*septa),(.03,.91))
        sheet('clavicular head',lambda t,s:pec(t,.778+.222*s),
              212.05*my.BODY_KG/66.22*.22,10.,(.04,.91))
    elif group=='Rhomboid':
        def rhomboid(t,s):
            return point(-64.-7.*t-3.*sin(np.pi*t),6.+t*(77.-20.*s),
                         218.+112.*s-(20.+7.*s)*t)
        sheet('major',lambda t,s:rhomboid(t,.80*s),.81*ref,6.)
        sheet('minor',lambda t,s:rhomboid(t,.8+.2*s),.19*ref,6.)
    elif group in ('Subscapularis','Infraspinatus','Supraspinatus'):
        # Trace the actual tilted scapula, which is very different on
        # the two sides in Night. Cover the two faces of the blade with
        # separate sheets, brought together only at the humeral insertion.
        def cuff(t,s):
            if group=='Supraspinatus':
                medial=point(-70.+9.*s,62.+7.*s,296.+29.*s)
                apex=point(shoulder[0]-11.,shoulder[1]-22.,shoulder[2]+4.+22.*s)
                return blend(blend(medial,apex,t),b+point(-3.+6.*s,0.,5.*s),ease((t-.57)/.43))
            rear=group=='Infraspinatus'
            side=-1. if rear else 1.
            medial=point(-49.-16.*s+side*12.,95.-32.*s,207.+(91. if rear else 103.)*s)
            ridge=point(shoulder[0]-12.+side*11.,shoulder[1]-8.,shoulder[2]-65.+66.*s)
            arc=blend(medial,ridge,t)
            arc[...,0]-=sin(np.pi*t)*(10.+9.*s)
            return blend(arc,b+point(0.,3.*s,-14.+21.*s),ease((t-.50)/.50))
        if group=='Infraspinatus':
            sheet('teres minor',lambda t,s:cuff(t,.19*s),.17*ref,8.)
            sheet('infraspinatus',lambda t,s:cuff(t,.19+.81*s),.83*ref,13.)
        else:
            sheet(group,cuff,ref,11.)
    elif group=='PecMinor':
        for i in range(3):
            def minor(t,s):
                z=212.+i*21.+17.*s
                p=flank(z+(b[2]-z)*t,.56+.73*t,1.)
                return blend(p,point(b[0]+8.,b[1]-4.,b[2]+6.*s+i*3.),ease((t-.58)/.49))
            sheet('deep costal '+str(i+3),minor,33.63*my.BODY_KG/66.22/3.,5.,(.07,.89))
    elif group=='Serratus':
        # Costal fingers opposing the first five external-oblique teeth.
        # Each climbs around the thorax toward the medial scapular border.
        for i in range(8):
            def slip(t,s):
                if i<5:
                    edge,z0=rib_margin((4-i+s)/8.)
                    z0-=3.
                else:
                    edge=.62+.47*(i-5+s)/3.
                    z0=233.+23.*(i-5+s)
                az=edge+(2.62-edge)*t
                z=z0+(201.+15.*i+15.*(1.-s)-z0)*t+5.*sin(np.pi*t)
                return flank(z,az,9.4-5.*t)
            sheet('rib slip '+str(8-i),slip,ref/8,6.,(.011,.94))
    elif group=='Latissimus':
        def lat(t,s):
            # Fan from the thoracolumbar fascia, broad at the iliac crest
            # and ascending around the side to the posterior axillary fold.
            az=3.11-1.15*s-t**1.7*(1.25-.89*s)
            z0=-38.+31.*s
            z=z0+(b[2]-z0)*t-39.*s*sin(np.pi*t)
            p=flank(z,az,9.+2.*s)
            return blend(p,point(b[0]-7.*(1.-s),b[1]-11.+8.*s,b[2]+9.*s),
                         ease((t-.64)/.41))
        sheet('thoracolumbar fan',lat,ref,7.,(.08,.958))
    elif group=='Trapezius':
        def trap(t,s):
            # Occiput to low thoracic spines, converging on the shoulder.
            z=123.+346.*t
            y0=1.+1.6*np.square(1.-t)
            f=np.interp(t,[0.,.21,.46,.58,.635,.714,.84,1.],
                        [8.,44.,86.,119.,135.,78.,41.,27.])
            y=y0+f*s
            x=-80.+.0013*y*y+36.*ease((z-328.)/76.)+44.*ease((z-401.)/68.)
            x+=(b[0]+35.)*s**3*np.exp(-((z-343.)/42.)**2)
            return point(x,y,z)
        sheet('posterior cervical and scapular sheet',trap,168.14*my.BODY_KG/66.22,
              7.,(.045,.938))
    else:
        raise ValueError('Unmodelled region '+group)
    return parts
