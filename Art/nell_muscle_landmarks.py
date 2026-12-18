"""Skeletal landmarks for Nell's muscle study, built in the Night bind pose.

Coordinates below are mm from the upper pelvis in the rig's facing frame.
The joint centres come from the armature. The intervening shapes are drawings
in three dimensions, following the landmarks in OpenStax Anatomy and Physiology
2e §§7.2–7.4 and §§8.1–8.4 and the fitted digit/foot studies in this folder.
"""
from math import pi

import bpy
import numpy as np


X, Y, Z = np.eye(3)
SIDES = (('.L', 1), ('.R', -1))
LUMBAR = ['lumbar'] + [f'lumbar.{i:02}' for i in range(4, 0, -1)]
THORAX = ['ribs'] + [f'thoracic.{i:02}' for i in range(11, 0, -1)]
NECK = ['neck'] + [f'cervical.{i:02}' for i in range(6, 0, -1)]


def unit(v):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    if np.any(n < 1e-7):
        raise ValueError('Landmark has no direction')
    return v / n


def across(v, axis):
    """Direction of v in the plane normal to a unit axis."""
    return unit(v - axis * np.dot(v, axis))


def interpolate(rows, steps):
    """Cubic through the cross sections, with short endpoint tangents."""
    p = np.asarray(rows, float)
    if steps == 1:
        return p
    d = np.empty_like(p)
    d[1:-1] = (p[2:] - p[:-2]) * .5
    d[0], d[-1] = p[1] - p[0], p[-1] - p[-2]
    t = np.arange(steps)[None, :, None] / steps
    q = p[:-1, None] + (p[1:] - p[:-1])[:, None] * (t*t*(3-2*t))
    q += t*(1-t)*((1-t)*d[:-1, None] - t*d[1:, None])
    return np.vstack((q.reshape(-1, p.shape[1]), p[-1]))


