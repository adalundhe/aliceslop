"""Nell's pin-set chestnut waves. Coordinates are millimetres in rest pose.

The raised roots and side comb stay on the skull. Under the twist, sixteen
lanes span the nape from Nell's right to her left. Each lane contains overlapping
locks, fine hairs that cling to them and loose fibres on a lighter guide.
"""
from math import cos, pi, sin, tau
from random import Random

from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
from nell import axis_profile, curve
from nell_portrait import contour, face, skull, fit_vault
from nell_surfaces import tag


# Separate warm reflected colour from the black-red underneath. Reuse dyes so
# a close shot does not require a new Blender material for every hair.
CHESTNUT = ('1A1013', '241215', '301819', '3B1C1B', '44211B', '50261C',
            '602E20', '713A28', '84452F', 'A45F3D', 'BA7950')


def dye(i):
    return CHESTNUT[max(0, min(len(CHESTNUT)-1, round(i)))]


def breeze(point):
    """Rest arc behind the nape, carried towards Nell's right shoulder.
    Apply before sectioning each wave so the shaft keeps its thickness."""
    x,y,z = point
    exposure = min(1., max(0., (.5-y/221)))
    fall = min(1., max(0., (1540-z)/324))
    if x>=0 or not fall:
        return V(point)
    gust = fall**1.36*(.64+.36*fall)
    shelter = min(1., -x/58)
    # Only the resting fall belongs in this guide. The animated head
    # frame supplies the extra displacement from wind and turning.
    broad = (27+75*exposure)*shelter
    drift = (gust+.13*sin(pi*fall))*broad
    return V((x-drift*.22,y-drift,z+drift*(.19+.09*exposure)))


def strand(m, points, radius, colour):
    """Closed fibre sections so the hair still reads from above and in profile."""
    end = len(points)-1
    widths = []
    for i in range(end+1):
        u = i/end
        widths.append(radius*.001 * (.33+.67*min(1, u*9)) *
                      (1-.21*u)*(.09+.91*min(1, 3.6*(1-u))**.78))
    m.tube(colour, [p*.001 for p in points], widths, 3)


def section(guide, widths, steps, phase, depth):
    """A flattened, turning lock. Follow the scalp until the nape, then
    keep the broad face towards the back of the head as the ends spiral."""
    result = []
    prev = None
    for i in range(steps+1):
        u = i/steps
        p = curve(guide, u)
        d = (curve(guide, u+.001)-curve(guide, u-.001)).normalized()
        n = V(((p.x+12)*.78, p.y*1.32, p.z-1600)).normalized()
        below = min(1., max(0., (1565-p.z)/112))
        free = V((-.98, .68*p.y/110, .03)) if p.x < -10 else V((.6, p.y/77, 0))
        n = n.lerp(free.normalized(), below)
        across = d.cross(n).normalized()
        if prev is not None:
            carried = (prev-d*d.dot(prev)).normalized()
            if across.dot(carried) < 0:
                across.negate()
            across = across.lerp(carried, .68).normalized()
        prev = across
        outside = across.cross(d)
        # Centre ridges bank into the curl, and fan apart towards the ends.
        turn = .19*sin(8*u+phase)+below*(.29*sin(10*u+phase)+.72*u*u*sin(phase))
        width = max(.12, curve(widths, u))
        height = width*depth*(1+.19*sin(9*u+phase))
        result.append((p, (across*cos(turn)+outside*sin(turn))*width,
                       (outside*cos(turn)-across*sin(turn))*height))
    return result


