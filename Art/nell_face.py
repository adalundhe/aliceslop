"""Nell's head, jaw and throat. Run from cast.py, millimetres, +X anterior.
NellCage.json is an upper-neck crop of CC0 hm08 with the female macro
applied in its own local space. See Anatomy/README.md for credits.
"""
from math import exp,sin,cos,pi,sqrt,tau,atan2
from pathlib import Path
from random import Random
import json
import bpy
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
from nell import HEAD_DROP_MM,axis_profile,shade,curve,line,pendant
from nell_portrait import skull,contour,fit_vault

def smooth(lo,hi,x):
    t=max(0,min(1,(x-lo)/(hi-lo)))
    return t*t*(3-2*t)
def g(d):
    return exp(-d*d)

def scalp():
    # The hair grows over a shared scalp. Refit the cranial vault along
    # rays, blending out below the temples so the facial bones stay intact.
    pts=[];faces=[]
    n=96
    for i in range(63):
        z=1570+133*sin(pi*.5*i/62)
        _,rx,ry,c=axis_profile(skull,z)
        for j in range(n):
            a=tau*j/n
            y=ry*sin(a)
            pts.append(V((contour(y,z,c,rx,cos(a)),y,z))*.001)
            p=i*n+j; q=i*n+(j+1)%n
            if i:faces.append((p-n,q-n,q,p))
    faces.append(tuple(range(62*n,63*n)))
    fit_vault(pts)
    return BVHTree.FromPolygons([p*1000 for p in pts],faces)

def shape(x,y,z):
    # Eye line fixed at 1580. The jaw is narrower at the hinge, with an
    # asymmetric cheek pad and a shorter, more compact lower third.
    w=abs(y)
    s=1 if y>0 else -1
    front=smooth(68,119,x)
    orbit=g((w-29)/19)*g((z-679)/13)*front
    x0=x
    x-=50.2
    y*=.968+.093*g((w-29)/25)*g((z-680)/37)*front
    z0=z
    z=1580+(z0-678.45)*.961
    z+=.15*s*orbit+.9*orbit*(z0-678.4)/5+.049*orbit*(w-28)
    x-=3.35*g((z0-648)/13)*g(w/16)*front
    y*=1-.085*g((z0-646)/11)*g(w/22)*front
    x+=2.4*g((w-35)/18)*g((z0-657-.2*(w-35))/17)*front
    x-=1.3*g((w-45)/12)*g((z0-640)/14)*front
    x-=1.82*g((z0-593)/11)*g(w/22)*front
    # Bring the mental prominence out from below the lower lip. The
    # maxilla recedes as a unit, with a shallow fold over the chin pad.
    x+=front*(6.65*g((z-1498.3)/12)*g(w/27) - 1.18*g((z-1509.8)/3.6)*g(w/17))
    x-=front*g(w/24)*(4.84*g((z-1533.8)/12.3)+2.19*g((z-1521)/9.8))
    x-=front*g(w/14)*1.36*g((z-1558)/19)
    y*=1+front*.112*g((z-1550)/7.7)*g((w-8)/11)
    x+=front*(1.62*g((w-13.2)/3.2)*g((z-1548.3)/4.3)-
        .74*g((w-16.3+.24*(z-1549))/1.46)*g((z-1548.4)/5.5))
    x+=front*(.67*g((w-3.25)/1.39)-.46*g(w/2.35))*g((z-1535.1)/6.1)
    x+=front*1.12*g((w-34)/17)*g((z-1558-.28*(w-32))/8)
    x-=front*.8*g((w-35)/14)*g((z-1569.3-.16*(w-32))/2.8)
    x-=front*1.15*g((w-22.3)/3.1)*g((z-1522.1)/4.5)
    # Fold the lid into the upper socket and give the lower lid a real
    # rolled edge. Leave the eyeball centre outside the skin adjustment.
    if x0>116:
        arc=(w-28.7)/14
        t=z-(1579.8+s*.15+.72*arc)
        x+=front*g(arc)*(.76*g((t+4.9-2.8*arc**2)/1.17)
            -.47*g((t+7.18-2.57*arc**2)/.94)
            +.67*g((t-6.1+2.86*arc**2)/1.88)-.66*g((t-8.64+3*arc**2)/1.27))
        x-=.65*g((w-19.6)/6.5)*g((z-1570+.47*(w-19.6))/1.62)
    # Deepen the alar opening below the tip. Recess the underside rather
    # than painting a nostril on the forward-facing bridge.
    depression=g((w-8.2)/3.72)*g((z-1546.95-.136*(w-8)) / 1.93)*front
    x-=3.38*depression
    z+=1.19*depression
    x+=1.24*front*g((w-11.65)/3.3)*g((z-1551)/4.9)
    # Mild tension between brows. Raise one inside brow, release the other.
    x+=front*(.82*g((w-9)/5)-.52*g((w-6)/1.8))*g((z-1597)/10)
    x+=.15*g((y-19)/8)*g((z-1595)/6)*front
    x-=.44*g((y-16.8+.06*(z-1606)+.38*sin(z*.43))/.65)*g((z-1606)/5)*front
    # Part the lips gently, carrying the corners back into the buccal plane.
    mouth=g(w/22)*g((z0-619)/13)*front
    z+=mouth*(2.94*smooth(618.25,619.85,z0)-1.71)
    z+=front*g((z0-619.2)/4.7)*(1.33*g(w/4.95)-1.0*g((w-8.4)/4.65))
    z+=.89*mouth*g((z0-620.1)/3.2)*smooth(619.3,620.8,z0)
    x+=1.1*g((z0-614)/4.6)*g(w/13)*front
    z-=1.22*front*g((w-20)/6)*g((z0-619)/6)
    y*=1-.023*mouth
    x+=.87*mouth+.84*front*g((z-1525)/3.7)*g(w/16)
    x-=.41*front*g((z-1515)/3.1)*g(w/14)
    # Neck column centred on the collar instead of an intersecting tube.
    if z0<615:
        neck=1-smooth(573,616,z0)
        neck*=1-smooth(74,114,x0)
        x+=neck*(16.5-.16*(x0-30))
        settle=1-smooth(544,590,z0)
        x+=settle*(12-.16*x0)
        y*=1-.13*neck
        if z0<554:
            span=max(.001,sqrt(x*x+y*y))
            r=(1-smooth(528,554,z0))*min(1,max(0,(span-39)/span))
            x*=1-r; y*=1-r
    x-=(1-smooth(-61,-12,x))*(4.6*g((z-1544)/14)+2.9*g((z-1580)/20)-5.25*g((z-1512)/16))
    return V((x,y,z))

