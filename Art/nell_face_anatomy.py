"""Nell's exposed craniofacial layers in the Night study.

Use the portrait sculpt's millimetres, before fit_figure('head'). The body
armature has a single rigid head. These illustrations never enter the force
or volume tables. See Anatomy/FaceLayers.md for the scope and sources.
"""
from math import tau

import numpy as np

from nell_muscle_landmarks import Form, X, Y, Z, interpolate, unit
from nell_tissue import ROOF, SILL, ramp


FLESH = np.array([.44, .080, .052])
DEEP = np.array([.263, .038, .025])
LIGHT = np.array([.528, .129, .078])
SINEW = np.array([.72, .53, .35])
CARTILAGE = np.array([.69, .52, .34])
MUCOSA = np.array([.34, .080, .071])
UMBRA = np.array([.039, .008, .006])


def _registration(bones, origin, basis):
    # Recover the oblique portrait basis from the original four landmarks
    # in nell_body_rig.cranial. Use bind heads only, never posed hair pivots.
    source = np.array([[-91,75,1540], [-91,-75,1540], [60,75,1585], [60,-75,1585]])
    target = np.array([bones[k].head_local for k in
                       ('locks.L','locks.R','temple.L','temple.R')])
    target = (target-origin) @ basis * 1000
    side = unit(target[0]-target[1])
    front = unit(np.cross(side, target[2]-target[0]))
    forward = unit(151*np.cross(front,side) + 45*front)
    axes = np.stack((forward,side,np.cross(forward,side)))
    offset = (target-source @ axes).mean(axis=0)
    if np.max(np.linalg.norm(source @ axes + offset-target,axis=1)) > .1:
        raise ValueError('Night cranial references have moved. Refit facial anatomy.')
    head = bones['head']
    to_bone = np.array(head.matrix_local.to_3x3())

    def local(points):
        p = np.asarray(points,dtype=float).reshape(-1,3).copy()
        p[:,2] -= 32. + 10.*ramp(1604.,1696.,p[:,2])
        rig_space = origin + ((p @ axes+offset) @ basis.T)*.001
        return (rig_space-np.array(head.tail_local)) @ to_bone
    return local


def _horizontal(form,rows,n):
    # Keep each cross section level even when its centroid moves rapidly,
    # for example between the temples and the narrower orbital recesses.
    z,x,w,d = interpolate(rows,5).T
    form.loft(x[:,None]*X+z[:,None]*Z,w[:,None]*Y,-d[:,None]*X,n)


def _skeleton():
    """Resection the former schematic vault at the actual orbit and jaw."""
    m = Form('head','Cranium, orbits and mandible','ivory')
    _horizontal(m,[
        (1509,-26,20,19),(1519,-30,40,39),(1540,-28,54,54),
        (1562,-22,61,63),(1581,-20,62,65),(1592,-10,64,78),
        (1604,-4,65,87),(1625,-3,65,85),(1642,-1,60,79),
        (1657,0,50,68),(1670,0,30,41),(1675,0,5,8)],60)
    # Midface and alveolar process behind the lip constrictor.
    _horizontal(m,[
        (1517,56,21,18),(1532,45,33,31),(1549,37,45,36),
        (1560,32,43,33),(1567,27,34,27)],36)
    _horizontal(m,[
        (1567,77,5,6),(1580,77,8,10),(1594,73,10,9),(1601,67,9,7)],22)
    for s in (1,-1):
        def span(width, controls):
            m.sweep(width,[(np.array([x,s*y,z]),a,b) for x,y,z,a,b in controls],20,4)
        span(X,[(74,8,1584,5,5),(74,16,1595,5,5),(70,36,1598,6,5),
                (59,50,1591,6,6),(54,53,1575,6,6),(62,46,1563,8,7),
                (67,28,1560,7,7),(72,13,1568,5,5),(74,8,1584,5,5)])
        span(Z,[(58,46,1559,10,8),(42,55,1550,7,5),(20,59,1554,5,4),
                (0,57,1556,5,5),(-12,52,1554,7,6)])
        span(Y,[(8,48,1542,6,8),(12,46,1523,5,14),(14,42,1509,6,14),
                (22,41,1502,5,9)])
        span(Z,[(16,42,1507,10,5),(38,39,1504,9,6),(63,25,1498,12,6),
                (75,10,1497,13,7),(76,0,1497,13,7)])
        span(Y,[(23,45,1514,4,7),(29,45,1539,4,5),(32,45,1550,2,3)])
        m.relief(np.array([8,s*48,1542]),(7,9,6))
        m.relief(np.array([-13,s*49,1528]),(8,7,13))
    return m


