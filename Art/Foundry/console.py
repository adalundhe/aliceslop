"""Carved and gilded fascia terminal, red pine with jet oval and six petals.
Rear face at y=0. Outer faces point to the street along +Y.
"""
import bpy
from math import sin,cos,pi,tau
from foundry import material

def make(lod):
    near = not lod
    pine=material('Casein paint',40,(.067,.044,.059),roughness=.52)
    moss=material('Carved acanthus',40,(.07,.143,.123),roughness=.44)
    gilt=material('Dutch metal',44,(.68,.411,.144),roughness=.39)
    bronze=material('Aged brass',44,(.235,.131,.063),roughness=.46)
    jet=material('Jet',40,(.017,.014,.023),roughness=.23)
    def create(name,vertices,faces,finish,bevel=0.):
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(vertices,[],faces)
        if mesh.validate(): raise ValueError(name)
        mesh.materials.append(finish)
        o=bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(o)
        if near and bevel:
            mod=o.modifiers.new('Worn arris','BEVEL')
            mod.width=bevel
            mod.segments=1
            mod.harden_normals=True
    def fret(name,centre,radii,finish,turn=0.,sides=8):
        verts=[]
        for y,w,h in radii:
            for j in range(sides):
                a=tau*j/sides
                x=w*cos(a)
                z=-h*sin(a)
                verts.append((centre[0]+x*cos(turn)-z*sin(turn), y,
                              centre[1]+x*sin(turn)+z*cos(turn)))
        faces=[]
        for i in range(len(radii)-1):
            for j in range(sides):
                a=i*sides+j
                b=i*sides+(j+1)%sides
                faces.append([a,b,b+sides,a+sides])
        faces.append(list(reversed(range(sides))))
        faces.append(list(range(len(verts)-sides,len(verts))))
        create(name,verts,faces,finish)
    def cornice(z,w,d,h,mat,cut):
        points=[(s*w,y,z+u*h) for u in (-1,1) for s,y in ((-1,-1),(1,-1),(1,d),(-1,d))]
        faces=[[3,2,1,0],[4,5,6,7]]+[[i,(i+1)%4,(i+1)%4+4,i+4] for i in range(4)]
        create('Stepped capital',points,faces,mat,cut)
    # Convex moulding under the cornice and carved return to the fascia.
    profiles=[(-41,4,5),(-35,6,7),(-30,6,6),(-18,7,7),(-9,10,12),(4,12,16),
              (16,13,16),(22,11,14),(28,13,18)]
    if not near: profiles=profiles[::2]
    pts=[(s*w,f*depth,z) for z,w,depth in profiles for s,f in ((-1,0),(1,0),(1,1),(-1,1))]
    faces=[[3,2,1,0],list(range(len(pts)-4,len(pts)))]
    for i in range(len(profiles)-1):
        for j in range(4):
            a=i*4+j
            b=i*4+(j+1)%4
            faces.append([a,b,b+4,a+4])
    create('Scrolled corbel',pts,faces,pine,.55)
    cornice(28.5,14,19,1.6,moss,.54)
    cornice(31,15,20,1.2,bronze,.45)
    cornice(-32,7,8,1.6,gilt,.54)
    fret('Medallion',(0,7),[(13,11,11),(17,11.5,11.5),(19,10,10)],bronze,sides=14 if near else 7)
    fret('Enamel',(0,7),[(18.3,9.4,9.4),(19.4,8.4,8.4)],jet,sides=14 if near else 7)
    fret('Sun centre',(0,7),[(18.7,2.4,2.4),(21.7,1.75,1.75)],gilt)
    for j in range(6):
        t=j*pi/3
        fret('Daisy',(5.2*cos(t),7+5.2*sin(t)),[(19,3.4,1.65),(20.3,2.9,.81)],gilt,t,6 if near else 4)
    if near:
        for side in (-1,1):
            for j in range(3):
                z=-8-7*j
                y=13-2.35*j
                fret('Waterleaf',(side*(4.7-.62*j),z),[(y-4,2.96,8),(y,1.46,6.4),(y+1,.4,4.1)],
                     moss,side*.34,6)
            for h in (-17,-24):
                fret('Clout',(side*4.5,h),[(7,1.4,1.4),(9.6,.94,.94)],bronze,sides=6)
        cornice(-37,5.1,7,.8,bronze,.23)
        cornice(24,13,17,.68,gilt,.17)