def lock(m, rng, points, widths, lane, shade, count, depth=.54, steps=32,
         loose=.19, spread=1., segments=16):
    """Build occluding underhair, raised filament groups and lifted ends
    from the same swept cross-section. The guides separate below the ears."""
    ph = rng.uniform(0, tau)
    frames = section(list(map(V if lane is None else breeze, points)), widths, steps, ph, depth)
    anchored = 'hair:root' if lane is None else f'hair:lock{lane}'
    m.finish(anchored)
    rows = []
    for i, (p, across, out) in enumerate(frames):
        u = i/steps
        row = []
        for j in range(segments):
            a = tau*j/segments
            flute = 1+.085*sin(5*a+ph+u*3)+.045*sin(7*a-ph-u*4)
            row.append((p+flute*(across*sin(a)+out*(cos(a)+.10*sin(a*3+ph))))*.001)
        rows.append(row)
    # Section winding runs from the outside towards tangent x outside.
    tones = [dye(shade-.8+1.22*cos(tau*(j+.5)/segments)+rng.uniform(-1, .91))
             for j in range(segments)]
    m.shell(rows, tones.__getitem__)
    # Break the rim into both loose individual hairs and pairs which stay
    # together until the last bend. Most sit barely proud of the dark mass.
    for k in range(count):
        detached = rng.random() < loose
        m.finish(f'hair:wisp{lane}' if detached and lane is not None else anchored)
        a = rng.uniform(-1.75, 1.75) if k % 5 else rng.uniform(-pi, pi)
        h = rng.uniform(0, tau)
        roll = rng.uniform(-.47, .47)
        length = rng.uniform(.51, 1.15) if detached else rng.uniform(.77, 1.02)
        arch = rng.uniform(4., 19.)*spread if detached else rng.uniform(.48, 2.45)
        drift = rng.uniform(-1, 1)
        fine = rng.uniform(.093, .238) if detached else rng.uniform(.124, .344)
        colour = dye(shade+rng.triangular(-2.1, 5.3, 1.55)+.91*cos(a))
        arc = []
        for i, (p, across, out) in enumerate(frames):
            u = i/steps
            if u > length:
                break
            v = u/length
            angle = a+roll*u+.12*sin(5*u+h)
            lift = arch*(sin(pi*v)**1.5+.72*v**3)
            axis = across.normalized()
            radial = out.normalized()
            R = 1.047+.08*sin(5*angle+ph+3*u)+.043*sin(9*u+h)
            side = sin(angle)*R
            face = (cos(angle)+.10*sin(3*angle+ph))*R
            arc.append(p+across*side+out*face+lift*(
                axis*(.53*sin(8*v+h)+drift*v)+radial*(.72+.37*cos(7*v+h))))
        if length > 1:
            tail = arc[-1]-arc[-2]
            for i in range(round((length-1)*steps)):
                arc.append(arc[-1]+tail*.73+axis*(i+.3)*drift)
        strand(m, arc, fine, colour)


def crown_fit(p):
    p.y*=1+.054*max(0,min(1,(p.z-1.585)/.041))*max(0,min(1,(.080-p.x)/.083))
    p.x+=.026*max(0,min(1,(-p.x-.009)/.092))*max(0,min(1,(p.z-1.515)/.064))

def skin_contact(head):
    """Anchor the fine fringe to the fitted facial mesh. Below the bony
    ridge the temple no longer has the same curvature as the skull guide."""
    skin = tag('face')
    polygons = [f for f,c in zip(head.f,head.finishes) if c == skin]
    tree = BVHTree.FromPolygons([p*1000 for p in head.v], polygons)

    def fitted(p):
        q = p*.001
        fit_vault([q],hair=True)
        crown_fit(q)
        return q*1000

    def contact(p, height, minimum=False):
        point = fitted(p)
        q,n,_,_ = tree.find_nearest(point)
        if minimum and (point-q).dot(n) >= height:
            return p
        target = q+n*height
        # Return to the same space as the unposed locks. The common head
        # warp will subsequently move both skin and hair together.
        result = p+(target-point)
        for _ in range(6):
            result += target-fitted(result)
        return result
    return contact


