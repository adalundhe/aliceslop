"""Maya yarn centre line authoring, in centimetres.

The drawdown decides which yarn is visible at an interlacement. Draft facts
are per fabric. Packing, twist and irregularity are editable working values.
"""
from collections import namedtuple
import math, random, uuid

tau=math.tau
# Fibres are grouped for drafting only. Approximate kg/m3, spun packing,
# thread flattening, strand count, protruding hair density and colour scatter.
BANDS={
    'filament': (1330,.76,1.18,2,.035,.054),
    'linen':    (1490,.53,1.23,2,.241,.167),
    'cotton':   (1510,.54,1.24,2,.266,.145),
    'combed':   (1310,.56,1.28,3,.398,.138),
    'carded':   (1290,.39,1.39,2,.926,.196),
    'cord':     (1400,.46,1.15,3,.648,.232),
    'hair':     (1310,.71,1.07,1,.042,.063),
    'elastic':  (1050,.8,1.13,1,.011,.031)
}
GROUP={}
for k,raw in [('filament','silk tussar'),('linen','flax ramie'),('cotton','cotton'),('combed','worsted mohair spunSilk'),
 ('carded','beaver alpaca merino wool cashmere recovered hare cheviot'),('filament','gilt'),('cord','rush straw coir hemp jute cane abaca tow'),('hair','horsehair'),('elastic','rubber')]:
    for item in raw.split():GROUP[item]=k


# Effective fibre diameter in micrometres. Modelling defaults for individual
# filaments or small unresolved bundles, not diameter measurements per bolt.
MICRONS = dict(filament=11, linen=23, cotton=17, combed=24, carded=32,
               cord=53, hair=75, elastic=67)
MICRONS.update(merino=18, cashmere=15, coir=92, cane=132, gilt=68, tussar=24, spunSilk=14)
Yarn = namedtuple('Yarn','radius thickness plies twists fuzz contrast phase twistSign fibreUm lentil')
NET = {'net','mesh','lace','rosette','curtain'}
LOOP = {'knit','ribknit','crochet','loop'}
CORD = {'braid','lay3','lay2','strand','fringe'}
WOVEN_EXCEPTIONS = NET | LOOP | CORD | {'felt'}

def controls(knots, turn):
    """Cubic CVs through stations, uniform knot interval, period shift turn.
    Solve the cyclic tridiagonal (1,4,1) system by rank-one correction.
    Subtract secular drift first so translating curves have the same smooth
    boundary as closed motifs. Padding is for Maya's open uniform curve.
    """
    n = len(knots)
    if n < 4:
        raise ValueError('At least four stations required')
    def solve(b):
        diagonal = [8.] + [4.] * (n-2) + [4.25]
        for i in range(1,n):
            diagonal[i] -= 1./diagonal[i-1]
            b[i] -= b[i-1]/diagonal[i-1]
        b[-1] /= diagonal[-1]
        for i in range(n-2,-1,-1):
            b[i] = (b[i]-b[i+1])/diagonal[i]
        return b
    corr = solve([-4.] + [0.] * (n-2) + [1.])
    rows = []
    for axis,d in enumerate(turn):
        q = solve([6*(p[axis]-d*i/n) for i,p in enumerate(knots)])
        scale = (q[0]-.25*q[-1])/(1+corr[0]-.25*corr[-1])
        line = [q[i]-scale*corr[i]+d*i/n for i in range(n)]
        rows.append([line[-1]-d]+line+[line[0]+d,line[1]+d])
    return list(zip(*rows))

def stations(cv):
    """Plain Python oracle for Maya MFnNurbsCurve integer-knot queries."""
    out = []
    for a,b,c in zip(cv,cv[1:],cv[2:]):
        out.append(tuple((x+4*y+z)/6 for x,y,z in zip(a,b,c))+
                   tuple((z-x)/2 for x,z in zip(a,c)))
    return out

