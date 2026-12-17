"""Native Maya operations for finite, millimetre-scale samples. No timed or camera terms."""
from master import c,connect,utility
from math import pi,cos,sin
import uuid,random,zlib

def sq(g,name,x):
    return g.mul(name,x,x)

def crest(g,name,x,centre,width):
    if not width>0:raise ValueError(width)
    stops=[(centre-width,0.),(centre,1.),(centre+width,0.)]
    if not 0.<stops[0][0]<stops[-1][0]<1.: raise ValueError(stops)
    return g.shape(name,x,(0.,0.),*stops,(1.,0.))

def opposite(g,tag,x):
    return g.affine(tag,1.,(x,-1.))

def between(g,tag,a,b,portion):
    diff=g.affine(tag+'Difference',0.,(b,1.),(a,-1.))
    return g.affine(tag,0.,(a,1.),(g.mul(tag+'Amount',diff,portion),1.))

def maximum(g,tag,fields):
    if len(fields)<2:raise ValueError(tag)
    node=utility('max',g.name(tag))
    for j,p in enumerate(fields):connect(p,node+'.input[%d]'%j)
    return node+'.output'

def seed(g,tag):
    # Material IDs are per face. The footprint comes from the physical component.
    return zlib.crc32((g.r['componentUuid']+'/'+tag).encode())

def fixed(g,tag,mm,*args,**kw):
    value=g.grain(tag,mm,*args,**kw)
    n=g.n+tag+'Matrix'
    z=seed(g,tag)
    c.setAttr(n+'.offset',float(z&65535)/65536.,float(z>>16)/65536.,type='double2')
    return value

def wavering(g,tag,coord,cycles,detail=.22):
    # Aperiodic shoulders, identically fitted on both sides of each component.
    rng=random.Random(seed(g,tag))
    phase=[rng.uniform(-pi,pi) for i in range(3)]
    n=cycles*7+9
    table=[]
    for i in range(n+1):
        x=i/n
        a=2*pi*cycles*(x+.033*sin(7.7*x+phase[2]))
        q=(sin(a+phase[0])+.4*cos(.58*a+phase[1])+detail*cos(2.18*a+phase[2]))/(1.4+detail)
        table.append((x,.5+.5*q))
    return g.shape(tag,coord,*table)

def oval(g,tag,x,y,position,angle=0.):
    u,v,a,b=position
    theta=angle*pi/180.
    co,si=cos(theta),sin(theta)
    long=g.affine(tag+'X',(-u*co-v*si)/a,(x,co/a),(y,si/a))
    depth=g.affine(tag+'Y',(u*si-v*co)/b,(x,-si/b),(y,co/b))
    # Squared normalised distance remains signed relative to the eventual cut.
    return g.affine(tag+'Radius',0.,(sq(g,tag+'UU',long),1.),(sq(g,tag+'VV',depth),1.))

def inset(g,tag,squared,lo=.975,hi=1.025):
    # Unit contours at 1.0. Maya ramps repeat outside the unit interval.
    t=g.affine(tag+'Half',0.,(squared,.5))
    return g.shape(tag,t,(0.,1.),(lo*.5,1.),(hi*.5,0.),(1.,0.))

def cutout(g,edge,threshold=.5,band=.04):
    return g.shape('Occupied',edge,(0.,0.),(threshold-band,0.),(threshold+band,1.),(1.,1.))

def build(g):
    program=g.r['process'][len('study_'):]
    group,method=program.split('_',1)
    g.seat=g.r['placementRules']
    g.p=g.seat['profile']
    g.scales=g.r['largeMm'],g.r['midMm'],g.r['fineMm']
    if group=='fungus':
        from Mycology import draw
    elif group=='skin':
        from Covering import draw
    elif group=='organ':
        from Lining import draw
    else:
        raise ValueError(program)
    result=draw(g,method)
    if ('Occupied' in g.seen)!=(g.r.get('coverageMode')=='cutout'):
        raise ValueError('Missing or misplaced cut on '+program)
    return result