def vault(s, t, v, lift=0.):
    """Trace the sculpted skull from the part (v=0) out over each temple.
    t runs from the front hairline back towards the occiput. Both banks
    start on the same slightly wandering meridian, leaving skin between."""
    theta = .443+1.87*t
    lateral = .199*cos(theta)+.006*sin(41*t)+.0034*sin(107*t)+.0026*cos(181*t)
    slit = .0071-.0033*sin(theta)**2+.0028*sin(79*t)-.0024*cos(47*t)
    phi = lateral*max(0,1-v*.72)**2+s*(slit+v)
    forward = cos(theta)*cos(phi)
    side = sin(phi)
    z = 1600+103*sin(theta)*cos(phi)
    # A low curved temple and a small peak, with a lifted side on the
    # unpinned bank. Fade these variations before reaching the crown.
    brow = max(0,1-4*t)**2
    z += brow*(3.2*sin(4.3*v)+.61*sin(23*v+2*s)-23*v**3+3*s*v)
    z += brow*min(1,8*abs(v))*(1.5*sin(13*v+2*s)+.86*cos(30*v+s)+.5*sin(55*v-3*s))
    # Move the hairline down the frontal bone, tapering into the old
    # sideburns. Re-evaluate the skull radii at the new roots.
    front = min(1,max(0,t/.25))
    temple = min(1,max(0,(abs(phi)-.47)/.59))
    z -= 8.15*(1-front*front*(3-2*front))*(1-temple*temple*(3-2*temple))
    _,rx,ry,c = axis_profile(skull,z)
    r = (side**2+forward**2)**.5
    y = ry*side/r
    x = contour(y,z,c,rx,forward/r)
    # At the terminal skull ring the mesh has a finite radius. Blend
    # onto its cap rather than making the part fork around that ring.
    cap = max(0,min(1,(z-1701.5)/1.35))
    x += cap*(c+126*forward-x)
    y += cap*(93*side-y)
    normal = V(((x-c)*.76,y*1.54,z-1600)).normalized()
    # Cancel the extra crown lift in fit_vault only where roots meet
    # scalp. The outer fibres keep a little loft.
    h = max(0,min(1,(z-1658)/59))
    z -= 6.6*h*h*(3-2*h)
    return V((x,y,z))+lift*normal


def parting(m, rng, contact):
    m.finish('hair:root')
    for s in (-1,1):
        # Two thin underlayers. Their open edges expose the actual skin,
        # including at the front, where the follicle groups thin out.
        rows = []
        for j in range(61):
            t = .012+j/53
            row = []
            for k in range(39):
                v = (k/38)**1.43*1.29-.006*min(1,t*6)
                loft = min(1,(t-.012)*36)*min(1,v*11)
                height=.23+loft*(1.7+1.25*v)-.49*max(0,1-46*t)
                root=contact(vault(s,t+.011*(1+sin(17*v+s))*max(0,1-7*t),v),height)
                # Feather the open underlayer back inside the temple.
                if j<=1 and k>=37:
                    root.y-=s*(5 if k==38 else 2)
                row.append(root*.001)
            rows.append(row if s>0 else row[::-1])
        m.shell(rows,'241517',closed=False,caps=False)
        # Vary root spacing and comb angle independently of the lengths.
        # Small sections grow tangent to the scalp before lifting and
        # pulling into the comb. The two sides have different tension.
        for j in range(31):
            t = (j+rng.uniform(.17,.77))/30.7
            wave = sin(pi*t)
            fringe = max(0,1-4*t)
            pitch = rng.uniform(-.031,.033)+.038*sin(19*t+s)
            swell = rng.uniform(-1.2,1.6)+1.7*sin(26*t+s)
            lift = 9.1 + swell - 2*s - fringe*2.4
            spread = rng.uniform(-3.6,3.3)
            path = []
            for v,h in ((0,-.036),(.041,.041),(.126,.237),(.303,.735),
                        (.56,1),(.847,1.15),(1.14,1.63)):
                u = t+pitch*sin(2.3*v)+fringe*(.033-.049*s)*sin(4.5*v)
                p = contact(vault(s,u,v),h*lift)
                p.z += fringe*v*(7*s-3.2)
                # Follow the ear and break out of the cap at the sides.
                tail = v**3
                p.x += tail*(5-23*t)
                p.y += s*tail*(1.8+spread)
                path.append(p)
            path.extend([(-32-113*t,s*(88-48*t**3+spread),1579+48*wave+9*t),
                         (-88-56*t,s*(82-61*t**2+spread),1570+27*wave-12*t),
                         (-134-16*t,s*(51-52*t),1542+25*wave-17*t)])
            width = [.34,1.4,2.9,4.0,5.2,6.3,7,8.3,7,.39]
            lock(m,rng,path,width,None,rng.uniform(2.25,4.3),23,.4,38,.18,.41,12)
        # Hair at the side grows independently of the centre part. These
        # locks feed the side comb and wrap around the ear.
        for j in range(8):
            t = j*.016
            x = rng.uniform(-4,4)
            path = [vault(s,t+.004,.49,-.6),vault(s,t,.69,3.3),
                    vault(s,t,.91,9),vault(s,t,1.08,15),
                    (21+x-j*2,s*(85+j*.8),1582+4*j+4*s),
                    (-21+x-j*2,s*93,1574+4*j),(-55-j*2,s*90,1576+4*j),
                    (-89-j*2,s*79,1573+4*j),(-135,s*46,1552+3*j)]
            lock(m,rng,path,[.9,2,3.1,4.2,4.5,5,4,3,.3],None,
                 rng.uniform(2.4,4.1),13,.41,33,.3,.43,10)
    # The part finishes before the highest point. A diagonal sweep grows
    # from the far bank over the whorl, lifting over the crown and settling
    # into the opposite temple. Its underside is rooted beneath the part.
    sweep = Random(3283)
    for j in range(16):
        t = .231+(j+sweep.random()*.48)*.049
        rise = min(1,max(0,(t-.22)/.237))
        fall = min(1,max(0,(.99-t)/.206))
        lift = (14.65+sweep.uniform(-.58,.58))*rise*rise*(3-2*rise)*fall
        slant = sweep.uniform(.028,.071)
        path = []
        for phi,h in ((-.626,-.02),(-.429,.51),(-.235,.858),(-.054,.987),
                      (.121,.971),(.29,.79),(.49,.58),(.71,.35),(.94,.21)):
            side = -1 if phi>0 else 1
            u = t+slant*sin(3*phi+.46)
            path.append(contact(vault(side,u,abs(phi)),h*lift))
        path.extend([(-53-62*t,-69+27*t,1602+34*sin(pi*t)),
                     (-100-22*t,-60+21*t,1577+25*sin(pi*t))])
        lock(m,sweep,path,[.71,2.73,4.7,5.9,6.3,6.6,6.2,5,4.7,3,.32],None,
             sweep.uniform(2.4,3.9),15,.27,42,.11,.24,12)
    # A fan growing from the whorl crosses behind the part. It covers the
    # roots of the lengths and threads through the two temple rolls.
    for j in range(11):
        u = (j-5)/5
        w = u*u
        v = rng.uniform(-8,8)
        path = [(-40,v+19*u,1678),(-62,26*u,1685-6*w),(-86,33*u,1675-4*w),
                (-111+13*w,41*u,1663),(-133+18*w,53*u,1642),
                (-147+21*w,58*u+v,1621),(-151+14*w,61*u+v,1590),
                (-156+18*w,53*u+v,1557),(-165+19*w,55*u,1504-4*v),
                (-139+6*w,46*u,1454-4*v)]
        lock(m,rng,path,[5,9,10,12,14,13,12,11,4,.2],None,
             rng.uniform(2.9,4.3),9,.42,28,.17,.44,14)