# Art-directed cross-section shape, protruding hair and pigment scatter.
# These are ratios on the named fibre group, never measured wear or lighting.
FINISH={
    'loom':(.18,1.,1.), 'wash':(.21,1.07,.94), 'scour':(.17,.81,.91),
    'press':(.52,.65,.96), 'starch':(.47,.41,.92), 'size':(.45,.46,.90),
    'wax':(.48,.24,.75), 'oil':(.39,.40,.80), 'tar':(.60,.15,.70),
    'shellac':(.59,.16,.74), 'rubber':(.57,.06,.61), 'glaze':(.56,.26,.76),
    'mill':(.31,1.30,.83), 'raise':(.15,1.49,1.06), 'shear':(.28,.76,.89),
    'cut':(.22,1.24,1.02), 'felt':(.36,1.35,.94),
    'water':(.44,.59,.93), 'crape':(.10,1.18,1.15)
}

def size(r,is_warp):
    raw=r['warp' if is_warp else 'weft']
    group=GROUP[raw]
    density,packing,flatten,plies,hairs,contrast=BANDS[group]
    tex=r['warpTex' if is_warp else 'weftTex']
    pitch=1./r['ends' if is_warp else 'picks']
    area=.01*tex/(density*packing)
    diameter=math.sqrt(4*area/math.pi)
    facet,tufts,dye=FINISH[r['finish']]
    pressed=facet>.35 or r['finish']=='mill'
    raised=r['finish'] in ('raise','mill','felt','shear','cut')
    openwork=r['mark'] in ('eye','open') or r['draft'] in ('leno','net','mesh','eyelet')
    lo,hi=(.21,.62) if openwork else (.77,1.032) if not raised else (.92,1.205)
    if r['draft'] in ('rep','weftrep','cord','wale'):
        same=(r['draft'] in ('rep','wale'))==is_warp
        if same:lo,hi=.943,1.119
    width=max(lo*pitch,min(hi*pitch,diameter*flatten*(1.114 if pressed else 1.)))
    z=min(.86*width,max(.207*width,4*area/(math.pi*width)))
    # Twist repeats as an integer over a chart. Handedness remains
    # independent of the projected direction of the guide.
    return width,z,plies,hairs*tufts,contrast*dye,group


def laid(r,geom,end,kind,seq,tile):
    width,thickness,plies,hairs,contrast,group=geom
    fibre=r['warp' if end else 'weft']
    tex=r['warpTex' if end else 'weftTex']
    direct=(1 if end else -1)*(-1 if r['mark']=='reverse' else 1)
    if r['finish']=='crape':
        direct *= seq.choice([-1,1])
    twist={'filament':.72,'elastic':.22,'hair':0.,'cotton':3.35,'linen':2.9,
           'carded':2.46,'combed':3.1,'cord':2.45}[group]
    if fibre=='gilt': twist=3.1
    q=round(tile*twist*(2.1 if r['finish']=='crape' else 1.)*
            seq.uniform(.85,1.18)/math.sqrt(tex*.01))
    lentil = FINISH[r['finish']][0]*seq.uniform(.92,1.09)
    return Yarn(width*.5*seq.uniform(.944,1.059),thickness*.5*seq.uniform(.971,1.033),
                plies,q,hairs*seq.uniform(.79,1.18),contrast*seq.uniform(.91,1.09),seq.random(),direct,
                MICRONS.get(fibre,MICRONS[group])*seq.uniform(.91,1.085),lentil)

def issued(r):
    return int.from_bytes(uuid.UUID(r['uuid']).bytes[:8],byteorder='little')

def curve(key,ink,yarn,samples,turn,sections=None):
    samples=list(samples)
    if sections is None:
        sections=[]
        for k in range(len(samples)):
            a=tau*(k/len(samples)+yarn.phase)
            swell=(.061*math.sin(3*a)+.031*math.cos(7*a))*min(1.,yarn.contrast*6.)
            sections.append((2*yarn.radius*(1+swell),2*yarn.thickness*(1+.55*swell)))
    return dict(key=key, ink=ink, period=tuple(turn), cv=controls(samples,turn),
                yarn=yarn, sections=sections)

