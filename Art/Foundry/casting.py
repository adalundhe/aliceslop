"""Construction tools for individual Saint Orra castings. All measurements are centimetres."""
from math import cos, sin, tau, sqrt

def plus(a,b):
    return tuple(x+y for x,y in zip(a,b))

def minus(a,b):
    return tuple(x-y for x,y in zip(a,b))

def mul(a,t):
    return tuple(x*t for x in a)

def norm(a):
    return mul(a,1/sqrt(sum(x*x for x in a)))

def cross(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])

def basis(t):
    x=norm(cross((0,0,1) if abs(t[2])<.95 else (1,0,0),t))
    return x,cross(t,x)

class Cast:
    """Convex caps and ordered rings. Each finish remains editable as a native Maya mesh."""
    def __init__(self):
        self.shapes={}

    def patch(self,key,points,facets):
        v,f=self.shapes.setdefault(key,([],[]))
        start=len(v)
        v.extend(points)
        f.extend(tuple(start+i for i in q) for q in facets)

    def sheets(self,key,rings,cap=True,loop=False):
        n=len(rings[0])
        m=len(rings)
        if n<3 or m<2 or any(len(r)!=n for r in rings):
            raise ValueError(key)
        quads=[]
        for j in range(m-1+int(loop)):
            a=j*n
            b=((j+1)%m)*n
            for i in range(n):
                k=(i+1)%n
                quads.append((a+i,a+k,b+k,b+i))
        if cap and not loop:
            quads.extend((tuple(reversed(range(n))), tuple(range((m-1)*n,m*n))))
        self.patch(key,[p for row in rings for p in row],quads)

    def turn(self,key,origin,axis,profile,n,spin=.0,hollow=False):
        t=norm(axis)
        u,v=basis(t)
        def sweep(z,r):
            c=plus(origin,mul(t,z))
            return [plus(c,plus(mul(u,r*cos(angle)),mul(v,r*sin(angle))))
                    for angle in (spin+tau*i/n for i in range(n))]
        self.sheets(key,[sweep(z,r) for z,r in profile],loop=hollow)

    def tube(self,key,a,b,r,n):
        d=minus(b,a)
        self.turn(key,a,d,[(0,r),(sqrt(sum(x*x for x in d)),r)],n)

    def bar(self,key,a,b,width,depth=None,along=None):
        t=norm(minus(b,a))
        u,v=basis(t) if along is None else (norm(along),norm(cross(t,along)))
        u=mul(u,.5*width)
        v=mul(v,.5*(depth or width))
        def ring(o):
            return [minus(minus(o,u),v),minus(plus(o,u),v),plus(plus(o,u),v),plus(minus(o,u),v)]
        self.sheets(key,[ring(a),ring(b)])

    def block(self,key,center,size):
        a,b,h=size
        self.bar(key,plus(center,(0,0,-h/2)),plus(center,(0,0,h/2)),a,b,(1,0,0))

    def rim(self,key,x,dy,dz,r,width,band,count):
        self.turn(key,(x,dy,dz),(1,0,0),[(-width/2,r),(width/2,r),(width/2,r-band),(-width/2,r-band)],count, hollow=True)

    def wheel(self,key,c,r,width,spokes,n,taper=.1,spin=0):
        self.rim(key,*c,r,width,max(1.5,r*taper),n)
        self.tube(key,plus(c,(-width*.78,0,0)),plus(c,(width*.78,0,0)),r*.23, max(6,n//2))
        for k in range(spokes):
            a=tau*k/spokes+spin
            spoke=(0,cos(a),sin(a))
            self.bar(key,plus(c,mul(spoke,r*.2)),plus(c,mul(spoke,r*(1-taper*.4))),width*.65, r*.093,(1,0,0))