def lengths(m, rng, contact):
    # Keep the underlayer close to the shoulder blades. Fan out the outer lengths.
    for layer in range(2):
        for i in range(16):
            u = (i-7.5)/7.5
            edge = abs(u)
            a = rng.uniform(-1.6, 1.6)+u*6
            y = 101*u+rng.uniform(-5,5)
            height = 72*edge**1.35+rng.uniform(-41,42)+21*layer
            crest = 21*sin(a)
            sway = rng.uniform(-24,23)
            lift = rng.uniform(-32,14)
            x = -131+66*u*u-layer*27
            z = 1115+height
            path = [(x+38,y*.63,1653-45*edge),
                    (x+7,y*.87,1610-26*edge),
                    (x,y,1546+crest*.43),
                    (x-9+7*sin(a),y*1.06-9,1494),
                    (x-18+crest*.41,y*1.12-6+6*cos(a),1430),
                    (-158-34*layer+27*u*u+crest*.73,y*1.16+5+sway*.42,1374+height*.23),
                    (-181-24*layer+26*u*u+crest,y*1.11-6+sway,1319+height*.41),
                    (-180-33*layer+14*u*u-crest*.48,y*1.19-21+sway*.75,1264+height*.65),
                    (-199-36*layer+24*u*u-crest*.84,y*1.2-34+sway*.22,1200+height*.79),
                    (-222-31*layer+17*u*u+crest*.38,y*1.13-48-sway*.46,1158+height*.9),
                    (-234-34*layer+19*u*u+crest,y*1.09-59-sway*.4,z+12),
                    (-247-35*layer+21*u*u+crest+sway,y*1.11-68+sway*.12,z+lift)]
            widths = [5,12,18,21,22,20,17,16,11,5,1.8,.12]
            width = rng.uniform(.71,1.15) if layer else rng.uniform(1.08,1.34)
            lock(m,rng,path,[w*width*(.82-.18*edge) for w in widths],i,
                 rng.uniform(1.7,3.0) if not layer else rng.uniform(2.6,4.95),
                 8 if not layer else 24,.47 if not layer else .39,39,.33,1.8)
    # Escaping locks in front of and behind each ear. Keep the earrings clear.
    for s in (-1, 1):
        lane = 0 if s < 0 else 15
        for j in range(3):
            a = 13*j
            path = [(-17-a,s*69,1592),(-18-a,s*88,1545),(-32-a,s*94,1497),
                    (-46-a,s*99,1442),(-84-a,s*113,1401),(-134-a,s*123,1346),
                    (-148-a,s*116,1301-a),(-172-a,s*135,1281-a)]
            lock(m,rng,path,[4,7,8,7,6,4,2,.2],lane,3.3+j*.7,17,.48,30,.39)
        for j in range(3):
            a = 10*j
            drop = (17 if s == -1 else -11)+17*j
            path = [vault(s,.031*j,.58,1),vault(s,.029*j,.78,9),
                    (69-a,s*68,1595),(68-a,s*67,1567),
                    (58-a,s*78,1538),(62-a,s*73,1508-drop*.27),
                    (73-a,s*72,1489-drop*.77),(72-a,s*81,1470-drop),
                    (59-a,s*83,1457-drop)]
            lock(m,rng,path,[.6,2.1,2,1.55,1.3,1.15,.9,.4,.09],lane,
                 3.1+j*.4,10,.5,30,.46,.61,10)
        for j in range(16):
            # Warm broken contour around the part and crown.
            t = rng.uniform(.05,.93)
            dx = rng.uniform(-13,17)
            h = rng.uniform(-6,5)
            path = [contact(vault(s,t+dx*.002*sin(4*u),u),height)
                    for u,height in ((.05,.6),(.23,7.),(.42,12+h*.44),(.63,14+h*.7),
                                     (.84,15+h),(.98,12+h),(1.12,8.))]
            m.finish('hair:root')
            strand(m,[curve(path,k/43) for k in range(44)],rng.uniform(.09,.19),dye(rng.uniform(4,9)))
        # Two damp loose hairs fall toward the brow and curl across a cheek.
        for j in range(4 if s < 0 else 1):
            q = rng.uniform(-4,6)+(13 if s>0 else 0)
            path = list(map(V,[vault(s,.022,.31,.4),face(s*(39+q),1625,6)*1000,
                       (81,s*(46+q),1607),(73,s*(54+q),1580),
                       (70,s*(59+q),1555),(65,s*(67+q),1536-j*4),
                       (74,s*(65+q),1511-j*13),(75,s*(69+q),1499-j*15)]))
            m.finish(f'hair:wisp{lane}')
            strand(m,[curve(path,k/30) for k in range(31)],rng.uniform(.11,.23),dye(3+j))


