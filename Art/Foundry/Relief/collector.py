"""Maya model of the trap, high-side weir and free drop.

Read Outfall.json from the same resource library as the game. The
cadastral datum is translated before Maya stores the float vertices.
Faces of the lining point toward the air pocket or liquid. The dressing
uses both levels of detail with the same internal section and openings.
"""
from casting import Cast, minus, cross
from types import SimpleNamespace
import json
from pathlib import Path

FINISH={
    'BlueBrick':(40,(.075,.061,.052),.661,0,0),
    'Lintel':(43,(.163,.148,.122),.565,0,0),
    'Wash':(43,(.095,.107,.089),.374,0,0),
    'Silicate':(43,(.171,.154,.116),.407,0,0),
    'Oxide':(44,(.124,.065,.038),.653,0,0),
    'Iron':(44,(.061,.048,.041),.513,0,0),
    'Bore':(44,(.039,.031,.034),.629,0,0),
    'Lip':(44,(.185,.161,.123),.434,0,0),
    'Cement':(43,(.183,.165,.135),.722,0,0),
}

def survey(filename):
    spec=json.loads(Path(filename).read_text())
    record=next(r for r in spec['resources'] if r['id']=='Intercept')
    return SimpleNamespace(**record['values'])

SURVEY=survey(Path(__file__).with_name("Outfall.json"))