def vault_and_nape(points):
    """Rest coordinates in mm. Round the paired parietals into the occiput
    and carry the neck tendons past the angular break under the ear.
    See Anatomy/README.md for the section checks. No scan vertices imported.
    """
    for p in points:
        x,y,z=p
        w=abs(y)
        # At the centre of each section only the rear outline moves.
        # Preserve the ears and the jaw angle ahead of its attachment.
        rear=1-smooth(-62,-11,x)
        p.x+=rear*(6.7*smooth(1549,1591,z)+2.14*g((z-1555)/12)
            -6.22*g((z-1497)/27)-7.61*g((z-1480)/18)*smooth(1455,1479,z)
            -1.86*g((z-1528)/21))
        # Fill out the parietals. Take the slender profile above the
        # temples into a broader, gently flattening vault.
        # Carry the sidewall in one continuous arc from behind the ear.
        # Stagger the rise towards the temple and spare the outer ear rim.
        temple=smooth(-39,36,x)
        rise=smooth(1538+22*temple,1615+5*temple,z)
        ear=smooth(66,73,w)*(1-smooth(1579,1596,z))
        # Keep the approved frontal plane, orbital rims and brow position.
        # Only the sidewall needs the broader sweep.
        brow=smooth(18,56,x)
        front_width=.067*smooth(1581,1606,z)*(1-.77*smooth(16,77,x))
        p.y*=1+.070*rise*(1-ear)*(1-brow)+front_width*brow
        if z>1598:
            h=z-1598
            side=(1-smooth(-40,40,x))
            dx=p.x-1.5
            scale=((abs(dx)/89.8)**2.13+(abs(p.y)/73.25)**2.13)**(2.18/2.13)
            scale=(scale+(h/82.6)**2.18)**(-1/2.18)
            gain=smooth(1598,1642,z)*(.87+.11*side)
            p.x+=dx*(scale-1)*gain
            p.y*=1+(scale-1)*gain
            p.z+=h*(scale-1)*gain
        # Blend across the back of the neck. The narrow ridge on the old
        # profile was a second inflection between z 1505 and 1540.
        muscle=g((w-16-.19*(z-1499))/9.5)
        p.x+=rear*g((z-1501)/32)*(.9*g(y/6)-1.14*muscle)
        if 1450<z<1538:
            p.y*=1+.038*g((x+8-.48*(1510-z))/11)*g((z-1493)/29)