def twist(m, rng):
    # Overlapping twists from the temples pin the upper layer back at the
    # nape. Individual locks fall free under the knot and feed into the waves.
    for j in range(5):
        s = 1 if j%2 else -1
        d = j*5
        path = [(-37,s*84,1595+d),(-72,s*95,1581+d),
                (-111,s*88,1566+d),(-142,s*69,1552+d),(-163,s*34,1544+d),
                (-174,s*2,1541+d),(-178,s*-21,1531+d),(-181,s*-32,1506+d),
                (-183,s*-24,1482+d),(-173,s*-12,1434+d)]
        lock(m,rng,path,[1,5,8,10,10,9,8,6,4,.2],7+j%2,3.5+j*.27,11,.56,32,.32,.56,12)
    # Profile wisps catch the light separately from the mass on either side.
    for s in (-1, 1):
        for j in range(12):
            q = rng.uniform(-19,19)
            x = rng.uniform(-31,24)
            x2 = -134+x
            points = list(map(breeze,[(-21,s*79,1571),(-64,s*111,1525+q),
                                (-91+x,s*(123+q),1475+q), (x2,s*134-4,1414+2*q),
                                (x2-27,s*142-17,1397+q), (x2-54,s*130-36,1361+q),
                                (x2-66,s*140-55,1319+q), (x2-79,s*163-56,1310+q)]))
            m.finish('hair:wisp0' if s < 0 else 'hair:wisp15')
            strand(m,[curve(points,i/28) for i in range(29)],rng.uniform(.13,.4),dye(rng.randrange(3,10)))