def casting(lod):
    S=SURVEY
    m=Cast()
    def local(p):return minus(p,S.datum)
    def face(name,n,*xy):
        q=[local(p) for p in xy]
        a,b,c=q[:3]
        w=cross(minus(b,a),minus(c,a))
        assert len(xy)==4 and abs(w[abs(n)-1])>1.e-6
        if w[abs(n)-1]*n<0:q.reverse()
        m.patch(name,q,[(0,1,2,3)])
    def u(k,x,y0,y1,z0,z1,name='BlueBrick'):
        face(name,k,(x,y0,z0),(x,y1,z0),(x,y1,z1),(x,y0,z1))
    def v(k,y,x0,x1,z0,z1,name='BlueBrick'):
        face(name,k,(x0,y,z0),(x1,y,z0),(x1,y,z1),(x0,y,z1))
    def flat(k,z,x0,x1,y0,y1,name='Silicate'):
        face(name,k,(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z))
    def cut(k,span,t):
        # Opening t=(left,right,invert,crown) in a rectangular transverse wall.
        x0,x1,z0,z1=span
        l,r,b,h=t
        assert x0<=l<r<=x1 and z0<=b<h<=z1
        if x0<l:k(x0,l,z0,z1)
        if r<x1:k(r,x1,z0,z1)
        if z0<b:k(l,r,z0,b)
        if h<z1:k(l,r,h,z1)
    # Gully pit. The high outlet retains the low wet volume.
    x0,y0,z0=S.catchLow
    x1,y1,z1=S.catchHigh
    ax,ay,az=S.approach
    bx,by,bz=S.entry
    assert x1==ax and ay==by
    lo=ay-S.approachWidth*.5
    hi=ay+S.approachWidth*.5
    ht=S.approachSoffit
    u(1,x0,y0,y1,z0,z1)
    cut(lambda *a:u(-1,x1,*a),(y0,y1,z0,z1),(lo,hi,az,ht))
    v(2,y0,x0,x1,z0,z1)
    v(-2,y1,x0,x1,z0,z1)
    flat(3,z0,x0,x1,y0,y1,'Wash')
    face('Silicate',3,(ax,lo,az),(bx,lo,bz),(bx,hi,bz),(ax,hi,az))
    flat(-3,ht,ax,bx,lo,hi,'Lintel')
    for a,k in ((lo,2),(hi,-2)):
        face('BlueBrick',k,(ax,a,az),(bx,a,bz),(bx,a,ht),(ax,a,ht))
    # Collector walls and clear drop. The crown of the overflow is
    # lower than the deck. There is no connection up from the barrel.
    x0,y0,z0=S.chamberLow
    x1,y1,z1=S.chamberHigh
    tx,ty,tz=S.toe
    cx,cy,cz=S.crest
    sx,sy,sz=S.seat
    assert bx==x0 and tx==cx==sx and cy==y0 and S.lip[:2]==S.toe[:2]
    inner=S.bore/2
    r=inner+S.wall
    left=cx-S.clear*.5
    right=cx+S.clear*.5
    cut(lambda *a:u(1,x0,*a),(y0,y1,z0,z1),(lo,hi,bz,ht))
    u(-1,x1,y0,y1,z0,z1)
    cut(lambda *a:v(2,y0,*a),(x0,x1,z0,z1),(left,right,cz,S.soffit))
    v(-2,y1,x0,x1,z0,z1)
    cut(lambda a,b,c,d:flat(3,z0,a,b,c,d,'Wash'),(x0,x1,y0,y1),(tx-r,tx+r,ty-r,ty+r))
    flat(-3,z1,x0,x1,y0,y1,'Lintel')
    # The sill is level for its physical length. The upper soffit
    # becomes the full external height at the wet seat.
    lip=cy-S.sillLength
    flat(3,cz,left,right,lip,cy)
    face('Wash',3,(left,sy,sz),(right,sy,sz),(right,lip,cz),(left,lip,cz))
    assert sy<S.expansionY<lip
    face('Lintel',-3,(left,sy,S.crown),(right,sy,S.crown),
         (right,S.expansionY,S.soffit),(left,S.expansionY,S.soffit))
    flat(-3,S.soffit,left,right,S.expansionY,cy,'Lintel')
    # Side panels in the wall are already its actual returns.
    back=sy+S.kerb
    zBack=sz+(back-sy)/(lip-sy)*(cz-sz)
    for x,k in ((left,1),(right,-1)):
        face('BlueBrick',k,(x,back,zBack),(x,lip,cz),(x,lip,S.soffit),(x,back,S.soffit))
        u(k,x,lip,cy,cz,S.soffit)
    # Both open ends of a uniform bore. Each annular ferrule is
    # formed in courses and has a true hollow centre in both LODs.
    top=S.lip[2]
    def section(radius,z):
        return [(tx+i*radius,ty+j*radius,z) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
    def ring(a,b,name,direction):
        keys=(2,1,2,1)
        direction=int(direction)
        for i in range(4):
            j=(i+1)%4
            face(name,keys[i]*direction*(-1 if i in (0,3) else 1),a[i],a[j],b[j],b[i])
    def endplate(a,b,z,dir,name):
        outer,inside=section(a,z),section(b,z)
        for i in range(4):
            j=(i+1)%4
            face(name,dir,outer[i],outer[j],inside[j],inside[i])
    endplate(r,inner,top,3,'Lip')
    endplate(r,inner,tz,-3,'Lip')
    ring(section(inner,tz),section(inner,top),'Bore',-1)
    ring(section(r,tz),section(r,top),'Iron',1)
    # A flaring cast socket and square shanks lock the pipe into the
    # intrados. Details are kept entirely outside the opening.
    for z in (tz+2,tz+31,top-12):
        height=4.5
        shoulder=r+2.8
        endplate(shoulder,r,z,-3,'Oxide')
        endplate(shoulder,r,z+height,3,'Lip')
        ring(section(shoulder,z),section(shoulder,z+height),'Oxide',1)
        if not lod:
            for i in (-1,1):
                for j in (-1,1):
                    seat=local((tx+i*(r+1.3),ty+j*(r+1.3),z))
                    m.turn('Lip',seat,(0,0,-1),[(0,1.25),(.85,1.25),(1.02,.97)],6,spin=.27*i-.1*j)
    if not lod:
        # Front face of the shaft flange near the top has a clear
        # reveal for each of the four studs.
        for i in (-1,1):
            for j in (-1,1):
                m.turn('Cement',local((tx+i*(r+1.3),ty+j*(r+1.3),z0)),(0,0,1),
                       [(0,1.59),(.63,1.43),(.79,1.14)],8)
    return m.shapes