def _fibre(t,v,count,base,attachment):
    # Same strand coordinates for microrelief and the Workbench pigment.
    phase = tau*count*(v+.011*np.sin(5*v+3*t)+.006*np.cos(9*v-2*t))
    strand = .126*np.cos(phase)+.075*np.sin(phase*1.63+3*v)+.052*np.sin(22*v+t)
    veil = .043+.096*(.5+.5*np.sin(phase+1.5))**4
    veil += attachment*(.83+.15*np.sin(phase))
    return strand, (base*(1-veil[...,None])+SINEW*veil[...,None])*(1+strand[...,None])


def _sheet(add, name, outward, rows, tint=FLESH, strands=8, ends=(.10,.09)):
    """Two anatomical margins per station, camber above chord, half-depth.

    Fibres run between stations. The transverse arch wraps around the bone
    independently of the thickness of each belly.
    """
    p = interpolate(rows,5)
    a,b = p[:,:3], p[:,3:6]
    centre = (a+b)*.5
    across = (a-b)*.5
    normal = unit(np.cross(np.gradient(centre,axis=0),across))
    if np.mean(normal @ outward) < 0:
        normal *= -1
    u = np.linspace(0.,1.,len(p))[:,None]
    n = max(40,8*strands)
    theta = np.arange(n)[None,:]*(tau/n)
    v = .5+.5*np.cos(theta)
    fade = .47*(1-ramp(0.,ends[0],u)+ramp(1.-ends[1],1.,u))
    strand, color = _fibre(u,v,strands,tint,fade)
    depth = np.maximum(.15,p[:,7:8])*np.sin(theta)*(1+.098*strand)
    height = depth + 4*v*(1-v)*p[:,6:7]
    pts = centre[:,None]+across[:,None]*np.cos(theta)[...,None]+normal[:,None]*height[...,None]
    add(name,pts,color)


def _ring(add,name,inside,outside,depth,tint,strands,roll=0.):
    """Closed annular sheet with turned inner and outer margins."""
    t = np.arange(len(inside))[:,None]*tau/len(inside)
    theta = np.arange(64)[None,:]*(tau/64)
    v = .5-.5*np.cos(theta)
    strand, color = _fibre(np.cos(t),v,strands,tint,.04+.14*v**5)
    p = inside[:,None]+(outside-inside)[:,None]*v[...,None]
    p[:,:,0] += np.sin(theta)*depth*(1+.095*strand)+4*v*(1-v)*roll
    add(name,p,color,True)


def _eye(add,s):
    # Globe centre and radii from nell_performance and nell_face. Seat each
    # iris in the dome itself and preserve the temporal clearance correction.
    cy,cz = 30.4519, 1581.21+.15*s
    t = np.arange(96)[None,:]*tau/96
    c,h = np.cos(t),np.sin(t)
    radius = 1./np.hypot(c/18.18,h/15.10)
    iris = np.array([.035,1.86,1.99,2.12,2.24,2.58,3.1,3.7,4.6,5.18,5.43,5.6,5.87,6.04,6.32])
    a = np.arcsin(iris[:,None]/radius)
    arc = np.vstack((a,a[-1]+(np.pi-.002-a[-1])*np.linspace(.018,1.,48)[:,None]))
    r = radius*np.sin(arc)
    y,z = r*c,r*h
    x = 15.18*np.cos(arc)
    x += 1.06*np.exp(-(r/5.3)**2)*(x>0)
    points = np.stack((61.5764+x, cy+y-1.9*ramp(9.,17.6,y), cz+z),axis=2)
    shade = 1.-.28*ramp(0.,5.,z)-.26*ramp(7.,14.,abs(y))
    white = np.array([.69,.60,.52])*shade[...,None]
    radial = .76+.18*np.cos(29*t+.44*r)+.095*np.sin(41*t+r)
    iris_rgb = np.array([.118,.207,.190])*radial[...,None]
    iris_rgb += np.array([.135,.066,.018])*(1.-ramp(2.45,3.55,r))[...,None]
    iris_rgb *= (1.-.86*ramp(5.1,5.7,r))[...,None]
    iris_rgb *= (.05+.95*ramp(1.99,2.22,r))[...,None]
    color = np.where(((r<6.04)&(x>0))[...,None],iris_rgb,white)
    add('Globe and iris',points,color)

    # Follow the same lid_line as Nell's facial armature. A second, broader
    # orbital sweep dives around the temple and underlaps the cheek.
    c,h = c[0],h[0]
    y = cy+14.6*c
    # Round off the very end of each canthus so the margin can turn back
    # onto the opposite lid without making a cusp in the narrow dark rim.
    span = abs(h)*(h*h+.008)**.34/(1.008**.34)
    z = 1579.65+.15*s+1.1*c+np.where(h>0,5.95+.13*s,-4.5)*span
    margin = np.column_stack((78.05-5.4*c*c-.86*c,y,z))
    mid = np.column_stack((77.3-6.2*c*c-4.5*c+2.1*h,31.+19.4*c,
                           1580.+.15*s+.9*c+11.1*h))
    edge = np.column_stack((76.3-11.4*c*c-8.1*c+4.*h,31.9+25.9*c,
                            1579.1+.15*s+1.7*c+19.8*h))
    _ring(add,'Orbicularis oculi • orbital',mid-.09*(edge-mid),edge,2.4,LIGHT,7,.7)
    _ring(add,'Orbicularis oculi • palpebral',margin,mid,1.86,FLESH,4,.48)
    _ring(add,'Palpebral margin',margin-.033*(mid-margin),margin+.095*(mid-margin),
          .55,UMBRA,2,.24)