def hairline(m, rng, contact):
    for s in (-1,1):
        m.finish('hair:root')
        # Broken groups of follicles grow out of the skin into the
        # heavier swept locks, densest a few mm behind the leading edge.
        for j in range(135):
            v = rng.uniform(.015,1.03)
            t = rng.uniform(-.029,.019)
            incline = rng.uniform(.046,.113)
            along = rng.uniform(.056,.22)
            for k in range(rng.randrange(2,5)):
                a = v+rng.uniform(-.01,.012)
                b = t+rng.uniform(-.005,.005)
                path = [contact(vault(s,b+incline*u,a+along*u,h),h)
                        for u,h in ((0,-.33),(.18,.46),(.44,1.37),(.75,2.9),(1,3.7))]
                strand(m,[curve(path,i/11) for i in range(12)],
                       rng.uniform(.068,.144),dye(rng.uniform(2,6)))
        # The very fine roots flanking the part sweep over, or pull free
        # of, the heavier sections in uneven groups.
        for j in range(71):
            t = rng.uniform(-.006,.74) if j%3 else rng.uniform(.003,.128)
            drift = rng.uniform(-.011,.052)
            h = rng.uniform(6,13)-1.4*s
            for k in range(rng.randrange(2,6)):
                a = t+rng.uniform(-.009,.009)
                b = rng.uniform(-.012,.017)
                height = h+rng.uniform(-.94,1.3)
                path = [contact(vault(s,a+drift*sin(3*v),v+b),height*lift)
                        for v,lift in ((0,-.032),(.023,.104),(.07,.29),(.18,.64),
                                       (.43,1),(.72,1.03),(.91,1.19),(1.12,1.41))]
                strand(m,[curve(path,i/26) for i in range(rng.randrange(18,28))],
                       rng.uniform(.086,.21),dye(rng.triangular(1.5,8.,3.1)))
        lane = 0 if s<0 else 15
        # Asymmetric spirals and wet locks in front of the ears.
        for j in range(17 if s<0 else 9):
            y = rng.uniform(43 if s<0 else 53,69)
            knot = rng.uniform(-8,6)
            x = 113-y
            drop = rng.uniform(-16,47)
            fling = rng.uniform(17,57) if s<0 else rng.uniform(-9,11)
            for k in range(rng.randrange(3,9)):
                m.finish(f'hair:wisp{lane}' if k%3==0 else f'hair:lock{lane}')
                a = rng.uniform(-2,2)
                b = rng.uniform(-3,3)
                pts = [vault(s,.016,.51,.4),(x+18,s*(y-5+a),1622),
                       (x+12,s*(y+a),1607),(x+7,s*(y+knot+a),1576),
                       (x+4,s*(y+7+a),1547),(x+12,s*(y+13+b),1520-drop*.4),
                       (x+8,s*(y+18+fling*.3+b),1496-drop*.71),
                       (x-14,s*(y+fling+9+2*b),1471-drop+2*b),
                       (x-46,s*(y+fling+4*b),1458-drop+2*b)]
                path = list(map(V,pts))
                n = rng.randrange(20,35)
                # Sweep these wet strands around the orbital rim. The
                # hollow above the lid would admit a straight guide through
                # the brow, leaving a fragment hovering over the cornea.
                fibres = [path[0]]
                for i in range(1,n+1):
                    q = curve(path,i/34)
                    if 1518 < q.z < 1627:
                        t = max(0.,min(1.,(1627-q.z)/29,(q.z-1518)/46))
                        u = t*t*(3-2*t)
                        margin = 51+.47*a+.18*knot-abs(q.y)
                        q.y += s*u*(margin+(margin**2+13)**.5)*.5
                        q = contact(q,.7+1.36*u,True)
                    fibres.append(q)
                strand(m,fibres,rng.uniform(.09,.24),dye(rng.triangular(1.,7.,2.76)))
    # Irregular follicle groups thread across the meridian. Their arcs
    # overlap the part at intervals, so it closes towards the crown.
    m.finish('hair:root')
    fine = Random(9478)
    for j in range(128):
        side = fine.choice((-1,1))
        t = fine.uniform(.002,.68) if j%3 else fine.uniform(-.008,.126)
        drift = fine.uniform(-.044,.041)
        width = fine.uniform(.049,.194)
        h = fine.uniform(1.6,3.6)
        for k in range(fine.randrange(1,5)):
            a = t+fine.uniform(-.006,.006)
            b = fine.uniform(-.026,.007)
            path = [contact(vault(side,a+drift*u,b+u*width),rise*h)
                    for u,rise in ((0,-.07),(.12,.19),(.36,.67),(.68,1.06),(1,.94))]
            strand(m,[curve(path,i/13) for i in range(14)],fine.uniform(.072,.149),
                   dye(fine.uniform(2,5)))
    # The short hairs above the temples part and turn back into the roll.
    # Individual ends escape in a shallow arc, just clear of the skin.
    for s in (-1,1):
        for j in range(59):
            v = fine.uniform(.036,.87)
            a = fine.uniform(-.036,.006)
            width = fine.uniform(.13,.39)
            bow = fine.uniform(-.049,.017)
            for k in range(fine.randrange(2,5)):
                t = a+fine.uniform(-.005,.005)
                path = [contact(vault(s,t+u*.053+bow*sin(u*pi),v+u*width),lift)
                        for u,lift in ((0,-.19),(.14,.45),(.33,1.18),(.63,2.41),(1,4.5))]
                strand(m,[curve(path,i/17) for i in range(fine.randrange(11,19))],
                       fine.uniform(.083,.169),dye(fine.uniform(2,6)))
    # A few lifted temple groups break the outline of the waxed side roll.
    for s in (-1,1):
        for j in range(23):
            v = fine.uniform(.09,.56)
            pitch = fine.uniform(-.02,.036)
            height = fine.uniform(3,9)
            for k in range(fine.randrange(2,5)):
                a = v+fine.uniform(-.018,.018)
                path = [contact(vault(s,pitch-.029*sin(u*pi)+u*.11,a+u*.53),height*h)
                        for u,h in ((0,-.03),(.17,.22),(.33,.52),(.58,.9),(.8,1.24),(1,1.36))]
                strand(m,[curve(path,i/28) for i in range(fine.randrange(21,30))],
                       fine.uniform(.084,.177),dye(fine.uniform(2.2,7.3)))
    # A few overlapping roots at the peak soften the entrance to the part.
    for j in range(34):
        side = 1 if j%3 else -1
        v = fine.uniform(-.048,.056)
        t = fine.uniform(-.024,.015)
        path = [contact(vault(side,t+.033*u,v+.205*u),h)
                for u,h in ((0,-.15),(.16,.42),(.43,1.88),(.78,3.5),(1,3.16))]
        strand(m,[curve(path,i/19) for i in range(20)],fine.uniform(.082,.157),
               dye(fine.uniform(1.7,4.8)))
    # A few shorter damp locks have slipped free of the pins. One curls
    # down over her temple. Its neighbours catch on the edge of the comb.
    m.finish('hair:wisp0')
    for j in range(5):
        f = rng.uniform(-13,1)
        drop = rng.uniform(-2,12)
        for k in range(rng.randrange(5,12)):
            q = f+rng.uniform(-1,1)
            d = rng.uniform(-1.5,1)
            path = list(map(V,[contact(vault(-1,.009,.18),-.24),
                        contact(face(-17,1639+drop+d)*1000,1.9),
                        contact(face(-29+q,1632+drop)*1000,2.3),
                        contact(face(-42+q,1619+drop)*1000,3+d),
                        (81,-46+q,1598+drop),(78,-48+q+d,1582),
                        (81,-57+q,1555+drop),(79,-66+q,1521+drop),
                        (84+d,-56+q,1495+drop)]))
            n = rng.randrange(13,35)
            strand(m,[curve(path,i/34) for i in range(n+1)],rng.uniform(.10,.19),dye(rng.randrange(2,7)))


