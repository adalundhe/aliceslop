"""Orra gas undertaking. Dimensions in centimetres. Vertical axis +Z.
A fluted stem on an octagon with a cast base, curled ladder rests and tie bolts.
"""
from math import cos,sin,pi,tau
from collections import defaultdict

PAINT = {
 'black':((.031,.043,.046),.57),
 'stem':((.043,.093,.091),.38),
 'worn':((.143,.167,.141),.42),
 'collar':((.36,.179,.067),.36),
 'edge':((.476,.298,.119),.31),
 'oxide':((.053,.147,.119),.68),
}
def casting(lod):
    parts=defaultdict(lambda:[[],[]])
    def shell(name,rings):
        pts,faces = parts[name]
        base=len(pts)
        n=len(rings[0])
        for row in rings: pts.extend(row)
        for row in range(len(rings)-1):
            a=base+n*row
            for j in range(n):
                b=a+j
                c=a+(j+1)%n
                faces.append([b,c,c+n,b+n])
        faces.append([base+j for j in range(n-1,-1,-1)])
        faces.append([base+n*(len(rings)-1)+j for j in range(n)])
    def turned(name,profile,n=12,centre=(0,0),flute=0.):
        shell(name,[[(centre[0]+(r+flute*(j%2))*cos(tau*(j+.5)/n),
                       centre[1]+(r+flute*(j%2))*sin(tau*(j+.5)/n),z) for j in range(n)] for z,r in profile])
    n=8 if lod else 16
    turned('black',[(0,24),(7,24),(11,18)],8)
    turned('stem',[(10,17),(17,16),(48,14),(54,17),(63,10),(74,8)],n,flute=0 if lod else 1.25)
    turned('stem',[(73,7.6),(209,5.6),(238,7.2),(256,10)],8 if lod else 24,flute=0 if lod else .85)
    turned('black',[(251,10),(255,13),(259,13),(262,8)],n)
    for z,r,h in [(13,17.5,4),(52,18,3.2),(209,10,5),(249,11,3)]:
        turned('collar',[(z,r-.7),(z+h,r)] if lod else [(z,r-1),(z+.75,r),(z+h-.6,r),(z+h,r-1)],n)
    if not lod:
        for z,r in [(6,24.1),(17.7,16.7),(49,16.1),(57,15.4),(69,9.9),(77,8.8),(205,7.8),(218,8.7),(244,9.6),(258,13.4)]:
            turned('worn',[(z,r-1),(z+.8,r),(z+1.6,r-.7)],n)
        for j in range(8):
            a=j*pi/4
            # Raised strap with a field of verdigris below each drip tip.
            turned('oxide' if j%3==0 else 'stem',[(18,1.35),(22,2.1),(44,1.4),(48,2)],6,(15*cos(a),15*sin(a)))
            turned('edge',[(7,1.4),(10.1,1.4),(10.4,.9)],6,(20.5*cos(a),20.5*sin(a)))
            turned('worn',[(60,.8),(63,2.3),(73,.45)],5,(10*cos(a),10*sin(a)))
    # Hollow ladder bearer, with a pair of leaf terminals and curled braces.
    def scroll(name,path,r):
        rings=[]
        for j,(y,z) in enumerate(path):
            a=path[max(j-1,0)]
            b=path[min(j+1,len(path)-1)]
            dy,dz=b[0]-a[0],b[1]-a[1]
            length=(dy*dy+dz*dz)**.5
            rings.append([(r*cos(t),y+r*sin(t)*dz/length,z-r*sin(t)*dy/length)
                           for t in (tau*i/(4 if lod else 6) for i in range(4 if lod else 6))])
        shell(name,rings)
    scroll('black',[(-52,211),(52,211)],3.6)
    for side in (-1,1):
        turned('collar',[(203,2),(210,5.5),(215,4.2),(223,.6)],6,(0,side*51))
        if not lod:
            path=[(side*(27+19*cos(t)),211+19*sin(t)) for t in (pi+j*pi/12 for j in range(13))]
            scroll('stem',path,2.25)
            scroll('worn',[(side*26,193),(side*26,211)],1.55)
            for d in (-1,1):
                scroll('oxide',[(side*26,196),(side*(26+d*6),203),(side*26,210)],1.35)
            turned('edge',[(210,5.6),(211.3,5.6)],8,(0,side*51))
    return parts

def make(lod):
    from foundry import material
    import bpy
    for name,(vertices,faces) in casting(lod).items():
        mesh=bpy.data.meshes.new('Cast iron '+name)
        mesh.from_pydata(vertices,[],faces)
        if mesh.validate(): raise ValueError('Invalid ironwork')
        tint,rough=PAINT[name]
        mesh.materials.append(material('Column.'+name,44,tint,roughness=rough))
        o=bpy.data.objects.new(mesh.name,mesh)
        bpy.context.collection.objects.link(o)