def _mouth(add):
    t = np.arange(128)*tau/128
    c,h = np.cos(t),np.sin(t)
    y = 21*c
    w = abs(y)
    # The two sampled boundaries touch at each modiolus. The rounded
    # margins return posteriorly to a recessed aperture.
    z = 1520 + np.where(h>0,np.interp(w,np.arange(len(ROOF)),ROOF),
                         np.interp(w,np.arange(len(SILL)),SILL))
    corner = 1520+SILL[-1]
    z += ramp(19.,21.,w)*(corner+1.1*h+1.5*h*h-z)
    opening = np.column_stack((87.1-10.9*c*c,y,z))
    bow = 1530.6+1.42*np.exp(-((w-5.)/3.)**2)-.022*w*w-.63*np.exp(-(w/3.2)**2)
    border = np.where(h>0,bow,1512.1+.018*w*w)
    border += ramp(15.,21.,w)*(corner+7.6*h+2*h*h-border)
    pad = np.column_stack((87.6-11.7*c*c,22*c,border))
    outer = np.column_stack((82.9-12.8*c*c,27.4*c,1520.9+17.5*h+1.2*h*h))
    _ring(add,'Orbicularis oris • peripheral',pad-.12*(outer-pad),outer,3.55,LIGHT,6,.41)
    taper = .19+.81*ramp(0.,.72,abs(h[:,None]))
    _ring(add,'Orbicularis oris • marginal',opening,pad,3.35*taper,MUCOSA,5,.42*taper)
    form = Form('head','Oral vestibule',None)
    form.relief(np.array([74.,0.,1521.]),(10.8,22.6,7.),n=40)
    add(form.label,np.array(form.verts).reshape(-1,40,3),UMBRA)


def _nose(add):
    # The bridge ends between the wings. Leave room under each lateral
    # cartilage for an oblique, recessed opening and the central columella.
    nose = Form('head','Septum and nasal dorsum',None)
    _horizontal(nose,[
        (1542,90,2,3),(1547,93,3,6),(1553,95,6.6,8.7),
        (1558,93,7.4,10),(1566,88,8,9.8),(1578,81,7,10),
        (1587,77,7,8)],36)
    add(nose.label,np.array(nose.verts).reshape(-1,36,3),CARTILAGE)
    _sheet(add,'Procerus',X,[
        (91,-2,1576, 91,2,1576, .3,.6),
        (88,-4,1583, 88,4,1583, 1.,1.6),
        (86,-6,1591, 86,6,1591, 1.8,2.1),
        (86,-8,1597, 86,8,1597, 1.7,1.4),
        (86,-6,1603, 86,6,1603, .7,.5)],FLESH,6,(.26,.15))


