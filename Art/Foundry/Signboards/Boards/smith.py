"""Solid-making tools for a sign shop. Grain charts and dimensions are cm."""
from math import cos, sin, tau, sqrt
from random import Random
from hashlib import sha256


def add(p,q):
    return tuple(x+y for x,y in zip(p,q))


def sub(p,q):
    return tuple(x-y for x,y in zip(p,q))


def mul(p,a):
    return tuple(x*a for x in p)


def cross(p,q):
    a,b,c = p
    x,y,z = q
    return b*z-c*y,c*x-a*z,a*y-b*x


def dot(p,q):
    return sum(x*y for x,y in zip(p,q))


def norm(p):
    return sqrt(dot(p,p))


def unit(p):
    return mul(p,1./norm(p))


X,Y,Z = (1.,0.,0.),(0.,1.,0.),(0.,0.,1.)


def rect(l,b,r,t,c=0):
    if c:
        return [(l+c,b),(r-c,b),(r,b+c),(r,t-c),(r-c,t),(l+c,t),(l,t-c),(l,b+c)]
    return [(l,b),(r,b),(r,t),(l,t)]


def stream(key, seed, label):
    return Random(int.from_bytes(sha256(f'{key}/{seed}/{label}'.encode()).digest()[:8],'big'))


def ends(ring,base=0):
    """Triangulate the cap of a simple planar contour, including mortises."""
    normal = (0.,0.,0.)
    for p,q in zip(ring,ring[1:]+ring[:1]):
        normal = add(normal,cross(p,q))
    skip = max(range(3),key=lambda i: abs(normal[i]))
    points = [(p[(skip+1)%3],p[(skip+2)%3]) for p in ring]
    sign = 1. if normal[skip]>0 else -1.
    def area(i,j,k):
        x,y = points[i]
        s,t = points[j]
        u,v = points[k]
        return ((s-x)*(v-y)-(t-y)*(u-x))*sign
    caps = []
    order = list(range(len(points)))
    while len(order)>3:
        for l,j in enumerate(order):
            i,k = order[l-1],order[(l+1)%len(order)]
            if area(i,j,k)<1.e-8:
                continue
            if any(min(area(i,j,n),area(j,k,n),area(k,i,n))>=-1.e-9
                   for n in order if n not in (i,j,k)):
                continue
            caps.append([i+base,j+base,k+base])
            order.pop(l)
            break
        else:
            raise ValueError('Untriangulable end return')
    caps.append([i+base for i in order])
    return caps


def skin(rows, loop=False, caps=True):
    """Rows advance along the axis of an extrusion. Contours are CCW
    when viewed from the leading end. All indices refer to this part."""
    n,m = len(rows[0]),len(rows)
    assert n>=3 and all(len(a)==n for a in rows)
    pts = [p for row in rows for p in row]
    faces = []
    for j in range(m if loop else m-1):
        a,b = j*n,((j+1)%m)*n
        for i in range(n):
            k = (i+1)%n
            faces.append([a+i,a+k,b+k,b+i])
    if not loop and caps:
        faces.extend([list(reversed(f)) for f in ends(rows[0])])
        faces.extend(ends(rows[-1],n*(m-1)))
    return pts,faces


class Bench:
    def __init__(self, key, seed, w,h,depth,finish):
        self.key,self.seed,self.w,self.h,self.d = key,seed,w,h,depth
        self.face = finish
        self.parts = []
        self.charts = []

    def rng(self,label):
        return stream(self.key,self.seed,label)

    def part(self,name,finish,mesh,role='fitting'):
        vertices,faces = mesh
        self.parts.append(dict(name=name,finish=finish,role=role,vertices=vertices,faces=faces))

    def profile(self,name,finish,outline,back,front,role='fitting'):
        assert back<front
        rows = [[(x,y,z) for x,y in outline] for z in (back,front)]
        self.part(name,finish,skin(rows),role)

    def box(self,name,finish,a,b,role='fitting'):
        x,y,z = a
        w,h,d = b
        assert w>x and h>y
        self.profile(name,finish,rect(x,y,w,h),z,d,role)

    def axle(self,name,finish,start,axis,section,sides=8,phase=0,role='fitting'):
        a = unit(axis)
        b = unit(cross(Z if abs(a[2])<.92 else Y,a))
        c = cross(a,b)
        circle = [add(mul(b,cos(tau*i/sides+phase)),mul(c,sin(tau*i/sides+phase)))
                  for i in range(sides)]
        self.part(name,finish,skin([[add(add(start,mul(a,d)),mul(r,radius)) for r in circle]
                                    for d,radius in section]),role)

    def eye(self,name,finish,centre,axis,radius,wire,steps=12,n=6):
        a = unit(axis)
        b = unit(cross(Z if abs(a[2])<.92 else Y,a))
        c = cross(a,b)
        loops = []
        for j in range(steps):
            theta = tau*j/steps
            outward = add(mul(b,cos(theta)),mul(c,sin(theta)))
            loops.append([add(centre,add(mul(outward,radius+wire*cos(tau*i/n)),
                                         mul(a,-wire*sin(tau*i/n)))) for i in range(n)])
        self.part(name,finish,skin(loops,loop=True))

    def band(self,name,finish,path,width,thickness,z):
        """Wrought ribbon with thickness across the depth of the bracket."""
        loops = []
        for i,(x,y) in enumerate(path):
            dx,dy = unit(sub(path[min(i+1,len(path)-1)],path[max(i-1,0)]))
            w = width[i] if isinstance(width,list) else width
            loops.append([(x-dy*u*w,y+dx*u*w,z+v*thickness)
                          for u,v in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]])
        self.part(name,finish,skin(loops))

    def chart(self,name,bounds,cut='straight',axis=(1.,0.)):
        item = dict(name=name,bounds=list(bounds),axis=list(axis),cut=cut,
                    seed=self.rng(name+'coating').getrandbits(31),finish=self.face,
                    cuts=[],pegs=[],nailHoles=[],seam=[],patches=[])
        self.charts.append(item)
        return item