class Form:
    """A set of contiguous sections and reliefs attached to one moving joint."""
    def __init__(self, bone, label, material):
        self.bone, self.label, self.material = bone, label, material
        self.verts, self.faces = [], []

    def loft(self, centres, widths, depths, n=14):
        # The two vectors at a station give both radii and local rotation.
        t = np.arange(n) * (2*pi / n)
        rings = (centres[:, None] + widths[:, None] * np.cos(t)[:, None]
                 + depths[:, None] * np.sin(t)[:, None])
        base = len(self.verts)
        self.verts.extend(rings.reshape(-1, 3))
        for i in range(len(centres) - 1):
            k = base + i*n
            for j in range(n):
                a, b = k+j, k+(j+1) % n
                self.faces.append((a, b, b+n, a+n))
        self.faces.append(tuple(reversed(range(base, base+n))))
        self.faces.append(tuple(range(len(self.verts)-n, len(self.verts))))

    def sweep(self, width, stations, n=14, steps=3):
        # Project a preferred direction through the curved centreline. Recover
        # from near-parallel spans with the last valid transverse direction.
        path = interpolate([(*p, w, d) for p, w, d in stations], steps)
        axis = unit(np.gradient(path[:, :3], axis=0))
        v = np.cross(axis, width)
        for i in range(len(v)):
            if np.linalg.norm(v[i]) < .1:
                v[i] = across(v[i-1], axis[i]) if i else np.cross(
                    axis[0], np.eye(3)[np.argmin(abs(axis[0]))])
            if i and np.dot(v[i], v[i-1]) < 0:
                v[i] *= -1
        v = unit(v)
        radii = np.maximum(.2, path[:, 3:])
        self.loft(path[:, :3], np.cross(v, axis)*radii[:, :1], v*radii[:, 1:], n)

    def relief(self, centre, radii, axis=Z, width=X, n=16):
        """Rounded joint surface in an anatomical frame."""
        u = across(width, axis)
        t = np.linspace(-1.51, 1.51, 11)[:, None]
        a, b, c = radii
        self.loft(centre + axis*c*np.sin(t), u*a*np.cos(t),
                  np.cross(axis, u)*b*np.cos(t), n)

    def socket(self, centre, normal, r, depth):
        # Open cup with a concave inner surface and a turned lip.
        w = across(Z, normal)
        v = np.cross(normal, w)
        curve = np.array([[-1.12, .05], [-1.06, .48], [-.83, .9], [-.55, 1.12],
                          [-.15, 1.18], [.05, 1.13], [.10, 1.05], [.02, 1.01],
                          [-.28, .97], [-.58, .83], [-.81, .61], [-.96, .34], [-1, .05]])
        self.loft(centre + normal*depth*curve[:, :1], w*r*curve[:, 1:],
                  v*r*curve[:, 1:], 24)

    def blade(self, normal, stations):
        """Loft a curved plate from its two uneven margins at each height."""
        rows = interpolate([(*a, *b, r) for a, b, r in stations], 3)
        c = .5*(rows[:, :3]+rows[:, 3:6])
        w = .5*(rows[:, :3]-rows[:, 3:6])
        if np.dot(np.cross(w[len(c)//2], normal), c[-1]-c[0]) < 0:
            w *= -1
        self.loft(c, w, normal*rows[:, 6:7], 20)


def pelvis(form, joint):
    # Each hemipelvis is laid out from its own acetabular centre to the
    # midline. Leave a genuine opening between the ischial and pubic rami.
    m = form('pelvis', 'Pelvic ring and sacrum', 'ochre')
    a, b = joint['pelvis']
    left, right = (joint['thigh'+s][0] for s, _ in SIDES)
    centre = .5*(left+right)
    up = unit(b-a)
    lat = across(left-right, up)
    front = np.cross(lat, up)
    base = b-16*front
    m.sweep(lat, [(base+8*up, 28, 12), (base-20*up, 50, 17),
                  (base-60*up-23*front, 43, 14), (base-96*up-34*front, 22, 10),
                  (base-125*up-21*front, 5, 4)])
    pubis = centre + 73*front - 12*up
    for suffix, sign in SIDES:
        hip = joint['thigh'+suffix][0]
        side = sign*lat
        def p(x, y, z):
            return hip+x*front+y*side+z*up
        crest = [base+35*side-27*up, p(-48, -10, 140), p(-22, 25, 148),
                 p(19, 46, 133), p(55, 32, 101)]
        m.blade(unit(side-.45*front), [
            (p(-17,-12,-12),p(15,-7,-7),9),
            (p(-36,-20,38),p(46,5,43),12),
            (base+35*side-56*up,p(55,32,101),8),
            (crest[0],crest[3],7), (crest[1],crest[2],5)])
        m.sweep(Z, [(v, 7, 8) for v in crest])
        m.socket(hip, unit(side+.28*front-.30*up), 22, 21)
        m.sweep(up, [(p(2,-8,18),15,14),(p(38,-28,8),10,9),
                     (pubis+18*side,10,11),(pubis,13,8)])
        m.sweep(front, [(p(-16,-6,12),16,11),(p(-23,-14,-17),13,13),
                        (p(-11,-22,-48),16,12),(p(12,-31,-56),9,7),
                        (pubis+22*side-24*up,8,7),(pubis+4*side,10,9)])
        m.sweep(front, [(base+14*side,5,4), (base-51*up-26*front+13*side,4,4),
                        (base-92*up-41*front+9*side,2,2)])


def column(form, joint):
    for zone, keys, width, depth, reach in [
            ('Lumbar', LUMBAR, 20, 14, 39),
            ('Thoracic', THORAX, 15, 11, 35),
            ('Cervical', NECK, 11, 8, 19)]:
        for i, key in enumerate(keys):
            a, b = joint[key]
            z = unit(b-a)
            y = across(Y, z)
            x = np.cross(y, z)
            h = np.linalg.norm(b-a)
            mid = .5*(a+b)
            w = width*(1.07-.18*i/len(keys))
            m = form(key, f'{zone} {len(keys)-i}', 'teal')
            m.sweep(y, [(mid+z*h*t, w*k, depth*k) for t,k in (
                (-.43,.90),(-.37,1),(-.12,.91),(.16,.90),(.38,1),(.43,.90))], 18, 2)
            arch = mid - x*(depth+12)
            for s in (-1, 1):
                root = mid + y*(s*w*.6) - x*depth*.65
                facet = mid + y*(s*w*.85) - x*(depth+5)
                m.sweep(z, [(root,4,4),(facet,5,5),(arch,4,4)], 10)
                m.sweep(z, [(facet,5,5),(facet+s*y*6-x*3,3,3),
                            (mid + s*y*w*1.85 - x*(depth+6),4,4)], 10)
            m.sweep(y, [(arch+x*3,5,4),(arch-x*6-z*h*.1,3,5),
                        (mid-x*(reach+depth*.60)-z*h*.34,2.4,3.2)], 12)
    m = form('skull cradle', 'Occipital condyles', 'teal')
    for s in (-1,1):
        m.relief(joint['skull cradle'][0]+s*Y*11,(9,6,7))


def thorax(form, joint):
    top = joint['neck'][0]
    root = THORAX[-1]
    # First seven pairs seat at the sternum, 8–10 meet the costal margin,
    # and 11–12 finish freely at the flank. Anterior ends follow the manubrium.
    m = form(root, 'Manubrium, sternum and xiphoid')
    m.sweep(Y, [(top+x*X+z*Z,w,d) for x,z,w,d in (
        (59,4,14,4),(61,-7,22,8),(72,-30,14,7),(85,-69,10,5),
        (92,-104,14,5),(94,-124,10,4),(93,-146,2,2))])
    for n, key in enumerate(reversed(THORAX), 1):
        anchor = np.mean(joint[key], axis=0)
        lateral = (54,74,89,101,111,118,121,123,120,112,97,77)[n-1]
        for suffix, s in SIDES:
            side = s*Y
            m = form(key, f'Rib {n:02}'+suffix)
            start = anchor-X*6+side*13
            # Inclined lateral rib angle and scalloped costal margin.
            # Stay inside the muscular envelope along the anterior arc.
            rails = [(start,4,4), (anchor-X*18+side*25,5,4),
                     (anchor-X*27+side*lateral*.51-6*Z,6,3.4),
                     (anchor-X*13+side*lateral*.80-18*Z,6.5,3.3),
                     (anchor+X*20+side*lateral*.92-34*Z,6,3.2)]
            if n <= 10:
                f = min(n,7)
                end = top+X*(61+4.4*f)+side*(13+max(0,n-7)*15)-Z*(3+16*f+max(0,n-7)*12)
                front = anchor+X*(36+.17*lateral)+side*lateral*.79-48*Z
                rails.extend([(front,5.7,3.3),
                              (.5*(front+end)+8*X-13*Z,4.5,3), (end,3.8,3)])
                if key != root:
                    m.bridge = root
            else:
                rails.append((anchor+X*37+side*lateral*.74-Z*52,2,1.7))
            m.sweep(Z,rails,12,4)
            # Guard the anterior and lateral arcs against crossing the
            # inner wall of the continuous abdominal and serratus layers.
            from nell_torso_layers import profile
            v=np.array(m.verts)
            z=v[:,2]
            # Below the external slips there is a third layer, with
            # its inner surface up to 9.2 mm inside the common envelope.
            # Fit the lateral ribs to its elliptical section, including
            # the posterior quadrant where a half-ellipse leaks through.
            from nell_torso_layers import ease
            inset=5.+5.*(1.-ease((z-146.)/54.))
            ry=profile(z,[113,123,109,94,103,115,119,112,92,66])-inset
            front=profile(z,[78,80,82,77,80,86,90,81,66,42])
            back=profile(z,[-63,-67,-61,-57,-63,-64,-65,-64,-56,-46])
            centre=(front+back)*.5
            radial=np.hypot((v[:,0]-centre)/(front-centre-inset),v[:,1]/ry)
            k=1./np.maximum(1.,radial)
            v[:,0]=centre+(v[:,0]-centre)*k
            v[:,1]*=k
            m.verts=v.tolist()

def shaft(m, a, b, width, sections):
    """Stations are distance fraction, radial drift, bow and two half-depths."""
    z = unit(b-a)
    u = across(width, z)
    v = np.cross(z, u)
    m.sweep(u, [(a+t*(b-a)+x*u+y*v, w,d) for t,x,y,w,d in sections], 16)


def shoulder(form, joint, suffix, s):
    clavicle = 'clavicle'+suffix
    scapula = 'scapula'+suffix
    base, tip = joint[clavicle]
    blade, shoulder = joint[scapula]
    # The Night clavicle pivot lies at the thorax axis. The visible S curve
    # runs from the manubrial notch to the acromion above the humeral head.
    side = s*Y
    m = form(clavicle, 'Clavicle'+suffix)
    inner, outer = base+60*X+15*side, tip-8*X-6*side+21*Z
    shaft(m,inner,outer,Z,[(0,0,0,9,8),(.19,3,-s*10,6,6),
                          (.52,2,-s*8,5,5),(.78,-1,s*4,4,6),(1,0,0,5,10)])
    m = form(scapula, 'Scapular blade and glenoid'+suffix)
    socket = shoulder-side*14
    apex = blade+side*21-75*Z+12*X
    medial = blade+Z*18-side*11
    m.blade(unit(X-side*.48), [
        (apex-4*side,apex+5*side,3),
        (blade-side*7-Z*32,socket-side*25-60*Z-15*X,4),
        (medial-Z*13,socket-Z*14,5),
        (medial+18*Z,socket-8*side+Z*9,3),
        (medial+29*Z,medial+17*side+27*Z,2)])
    m.sweep(Z,[(medial-5*X,4,4),(blade+side*35-X*7+Z*24,7,6),
               (outer-side*14-X*14,7,7),(outer+side*11,5,10)])
    m.sweep(side, [(socket-16*side+Z*7,6,5),(socket+12*X+16*Z,6,6),
                   (socket+26*X+11*Z,4,5)])
    m.socket(shoulder,unit(side+.25*X),18,15)


def arm(form, joint, suffix, s):
    upper, forearm = 'upper_arm'+suffix, 'forearm'+suffix
    a, elbow = joint[upper]
    _, wrist = joint[forearm]
    side = s*Y
    m = form(upper, 'Humerus'+suffix)
    m.relief(a,(19,18,19))
    shaft(m,a,elbow,side,[(.01,8,0,13,14),(.07,6,0,15,16),(.14,4,0,10,12),
                           (.34,1,0,9,10),(.51,3,0,10,10),(.72,1,3,8,9),
                           (.89,0,3,13,8),(.96,0,1,22,10),(.995,0,0,18,8)])
    lateral = across(side, unit(elbow-a))
    for sign in (1,-1):
        m.relief(elbow+12*sign*lateral,(10,10,10))
    m = form(forearm, 'Radius and ulna'+suffix)
    z = unit(wrist-elbow)
    radial = across(joint['Thumb Base'+suffix][0] - joint['Little Base'+suffix][0],z)
    dorsal = unit(np.cross(radial,z))*s
    ulnar_head = elbow - 8*lateral
    radial_head = elbow + 10*lateral + 12*z
    # The bones diverge below the elbow, then the radius widens under the thumb.
    m.sweep(dorsal,[(ulnar_head-14*z+9*dorsal,7,9),(ulnar_head+9*dorsal,12,10),
                    (ulnar_head+29*z,10,8),(.5*(elbow+wrist)-10*radial,6,6),
                    (wrist-12*radial-14*z,6,6),(wrist-12*radial,7,6)])
    m.sweep(dorsal,[(radial_head-4*z,9,9),(radial_head+3*z,9,9),
                    (radial_head+17*z,6,6),(.55*elbow+.45*wrist+11*radial,7,6),
                    (wrist+9*radial-36*z,7,8),(wrist+6*radial-4*z,11,13),
                    (wrist+7*radial,9,12)])
    m = form('hand'+suffix, 'Carpus'+suffix)
    palm = joint['Middle Base'+suffix][0]-wrist
    along = unit(palm)
    cross = across(radial,along)
    for row in range(2):
        for j in range(4):
            v = wrist + (.08+.14*row)*palm + (j-1.5)*(8+2*row)*cross
            m.relief(v+dorsal*(3-(j-1.5)**2), (5+row,6+row,6),along,cross,12)
    for digit, width in zip(('Thumb','Index','Middle','Ring','Little'), (5.6,4.6,4.8,4.3,3.9)):
        names = ['metacarpal','Base','Tip'] if digit=='Thumb' else ['metacarpal','Base','Middle','Tip']
        for i, link in enumerate(names):
            key = digit+' '+link+suffix
            start,end = joint[key]
            m = form(key,key)
            digit_bone(m,start,end,width*(1-.095*i),cross,link=='Tip')


def digit_bone(m, a, b, w, cross, tip):
    # Narrow diaphysis with proximal base, palmar bow and distal tuft.
    length = unit(b-a)
    transverse = cross if abs(np.dot(cross,length)) < .94 else np.eye(3)[np.argmin(abs(length))]
    shaft(m,a,b,transverse,[(.02,0,0,w,w*.9),(.13,0,0,w*1.13,w),
          (.39,0,w*.13,w*.72,w*.73),(.65,0,w*.16,w*.67,w*.71),
          (.85,0,0,w*(1.04 if tip else 1.19),w*.97),
          (.99,0,0,w*(.58 if tip else .94),w*(.42 if tip else .76))])


def leg(form, joint, suffix, s):
    hip, knee = joint['thigh'+suffix]
    _, ankle = joint['shin'+suffix]
    side = s*Y
    m = form('thigh'+suffix,'Femur'+suffix)
    m.relief(hip,(20,20,20),n=22)
    # Oblique femoral neck, expanded greater trochanter and anterior shaft bow.
    shaft(m,hip,knee,side,[(.02,3,0,13,13),(.055,22,0,12,12),
          (.098,35,0,17,16),(.16,30,0,15,15),(.33,23,6*s,12,13),
          (.60,13,11*s,12,13),(.78,7,6*s,14,15),(.91,2,2*s,23,19),
          (.946,0,0,31,21),(.991,0,0,29,16)])
    lateral = across(side,unit(knee-hip))
    m.relief(hip+39*lateral-24*Z,(15,12,22))
    for sign in (-1,1):
        m.relief(knee+sign*16*lateral+10*Z-X*4,(20,15,17))
    m = form('shin'+suffix, 'Tibia and fibula'+suffix)
    axis = unit(ankle-knee)
    front = across(X,axis)
    lateral = np.cross(front,axis)*s
    m.relief(knee+front*24-axis*8,(11,16,19),-axis,front)
    shaft(m,knee,ankle,lateral,[(.018,0,0,28,18),(.041,0,0,32,21),
          (.092,-1,0,23,20),(.2,-3,4*s,14,16),(.41,-3,6*s,11,14),
          (.72,-5,4*s,10,12),(.88,-4,0,12,13),(.98,-3,0,18,16),(1,-6,0,17,13)])
    m.relief(ankle-19*lateral,(9,7,14))
    shaft(m,knee+27*lateral-8*front,ankle+21*lateral,lateral,[
          (.052,0,0,7,9),(.073,0,0,10,10),(.13,-1,0,6,6),
          (.44,-6,0,5,6),(.78,-7,0,5,5),(.95,-2,0,6,7),
          (1,0,0,8,10),(1.045,-1,0,5,7)])


def foot_frame(ankle, toe):
    # The boot axis includes a 56 mm drop to the forefoot in the neutral
    # left boot. Undo its pitch in that plane, preserving the raised right heel.
    axis = unit(toe-ankle)
    side = unit(np.cross(Z,axis))
    forward = unit(axis + .38*np.cross(axis,side))
    up = np.cross(forward,side)
    return forward, side, up


def foot(form, joint, suffix, s):
    key = 'boot'+suffix
    m = form(key,'Heel, arches and toe rays'+suffix)
    ankle, toe = joint[key]
    forward, side, up = foot_frame(ankle, toe)
    medial = -s*side
    def p(x,y,z):
        return ankle + forward*x + medial*y + up*z
    m.relief(p(3,0,-15),(26,20,16),up,forward)
    m.sweep(side,[(p(-47,0,-50),12,12),(p(-34,0,-48),18,21),(p(-13,0,-44),20,19),
                  (p(15,-5,-42),18,14),(p(31,-10,-47),14,13)])
    m.relief(p(37,10,-34),(14,18,12),up,forward)
    for j in range(3):
        m.relief(p(55,20-14*j,-46-2*j),(12,8,11),up,forward)
    m.relief(p(41,-21,-51),(19,13,13),up,forward)
    # Ankle-local fitted points from nell_yard_feet.joints. Medial is positive.
    rays = [
        [(118,33.8,-68),(158,29.6,-67.2),(190,24.4,-65.7)],
        [(119,14.8,-69.5),(154,12.9,-66.2),(174,12.3,-69.7),(195,11.6,-71)],
        [(114,-2.7,-69.8),(147,-3.2,-67.3),(165,-2.9,-70.8),(187,-1.5,-71.8)],
        [(108,-18.7,-69.4),(138,-19,-68.6),(154,-18.4,-71.7),(172,-16.7,-72.5)],
        [(100,-33.5,-68.4),(126,-34.4,-69.2),(140,-32.3,-72.4),(154,-30.6,-73.3)]]
    for i, ray in enumerate(rays):
        start = p(59-2*i,24-12*i,-45-i*3)
        for j, node in enumerate(ray):
            end = p(*node)
            digit_bone(m,start,end,(8.7,6.0,5.6,5.0,4.9)[i]*(1-.10*j),side,j==len(ray)-1)
            start = end

def skull(form, joint):
    a, b = joint['head']
    up = unit(b-a)
    side = across(Y, up)
    face = np.cross(side, up)
    root = a + (b-a)*.5 - 17*face
    m = form('head', 'Cranium, orbits and mandible')
    def p(x,y,z):
        return root+x*face+y*side+z*up

    # Cranial vault, flattened temporal walls and receding occipital base.
    m.sweep(side,[(p(x,0,z),w,d) for z,x,w,d in [
        (-39,-30,27,26),(-25,-27,47,44),(-6,-23,59,61),
        (14,-21,63,64),(37,-11,67,79),(58,-10,64,77),
        (81,-11,55,66),(98,-10,35,45),(105,-9,8,11)]],24)
    m.sweep(side,[(p(50,0,-50),24,11),(p(51,0,-34),34,17),
                  (p(47,0,-16),42,17),(p(38,0,1),35,12)],20)
    # Nasal root and maxilla leave paired orbital hollows below the brow.
    m.sweep(side,[(p(73,0,-20),5,4),(p(68,0,-2),7,8),
                  (p(62,0,19),6,7),(p(59,0,31),10,6)])
    for s in (-1,1):
        def q(x,y,z):
            return p(x,s*y,z)
        m.sweep(face,[(q(x,y,z),w,d) for x,y,z,w,d in (
            (60,5,13,5,4),(61,16,25,7,5),(57,39,26,8,6),
            (49,53,12,6,6),(54,48,-6,7,7),(61,31,-13,6,6),
            (64,14,-9,6,5),(61,6,11,4,4))])
        m.sweep(up,[(q(47,43,-12),11,9),(q(26,58,-10),5,5),
                    (q(-1,58,-8),5,4),(q(-18,52,-10),7,8)])
        m.sweep(side,[(q(1,50,-13),7,8),(q(4,49,-28),6,13),
                      (q(2,42,-58),7,13),(q(9,40,-65),7,9)])
        m.sweep(up,[(q(4,42,-58),12,8),(q(24,38,-65),10,7),
                    (q(52,23,-71),12,6),(q(64,0,-73),13,8)])
        m.sweep(side,[(q(56,8,-9),5,5),(q(63,14,-25),4,5),
                      (q(64,9,-32),5,5)])


def build(rig, origin, basis):
    """Add diagnostic bones without changing armature data, pose or actions."""
    bones = rig.data.bones
    frame, pivot = np.asarray(basis, float), np.asarray(origin, float)
    joint = {b.name: (np.array([b.head_local, b.tail_local])-pivot) @ frame * 1000
             for b in bones}
    forms = []

    def form(key, label, material='ivory'):
        part = Form(key,label,material)
        forms.append(part)
        return part

    pelvis(form,joint)
    column(form,joint)
    thorax(form,joint)
    skull(form,joint)
    for suffix, s in SIDES:
        shoulder(form,joint,suffix,s)
        arm(form,joint,suffix,s)
        leg(form,joint,suffix,s)
        foot(form,joint,suffix,s)

    collection = bpy.data.collections.new('04 · Skeletal landmarks')
    bpy.context.scene.collection.children.link(collection)
    palette = {}
    for name, rgb in [('ivory',(.85,.74,.55)), ('teal',(.065,.62,.55)),
                      ('ochre',(.71,.39,.105))]:
        material = bpy.data.materials.new('Landmarks · '+name)
        material.diffuse_color = (*rgb,1)
        material.roughness = .65
        palette[name] = material

    for part in forms:
        bone = bones[part.bone]
        coords = (np.asarray(part.verts) @ frame.T)*.001+pivot
        if not np.isfinite(coords).all():
            raise ValueError(f'Invalid vertices in {part.label}')
        # A rigid bone parent is evaluated at its tail. For a curved rib,
        # retain the bind coordinates and progressively weight its costal
        # cartilage to the same thoracic segment as the sternum.
        bridge = getattr(part, 'bridge', None)
        if bridge is None:
            coords = (coords-np.array(bone.tail_local)) @ np.array(bone.matrix_local.to_3x3())
        mesh = bpy.data.meshes.new(part.label)
        mesh.from_pydata(coords.tolist(), [], part.faces)
        mesh.materials.append(palette[part.material])
        mesh.polygons.foreach_set('use_smooth', np.ones(len(part.faces), dtype=bool))
        mesh.update()
        if mesh.validate():
            raise ValueError(f'Invalid landmark topology in {part.label}')
        ob = bpy.data.objects.new('Bone · '+part.label,mesh)
        collection.objects.link(ob)
        ob.parent = rig
        if bridge is None:
            ob.parent_type = 'BONE'
            ob.parent_bone = part.bone
        else:
            if not bone.use_deform or not bones[bridge].use_deform:
                raise ValueError(f'{part.bone} and {bridge} must both deform the costal arch')
            root = ob.vertex_groups.new(name=part.bone)
            sternum = ob.vertex_groups.new(name=bridge)
            for i in range(0,len(coords),12):
                t = np.clip((i/(len(coords)-12)-.40)/.55,0,1)
                weight = float(t*t*(3-2*t))
                indices = list(range(i,i+12))
                root.add(indices,1-weight,'REPLACE')
                sternum.add(indices,weight,'REPLACE')
            ob.modifiers.new('Costal attachments','ARMATURE').object = rig
    return collection
