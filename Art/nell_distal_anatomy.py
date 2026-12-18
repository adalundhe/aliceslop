"""Distal anatomy for Nell's editable muscle study, in bind-frame mm.

These are visible continuations and local structures. Motor spans and
calibrated volumes are kept separate. See Anatomy/DistalLayers.md.
"""
import numpy as np
from nell_muscle_landmarks import Form, unit, across, interpolate, foot_frame, SIDES

# Palette shared with the muscle study's vertex colours.
FLESH, DEEP, SINEW, BAND = range(4)
RGB = np.array([[.393, .055, .033], [.276, .032, .021],
                [.713, .584, .432], [.758, .634, .484]])


def _curve(stations, steps):
    # Keep the handle of a short slip shorter than the neighbouring link.
    # A uniform derivative can turn a short insertion back inside itself.
    data = np.asarray([(*p, w, h) for p, w, h, _ in stations], dtype=float)
    line = data[:, :3]
    delta = np.diff(line, axis=0)
    length = np.linalg.norm(delta, axis=1, keepdims=True)
    if np.min(length) < .01:
        raise ValueError('Coincident distal controls')
    direction = delta/length
    handle = np.empty_like(line)
    handle[0], handle[-1] = delta[0], delta[-1]
    handle[1:-1] = .5*(direction[:-1]+direction[1:])*np.minimum(length[:-1], length[1:])
    u = np.arange(steps)[None, :, None]/steps
    points = line[:-1, None]+delta[:, None]*u*u*(3.-2.*u)
    points += u*(1.-u)*((1.-u)*handle[:-1, None]-u*handle[1:, None])
    guide = interpolate(data, steps)
    guide[:-1, :3] = points.reshape(-1, 3)
    return guide


def _mix(a, b, t=.5):
    return {a: 1.} if a == b else {a: 1.-t, b: t}


class _Layer(Form):
    """Closed sections with smooth attachment transitions along each path."""
    def __init__(self, label):
        super().__init__(None, label, None)
        self.colour, self.slots, self.groups, self.names = [], [], {}, []

    def path(self, label, axis, stations, tissue=SINEW, ends=(.10, .80)):
        # Each control station specifies position, half-width, half-depth,
        # and either a rigid attachment or an explicit blend of neighbours.
        steps, n = 4, 16
        guide = _curve(stations, steps)
        centre = guide[:, :3]
        tangent = unit(np.gradient(centre, axis=0))
        cross = np.cross(tangent, axis)
        for j in range(len(cross)):
            if np.linalg.norm(cross[j]) < .12:
                last = cross[j-1] if j else np.eye(3)[np.argmin(abs(tangent[j]))]
                cross[j] = across(last, tangent[j])
            if j and cross[j] @ cross[j-1] < 0:
                cross[j] *= -1.
        cross = unit(cross)
        base = len(self.verts)
        self.loft(centre, np.cross(cross, tangent)*guide[:, 3:4].clip(.15),
                  cross*guide[:, 4:5].clip(.14), n)
        arc = np.r_[0., np.cumsum(np.linalg.norm(np.diff(centre, axis=0), axis=1))]
        if not np.isfinite(arc).all() or arc[-1] < 1:
            raise ValueError('Invalid distal path '+label)
        u = arc/arc[-1]
        phase = np.arange(n)[None, :]*2*np.pi/n + .42*u[:, None]
        streak = 1.+.078*np.cos(5*phase)+.047*np.cos(7*phase+u[:, None])
        if tissue in (FLESH, DEEP):
            start, stop = ends
            edge = np.minimum(u-start, stop-u)
            f = (.5 + 5.*edge[:, None] + .19*np.sin(phase*3.)).clip(0, 1)
            colour = RGB[SINEW]+(RGB[tissue]-RGB[SINEW])*f[:, :, None]
            indices = np.where(edge >= 0., tissue, SINEW)
        else:
            colour = RGB[tissue]
            indices = np.full(len(centre), tissue)
        self.slots.extend(np.repeat(indices[:-1], n))
        self.slots.extend((indices[0], indices[-1]))
        self.colour.append((colour*streak[:, :, None]).reshape(-1, 3))

        weights = [({k: 1.} if isinstance(k, str) else k) for _, _, _, k in stations]
        t = np.arange(steps)/steps
        t = t*t*(3.-2*t)
        for key in sorted(set().union(*weights)):
            w = np.array([item.get(key, 0.) for item in weights])
            segment = w[:-1, None] + np.diff(w)[:, None]*t
            values = np.r_[segment.ravel(), w[-1]]
            for i, v in enumerate(values):
                if v <= 0.:
                    continue
                a = base + i*n
                by_weight = self.groups.setdefault(key, {})
                by_weight.setdefault(round(float(v), 7), []).extend(range(a, a+n))
        self.names.append(label)

    def validate(self):
        coverage = np.zeros(len(self.verts))
        for batches in self.groups.values():
            for w, ids in batches.items():
                coverage[ids] += w
        if (not len(coverage) or not np.allclose(coverage, 1., atol=1.e-6)
                or not np.isfinite(self.verts).all() or len(self.slots) != len(self.faces)):
            raise ValueError('Invalid weighted geometry in '+self.label)


