"""Harrow Basin hand crane. The short post clears the passage under the stone counterweight.

Archive notes and use in Saint Orra are recorded in Harbour.md.
The brake wheel carries an open rim. There is no disk behind it.
"""
from math import cos,sin,tau
from casting import Cast,plus,minus,mul,norm

FINISH={
    "Basalt":(43,(.126,.139,.124),.788,0,0),
    "Seat":(43,(.247,.223,.182),.692,0,0),
    "Cinder":(44,(.054,.079,.089),.548,0,0),
    "Blacking":(44,(.021,.033,.039),.486,0,0),
    "Bronze":(44,(.271,.136,.045),.319,0,0),
    "Rubbed":(44,(.386,.314,.219),.244,0,0),
    "Gear":(44,(.117,.086,.056),.421,0,0),
    "Boxwood":(47,(.309,.162,.061),.476,0,0),
    "Creosote":(47,(.137,.073,.035),.668,0,0),
    "Wire":(44,(.078,.074,.064),.396,0,0),
    "Pit":(44,(.106,.039,.018),.832,0,0)
}
for i in range(1,9):
    FINISH['Nut%02d'%i]=(44,(.179,.108,.055),.34+(i%4)*.042,0,i)

# Keep the same bearing, open space under the weight, stays, jib,
# drum and parked block against the sky. The teeth and separate skins
# of the channel and the flange disappear at this distance.
DISTANCES=("Near","Street","Skyline")

def distant():
    s=Cast()
    up=(0,0,1)
    axis=(1,0,0)
    s.turn('Seat',(0,0,0),up,[(0,66),(39,56)],6,.075)
    s.turn('Cinder',(0,0,0),up,[(39,39),(77,30),(184,19)],6)
    s.block('Basalt',(0,-131,265),(75,113,56))
    for side in (-1,1):
        x=20*side
        a=(x,0,113)
        b=(x,-39,198)
        c=(x,-114,240)
        s.bar('Cinder',a,b,9,12,axis)
        s.bar('Cinder',b,c,9,12,axis)
        s.bar('Cinder',c,(x,56,172),9,9,axis)
        s.bar('Cinder',a,(x,62,175),10,10,axis)
        s.tube('Wire',(side*30,-98,248),(side*17,347,431),2.42,3)
    s.bar('Creosote',(0,2,89),(0,343,426),30,33,axis)
    s.bar('Blacking',(0,316,409),(0,357,435),32,22,axis)
    s.tube('Gear',(-19,353,433),(19,353,433),13,6)
    s.tube('Wire',(0,365,433),(0,365,355),2.15,3)
    s.tube('Wire',(0,365,355),(0,295,377),2.15,3)
    s.block("Bronze",(0,365,355),(12,11,17))
    s.tube('Gear',(-39,47,174),(40,47,174),14.5,6)
    s.rim('Cinder',35,47,174,40,10,6,8)
    for i in range(3):
        t=tau*i/6+.13
        p=(0,cos(t)*37,sin(t)*37)
        s.bar("Cinder",minus((35,47,174),p),plus((35,47,174),p),7,5,axis)
    return s.shapes


