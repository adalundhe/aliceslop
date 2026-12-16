"""Union of inked strokes for a cut-metal letter, in chart space.
Resolve proper crosses, collinear seams, touching ends and counters.
Use once at authoring time only. One extrusion per component and its holes.
"""
from math import atan2,hypot,pi
from collections import defaultdict
from signwork import Face,polyline

def area(p):
    x,y=p[0]
    return .5*sum((u-x)*(b-y)-(v-y)*(a-x) for (u,v),(a,b) in polyline(p))

def loops(face):
    out=Face()
    if not face.paths:return out
    coords=[point for _,p in face.paths for point in p]
    x0=min(p[0] for p in coords);y0=min(p[1] for p in coords)
    unit=max(max(p[0] for p in coords)-x0,max(p[1] for p in coords)-y0)*1.e-9
    if not unit:return out
    def snap(x,y):return round((x-x0)/unit),round((y-y0)/unit)
    shapes=[]
    edges=[]
    for negative,path in face.paths:
        points=[snap(x,y) for x,y in path]
        if len(set(points))<3:continue
        links=polyline(points)
        xs,ys=zip(*points)
        shapes.append((min(xs),max(xs),min(ys),max(ys),negative,links))
        for p,q in links:
            if p!=q:
                x,y=p;u,v=q
                edges.append((min(x,u),max(x,u),min(y,v),max(y,v),p,q,{p,q}))
    edges.sort(key=lambda e:e[0])
    sweep=[]
    for edge in edges:
        x0e,x1e,y0e,y1e,p,q,breaks=edge
        x,y=p
        u,v=q[0]-x,q[1]-y
        sweep=[r for r in sweep if r[1]>=x0e]
        for l,h,b,t,a,c,cuts in sweep:
            if b>y1e or t<y0e:continue
            if a==p and c==q or a==q and c==p:continue
            s,r=a[0]-x,a[1]-y
            m,n=c[0]-a[0],c[1]-a[1]
            det=u*n-v*m
            if not det:
                if s*v!=r*u:continue
                for k in (a,c):
                    if x0e<=k[0]<=x1e and y0e<=k[1]<=y1e:breaks.add(k)
                for k in (p,q):
                    if l<=k[0]<=h and b<=k[1]<=t:cuts.add(k)
                continue
            num=s*n-r*m
            alt=s*v-r*u
            if not (min(det,0)<=num<=max(det,0) and min(det,0)<=alt<=max(det,0)):continue
            intersection=(round(x+u*num/det),round(y+v*num/det))
            breaks.add(intersection);cuts.add(intersection)
        sweep.append(edge)
    def inside(x,y,active):
        filled=False
        for low,high,b,t,hole,links in active:
            if not (low<=x<=high and b<=y<=t):continue
            state=False
            for (a,j),(c,k) in links:
                if (j>y)!=(k>y) and x<a+(y-j)*(c-a)/(k-j):state=not state
            if state:
                if hole:return False
                filled=True
        return filled
    segments=set()
    for low,high,bottom,top,p,q,breaks in edges:
        active=[s for s in shapes if s[1]>=low-10 and s[0]<=high+10 and s[3]>=bottom-10 and s[2]<=top+10]
        axis=abs(p[1]-q[1])>abs(p[0]-q[0])
        ordered=sorted(breaks,key=lambda u:u[axis])
        for a,b in zip(ordered,ordered[1:]):
            x=(a[0]+b[0])*.5;y=(a[1]+b[1])*.5
            dx=b[0]-a[0];dy=b[1]-a[1];size=hypot(dx,dy)
            if size<1:continue
            k=1.75/size
            left=inside(x-dy*k,y+dx*k,active)
            right=inside(x+dy*k,y-dx*k,active)
            if left==right:continue
            segments.add((a,b) if left else (b,a))
    outgoing=defaultdict(set)
    incoming=defaultdict(int)
    for a,b in segments:
        outgoing[a].add(b);incoming[b]+=1
    for a in set(outgoing)|set(incoming):
        if len(outgoing[a])!=incoming[a]:raise ValueError('Nonmanifold edge at '+repr((a[0]*unit+x0,a[1]*unit+y0)))
    while segments:
        a,b=min(segments)
        points=[a]
        while True:
            segments.remove((a,b));outgoing[a].remove(b)
            if b==points[0]:break
            points.append(b)
            if not outgoing[b]:raise ValueError('Open metal profile')
            # At a kiss keep the next edge immediately clockwise from
            # the reverse edge, so the solid stays on our left.
            def turn(c):
                return (atan2(a[1]-b[1],a[0]-b[0])-atan2(c[1]-b[1],c[0]-b[0]))%(2*pi)
            a,b=b,min(outgoing[b],key=lambda z:(turn(z),z))
        if len(points)<3:continue
        ring=[(x*unit+x0,y*unit+y0) for x,y in points]
        signed=area(ring)
        if abs(signed)>unit*unit*4:out.paths.append((signed<0,ring))
    return out