def _ala(add):
    t = np.arange(60)*tau/60
    c,h = np.cos(t),np.sin(t)
    # The front wall rolls toward the sill. Its recessed floor looks down
    # and slightly forward while the wing meets the lateral nasal wall.
    inner = np.column_stack((95.5+2*h,8.2+3.7*c,1546.5+.5*c+1.5*h))
    outer = np.column_stack((92.3+5.7*h-3.2*c,9.+7.7*c,1549.+.75*c+6.8*h))
    _ring(add,'Greater alar cartilage',inner,outer,2.8,CARTILAGE,3,.6)
    lumen = Form('head','Nasal vestibule',None)
    lumen.relief(np.array([93,8.2,1547.6]),(2.1,4.5,3.8),
                 axis=unit(.7*X-Z),width=Y,n=28)
    add(lumen.label,np.array(lumen.verts).reshape(-1,28,3),UMBRA)
    _sheet(add,'Nasalis • transverse',X+.55*Y,[
        (82,14,1546, 79,19,1550, .4,.6),
        (88,13,1552, 81,18,1556, 1.,1.8),
        (97,9,1559, 88,13,1563, 1.3,1.75),
        (99,5,1563, 93,7,1569, .7,1.4),
        (98,0,1566, 93,0,1573, .3,.58)],FLESH,5,(.1,.35))
    _sheet(add,'Nasalis • alar',X+.6*Y,[
        (82,14,1543, 81,16,1543, .35,.45),
        (86,14,1545, 84,17,1548, .6,1.25),
        (92,13,1548, 89,16,1551, .6,1.4),
        (96,12,1551, 94,12,1554, .5,.75)],LIGHT,4)


def _auricle(add):
    # Helix, antihelix and conchal cup within the cage's auricular extent.
    t = np.arange(72)*tau/72
    c,h = np.cos(t),np.sin(t)
    lobe = (1.+.23*h)
    outer = np.column_stack((-8.-3.6*h+13*c*lobe,72.6-5.3*c+3*h,
                             1568.+30.8*h+1.4*c))
    inner = np.column_stack((-6.+7.1*c-.75*h,65.-2.5*c+2*h,1567.+14.2*h))
    u = np.linspace(.01,1.,15)[:,None,None]
    bowl = np.array([-5.,60.,1565.])*(1-u)+inner[None]*u
    bowl[:,:,1] += 5.4*(u[:,:,0]**3-u[:,:,0])
    rim = np.linspace(0.,np.pi,9)[1:-1,None,None]
    shell = inner+(np.cos(rim)-1.)*1.05*Y+np.sin(rim)*(c[:,None]*X+1.65*h[:,None]*Z)
    shell = np.concatenate((bowl,shell,bowl[::-1]-2.1*Y))
    tint = .39+.57*np.concatenate((u,np.ones_like(rim),u[::-1]))
    add('Concha',shell,np.array([.425,.242,.138])*tint)
    # Make the curled outer flange in its inclined plane, then roll back
    # towards the cup instead of closing the ear with a flat disc.
    v = np.arange(36)[None,:]*(tau/36)
    w = .5+.5*np.cos(v)
    p = inner[:,None]+(outer-inner)[:,None]*w[...,None]
    p[:,:,1] += 3.7*np.sin(v)+2.1*np.sin(v)**2
    add('Helix',p,CARTILAGE,True)
    for label, controls in [
            ('Antihelix',[(-3,68,1547,1),(-10,71,1555,2.8),(-13,74,1567,2.6),
                          (-12,73,1577,2.5),(-7,72,1587,1.2)]),
            ('Tragus',[(0,65,1558,1),(2,68,1563,3.6),(0,68,1568,1)])]:
        form = Form('head',label,None)
        form.sweep(Y,[(np.array([x,y,z]),r,r) for x,y,z,r in controls],18,4)
        add(label,np.array(form.verts).reshape(-1,18,3),CARTILAGE)


def _brow(add):
    _sheet(add,'Frontalis',X,[
        (84,5,1592, 69,44,1596, 4.3,1.1),
        (86,2,1602, 66,48,1604, 5.6,2.4),
        (86,1,1619, 61,51,1618, 6.5,3.1),
        (83,3,1636, 51,52,1630, 7.3,3.1),
        (75,7,1651, 45,48,1643, 6.4,2.4),
        (63,14,1661, 44,40,1653, 3.8,1.8),
        (55,21,1663, 48,31,1660, .9,.48)],LIGHT,16,(.12,.28))
    _sheet(add,'Corrugator supercilii',X,[
        (78,7,1585, 81,6,1590, .4,.78),
        (81,11,1588, 85,9,1596, .8,2.3),
        (82,14,1590, 87,14,1601, 1.,2.5),
        (84,21,1593, 86,22,1604, 1.,1.94),
        (83,29,1597, 84,27,1603, .6,.53)],FLESH,6)
    _sheet(add,'Depressor supercilii',X,[
        (81,8,1579, 79,10,1580, .1,.5),
        (83,6,1588, 82,12,1587, .3,1.56),
        (86,8,1594, 85,12,1596, .5,.85)],LIGHT,3)