def loose_ends(m, rng):
    # The shorter hairs on the windward side leave the longer wet mass in
    # irregular groups. Some curl back towards the shoulder at the last bend.
    for j in range(13):
        dx = rng.uniform(-25,19)
        edge = rng.uniform(4,43)
        fall = rng.uniform(-45,50)
        tilt = rng.uniform(-21,19)
        m.finish(f'hair:wisp{j%4}')
        for k in range(rng.randrange(4,9)):
            y = rng.uniform(-5,6)
            v = rng.uniform(-8,11)
            x = dx+y*.63
            path = [(-27,-83,1575),(-54+x,-102+y,1534),
                    (-78+x,-105+y-edge*.31,1493+tilt),
                    (-92+x,-113-edge+y,1442+tilt+v),
                    (-125+x,-134-edge+y,1421+tilt+v),
                    (-151+x,-142-edge-2*y,1408+fall*.45),
                    (-165+x,-137-edge-2*y,1374+fall*.78),
                    (-173+x,-158-edge+y,1356+fall),
                    (-196+x,-188-edge+2*y,1344+fall+v),
                    (-205+x,-201-edge+3*y,1351+fall+2*v)]
            path = [breeze(p) for p in path]
            n = rng.randrange(23,34)
            strand(m,[curve(path,i/33) for i in range(n+1)],
                   rng.uniform(.17,.37),dye(rng.uniform(3.5,8.4)))