def _hand(joints, normals, suffix, sign):
    pad = _Layer('Palmar muscles'+suffix)
    web = _Layer('Interossei and lumbricals'+suffix)
    back = _Layer('Dorsal tendons and hoods'+suffix)
    palm = _Layer('Palmar tendons and pulleys'+suffix)
    cuff = _Layer('Carpal retinacula'+suffix)
    arm, hand = 'forearm'+suffix, 'hand'+suffix
    elbow, wrist = joints[arm]
    digits = ('Thumb', 'Index', 'Middle', 'Ring', 'Little')
    meta = [name+' metacarpal'+suffix for name in digits]
    roots = np.array([joints[k][1] for k in meta])
    along = unit(roots[2]-wrist)
    radial = across(roots[1]-roots[4], along)
    dorsal = sign*np.cross(radial, along)
    fore = unit(wrist-elbow)
    radius = across(roots[0]-roots[4], fore)
    back_arm = sign*np.cross(radius, fore)

    def p(x, r, d):
        return wrist+x*along+r*radial+d*dorsal

    def f(x, r, d):
        return wrist+x*fore+r*radius+d*back_arm

    def shaft(i, t):
        a, b = joints[meta[i]]
        return a+t*(b-a)

    def muscle(name, i, root, mid, tip, radii, deep=False):
        start, end = root, tip
        w, d = radii
        pad.path(name, radial, [
            (start, w*.42, d*.29, hand), (.40*start+.60*mid, w*.9, d*.87, _mix(hand, meta[i])),
            (mid, w, d, meta[i]), (.43*mid+.57*end, w*.72, d*.63, meta[i]),
            (end, w*.31, d*.20, meta[i])], DEEP if deep else FLESH)

    # Thenar and hypothenar pads sit on either side of the flexor fan.
    muscle('Opponens pollicis', 0, p(15, 11, -6), shaft(0,.37)+radial*5-dorsal*3,
           shaft(0,.90)+radial*4, (6, 4.2), True)
    muscle('Abductor pollicis brevis', 0, p(13, 9, -13), shaft(0,.36)+radial*6-dorsal*10,
           roots[0]+radial*4-dorsal*3, (8, 5.6))
    muscle('Flexor pollicis brevis', 0, p(20, 6, -11), shaft(0,.58)-radial*2-dorsal*9,
           roots[0]-radial*1-dorsal*5, (5, 4))
    muscle('Abductor digiti minimi', 4, p(17, -15, -8), shaft(4,.48)-radial*6-dorsal*7,
           roots[4]-radial*4-dorsal*2, (6, 5))
    muscle('Opponens digiti minimi', 4, p(17, -10, -7), shaft(4,.39)-dorsal*5,
           shaft(4,.86)-dorsal*3, (5, 3.6), True)
    muscle('Flexor digiti minimi brevis', 4, p(20, -10, -12), shaft(4,.52)+radial*3-dorsal*10,
           roots[4]-dorsal*5, (4, 3))
    for i, t in enumerate((.14, .83)):
        a, b = shaft(2, t)-dorsal*5, roots[0]-radial*4
        pad.path(('Oblique','Transverse')[i]+' adductor pollicis', along, [
            (a, 4, 2, meta[2]), ((a+b)/2-dorsal*4, 7, 4, _mix(meta[2],meta[0])),
            (b, 3, 1, meta[0])], DEEP)

    # Distinct muscles in the four spaces and on the three palmar faces.
    for i in range(4):
        target = (1, 2, 2, 3)[i]
        pair = _mix(meta[i], meta[i+1])
        j = 1 if target == i+1 else -1
        web.path('Dorsal interosseous '+str(i+1), radial, [
            ((shaft(i,.12)+shaft(i+1,.12))*.5, 2.1, 1.7, pair),
            ((shaft(i,.55)+shaft(i+1,.55))*.5+dorsal*2, 6.5 if i==0 else 4.7, 4.3, pair),
            ((shaft(i,.82)+shaft(i+1,.82))*.5+dorsal*3, 4, 3, pair),
            (roots[target]+radial*5*j+dorsal*1.4, 1.8, 1.2, meta[target])], DEEP)
    for i in (1, 3, 4):
        j = -1 if i==1 else 1
        web.path(digits[i]+' palmar interosseous', radial, [
            (shaft(i,.20)+j*radial*3-dorsal*2, 2, 1, meta[i]),
            (shaft(i,.60)+j*radial*5-dorsal*3, 3.2, 2.6, meta[i]),
            (roots[i]+j*radial*4-dorsal*2, 1, .7, meta[i])], DEEP)

    for i, digit in enumerate(digits):
        thumb = i==0
        base, middle, tip = (digit+' '+s+suffix for s in ('Base','Middle','Tip'))
        m = meta[i]
        # Finger roll encodes the nail-facing axis in the flexed Night grip.
        d0, d2 = normals[base], normals[tip]
        d1 = d2 if thumb else normals[middle]
        root, pip = joints[base]
        dip, end = joints[tip]
        knuckle = unit(d0+(d0 if thumb else dorsal))
        hinge = unit(d0+d1)
        last = unit(d1+d2)
        across0 = sign*unit(np.cross(unit(pip-root), d0))
        across1 = sign*unit(np.cross(unit(end-dip), d2))
        a = _mix(m, base)
        b = _mix(base, tip if thumb else middle)
        c = b if thumb else _mix(middle, tip)
        wide = 5.6 if thumb else (4.9 if i<3 else 4.4)
        lane = 14 if thumb else (2.5-i)*4.
        for extensor in (True, False):
            target = back if extensor else palm
            j = 1 if extensor else -1
            tendon = ' extensor' if extensor else ' deep flexor'
            r = 1.55 if extensor else 1.35
            q = 10.8 if extensor else 9.7
            run = [(f(-65,lane,j*14), r*1.6, 1.4, arm),
                   (f(-20,lane,j*q), r, .99, arm),
                   (f(0,lane,j*q), r, .95, _mix(arm, hand)),
                   (p(17,lane,j*9), r, 1., hand),
                   (shaft(i,.28)+j*7*dorsal, r, 1., _mix(hand,m)),
                   (shaft(i,.77)+j*6*dorsal, r*1.25, .94, m),
                   (root+j*knuckle*(wide+1), 3.7 if extensor else r, .9, a),
                   ((root+pip)*.5+j*d0*wide, r, .84, base),
                   (pip+j*hinge*wide, r, .78, b)]
            if thumb:
                run.append((dip+.23*(end-dip)+j*d2*4, r, .7, tip))
            elif extensor:
                run.append((pip+.22*(dip-pip)+d1*3.6, r, .55, middle))
            else:
                run.extend([((pip+dip)*.5-d1*3.7,r,.78,middle),
                            (dip-last*3.5,r,.72,c), (dip+.22*(end-dip)-d2*3,r,.54,tip)])
            target.path(digit+tendon, radial, run)
        if thumb:
            continue
        web.path(digit+' lumbrical', radial, [
            (shaft(i,.10)-dorsal*9, 1.6, 1.3, hand),
            (shaft(i,.48)+radial*3-dorsal*10, 3.1, 2.7, m),
            (shaft(i,.87)+radial*6-dorsal*6, 2.8, 2.2, m),
            (root+across0*6, 1.2, .7, a),
            (.7*root+.3*pip+across0*4+d0*2, .85, .5, base)], FLESH, (.07,.63))
        # Across the PIP the two extensor bands converge towards the DIP.
        # The perforated superficial flexor flanks the deeper flexor.
        palm.path(digit+' superficial flexor', radial, [
            (f(-64,lane, -18), 2.2, 1.2, arm), (f(-18,lane,-14),1.7,1.1,arm),
            (p(0,lane,-13), 1.55,1,_mix(arm,hand)), (p(17,lane,-12.5),1.55,1,hand),
            (shaft(i,.38)-dorsal*12.5,1.8,1,m), (root-knuckle*(wide+3),2.25,.87,a),
            (.77*root+.23*pip-d0*(wide+2),1.7,.68,base)])
        for side in (-1, 1):
            off, fell = across0*side, across1*side
            back.path(digit+' lateral band '+str(side), radial, [
                (root+knuckle*(wide+1)+off*2.3,1.45,.62,a),
                ((root+pip)*.5+d0*3+off*3.3,1.1,.55,base),
                (pip+hinge*2.7+off*3.8,1,.49,b),
                ((dip+pip)*.5+d1*3.5+fell*1.8,1,.46,middle),
                (dip+last*3.7+fell*.55,.72,.43,c),
                (.80*dip+.20*end+d2*3.1+fell*.55,.66,.4,tip)])
            palm.path(digit+' superficial slip '+str(side), radial, [
                (.77*root+.23*pip-d0*(wide+2)+off*.8,1,.55,base),
                ((pip+root)*.5-d0*wide+off*2.5,1,.46,base),
                (pip-hinge*3.3+off*3.4,.86,.5,b),
                (.72*pip+.28*dip-d1*2.8+off*2.5,.73,.43,middle)])
        for k, start, finish, normal, axis, owner, h in (
            ('A2', root, pip, d0, across0, base, wide+1.9),
            ('A4', pip, dip, d1, across1, middle, 5.1)):
            centre = .44*start+.56*finish
            palm.path(digit+' '+k+' pulley',unit(finish-start),[
                (centre+axis*h*np.sin(a)-normal*h*np.cos(a),2.3,.40,owner)
                for a in np.linspace(-1.45,1.45,7)], BAND)

    for j in (-1, 1):
        cuff.path('Flexor band' if j<0 else 'Extensor band', along, [
            (p(8.-5*j, 21*np.sin(t),j*(2+14*np.cos(t))), 6.6, .95, hand)
            for t in np.linspace(-1.43,1.43,11)], BAND)
    return pad, web, back, palm, cuff