def _jaw(add):
    _sheet(add,'Temporalis',Y,[
        (35,46,1539, 25,48,1541, .4,1.1),
        (43,51,1559, 14,57,1562, 2.,2.65),
        (45,52,1586, -26,61,1573, 6.7,4.),
        (46,55,1608, -51,55,1592, 11.9,4.9),
        (40,56,1625, -57,50,1615, 11.5,4.1),
        (23,58,1638, -53,48,1632, 8.7,2.8),
        (2,58,1647, -36,52,1644, 4.,.9)],FLESH,16,(.3,.12))
    _sheet(add,'Masseter • deep',Y,[
        (35,53,1556, 7,54,1559, 1.8,1.1),
        (36,54,1536, 7,52,1540, 3.1,4.7),
        (32,49,1515, 8,48,1517, 2.2,3.7),
        (26,44,1502, 14,45,1505, .8,1.)],DEEP,8)
    _sheet(add,'Masseter • superficial',Y,[
        (51,53,1557, 23,59,1553, 1.4,1.6),
        (49,54,1544, 15,58,1543, 2.4,4.6),
        (46,52,1528, 10,54,1522, 3.8,6.2),
        (39,47,1510, 10,48,1506, 3.1,4.7),
        (29,43,1498, 17,45,1499, 1.3,1.2)],FLESH,12,(.31,.16))
    _sheet(add,'Buccinator',X+Y,[
        (29,50,1543, 25,46,1516, .8,.9),
        (47,50,1543, 46,43,1511, 2.1,3.5),
        (61,43,1539, 60,36,1509, 3.2,3.2),
        (70,31,1532, 69,27,1512, 1.8,2.9),
        (74,22,1524, 73,22,1518, .5,1.1)],DEEP,10)
    _sheet(add,'Risorius',X+Y,[
        (29,59,1534, 28,58,1529, .3,.45),
        (45,56,1528, 44,54,1521, .9,1.4),
        (60,46,1525, 59,45,1518, 1.1,1.8),
        (71,33,1524, 69,33,1517, .8,1.8),
        (76,23,1522, 75,22,1519, .2,.68)],LIGHT,4)


def _cheek(add):
    _sheet(add,'Levator anguli oris',X,[
        (71,20,1555, 68,30,1556, .4,.8),
        (74,19,1546, 71,32,1547, .8,2.4),
        (75,20,1534, 71,30,1534, .8,2.6),
        (74,22,1520, 72,25,1522, .3,.9)],DEEP,5)
    _sheet(add,'Levator labii superioris',X,[
        (73,15,1566, 73,33,1561, 1.,.9),
        (80,15,1556, 76,31,1551, 1.6,2.35),
        (81,15,1546, 77,28,1540, 1.8,2.5),
        (84,10,1534, 80,19,1531, 1.2,1.8),
        (85,8,1529, 82,14,1528, .4,.6)],FLESH,7)
    _sheet(add,'Levator labii superioris alaeque nasi',X,[
        (79,9,1578, 77,12,1576, .35,.68),
        (84,10,1568, 80,15,1565, .5,1.6),
        (88,13,1555, 83,18,1554, .8,1.9),
        (86,12,1546, 82,17,1543, .6,1.7),
        (86,6,1534, 84,12,1532, .6,1.2),
        (86,6,1530, 85,9,1530, .2,.47)],LIGHT,4)
    _sheet(add,'Zygomaticus minor',X+.55*Y,[
        (68,33,1561, 65,40,1559, .5,.8),
        (76,30,1552, 73,37,1549, .7,2.1),
        (79,24,1542, 77,30,1538, .9,2.3),
        (82,17,1534, 80,22,1530, .6,1.58),
        (82,15,1529, 81,18,1528, .2,.47)],FLESH,5)
    _sheet(add,'Zygomaticus major',X+Y,[
        (62,49,1561, 55,53,1555, .6,.92),
        (70,45,1554, 63,50,1546, 1.,2.35),
        (75,37,1545, 70,43,1537, 1.6,2.85),
        (79,28,1536, 75,35,1529, 1.2,2.6),
        (79,22,1527, 75,27,1521, .7,1.76),
        (77,21,1522, 76,24,1519, .2,.58)],LIGHT,6,(.22,.1))
    _sheet(add,'Mentalis',X,[
        (79,2,1509, 76,9,1509, .5,1.15),
        (82,1,1503, 78,14,1504, 1.8,3.3),
        (82,1,1495, 77,16,1497, 1.8,4.8),
        (78,1,1488, 73,15,1491, 2.,3.8),
        (72,2,1482, 69,11,1484, .7,1.)],LIGHT,7)
    _sheet(add,'Depressor labii inferioris',X+.5*Y,[
        (68,20,1491, 62,30,1495, .7,1.),
        (77,12,1498, 70,27,1502, 1.6,2.8),
        (82,7,1507, 76,22,1510, 2.,2.8),
        (84,5,1514, 79,16,1516, .7,.83)],FLESH,6)
    _sheet(add,'Depressor anguli oris',X+.68*Y,[
        (66,22,1489, 39,40,1500, 3.,1.15),
        (73,23,1496, 53,41,1506, 2.4,2.45),
        (76,23,1507, 67,36,1514, 1.65,2.9),
        (78,21,1517, 74,28,1521, 1.,2.34),
        (77,22,1522, 76,25,1524, .4,.63)],LIGHT,8,(.22,.14))