def temple_curl(m, rng, contact):
    # Follow the brow ridge where the hair sticks to the damp skin. Only
    # the distal loop escapes into the pocket between the temple and ear.
    m.finish('hair:wisp0')
    for j in range(8):
        b = rng.uniform(-2.3,1.5)
        arc = rng.uniform(.6,2.7)
        path = [contact(vault(-1,.014,.21),-.2),face(-21+b,1636,3)*1000,
                face(-34+b,1627,arc+3)*1000,
                contact(face(-40+b,1617)*1000,arc+1.1),
                contact(face(-37+b,1605)*1000,arc+.74),
                # Bridge over the outside of the eye. A nearest point
                # query inside the orbital rim can catch the socket wall.
                V((79+arc,-44+b,1596)), V((70+arc,-50+b,1585)),
                V((66,-55+b,1573)), V((68,-58+2*b,1558)),
                V((72,-54+b,1547+2*b))]
        n = rng.randrange(21,37)
        strand(m,[path[0]]+[contact(curve(path,k/36),.36,True) for k in range(1,n+1)],
               rng.uniform(.077,.17),dye(rng.randrange(2,6)))
    # A few fine, damp fibres trail off the part in one shallow sweep.
    # Vary both the point at which they release and where they trail off.
    m.finish('hair:root')
    for j in range(6):
        b = rng.uniform(-.99,.96)
        bow = rng.uniform(1.02,2.74)
        path = [contact(vault(1,.008+.001*j,.004),-.19)]
        for y,z,r in ((17,1634,1.13),(22,1631,1.86),(27,1627,1.65),
                      (31,1623,1.05),(34,1618,.54),(35,1614,.41)):
            path.append(contact(face(y+b,z+b)*1000,r*.76+.29*bow))
        strand(m,[curve(path,i/31) for i in range(21+j*2)],rng.uniform(.078,.133),dye(3+j%3))


def comb(m):
    # An enamel mourning comb pins back the right wave. The central
    # cabochon has the same colour as the much smaller one on her collar.
    n = V((.61,-.79,0)).normalized()
    u = V((.79,.61,0)).normalized()
    up = V((0,0,1))
    center = V((29,-96,1597))
    def at(x, z, y=0):
        return (center+x*u+y*n+z*up)*.001
    m.finish('metal:root')
    for i in range(4):
        x = i*6-9
        m.tube('875437',[at(x-12,27,-12),at(x-7,15,1),at(x,0),at(x+7,-18,-18)],
               [.0004,.0016,.0013,.0003],7)
    m.ball('70432C',at(0,0),(.015,.007,.020),24,14,(0,0,.66))
    for j,(x,z,rad) in enumerate(((14,19,1.35),(11,16,.65),(9,13,1.05))):
        pts = [at(x*cos(i*tau/44),z*sin(i*tau/44),4+j*1.5) for i in range(45)]
        m.tube(('B5783F','70432C','E4AE5D')[j],pts,rad*.001,7)
    for j in range(21):
        a = tau*j/21
        m.ball('E4AE5D',at(12*cos(a),17*sin(a),5.3),.00092,6,4)
    m.finish('gem:root')
    m.ball('1D4441',at(0,0,6),(.009,.005,.013),22,12,(0,0,.66))
    m.ball('66AD9F',at(0,0,8),(.007,.004,.011),22,12,(0,0,.66))
    m.ball('DEE1C2',at(2.5,4,11.5),(.0016,.0008,.0027),10,6,(0,0,.66))


def make(model):
    rng = Random(1273)
    model.part('head')
    contact = skin_contact(model.g)
    parting(model, rng, contact)
    lengths(model, rng, contact)
    twist(model, rng)
    hairline(model, rng, contact)
    temple_curl(model, rng, contact)
    loose_ends(model, rng)
    comb(model)
    model.finish('')