def _foot(joints, suffix, sign, toes, chart):
    sole = _Layer('Superficial plantar muscles'+suffix)
    web = _Layer('Deep plantar muscles'+suffix)
    dorsum = _Layer('Dorsal muscles of foot'+suffix)
    top = _Layer('Anterior shank and extensor fan'+suffix)
    under = _Layer('Deep flexors and plantar tendons'+suffix)
    bands = _Layer('Ankle retinacula'+suffix)
    boot, shin = 'boot'+suffix, 'shin'+suffix
    ankle, toe = joints[boot]
    knee = joints[shin][0]
    fwd, side, up = foot_frame(ankle, toe)
    med = -sign*side
    high = unit(knee-ankle)
    anterior = across(np.array([1.,0.,0.]), high)
    inner = sign*np.cross(anterior, -high)*-1
    ankle_blend = _mix(shin, boot)

    def p(x, y, z):
        return ankle+x*fwd+y*med+z*up

    def shank(x, y, z):
        return ankle+x*anterior+y*inner+z*high

    # Use the Yard toe chart in the same foot frame as the landmarks.
    # The Night armature has one boot link. Its ray geometry follows it.
    points = chart[5:].reshape(5, 4, 3)*10.
    rays = [[p(*k) for k in row] for row in points]
    bases = [r[0] for r in rays]
    starts = [p(59-2*i,24-12*i,-45-i*3) for i in range(5)]
    heel = p(-31, 0, -68)

    def local(layer, name, nodes, material=FLESH, ends=(.08,.81), axis=med):
        layer.path(name, axis, [(pt,r,d,boot) for pt,r,d in nodes],material,ends)

    # Plantar layer one. Longitudinal medial arch and outer border surround
    # the broad short flexor, whose four distal slips fork around FDL.
    local(sole,'Abductor hallucis', [
        (heel+med*6,5,2), (p(-5,20,-58),8,7), (p(32,29,-55),10,8),
        (p(68,36,-61),10,7), (p(105,41,-71),6,4), (bases[0]+med*8-up*3,2,1)])
    local(sole,'Abductor digiti minimi', [
        (heel-med*6,5,2), (p(-4,-17,-65),7,6), (p(34,-28,-65),8,6),
        (p(69,-35,-68),7,5), (bases[4]-med*5-up*2,2,1)])
    local(sole,'Flexor digitorum brevis', [
        (heel,7,2.3), (p(-9,-2,-69),11,5), (p(23,-5,-69),15,7),
        (p(48,-6,-71),16,6), (p(72,-8,-74),15,3.2)], ends=(.055,.94))
    local(web,'Quadratus plantae',[
        (p(-23,-8,-60),6,3), (p(0,-7,-59),10,4), (p(27,-7,-60),10,4),
        (p(53,-4,-64),6,1.9)],DEEP)
    local(web,'Flexor digiti minimi brevis',[
        (p(44,-19,-62),3,1.4), (p(65,-24,-68),5,4),
        (p(84,-27,-73),4,3.5), (bases[4]-up*5,2,1)],DEEP)
    for j in (-1,1):
        local(web,'Flexor hallucis brevis '+str(j),[
            (p(43,13,-51),4,2), (p(67,21+4*j,-59),6,5),
            (p(94,28+5*j,-69),5,4.4), (bases[0]+med*(5*j)-up*8,3,2),
            (.80*bases[0]+.20*rays[0][1]+med*(5*j)-up*6,1.6,.95)], DEEP)
    local(web,'Oblique adductor hallucis', [
        (p(52,-16,-60),6,2), (p(73,-5,-64),8,4), (p(95,12,-69),7,4),
        (bases[0]-med*8-up*6,2,1)],DEEP)
    local(web,'Transverse adductor hallucis',[
        (bases[i]*.84+starts[i]*.16-up*7, w,d) for i,w,d in
        ((4,3,1.2),(3,4,2.1),(2,4.4,2.7),(1,4,1.9),(0,2,1))],DEEP,axis=fwd)
    for i in range(4):
        a = .5*(starts[i]+starts[i+1])
        b = .5*(bases[i]+bases[i+1])
        target = bases[1]+med*5 if i==0 else bases[i]-med*5
        local(dorsum,'Dorsal interosseous '+str(i+1),[
            (a,2.4,1.4), (.45*a+.55*b+up*2,4.4,5.8), (b+up*2,3.4,3.8),
            (target+fwd*5,1.7,1)],DEEP)
        if i:
            local(web,'Plantar interosseous '+str(i), [
                (a-up*3,1.8,.85), (.42*a+.58*b-up*4,3.1,3.8),
                (bases[i+1]+med*4-up*3,1.2,.75)],DEEP)

    # From the anterior compartment into the dorsum. Medial flexors turn
    # posterior to the malleolus, crossing under the arch before fanning.
    for i, digit in enumerate(toes):
        mtp, pip, dip, tip = rays[i]
        lane = 1.5*(i-2)
        hallux = i==0
        h = 8.9 if hallux else 6.6-.38*i
        r = 2.2 if hallux else 1.4
        y = 5. if hallux else -8.-3.4*i
        approach = p(51, 17 if hallux else 9-9*i, -26-i*3)
        top.path(digit+' long extensor', med,[
            (shank(18,y-5,204), r,2,shin),
            (shank(21,y-5,154), 3.7 if hallux else 2.6,4.3,shin),
            (shank(23,y-2,91), r*1.3,2.6,shin),
            (shank(24,y,39),r,1.3,shin),
            (shank(25,y,4),r,1.,ankle_blend),
            (p(34,y,-17),r,1.,boot),
            (approach,r,1.,boot),
            (.46*approach+.54*mtp+up*5,r,1.,boot),
            (mtp+up*h,r*1.45,.92,boot),
            (pip+up*(h*.9),r,.83,boot)]
            + ([] if hallux else [(dip+up*h*.8,1.22,.76,boot)])
            + [(.70*dip+.30*tip+up*h*.64,r,.68,boot)], FLESH,(.045,.29))
        if i<4:
            # The short extensor has slips for the first four rays.
            local(dorsum,digit+' short extensor', [
                (p(13,-19,-30-i*2), 3.5,1.4), (p(36,-11-i*4,-22-i*3),5.3,4.5),
                (p(63,10-i*10,-31-i*3),5,3.2), (mtp+up*h-med*4,1.65,.94),
                (.73*mtp+.27*pip+up*(h*.79),1,.68)], ends=(.08,.56))

        foot_lane = 17 if hallux else 4-5*i
        slide = p(51,foot_lane,-63-i*.8)
        under.path(digit+' long flexor',med,[
            (shank(-19 if hallux else -12, -10 if hallux else 14,205),r*2,2,shin),
            (shank(-20 if hallux else -14,-9 if hallux else 16+lane,141),r*3,3.7,shin),
            (shank(-22,5 if hallux else 16+lane,80),r*1.85,2.6,shin),
            (shank(-23,12 if hallux else 19+lane,29),r,1.3,shin),
            (p(-16,14 if hallux else 21+lane,-7),r,1.1,ankle_blend),
            (p(-2,15 if hallux else 23+lane,-36),r,1.1,boot),
            (p(21,12 if hallux else 13+lane,-56),r,1.1,boot),
            (slide,r,.93,boot),
            (.53*slide+.47*mtp-up*4,r,.95,boot),
            (mtp-up*(h+1),r,.96,boot), (pip-up*h*.9,r,.85,boot)]
            + ([] if hallux else [(dip-up*h*.8,r,.72,boot)])
            + [(.77*dip+.23*tip-up*h*.66,r,.61,boot)], DEEP,(.07,.27))
        if hallux:
            continue
        local(web, digit+' lumbrical', [
            (slide+med*2,1.45,.95), (.65*slide+.35*mtp+med*5-up*2,3.5,2.75),
            (.23*slide+.77*mtp+med*6-up*3,2.8,2.1), (mtp+med*6,1.4,.87),
            (.72*mtp+.28*pip+med*3+up*3,.95,.67)],ends=(.06,.63))
        fork = .79*mtp+.21*pip-up*(h+2)
        local(sole,digit+' short flexor', [
            (p(53,8-6*i,-71),4,2.5), (p(74,15-9*i,-75),3.6,2),
            (mtp-up*(h+3),2.3,1.2), (fork,1.7,.83)], ends=(0,.30))
        for j in (-1,1):
            local(sole,digit+' split tendon '+str(j),[
                (fork+med*j,.91,.6), ((mtp+pip)*.5+med*(j*2.5)-up*h,1,.62),
                (pip+med*(j*3)-up*3,.84,.54),
                (.7*pip+.3*dip+med*(j*2.2)-up*2,.72,.51)], SINEW)

    bands.path('Superior extensor retinaculum', high, [
        (shank(2+25*np.cos(t),29*np.sin(t),28+3*np.sin(t)),7,.87,shin)
        for t in np.linspace(-1.54,1.54,12)], BAND)
    for name, path, axis in (
        ('Inferior extensor stem', [(7,-29,-32),(19,-28,-18),(30,-17,-11)],up),
        ('Superior arm', [(30,-17,-11),(32,0,-4),(22,21,3),(6,27,5)],up),
        ('Inferior arm', [(30,-17,-11),(42,-2,-16),(48,16,-20),(47,28,-36)],fwd),
        ('Flexor retinaculum', [(3,25,6),(-10,28,-12),(-19,26,-26),(-28,18,-46)],fwd),
        ('Fibular retinaculum', [(1,-29,3),(-9,-31,-11),(-19,-27,-24),(-28,-16,-39)],fwd)):
        bands.path(name,axis,[(p(*q),5.2,.87,ankle_blend if q[2] > -9 else boot)
                              for q in path],BAND)
    return sole, web, dorsum, top, under, bands

