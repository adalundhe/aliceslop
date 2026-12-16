"""Private signwriter's pattern book. Original outlines in a 100-unit high frame.
The only textures are Maya graphs. Each run is an analytic pair of moving edges.
"""
import math

def polyline(points):
    return list(zip(points,points[1:]+points[:1]))

class Face:
    def __init__(self):
        self.paths=[]
    def poly(self,*nums,hole=False):
        if len(nums)<6 or len(nums)%2:
            raise ValueError(nums)
        self.paths.append((hole,list(zip(nums[::2],nums[1::2]))))
        return self
    def box(self,l,b,r,t,hole=False):
        return self.poly(l,b,r,b,r,t,l,t,hole=hole)
    def circle(self,x,y,a,b=None,hole=False,facets=24):
        b=a if b is None else b
        self.paths.append((hole,[(x+a*math.cos(math.tau*i/facets),y+b*math.sin(math.tau*i/facets))
                                for i in range(facets)]))
        return self
    def rule(self,a,b,c,d,w):
        u,v=c-a,d-b
        t=.5*w/math.hypot(u,v)
        x,y=-v*t,u*t
        return self.poly(a+x,b+y,c+x,d+y,c-x,d-y,a-x,b-y)
    def star(self,x,y,r,k=4,turn=0):
        def vertex(i):
            p=turn+math.pi*i/k
            m=r if not i%2 else r*.37
            return x+m*math.sin(p),y+m*math.cos(p)
        self.paths.append((False,[vertex(i) for i in range(2*k)]))
        return self
    def mount(self,other,x=0,y=0,sx=1,sy=1,shear=0):
        for hole,pts in other.paths:
            self.paths.append((hole,[(x+u*sx+v*shear,y+v*sy) for u,v in pts]))
        return self

def panel(f,w,edge=4,step=6,line=1.6):
    # Stepped corners, including a square return at the end of each rail.
    for s in (0,line):
        a=edge+s
        b=100-a
        e=step+a
        f.poly(e,a,w-e,a,w-e,e,w-a,e,w-a,100-e,w-e,100-e,w-e,b,
               e,b,e,100-e,a,100-e,a,e,e,e,hole=s!=0)
    return f

def roman(letter):
    # Cap height 60. Thin crossbars contrast with wedge-footed downstrokes.
    p=Face()
    def stem(x):
        p.poly(x,0,x+18,0,x+18,3,x+14,5,x+14,55,x+18,57,x+18,60,x,60,x,57,x+4,55,x+4,5,x,3)
    if letter=='T':
        stem(16)
        p.poly(0,44,3,44,8,54,42,54,47,44,50,44,49,60,1,60)
    elif letter=='E':
        stem(0)
        p.poly(10,60,44,60,45,46,42,46,36,54,10,54)
        p.poly(10,33,28,33,31,40,34,40,34,21,31,21,28,28,10,28)
        p.poly(10,0,45,0,48,16,45,16,37,6,10,6)
    elif letter=='A':
        p.poly(1,0,21,0,21,3,14,5,27,44,40,5,34,3,34,0,57,0,57,3,52,5,31,60,26,60,8,5,1,3)
        p.box(13,17,42,22)
    elif letter=='L':
        stem(0)
        p.poly(9,0,42,0,46,18,43,18,35,6,9,6)
    elif letter=='I':
        stem(0)
    elif letter=='V':
        p.poly(0,60,24,60,24,57,18,55,32,15,45,55,38,57,38,60,56,60,56,57,51,55,31,0,27,0,5,55,0,57)
    elif letter=='S':
        p.poly(3,2,3,20,6,20,10,10,19,5,30,5,37,10,37,17,33,22,12,31,5,37,3,44,6,53,15,60,28,61,39,57,43,60,43,43,40,43,36,52,29,56,19,56,12,52,12,45,16,41,36,33,44,27,47,18,44,9,37,2,24,-1,10,3,7,5)
    else:raise KeyError(letter)
    return p

def numeral(k):
    # Hand-cut fount with flag serifs, narrow joins and tall counters.
    p=Face()
    if k=='2':
        p.poly(1,0,40,0,43,16,40,16,36,10,11,10,27,24,37,34,40,42,39,50,33,57,24,61,13,60,5,55,2,48,
               3,43,9,41,14,44,14,49,10,52,17,56,24,56,29,51,30,41,27,33,20,24,1,5)
    elif k=='7':
        p.poly(1,43,4,43,8,51,34,51,29,43,16,25,11,12,11,4,14,0,20,0,23,4,23,16,27,31,42,56,42,60,3,60)
    elif k=='1':
        p.poly(7,0,37,0,37,4,27,6,27,61,22,61,5,52,5,48,16,51,16,6,7,4)
    elif k=='4':
        p.poly(25,0,43,0,43,4,38,6,38,61,33,61,27,55,27,6,22,4)
        p.poly(1,16,46,16,46,23,9,23,34,55,34,61,1,21)
    elif k=='8':
        p.poly(22,-1,8,2,1,10,1,19,7,27,13,31,4,39,3,48,9,57,20,61,31,59,39,53,41,45,37,37,31,32,41,23,44,15,41,7,32,1)
        p.poly(26,35,13,44,12,50,17,56,25,56,33,52,34,45,31,39,hole=True)
        p.poly(17,28,31,19,34,13,31,7,24,4,16,5,10,11,10,20,hole=True)
    elif k=='5':
        p.poly(6,30,11,28,19,32,27,31,32,23,31,13,26,6,17,4,9,8,14,12,12,18,6,19,1,15,3,6,11,0,23,-1,
               34,3,42,14,42,26,36,34,25,39,12,36,14,50,36,50,41,62,35,60,10,60)
    elif k=='0':
        p.circle(22,30,21,31).circle(22,30,10,26,hole=True)
    elif k=='6':
        p.poly(38,61,26,59,11,50,4,40,1,28,2,13,9,3,20,-1,31,1,40,8,43,21,39,31,30,37,19,37,12,33,16,44,25,52,39,58)
        p.circle(22,18,10,14,hole=True)
    elif k=='3':
        p.poly(2,49,6,56,15,61,28,60,38,54,40,45,34,36,26,31,36,28,42,22,43,13,36,4,25,-1,13,0,3,6,1,14,
               7,18,13,15,12,9,8,8,17,4,25,5,31,12,31,23,26,28,15,28,15,33,25,35,30,44,29,52,22,56,15,55,7,48)
    else:raise KeyError(k)
    return p

