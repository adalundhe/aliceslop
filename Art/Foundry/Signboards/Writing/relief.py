"""Closed signwriter's relief. All dimensions local cm, positive Z is out.
The cutter follows the left of each ordered boundary (including counters).
No remesh, offset duplicates, solid counter fills, or camera-dependent work.
"""
from math import hypot,isfinite
from collections import Counter
from boundaries import area
from signwork import polyline

def orient(a,b,c):
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])

def distance(a,b):
    return hypot(a[0]-b[0],a[1]-b[1])

def line_distance(x,a,b):
    u=b[0]-a[0];v=b[1]-a[1]
    d=u*u+v*v
    t=0. if not d else max(0.,min(1.,((x[0]-a[0])*u+(x[1]-a[1])*v)/d))
    return hypot(a[0]+u*t-x[0],a[1]+v*t-x[1])

def inside(p,ring):
    x,y=p
    return sum((j>y)!=(k>y) and x<a+(y-j)*(b-a)/(k-j)
               for (a,j),(b,k) in polyline(ring))%2

def clean(ring):
    p=list(ring)
    while len(p)>3:
        for i,x in enumerate(p):
            if line_distance(x,p[i-1],p[(i+1)%len(p)])<1.e-7:
                p.pop(i);break
        else:break
    if len(set(p))!=len(p) or abs(area(p))<1.e-9:raise ValueError('Collapsed relief')
    return p

def groups(face):
    groups=[[clean(p)] for h,p in face.paths if not h]
    for h,p in face.paths:
        if h:
            options=[g for g in groups if inside(p[0],g[0])]
            if not options:raise ValueError('Unattached counter')
            min(options,key=lambda g:abs(area(g[0]))).append(clean(p))
    return groups

def inset(group,amount):
    # Both short edges and narrow counter walls limit the real mitre.
    # Preserve the rest of the bevel rather than shrinking a whole glyph.
    segments=[s for ring in group for s in polyline(ring)]
    result=[]
    for ring in group:
        shifted=[]
        for i,p in enumerate(ring):
            a=ring[i-1];b=ring[(i+1)%len(ring)]
            d=distance(p,a);e=distance(b,p)
            nx=(a[1]-p[1])/d+(p[1]-b[1])/e
            ny=(p[0]-a[0])/d+(b[0]-p[0])/e
            m=hypot(nx,ny)
            if m<1.e-7:raise ValueError('Folded metal edge')
            size=min(2.*amount/m,d*.36,e*.36)
            for u,v in segments:
                if p==u or p==v:continue
                if (p[0]<min(u[0],v[0])-3*size or p[0]>max(u[0],v[0])+3*size
                    or p[1]<min(u[1],v[1])-3*size or p[1]>max(u[1],v[1])+3*size):continue
                size=min(size,.34*line_distance(p,u,v))
            shifted.append((p[0]+nx*size/m,p[1]+ny*size/m))
        if area(shifted)*area(ring)<=0:raise ValueError('Lost counter during inset')
        result.append(shifted)
    return result

def _separate(p,q,r,s,tol):
    if p==r or q==r or p==s or q==s:return True
    return (min(p[0],q[0])>max(r[0],s[0])+tol or min(r[0],s[0])>max(p[0],q[0])+tol
            or min(p[1],q[1])>max(r[1],s[1])+tol or min(r[1],s[1])>max(p[1],q[1])+tol
            or orient(p,q,r)*orient(p,q,s)>tol or orient(r,s,p)*orient(r,s,q)>tol)

def _cap(group):
    coords=[p for ring in group for p in ring]
    rings=[];k=0
    for p in group:rings.append(list(range(k,k+len(p))));k+=len(p)
    path=rings[0][:]
    edges=[s for ring in group for s in polyline(ring)]
    for hole in rings[1:]:
        prior=Counter(path)
        choices=sorted((prior[q],distance(coords[q],coords[r]),i,j)
                       for i,q in enumerate(path) for j,r in enumerate(hole))
        for _,_,i,j in choices:
            a,b=coords[path[i]],coords[hole[j]]
            x=((a[0]+b[0])*.5,(a[1]+b[1])*.5)
            if not inside(x,group[0]) or any(inside(x,h) for h in group[1:]):continue
            if all(_separate(a,b,p,q,1.e-14) for p,q in edges):
                path=path[:i+1]+hole[j:]+hole[:j+1]+path[i:]
                edges.append((a,b));break
        else:raise ValueError('No open bridge for counter')
    result=[]
    while len(path)>3:
        for i,b in enumerate(path):
            a,c=path[i-1],path[(i+1)%len(path)]
            p,q,r=coords[a],coords[b],coords[c]
            if orient(p,q,r)<=1.e-12:continue
            lo=min(p[0],q[0],r[0]);hi=max(p[0],q[0],r[0])
            low=min(p[1],q[1],r[1]);high=max(p[1],q[1],r[1])
            for j in path:
                if j in (a,b,c):continue
                v=coords[j]
                if v[0]<lo or v[0]>hi or v[1]<low or v[1]>high:continue
                if min(orient(p,q,v),orient(q,r,v),orient(r,p,v))>=-1.e-12:break
            else:
                result.append((a,b,c))
                path.pop(i)
                break
        else:raise ValueError('Non-simple relief cap')
    result.append(tuple(path))
    signed=[orient(coords[i],coords[j],coords[k])*.5 for i,j,k in result]
    expect=sum(area(ring) for ring in group)
    if min(signed)<=0 or abs(sum(signed)-expect)>max(expect*1.e-8,1.e-9):raise ValueError('Open or occluded counter')
    return result

def check_mesh(points,faces,holes):
    edges=Counter(e for ring in faces for e in polyline(list(ring)))
    if len(points)-len(edges)//2+len(faces)!=2-2*holes:raise ValueError('Counter topology')
    if any(a==b or count!=1 or edges[b,a]!=1 for (a,b),count in edges.items()):
        raise ValueError('Unsealed edge')
    if len(set(points))!=len(points):raise ValueError('Weld mismatch')

def blocks(face,depth=.65,bevel=.06):
    if not isfinite(depth+bevel) or not 0<bevel<depth:raise ValueError('Choose a bevel smaller than the relief')
    for group in groups(face):
        lip=inset(group,bevel)
        bottom=_cap(group);top=_cap(lip)
        points=[(x,y,z) for rings,z in ((group,0.),(group,depth-bevel),(lip,depth))
                for ring in rings for x,y in ring]
        n=len(points)//3
        polys=[(c,b,a) for a,b,c in bottom]+[(a+2*n,b+2*n,c+2*n) for a,b,c in top]
        offset=0
        for ring in group:
            for i in range(len(ring)):
                a=offset+i;b=offset+(i+1)%len(ring)
                polys.extend([(a,b,b+n,a+n),(a+n,b+n,b+2*n),(a+n,b+2*n,a+2*n)])
            offset+=len(ring)
        check_mesh(points,polys,len(group)-1)
        yield points,polys,bevel