def form(covered=False):
    cage=json.loads((Path(__file__).parent/'Anatomy/NellCage.json').read_text())
    guide=scalp()
    start=V((-14,0,1585))
    def fit(p):
        from_back=1-smooth(-42,12,p.x)
        h=1593-11*from_back
        if p.z<h:return p
        end=guide.ray_cast(start,(p-start).normalized(),170)[0]
        if end is None:return p
        # Retain the base topology and curvature at the occiput.
        return p.lerp(end,smooth(h,1625-5*from_back,p.z)*smooth(-50,49,p.x))
    points=[shape(*p) for p in cage['positions']]
    mesh=bpy.data.meshes.new('Nell | continuous face and neck')
    mesh.from_pydata(points,[],cage['quads'])
    ob=bpy.data.objects.new('Fitted head',mesh)
    bpy.context.scene.collection.objects.link(ob)
    sub=ob.modifiers.new('Orbital and perioral loops','SUBSURF')
    sub.levels=2
    bpy.context.view_layer.update()
    baked=ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    surface=baked.to_mesh()
    # Refine the lip rolls locally. Cut the deepest furrows into the
    # surface, sharing their centrelines with the finer normal texture.
    import bmesh
    from nell_dermis import grooves
    bm=bmesh.new()
    bm.from_mesh(surface)
    for scale in (1.16,1):
        edges=[e for e in bm.edges if (p:=e.verts[0].co).x>78 and abs(p.y)<24*scale and abs(p.z-1522)<12*scale]
        bmesh.ops.subdivide_edges(bm,edges=edges,cuts=1,use_grid_fill=True,smooth=.33)
    bm.to_mesh(surface)
    bm.free()
    coords=[fit(v.co.copy()) for v in surface.vertices]
    cuts=list(grooves())
    for p in coords:
        if not (p.x>79 and abs(p.y)<20 and abs(p.z-1522)<11):continue
        y,z=p.y,p.z
        fold=1522.45+.89*g(y/3)-.80*g((abs(y)-8)/4.2)-.0032*y*y
        for sign,off,slope,width,length,depth,phase in cuts:
            if abs(y-off)>4 or width<.133:continue
            t=sign*(z-fold)
            h=y-(off+slope*t+.18*sin(t*1.05+phase))
            p.x-=1.44*depth*g(h/(width+.12))*smooth(.5,2,t)*(1-smooth(length*.7,length+1,t))
    faces=[tuple(f.vertices) for f in surface.polygons]
    baked.to_mesh_clear()
    bpy.data.objects.remove(ob,do_unlink=True)
    bpy.data.meshes.remove(mesh)
    vault_and_nape(coords)
    # Fair the occipital transition across the longitudinal edge loops.
    # Fade to zero before reaching either auricle or the jaw.
    import numpy as np
    a=np.array(coords)
    strength=np.asarray([.48*(1-smooth(-50,-12,p.x))*smooth(1462,1482,p.z)*
        (1-smooth(1575,1630,p.z))*(1-smooth(43,61,abs(p.y))) for p in coords])
    edges=np.array([(j,f[k-1]) for f in faces for k,j in enumerate(f) if strength[j]>0 or strength[f[k-1]]>0])
    i,j=edges.T
    degree=np.bincount(edges.ravel(),minlength=len(a)).clip(1)
    for _ in range(27):
        out=np.bincount(i,a[j,0],minlength=len(a))+np.bincount(j,a[i,0],minlength=len(a))
        a[:,0]+=strength*(out/degree-a[:,0])
    for i in np.flatnonzero(strength):
        coords[i].x=a[i,0]
    # Keep the section slope continuous across the underside of the
    # occiput. A horizontal row in the original cage formed a sharp shelf.
    for p in coords:
        x,y,z=p
        w=abs(y)
        a=smooth(1486,1514,z)*(1-smooth(1582,1606,z))*(1-smooth(-57,-27,x))
        if a:
            curve=-52-37.2/(1+exp(-(z-1536-.003*w*w)/16.2))
            curve+=w*w*(.007+.004*(1-smooth(1530,1594,z))+.0000018*w*w)
            curve-=1.12*g((w-20)/10)*g((z-1517)/24)
            p.x+=(curve-x)*a*(1-smooth(24,51,w))*.986
        # Restore the back of the cervical column. The old costume fit
        # moved the centreline forward below the ear. Carry the extensor
        # muscles down into the trapezius, flaring into the shoulder seam.
        x=p.x
        if z<1546:
            posterior=1-smooth(-32,32,x)
            back=1-smooth(1447,1546,z)
            flare=1-smooth(1430,1480,z)
            p.x-=posterior*(32.7*back+6.3*flare-3.67*g((z-1495)/17)+2.26*g((z-1466)/14))
            p.x-=4.1*smooth(-28,28,x)*(1-smooth(1463,1494,z))
            # A pair of shallow neck ridges running from below the ears
            # toward the sternal end of each clavicle.
            band=1.85*g((x+8-.51*(1518-z))/10.8)*g((z-1498)/30)
            p.y*=1+.084*back+band/41
            p.x+=posterior*(1.24*g(y/7)-1.46*g((w-19)/9))*back
            # Keep the head and jaw unchanged. Ease both sides of the
            # column inwards, preserving the vertical posterior contour.
            neck=1-smooth(1495,1538,z)
            p.x+=5.62*posterior*neck
            p.x-=10.9*smooth(-29,21,x)*(1-smooth(34,69,x))*(1-smooth(1485,1502,z))
            p.y*=1-.095*neck*(1-smooth(3,49,x))
        # Widen the two posterior quarters of the neck, keeping both
        # sagittal outlines and the collar fit. Fade before the jaw hinge.
        p.y*=1+.066*g((z-1481)/24)*(1-smooth(-19,15,x))*smooth(1441,1465,z)
        # Narrow the lower cheeks along the body of the mandible.
        # Roll its underside towards the central chin pad. Protect the
        # oral ring, the chin tip and the floor of the mouth.
        if 1470<z<1552 and x>-35:
            jaw=smooth(-35,28,x)*smooth(1470,1490,z)*(1-smooth(1516,1552,z))
            taper=jaw*smooth(19,45,w)*g((z-1511)/29)
            pad=jaw*smooth(32,63,x)*g((z-1495)/15)
            corner=smooth(3,24,w)*g((w-23)/24)
            p.y-=y*(.071*taper+.075*pad*corner)
            p.x-=pad*corner*2.06
            p.z+=jaw*(2.32*g((z-1491)/14)*smooth(5,30,w)
                       +1.24*g((z-1508)/16)*smooth(32,55,w))
    shoulders(coords,faces,covered)
    return coords,faces