def woven(r,draw):
    rng=random.Random(issued(r))
    warp,weft=size(r,True),size(r,False)
    w,h=r['cm'][:2]
    n,m=round(w*r['ends']),round(h*r['picks'])
    d=r['draft']
    def top(i,j):
        return bool(draw[j%len(draw)][i%len(draw)])
    ends=[laid(r,warp,True,d,rng,h) for _ in range(n)]
    picks=[laid(r,weft,False,d,rng,w) for _ in range(m)]
    variety=.019 if r['warp']=='silk' else .076 if r['mark']=='slub' else .043
    u0=[i+.5+rng.uniform(-variety,variety) for i in range(n)]
    v0=[j+.5+rng.uniform(-variety,variety) for j in range(m)]
    def place(i,j):
        u=(i-i%n)+u0[i%n]; v=(j-j%m)+v0[j%m]
        if d=='leno':
            # Paired ends exchange lanes in each shed. Lift one at the
            # intermediate knot to keep the paths distinct in depth.
            u=2*(i//2)+1+(-1 if (i+j)%2 else 1)*.37+u0[i%n]-(i%n+.5)
        u+=variety*(.86*math.sin(tau*(v/m+u/n))+.37*math.cos(tau*(v/m*4-u/n*3)))
        v+=variety*(.71*math.sin(tau*(u/n*2+v/m))+.36*math.cos(tau*(u/n*3-v/m*4)))
        return u*w/n,v*h/m
    def section(y,k,count,float_length,cross):
        a=k/count
        # Co-moving variations. A slub is local to its own strand.
        l=tau*((a-y.phase+.5)%1-.5)
        lump=math.exp(-13*l*l) if r['mark']=='slub' else 0.
        irregular=min(.079,.36*y.contrast)
        mass=1+irregular*(math.sin(3*l)+.57*math.cos(7*l+2*y.phase))+.36*lump
        squeeze=(.088 if cross else -.032)+(.054 if r['finish']=='press' else 0.)
        if float_length: squeeze-=.06
        return (y.radius*2*mass**.61*(1+squeeze),y.thickness*2*mass**.39/(1+squeeze))
    # Each interlacement is authored once. Both centre lines use its own
    # station diameters, so the contacting surfaces meet on the same plane.
    def knot(i,j):
        a,b=ends[i%n],picks[j%m]
        aw=section(a,j,m,top(i,j-1)==top(i,j)==top(i,j+1),True)
        bw=section(b,i,n,top(i-1,j)==top(i,j)==top(i+1,j),True)
        high=.25*(aw[1]+bw[1])
        sign=1 if top(i,j) else -1
        z=.073*high*math.sin(tau*(i/n*3+j/m*2))
        if d=='pucker':z+=2.23*high*math.sin(tau*i/n*2)*math.cos(tau*j/m)
        if d in ('rep','weftrep','cord','wale'):
            z+=.54*high*math.cos(tau*(j if d in ('rep','cord') else i)/4.)
        if d=='cell':
            z+=.55*high*math.cos(tau*(i+j)/8)*math.cos(tau*(i-j)/8)
        x,y=place(i,j)
        return ((x,y,z+sign*bw[1]*.5),aw),((x,y,z-sign*aw[1]*.5),bw)
    for end,frames in [(True,ends),(False,picks)]:
        count=m if end else n
        for idx,y in enumerate(frames):
            points=[]; sections=[]
            for k in range(count):
                i,j=(idx,k) if end else (k,idx)
                ii,jj=(i,j+1) if end else (i+1,j)
                if d=='leno' and not end and j%2==0:
                    i=i^1; ii=ii^1
                (x0,y0,z0),wh=knot(i,j)[int(not end)]
                (x1,y1,z1),_=knot(ii,jj)[int(not end)]
                points.append((x0,y0,z0)); sections.append(wh)
                floating=top(i,j)==top(ii,jj)
                sign=1 if end==top(i,j) else -1
                lift=sign*.123*y.thickness if floating else 0.
                if d=='leno' and end:lift+=(1 if idx%2 else -1)*1.49*y.thickness
                if d=='terry' and not end and i%2==0:lift+=r['napMm']*.072
                shift=rng.uniform(-1.,1.)*variety*.75*y.radius
                points.append(((x0+x1)*.5+(shift if end else 0.),(y0+y1)*.5+(0. if end else shift),
                               .5*(z0+z1)+lift))
                sections.append(section(y,k+.5,count,floating,False))
            yield curve(('End' if end else 'Pick')+str(idx),int(not end),y,points,
                        (0,h,0) if end else (w,0,0),sections)
    if d=='eyelet':
        # Overcast buttonholes, cut centres in the analytic face.
        for i in range(2):
            for j in range(2):
                pts=[]
                # Uneven overcasting and the ground cut share this contour.
                # Changing tension changes the aperture, height and fibre lay.
                y=laid(r,weft,False,d,rng,tau*.101*min(w,h))
                skew=rng.uniform(-.044,.044)
                for k in range(96):
                    t=tau*k/96
                    tension=.65*math.sin(3*t+y.phase*tau)+.35*math.cos(7*t+y.phase*tau)
                    winding=24*t+y.phase*tau+.27*tension
                    s=.101+.009*math.sin(winding)+.004*tension
                    pts.append(((.25+.5*i+s*(1+skew)*math.cos(t))*w,
                                (.25+.5*j+s*(1-skew)*math.sin(t))*h,
                                y.thickness*(2.2+.57*math.cos(winding)+.24*tension)))
                y=y._replace(radius=.018*min(w,h),thickness=.014*min(w,h),twists=24)
                yield curve('Eye%d_%d'%(i,j),1,y,pts,(0,0,0))

def lace(r):
    """A ground net with travelling looped or needleworked borders.

    The period is the registered cloth sample. Closed rosettes share their
    outer contacts with an open net; the large apertures are actual gaps.
    """
    rng=random.Random(issued(r))
    w,h=r['cm'][:2]
    d=r['draft'];rose=d in ('lace','rosette','curtain')
    nx=round(r['ends']*w/4);ny=round(r['picks']*h/4)
    cell=min(w/nx,h/ny)
    sizes=(size(r,True),size(r,False))
    scale=cell*.042 if rose else cell*.046
    def thread(length,dim,ink):
        q=laid(r,sizes[ink],not ink,d,rng,length)
        return q._replace(radius=dim*scale,thickness=dim*scale*.71)
    for side in (0,1):
        direct=1 if side==0 else -1
        for j in range(ny):
            for strand in (0,1):
                points=[]
                for k in range(16*nx):
                    u=k/(16*nx)
                    t=tau*(u*nx)
                    movement=(.034*math.sin(2*t+.15*j)+.028*math.cos(t))if rose else (.035 if d=="mesh" else .137)*math.cos(t)
                    turn=(1-2*strand)
                    x=w*u
                    y=h*((j+.5)/ny+direct*u+((movement*direct)+turn*.033*math.sin(2*t))/ny)
                    z=scale*(.84*math.cos(t)*direct+turn*.58*math.cos(2*t))
                    points.append([x,y,z])
                yield curve('Net%d_%d_%d'%(side,j,strand),side,thread(math.hypot(w,h),.68 if d=="mesh" else .54,side),points,[w,h*direct,0])
    if not rose:return
    for i in range(nx):
        for j in range(ny):
            if (i+j)%2 and d!='curtain':continue
            x=w*i/nx;y=h*(j+.5)/ny
            petals=6 if d=='rosette' else 4 if d=='lace' else 8
            for ring in range(3):
                points=[]
                for k in range(petals*8):
                    t=k*tau/(petals*8)
                    m=.5-.5*math.cos(t*petals)
                    rho=(.171 if ring==0 else .412 if ring==1 else .166+.349*m)
                    rho+=.012*math.sin(2*t)+.017*math.cos(3*t)
                    x1=x+rho*w/nx*math.cos(t)
                    y1=y+rho*h/ny*math.sin(t)
                    z=scale*(1.95+(.17*math.sin(2*t)if ring!=2 else 1.05*math.sin(petals*t)))
                    points.append((x1,y1,z))
                yield curve('Needle%d_%d_%d'%(i,j,ring),int(ring==1),thread(cell*tau*.375,.76,int(ring==1)),points,[0.,0.,0.])
            for leaf in range(petals):
                points=[]
                t=leaf*tau/petals
                for k in range(12):
                    u=tau*k/12
                    rr=.277+.142*math.cos(u)
                    a=t+.17*math.sin(u)+.1
                    points.append((x+rr*w/nx*math.cos(a),y+rr*h/ny*math.sin(a),scale*(1.76+.72*math.sin(u))))
                yield curve('Fill%d_%d_%d'%(i,j,leaf),0,thread(cell*1.6,.49,0),points,[0.,0.,0.])

def knit(r):
    rng=random.Random(issued(r))
    w,h=r['cm'][:2]
    n=round(r['ends']*w*.5);m=round(r['picks']*h*.5)
    step=min(w/n,h/m)
    # Continuous row of stitches across a course. Horizontal excursions
    # reverse near the crown; the eye of the previous loop lies beneath.
    for j in range(m):
        row=[];shift=rng.uniform(-.022,.022)
        for i in range(n):
            reverse=r['draft']=='ribknit' and (i%4>=2)
            for k in range(16):
                t=k/16.
                phase=t*tau
                x=t+.241*math.sin(phase)+.084*math.sin(phase*2)
                y=.71*math.cos(phase)
                z=.154*math.cos(phase*2)-.12*math.cos(phase)
                if r["draft"]=="loop":
                    x=t+.025*math.sin(phase*3)
                    y=.245*math.sin(phase*2)
                    z=.377*math.cos(phase*2)
                if r['draft']=='crochet':x+=.18*math.cos(phase);y+=.08*math.cos(phase*3)
                row.append((w/n*(i+x+shift),h/m*(j+y+.5),z*step*(-1 if reverse else 1)))
        # Choose the actual fibre registered to the course. A floor covering
        # alternates coarse binder and lifted face yarn in independent courses.
        ink=int(j%2 and (r['mark']=='stripe' or r['draft']=='loop' or r['warp']!=r['weft']))
        a=laid(r,size(r,not ink),not ink,r['draft'],rng,w*2.3)
        yield curve('Loop'+str(j),ink,a._replace(radius=(.11 if r["draft"]=="crochet" else .187)*step,thickness=.137*step),row,[w,0,0])

def rope(r):
    rng=random.Random(issued(r))
    w,h=r['cm'][:2];d=r['draft']
    n=round(w*r['ends']/(3 if d in ('lay3','lay2')else 2))
    pitch=w/n
    for i in range(n):
        pieces=3 if d=='lay3' else 2 if d!='strand' else 1
        turns=max(1,round(h/(pitch*(2.24 if pieces==3 else 3.91))))
        for j in range(pieces):
            p=[]
            for k in range(24*turns):
                t=k/(24*turns)
                phase=tau*(turns*t+j/pieces)
                z=.245*math.sin(phase) if pieces>1 else 0.
                x=.225*math.cos(phase) if pieces>1 else .012*math.sin(phase)
                if d=='braid':
                    x=.29*math.cos(phase)
                    z=.201*math.sin(phase)
                if d=='fringe':
                    x=.209*math.cos(phase)+.072*math.cos(tau*t)
                    z=.148*math.sin(phase)
                p.append(((i+.5+x+.013*math.sin(phase+i))*pitch,t*h,z*pitch))
            ink=i%2 if pieces==1 else j%2
            a=laid(r,size(r,not ink),not ink,d,rng,h)
            radius=pitch*(.275 if pieces>1 else .419)
            yield curve('Lay%d_%d'%(i,j),ink,a._replace(radius=radius,thickness=.87*radius,twists=max(1,round(turns*4.7))),p,[0,h,0])

def felt(r):
    rng=random.Random(issued(r))
    w,h=r['cm'][:2]
    length=math.hypot(w,h)
    for j in range(132):
        p=[]
        phase=rng.random()*tau
        u,v=(rng.choice([1,2]),rng.choice([-1,0,1])) if j%2 else(rng.choice([-1,0,1]),rng.choice([1,2]))
        x,y=rng.random(),rng.random()
        for i in range(20):
            t=i/20.
            p.append((w*(x+u*t+.029*math.sin(3*t*tau+phase)),h*(y+v*t+.034*math.cos(4*t*tau+phase)),
                      .017*min(w,h)*math.sin(t*3*tau+phase)))
        ink=rng.randint(0,1)
        a=laid(r,size(r,not ink),not ink,'felt',rng,length)
        width=length*rng.uniform(.005,.013)
        yield curve('Batt%d'%j,ink,a._replace(radius=width,thickness=.41*width),p,[w*u,h*v,0.])

def guides(r,draw):
    d=r['draft']
    if not draw or any(len(row)!=len(draw) or any(k not in (0,1) for k in row) for row in draw):
        raise ValueError('Malformed drawdown')
    w,h=r['cm'][:2]
    for e,x in [(r['ends'],w),(r['picks'],h)]:
        if abs(e*x-round(e*x))>.00004 or round(e*x)%len(draw):
            raise ValueError('Off repeat '+r['key'])
    if d in NET:return lace(r)
    if d in LOOP:return knit(r)
    if d in CORD:return rope(r)
    if d=='felt':return felt(r)
    return woven(r,draw)

def measure(g):
    return dict(key=g['key'],ink=g['ink'],yarn=g['yarn'],period=g['period'],
                sections=g['sections'],knots=stations(g['cv']))

def validate(r,draw,lines):
    w,h,depth=r['cm']
    n,m=round(w*r['ends']),round(h*r['picks'])
    if not 1 <= len(lines) <= 512 or len(set(t['key'] for t in lines))!=len(lines):
        raise ValueError('Missing or duplicate guide')
    for g in lines:
        y=g['yarn']
        if g['ink'] not in (0,1) or not all(math.isfinite(a) for a in y) or not (
            1 <= y.plies <= 8 and 0 <= y.twists <= 512 and 0 <= y.fuzz <= 3 and
            0 <= y.contrast <= .5 and 0 <= y.phase <= 1 and y.twistSign in (-1,1)
            and 1 <= y.fibreUm <= 500 and 0 <= y.lentil <= 1):
            raise ValueError('Invalid strand '+g['key'])
        if not 4 <= len(g['sections']) <= 1024 or len(g['knots'])!=len(g['sections'])+1:
            raise ValueError('Incomplete curve '+g['key'])
        for a,b in g['sections']:
            if not (0<a<=w+h and 0<b<=w+h):
                raise ValueError('Invalid section '+g['key'])
        if not all(math.isfinite(a) for p in g['knots'] for a in p):
            raise ValueError('Invalid station '+g['key'])
        first,last=g['knots'][0],g['knots'][-1]
        if any(abs(b-a-d)>min(w,h)*1.e-5 for a,b,d in zip(first,last,tuple(g['period'])+(0,0,0))):
            raise ValueError('Open seam '+g['key'])
    if r['draft'] in WOVEN_EXCEPTIONS:return
    if len(lines)!=n+m+(4 if r['draft']=='eyelet' else 0):
        raise ValueError('Truncated interlacement '+r['key'])
    d=len(draw)
    for i in range(n):
        for j in range(m):
            kk=i^1 if r['draft']=='leno' and j%2==0 else i
            a,b=lines[i],lines[n+j]
            p,q=a['knots'][2*j],b['knots'][2*kk]
            # Small artistic edits may separate or compress a contact, but
            # they cannot reverse its order or detach the interlacement.
            touch=.5*(a['sections'][2*j][1]+b['sections'][2*kk][1])
            gap=(p[2]-q[2])*(1 if draw[j%d][i%d] else -1)
            if (math.hypot(p[0]-q[0],p[1]-q[1])>.13*min(w/n,h/m) or
                not .83*touch < gap < 1.18*touch):
                raise ValueError('Detached crossing %s %d %d'%(r['key'],i,j))