def text(f,items,x,y,sx=1,sy=1,shear=0):
    for shape,advance in items:
        f.mount(shape,x,y,sx,sy,shear)
        x+=advance*sx
    return f

def tea():
    border=panel(Face(),208,4,7,1.55)
    top=text(Face(),[(roman('T'),56),(roman('E'),50),(roman('A'),0)],23,20,1,1)
    top.star(15,50,6).star(193,50,6)
    return 208,border,Face().mount(top,2.3,-3.5),top

def number27():
    border=Face().circle(66,50,62,47).circle(66,50,59,44,True)
    ground=Face().circle(66,50,55,40)
    figures=text(Face(),[(numeral('2'),47),(numeral('7'),0)],25,21,.93,.96)
    return 132,border,ground,figures

def office():
    # An independent insurance foundry's mark, with a pail extinguishing
    # a divided flame above the abbreviated policy. No corporate crest.
    shield=Face().poly(4,9,4,70,10,83,24,91,40,98,56,91,70,83,76,70,76,9,69,2,11,2)
    shield.poly(7,10,7,69,13,81,25,88,40,95,55,88,67,81,73,69,73,10,68,5,12,5,hole=True)
    field=Face().poly(19,37,12,49,16,64,20,55,22,72,33,86,31,70,40,63,45,87,55,74,57,60,65,70,65,48,60,37)
    glyphs=Face().poly(23,60,57,60,53,42,27,42)
    glyphs.rule(25,60,35,71,1.7).rule(35,71,45,71,1.7).rule(45,71,55,60,1.7)
    glyphs.box(11,33,69,35)
    text(glyphs,[(numeral('4'),48),(numeral('1'),42),(numeral('7'),0)],13.5,10,.404,.331)
    return 80,shield,field,glyphs

DESIGNS={'Tea':tea,'Number27':number27,'Office':office}

def bands(face,width):
    """Exact affine edge pairs in horizontal bands, including crossings.
    Each active pair is a Maya ramp over V with two analytical U boundaries.
    A negative contour cuts the surrounding enamel, leaving a real counter.
    """
    edges=[]
    for gid,(hole,vertices) in enumerate(face.paths):
        for (x,y),(a,b) in polyline(vertices):
            if abs(y-b)<1.e-8:continue
            slope=(x-a)/(y-b)
            edges.append((min(y,b),max(y,b),slope,x-y*slope,hole,gid))
    levels={0.,100.}
    for i,(bottom,top,m,c,_,_) in enumerate(edges):
        levels.update((bottom,top))
        for low,high,d,k,_,_ in edges[:i]:
            if abs(m-d)<1.e-9:continue
            crossing=(k-c)/(m-d)
            if max(bottom,low)<crossing<min(top,high):
                levels.add(crossing)
    ys=sorted(y for y in levels if 0<=y<=100)
    pairs=[]
    for a,b in zip(ys,ys[1:]):
        if b-a<.00035:continue
        mid=(a+b)*.5
        hits=sorted([(m*mid+c,m,c,kind,tag) for low,high,m,c,kind,tag in edges if low<mid<high])
        positive,negative=set(),set()
        runs=[]
        state=False
        for x,m,c,minus,tag in hits:
            group=negative if minus else positive
            group.symmetric_difference_update([tag])
            visible=bool(positive and not negative)
            if not state and visible:left=(m,c)
            if state and not visible and x-(left[0]*mid+left[1])>1.e-6:
                runs.append((left,(m,c)))
            state=visible
        if state:raise ValueError('Open polygon')
        pairs.append((a,b,runs))
    count=max((len(row) for _,_,row in pairs),default=0)
    if not count:raise ValueError('No profile')
    for j in range(count):
        points=[]
        for a,b,row in pairs:
            pad=min(.00008,(b-a)*.2)
            for y in (a+pad,b-pad):
                if j>=len(row):
                    value=(0.,0.,0.)
                else:
                    (m,c),(t,k)=row[j]
                    value=(1-(m*y+c)/width,(t*y+k)/width,0.)
                if min(value)<-1.e-5 or max(value)>1.00001:
                    raise ValueError('Cut crosses chart')
                points.append((y*.01,value))
        # Keep the two breakpoints bracketing a discontinuity. Remove
        # redundant collinear samples inside one straight chisel cut.
        compact=[]
        for p,v in points:
            compact.append((p,v))
            while len(compact)>2:
                (a,u),(b,w),(c,t)=compact[-3:]
                f=(b-a)/(c-a)
                if max(abs(x+(y-x)*f-z) for x,y,z in zip(u,t,w))>1.e-8:break
                compact.pop(-2)
        yield compact