def casting(lod):
    if lod==2:
        return distant()
    out=Cast()
    n=8 if lod else 18
    k=5 if lod else 9
    bar,block,tube,turn=out.bar,out.block,out.tube,out.turn
    up=(0,0,1)
    axis=(1,0,0)
    # Two stones with a shadow line through the bearing shoulder.
    turn('Basalt',(0,0,0),up,[(0,66),(17.6,66),(21,62.1)],6,.075)
    turn('Seat',(0,0,0),up,[(21,59),(36,59),(39,56)],6,.075)
    turn('Blacking',(0,0,0),up,[(39,47),(46,47),(52,35),(54,31)],n)
    turn('Cinder',(0,0,0),up,[(54,30),(72,27.5),(153,21.8),(184,19.5)],n)
    turn('Gear',(0,0,0),up,[(69,28),(73,31),(77,31),(80,28)],n)
    # Eight cast sockets retain a rust recess after a fastener is lost.
    for i in range(8):
        a=tau*i/8+.093
        x,y=cos(a)*40.5,sin(a)*40.5
        tube("Pit",(x,y,46.2),(x,y,50.2),4.54,k)
        turn("Nut%02d"%(i+1),(x,y,50.18),up,[(0,3.4),(3.3,3.4)] if lod else
             [(0,3.4),(3,3.4),(3.52,2.89)],6,i*.79)
    if not lod:
        for z,r in [(59,29.8),(92,26.3),(135,23.7),(162,21.9)]:
            turn('Bronze',(0,0,z),up,[(0,r),(1,r+1.15),(2.16,r+.73),(2.84,r)],18)
    # A pair of curved cast ribs cup the dial, then split to carry the
    # open iron saddle. The void below them remains clear to the walkway.
    for s in (-1,1):
        x=20*s
        def rib(z0,z1,bend,l):
            count=4 if lod else 10
            a=(x,-4,z0)
            for i in range(1,count+1):
                t=i/count
                b=(x,-4-l*t*t,z0+(z1-z0)*(2*t-t*t)-bend*t*(1-t))
                bar('Cinder',a,b,8.3,13-4*t,axis)
                a=b
        rib(99,238,8,142)
        rib(155,224,34,77)
        bar('Cinder',(x,-115,233),(x,59,168),9,10,axis)
        bar('Cinder',(x,0,113),(x,64,176),9,12,axis)
        bar('Blacking',(x,57,167),(x,0,184),8,9,axis)
        if not lod:
            block('Pit',(x,-90,232),(13,13,14))
            bar('Bronze',(x,-150,238),(x,-66,238),13,5,axis)
            for y,z in [(-125,237),(-93,233),(-55,210),(-21,187),(0,114),(54,169)]:
                tube('Rubbed',(x,y,z),(s*26.91,y,z),2.58,7)
    block('Blacking',(0,-131,242),(77,114,8))
    # Weathered stone with clipped top corners and opposing retaining straps.
    ring=[]
    for z,shrink in ((246,0),(286,0),(291,4)):
        sx,sy=35-shrink,52-shrink
        ring.append([(x,y-131,z) for x,y in ((-sx+6,-sy),(sx-6,-sy),(sx,-sy+6),
            (sx,sy-6),(sx-6,sy),(-sx+6,sy),(-sx,sy-6),(-sx,-sy+6))])
    out.sheets('Basalt',ring)
    for y in (-163,-99):
        for s in (-1,1):
            block('Cinder',(s*36,y,268),(3,8,49))
        block('Cinder',(0,y,292),(75,8,2.38))
    # Jib and two stays. Keeper bands occupy different faces of the
    # same trunk, with a short mortise socket below the pulley.
    heel,tip=(0,2,89),(0,343,426)
    d=minus(tip,heel)
    bar('Creosote',heel,tip,30,33,axis)
    for t in (.085,.36,.78,.943):
        bar('Blacking',plus(heel,mul(d,t-.013)),plus(heel,mul(d,t+.013)),36,38,axis)
    tube('Gear',(-32,21,109),(32,21,109),10,k)
    for s in (-1,1):
        tube('Wire',(s*30,-98,248),(s*17,347,431),2.42,k)
        bar("Blacking",(s*14,316,409),(s*14,357,435),6.4,22,axis)
        if not lod:
            a=(s*15.16,1.5,90)
            bar('Boxwood',plus(a,mul(d,.105)),plus(a,mul(d,.337)),.46,13,axis)
            for t in (.085,.36,.78,.943):
                x,y,z=plus(heel,mul(d,t))
                tube('Bronze',(16*s,y,z),(21*s,y,z),3.3,7)
    # The fall is parked back to its own shoe. A free hook never
    # hangs over a passing boat. The centre block is pinned into the jib.
    tube('Gear',(-19,353,433),(19,353,433),13,n)
    tube('Rubbed',(-24,353,433),(24,353,433),5,k)
    # Tangent wire from the upper side of the drum. Keep the wire
    # above the beam via the small intermediate roller.
    for s in (-1,1):
        bar("Cinder",(s*5,249,333),(s*5,249,388),5,6,axis)
    tube("Bronze",(-9,249,388),(9,249,388),6,k)
    tube("Wire",(0,35,186),(0,245,393),2.15,k)
    tube("Wire",(0,246,393),(0,347,445),2.15,k)
    tube('Wire',(0,365,433),(0,365,355),2.15,k)
    tube('Wire',(0,365,355),(0,295,377),2.15,k)
    block("Bronze",(0,365,355),(12,11,17))
    # The compound drum has a toothed wheel outboard of the port cheek
    # and a separate open brake ring opposite. The handshaft passes
    # through two bearings just above the winding drum.
    module=2.55
    large,small=26,10
    center=(large+small)*module*.5
    line=9*tau/large
    py,pz=47+center*cos(line),174+center*sin(line)
    def wheel(name,x,y,z,count,phase):
        pitch=.5*module*count
        root=pitch-2.15
        if count==large:
            out.wheel(name,(x,y,z),root,9,5,n*2,.142,.52)
        else:
            tube(name,(x-4.2,y,z),(x+4.2,y,z),root,n)
        if lod:
            # Retain the implied pitch engagement in the street profile.
            out.rim(name,x,y,z,pitch-.06,7,2.6,n*2)
            return
        for j in range(count):
            a=j*tau/count+phase
            def corner(x,rad,t):
                angle=a+t/rad
                return (x,y+cos(angle)*rad,z+sin(angle)*rad)
            profile=[(root-.42,-1.93),(pitch+1.55,-1.25),
                     (pitch+1.55,1.25),(root-.42,1.93)]
            out.sheets(name,[[corner(xx,r,t) for r,t in profile] for xx in (x-3.7,x+3.7)])
    tube('Blacking',(-27,47,174),(27,47,174),15,n)
    tube('Gear',(-48,47,174),(47,47,174),7,k)
    out.wheel('Cinder',(35,47,174),40,10,6,n*2,.125,.13)
    wheel('Gear',-34,47,174,large,0)
    wheel('Rubbed',-34,py,pz,small,line+.5*tau+.5*tau/small)
    tube('Bronze',(-45,py,pz),(26,py,pz),5.6,k)
    for s in (-1,1):
        x=20*s
        bar("Cinder",(x,0,166),(x,py,pz),8.2,11,axis)
        bar("Cinder",(x,47,174),(x,py,pz),8.2,11,axis)
        tube('Blacking',(s*15,py,pz),(s*27,py,pz),9.35,k)
    bar("Gear",(-43,py,pz),(-43,py-21,pz+14),5,6,axis)
    tube("Boxwood",(-60,py-21,pz+14),(-43,py-21,pz+14),3.84,k)
    if not lod:
        out.rim("Rubbed",35,47,174,40.4,4.4,1.8,n*2)
        for i in range(6):
            x=-12.5+5.0*i
            tube("Wire",(x-1.82,47,174),(x+1.82,47,174),16.9,n)
        for x in (-22,22):
            bar("Cinder",(x,5,192),(x,36,146),5,15,axis)
        # Bent spring under the brake handle, bolted to the aft shoe.
        for i in range(7):
            def shoe(a):
                return (35,47+41*cos(a),174+41*sin(a))
            bar("Blacking",shoe(2.4+i*.154),shoe(2.4+(i+1)*.154),5.9,3.28,axis)
        bar("Bronze",shoe(2.4), (26,-4,181), 5.2,4.4)
        bar("Gear",shoe(3.478),(32,-41,184),5.4,4.2)
        tube("Boxwood",(32,-41,184),(32,-54,191),3.7,7)
    return out.shapes