def _layers(emit):
    _nose(emit)
    _mouth(emit)
    for suffix,s in (('.L',1),('.R',-1)):
        def side(name,points,color,loop=False):
            emit(name+suffix,points*[1,s,1],color,loop)
        _eye(side,s)
        _ala(side)
        _auricle(side)
        _brow(side)
        _jaw(side)
        _cheek(side)


def _faces(points, loop):
    n,m = points.shape[:2]
    grid = np.arange(n*m).reshape(n,m)
    nxt = np.roll(grid,-1,axis=1)
    end = np.roll(grid,-1,axis=0)
    quads = np.stack((grid,nxt,np.roll(end,-1,axis=1),end),axis=2)
    if not loop:
        quads = quads[:-1]
    faces = quads.reshape(-1,4).tolist()
    if not loop:
        # Close curved ends across their thin dimension. This avoids flat
        # n-gons cutting across the arch of the brow or temporal fossa.
        for row,reverse in ((grid[0],True),(grid[-1],False)):
            for j in range(m//2):
                face = [row[j],row[j+1],row[-j-1],row[-j]]
                face = list(dict.fromkeys(map(int,face)))
                faces.append(face[::-1] if reverse else face)
    # Account for both mirror and direction of travel. The mean flux
    # through the tube walls determines outward winding even for a torus.
    delta = points-points.mean(axis=1,keepdims=True)
    around = np.roll(points,-1,axis=1)-points
    along = np.gradient(points,axis=0)
    if np.sum(np.cross(around,along)*delta) < 0:
        faces = [f[::-1] for f in faces]
    return faces


def build(rig,origin,basis):
    """Fit closed anatomical volumes to the existing rigid head bone."""
    import bpy
    from nell_fibre_display import assign
    local = _registration(rig.data.bones,np.asarray(origin),np.asarray(basis))
    skull = _skeleton()
    existing = bpy.data.objects['Bone · '+skull.label]
    if (existing.parent != rig or existing.parent_type != 'BONE' or
            existing.parent_bone != 'head' or existing.data.users != 1):
        raise ValueError('Expected the muscle study’s own head landmark')

    def fill(mesh,points,faces):
        xyz = local(points)
        if not np.isfinite(xyz).all():
            raise ValueError('Invalid facial landmark in '+mesh.name)
        mesh.from_pydata(xyz.tolist(),[],faces)
        mesh.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
        mesh.update()
        if mesh.validate():
            raise ValueError('Invalid facial topology in '+mesh.name)

    existing.data.clear_geometry()
    fill(existing.data,skull.verts,skull.faces)
    collection = bpy.data.collections.new('07 · Craniofacial layers')
    bpy.context.scene.collection.children.link(collection)

    def emit(name,points,color,loop=False):
        mesh = bpy.data.meshes.new(name)
        fill(mesh,points,_faces(points,loop))
        rgb = np.broadcast_to(color,points.shape).reshape(-1,3)
        if not np.isfinite(rgb).all():
            raise ValueError('Invalid tissue colour in '+name)
        assign(mesh,rgb)
        mat = bpy.data.materials.new('Head · '+name)
        mat.diffuse_color = (*np.mean(rgb,axis=0),1.)
        mat.roughness = .6
        mesh.materials.append(mat)
        obj = bpy.data.objects.new('Head · '+name,mesh)
        collection.objects.link(obj)
        obj.parent = rig
        obj.parent_type = 'BONE'
        obj.parent_bone = 'head'
    _layers(emit)
    return collection