def build(rig, origin, basis):
    """Create study-only meshes in rig space. The original Night file stays untouched."""
    import bpy
    import nell_fibre_display
    from nell_yard_feet import TOES, joints as toe_chart

    bones = rig.data.bones
    pivot, frame = np.array(origin), np.array(basis)
    joints = {b.name: (np.asarray([b.head_local, b.tail_local])-pivot) @ frame*1000
              for b in bones}
    normals = {b.name: np.asarray(b.matrix_local.to_3x3())[:, 2] @ frame for b in bones}
    panels = []
    for suffix, sign in SIDES:
        panels.extend(_hand(joints, normals, suffix, sign))
        panels.extend(_foot(joints, suffix, sign, TOES, toe_chart()))

    for part in panels:
        part.validate()
        for name in part.groups:
            # In the copied study these five helper links also deform the
            # interossei and digit tendon guides when the palm cups.
            if ' metacarpal.' in name:
                bones[name].use_deform = True
            if not bones[name].use_deform:
                raise ValueError('Missing distal deformation link '+name)

    collection = bpy.data.collections.new('05 · Hands and feet')
    bpy.context.scene.collection.children.link(collection)
    palette = []
    for name, rgb in zip(('Intrinsic fibres', 'Deep fibres', 'Tendons', 'Retinacula'), RGB):
        mat = bpy.data.materials.new('Distal · '+name)
        mat.diffuse_color = (*rgb, 1.)
        mat.roughness = .57
        palette.append(mat)
    for part in panels:
        mesh = bpy.data.meshes.new(part.label)
        xyz = np.asarray(part.verts) @ frame.T*.001+pivot
        mesh.from_pydata(xyz.tolist(), [], part.faces)
        for mat in palette:
            mesh.materials.append(mat)
        mesh.polygons.foreach_set('material_index', np.array(part.slots, dtype=np.int32))
        mesh.polygons.foreach_set('use_smooth', np.ones(len(part.faces), dtype=bool))
        mesh.update()
        if mesh.validate():
            raise ValueError('Invalid distal topology '+part.label)
        nell_fibre_display.assign(mesh, np.concatenate(part.colour))
        obj = bpy.data.objects.new(part.label, mesh)
        collection.objects.link(obj)
        obj.parent = rig
        for name, batches in part.groups.items():
            group = obj.vertex_groups.new(name=name)
            for weight, vertices in batches.items():
                group.add(vertices, weight, 'REPLACE')
        deform = obj.modifiers.new('Distal attachments', 'ARMATURE')
        deform.object = rig
        deform.use_deform_preserve_volume = True
        obj['distributed'] = True
        obj['anatomical_paths'] = ', '.join(part.names)
    return collection