def shoulders(points,faces,covered):
    """Continue the open neck rim into the upper chest and shoulder slope.
    Fit in millimetres before the coat, head turn or breathing offsets.
    """
    edge=set()
    for face in faces:
        for i,j in zip(face,face[1:]+face[:1]):
            if max(points[i].z,points[j].z)>1450:continue
            if (j,i) in edge:edge.remove((j,i))
            else:edge.add((i,j))
    rim=dict(edge)
    loop=[min(rim)]
    while rim[loop[-1]]!=loop[0]:
        loop.append(rim[loop[-1]])
        assert len(loop)<=len(rim)
    assert len(loop)==len(edge)
    # Use one taper through the entire neck. The source crop has an
    # irregular edge and a second flare at its lower end. Blend above
    # that flare, then carry the same cross sections through the yoke.
    def surface(a,z):
        ca,sa=cos(a),sin(a)
        # The coordinate is height in the standing figure. A broad,
        # shallow shoulder slope reaches the sides before the sternum.
        t=1/(1+exp((z-1401)/12.1))
        # Carry the slope over the shoulder heads. A second, lower
        # change of curvature rounds off the deltoid, outside the neck.
        cap=1/(1+exp((z-1387)/10.7))
        span=33.2+53/(1+exp((z-1416)/9.4))+91*cap
        span-=.010*max(0,1349-z)**2
        centre=-24.1+19.8*t
        depth=37.6+29.0/(1+exp((z-1413)/15))
        x=centre+depth*ca
        y=span*sa
        w=abs(y)
        # A round deltoid turns into the arm below the acromion.
        # Keep the deltopectoral furrow separate from the clavicle.
        x+=ca*cap*(17*g((w-145)/30)-7*g((w-109+.19*(z-1350))/13))
        front=smooth(.04,.79,ca)
        band=1.82*g((abs(a)-.48-.019*(z-1412))/.255)*g((z-1436)/38)
        x+=band*ca
        y+=band*sa
        x+=front*(3.18*g((z-1400-.09*w+3.5*sin(w*.051))/4.8)*smooth(4,18,w)*(1-smooth(103,139,w))
                  -3.9*g(w/10)*g((z-1408)/10)
                  -2.1*g((w-53)/25)*g((z-1420)/11))
        x-=(1-front)*g((z-1426)/37)*(1.24*g((w-21)/14)-.72*g(w/9))
        return V((x,y,z+HEAD_DROP_MM))
    angles=[atan2(points[i].y,points[i].x+26) for i in loop]
    for p in points:
        if p.z>=1518:continue
        a=atan2(p.y,p.x+26)
        z=p.z-HEAD_DROP_MM*smooth(1360,1478,p.z)
        throat=smooth(-16,29,p.x)
        upper=1518-36*throat
        fade=1-smooth(1461,upper,p.z)
        if p.x>25:fade*=1-smooth(25,49,p.x)
        p[:]=p.lerp(surface(a,z),fade)
    params=[(a,points[i].z-HEAD_DROP_MM) for a,i in zip(angles,loop)]
    # Stop inside the coat on dressed figures. A rigid shoulder cap
    # would otherwise move through a raised sleeve during a dodge.
    base=1402 if covered else 1324
    previous=loop
    for k in range(1,49):
        u=k/48
        row=[]
        for a,z in params:
            row.append(len(points))
            points.append(surface(a,z+(base-z)*u))
        for j in range(len(row)):
            faces.append((previous[j],previous[j-1],row[j-1],row[j]))
        previous=row

def portrait(m,covered=False):
    m.part('head')
    verts,polys=form(covered)
    tree=BVHTree.FromPolygons(verts,polys)
    def on(y,z,r=0):
        hit=tree.ray_cast(V((158,y,z)),V((-1,0,0)),205)[0]
        assert hit is not None,(y,z)
        return (hit+V((r,0,0)))*.001
    def head():
        row=m.g.row(p*.001 for p in verts)
        for face in polys:
            x,y,z=sum((verts[k] for k in face),V())/len(face)
            w=abs(y)
            lip=x>78 and (w/22.8)**2+((z-1522.2)/10.4)**2<1
            m.finish('lip' if lip else 'face')
            base='BF9284'
            if x>66 and w<18 and abs(z-1522)<2.9 and x<79:base='542429'
            if z>1640 or (z>1610 and x<23):base='71433A'
            if 79<x<94 and 3.2<w<12.7 and 1545.3<z<1549:base='592C2C'
            m.g.face([row[k] for k in face],base)
    head()
    m.finish("skin")
    m.ball("2E141D",(.065,0,1.522),(.013,.024,.010),32,22)
    m.finish('skin:root')
    for s in (-1,1):
        for i in range(3):
            m.ball("CEB4A1",(.081-i*.0016,s*(.00315+i*.00625),1.5261+i*.00083),(.00152,.00316,.00415),22,16)
    for side in [-1,1]:
        m.finish('eye:globe')
        # Convex scleral globe and corneal bulge with a separate iris UV.
        root=shape(111.49,28.85*side,679.5)
        rings=[]
        for j in range(67):
            theta=.0002+(pi-.0004)*(j/110 if j<44 else .4+.60*(j-44)/22)
            points=[]
            for i in range(112):
                a=tau*i/112
                x=15.18*cos(theta); y=18.18*sin(theta)*cos(a); z=15.1*sin(theta)*sin(a)
                d=((y+1.25)**2+(z-.35)**2)**.5
                if x>0:x+=1.06*g(d/5.3)
                points.append((root+V((x,y,z)))*.001)
            rings.append(points)
        # Intrinsic tissue only. The upper lid moves independently of
        # this chart and casts its shadow in the live eye material.
        previous=None
        for ring in reversed(rings):
            row=m.g.row(ring)
            if previous is not None:
                def sclera(i):
                    arc=(abs(ring[i].y*1000)-30.45)/14.2
                    edge=smooth(.31,1.02,abs(arc))
                    return shade('A79B92','89514B',edge)
                m.g.link(previous,row,sclera)
            previous=row
        # Lash lines emanate from lid margins, including their slight tilt.
        r=Random(435+side)
        for upper,ids in enumerate([[72,53,50,47,44,41,36,33,30,27],[63,60,57,54,1,0,6,9,12,15,18]]):
            edge=[]
            cage=json.loads((Path(__file__).parent/'Anatomy/NellCage.json').read_text())
            for i in ids:
                x,y,z=cage['positions'][i]
                edge.append(shape(x,abs(y)*side,z)*.001)
            m.finish('brow')
            rim=[curve(edge,i/40) for i in range(41)]
            m.tube('492824' if upper else 'AD7771',rim,
                [.00005+(.00041 if upper else .000245)*sin(pi*i/40)**.62 for i in range(41)],6)
            for j in range(54 if upper else 27):
                u=.115+.88*(j+r.random())/(54 if upper else 27)
                p=curve(edge,u)
                a=1 if upper else -.56
                f=(.00372 if upper else .0026)*r.uniform(.56,1.26)*sin(pi*u*.76)
                line('40221D' if upper else '74483A',[p,p+V((f*.7,side*f*u*.6,.00017*a)),
                  p+V((f*1.36,side*f*(u*1.27+r.uniform(-.16,.22)),f*1.56*a))],[.000085,.000062,.000013],4,2)
        m.finish('skin')
        m.ball('AB6C65',(.0743,side*.01788,1.5791+side*.00014),(.00050,.00127,.00062),16,12)
        m.finish('brow')
        for i in range(285):
            w=8.1+40.9*((i+r.random())/285)**.89
            z=1591.94+4.55*g((w-37)/14)-1.97*g((w-49)/5)+side*.22+1.13*g((w-12)/6)
            spread=r.uniform(-2.8,2.58)*(.49+.51*smooth(8,15,w))*(1-.60*smooth(32,49,w))
            d=2.76-5.42*(w-10)/41+r.uniform(-.52,.52)
            n=2.6+2.4*smooth(10,25,w)+r.uniform(-.48,.72)
            line(r.choice(['3C211E','492722','572F28']),[on(side*(w+t*n),z+spread*(1-.4*t)+t*d,.14+.32*sin(pi*t)) for t in [0,.33,.65,1]],
                [.000056,.000105,.000077,.000014],4,1)
        m.finish('metal')
        m.hoop('D2A062',(.006,side*.071,1.531),.0058,.0088,.0011,'Y',22)
        m.rod('B5783F',(.006,.071*side,1.523),(.008,.072*side,1.511),.0011,6)
        m.finish('gem')
        pendant((.008,.072*side,1.509),.0062,1)
    m.finish('skin')
    line('834036',[on(y,z,.12) for y,z in [(18,1613),(16.75,1609),(16.5,1606),(16.7,1604),(17.6,1602)]],[.00005,.00032,.00051,.00031,.00005],5,4)
    m.ball('864637',on(36.5,1540,.13),(.00033,.00066,.00071),14,9)
