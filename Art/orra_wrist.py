"""Oblique distal forearm section for the two suspended wrists.

The carpal chart is in Blender cm before the placement scale. X increases
toward the palm, Y to the little finger, Z toward the fingertips. Both the
continuous bed and the buried tendon roots use that same chart.
"""

import numpy as np


def ramp(x, a, b):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


def fall(x, scale):
    return np.exp(-(x/scale)**2)


def blend(a, b, w):
    return a + (np.asarray(b)-a)*np.clip(w,0.,1.)[:,None]


def field(x, y, salt):
    """Smooth irregular value field with a fixed seed, no band harmonics."""
    i, j = np.floor(x), np.floor(y)
    u, v = ramp(x-i,0.,1.), ramp(y-j,0.,1.)

    def corner(s, t):
        h = (i+s).astype(np.int64).astype(np.uint32)*0x9e3779b1 ^ (j+t).astype(np.int64).astype(np.uint32)*0x85ebca77 ^ salt
        h ^= h >> 16
        h *= np.uint32(0x7feb352d)
        h ^= h >> 15
        h *= np.uint32(0x846ca68b)
        h ^= h >> 16
        return h.astype(np.float64)*(2./4294967296.)-1.

    return (1.-v)*((1.-u)*corner(0,0)+u*corner(1,0)) + v*((1.-u)*corner(0,1)+u*corner(1,1))


def cross_section(n, x, y):
    # A thin, continuous bed spans the gap between the bones. Recess the
    # interosseous plane and the flexor compartment instead of exposing a
    # uniform muscular slab. Unequal extension makes the breaks independent.
    warp = field(.214*x,.158*y,417+n)
    grain = field(.93*x+.17*warp,.78*y,71+n)
    pulp = field(.53*y,.17*x+.075*y,343+n)
    s = x-3.1-.13*(y-61.)
    deep = fall(s+2.1,4.4)*fall(y-61.7,6.4)
    pocket = fall(x-12.+warp,4.5)*fall(y-59.,10.7)
    z = 11.72 + .059*(y-59.) + 2.59*deep + 1.51*pocket + .93*warp + .42*pulp + .142*grain
    wet = np.clip(.79+.125*pulp+.193*deep-.109*grain,.36,1.)
    dye = np.outer(1.-.47*deep-.23*pocket+.28*warp+.14*pulp+.121*grain, [.115,.024,.025])
    mineral = np.zeros_like(x)
    marrow = np.zeros_like(x)

    # Distal radius, then ulna. One flattened, near trapezoidal, with a
    # dorsal flare and an ulnar notch. The other more nearly round. Break
    # planes leave one end short and the opposite cortex partially crushed.
    bones = ([(1.86,52.81,7.68,9.12,-.11,6.92), (1.21,68.72,5.31,5.71,.19,5.48)]
             if n else [(2.05,53.25,7.48,9.23,.16,4.28), (.32,68.96,5.28,5.61,-.12,10.56)])
    for k,(cx,cy,rx,ry,lean,level) in enumerate(bones):
        v = (y-cy)/ry
        u = (x-cx+lean*(y-cy))/rx
        if k:
            r = np.sqrt((u+.032*v)**2+(v-.071*u*u)**2)
            missing = ramp(v+.77*u+.17*warp,.46,1.15)*ramp(u,-.7,.2)
        else:
            notch = fall(u+.13,.49)*ramp(v,.23,.92)
            a = (u-.14*v*v)*(1.-.23*v)
            b = v+.166*notch+.092*u-.075*u*u
            r = (abs(a)**2.83+abs(b)**2.83)**(1./2.83)
            missing = ramp(.72*v-(1.-2.*n)*u+.23*warp,.59,1.23)*ramp(v,-.27,.16)
        # Neither bone is sawn square. An oblique split runs off the
        # cortical wall into the more recessed cancellous face.
        r += r*(.061*warp+.043*grain+.048*pulp)
        loss = ramp(((-1)**(k+n))*u-.62*v+.29*warp+.13*grain,.24,1.14)
        r += .27*loss
        split = (v+.38*u+.066*warp if n == k else u-.14*v-.48+.046*pulp)
        fault = ramp(split,-.068,.046)
        tooth = ramp(r,.63,.93)*missing
        outline = r+.24*tooth+.061*fault
        mask = ramp(outline,1.106,.852)
        plate = ramp(outline-.048*warp+.076*grain,.607,.881)
        scar = fall(split,.036)*ramp(r,.22,.68)
        # The trabeculae are an interconnected web, eroded unevenly. No
        # grid of drilled black holes. Separate levels survive minification.
        broad = field(.69*x+.15*pulp,.571*y+.09*warp,801+n)
        fine = field(1.71*x+.27*grain,1.56*y+.18*warp,93+n)
        net = 1.-ramp(abs(broad+.31*fine),.033,.283)
        gap = np.clip(.69-.51*net+.22*grain-.119*fine+.23*scar,.06,1.)
        void = gap*(1.-.94*plate)
        face = (level+(1.12 if n else -1.32)*u-(1.74 if n == k else -.89)*v
                + 1.57*fault + 2.1*tooth + .72*void+.88*scar+.226*grain+.28*warp
                + 2.39*loss -.73*plate)
        if k == 0:
            face -= 1.77*fall(v-.47+.12*warp,.29)*ramp(u,-.42,.82)
        face += .85*fall(u+.12*v+.24*warp,.19)*ramp(v,-.21,.73)
        # A chipped wall catches reflected red from the adjacent bed.
        z += (face-z)*mask
        mineral = np.maximum(mineral,mask*(.50+.48*plate+.22*net)*(1.-.55*scar))
        marrow = np.maximum(marrow,mask*void)
        stain = ramp(mask,1.,.28)+.61*tooth+.85*scar+.61*loss+.27*plate*ramp(grain,-.29,.64)
        ivory = np.outer(.89+.16*warp+.094*grain, [.482,.346,.219])
        trabeculae = np.outer(.79+.42*net+.184*pulp,[.415,.219,.119])
        core = blend(trabeculae,(.089,.024,.017),.83*void+.59*scar)
        bone = blend(core,ivory,plate)
        dye = blend(dye,blend(bone,(.157,.042,.025),stain),mask)
        wet += mask*(.36+.58*void+.21*stain-wet)

    # Pronator and retracting borders. Vary the fibre direction per
    # compartment. Small connective partitions occur only at boundaries.
    if n:
        beds = [(9.5,58.1,3.46,9.6,-.17,6.32,(.173,.037,.027)),
                (15.2,69.1,5.1,7.9,.36,5.7,(.212,.046,.029)),
                (15.6,48.8,3.7,6.2,-.53,7.5,(.181,.033,.033)),
                (-6.8,62.2,3.82,5.7,-.34,7.7,(.157,.033,.03)),
                (-1.7,76.2,4.3,3.,.23,8.2,(.233,.061,.047)),
                (-3.46,46.48,4.4,6.74,-.49,5.72,(.198,.039,.029)),
                (4.28,74.56,5.41,5.97,-.71,7.34,(.161,.029,.019)),
                (-2.06,61.81,3.76,6.7,-.86,8.2,(.139,.021,.022))]
    else:
        beds = [(9.1,59.7,3.5,9.,.23,6.79,(.181,.031,.023)),
                (13.5,47.4,4.13,6.7,-.21,4.16,(.217,.052,.039)),
                (13.9,72.4,4.63,6.6,.41,6.9,(.169,.033,.034)),
                (-6.1,63.5,3.36,5.92,.25,8.07,(.157,.033,.031)),
                (2.8,76.5,5.98,3.,.19,5.22,(.221,.048,.028)),
                (-1.89,72.6,6.91,5.8,.49,7.34,(.162,.033,.024)),
                (6.06,64.59,6.23,3.8,-.58,5.69,(.216,.052,.043)),
                (6.76,46.41,4.83,6.9,.27,5.73,(.183,.032,.026))]
    for k,(cx,cy,rx,ry,lean,level,pigment) in enumerate(beds):
        v = (y-cy)/ry
        u = (x-cx+lean*(y-cy)+.87*v*v+.52*warp)/rx
        fibre = field(1.57*u*rx,.185*ry*v,373+k)
        r = np.sqrt(u*u+v*v)+.066*grain+.105*warp+.037*fibre
        split = fall((u-.33*v+.058*pulp-.24*(-1)**k),.088)*fall(v+.36,.69)
        rim = fall(r-.79,.115)*ramp(pulp-.4*u,-.36,.59)
        face = (level+((k%3)-.79)*v + .85*u + .74*r*r + .72*warp + .36*pulp
                +.182*fibre + 1.37*split + .122*grain)
        seat = ramp(r,1.18,.69)*ramp(z-face+.59,.02,1.06)
        z += seat*(face-z)
        tone = np.outer(1.+.16*fibre+.21*pulp-.52*split+.097*grain, pigment)
        tone = blend(tone,(.399,.189,.102),.74*rim+.23*ramp(fibre,.41,.94))
        dye = blend(dye,tone,seat)
        mineral *= 1.-seat
        marrow *= 1.-seat
        wet += seat*(.71+.11*split+.175*pulp-.21*rim-wet)
    # Soft septa wind around tendons. Slightly contrasting fibre edges
    # still read in the shadow of the overhanging skin.
    fine = field(1.05*x+.21*warp,1.14*y-.28*warp,1391+n)
    separation = field(.41*x+.22*grain,.29*y+.24*warp,151+n)+.27*fine
    fascia = fall(separation,.09)*ramp(pulp+.6*grain,-.19,.39)
    elastic = 1.-ramp(mineral,.05,.35)
    z += elastic*(.24*grain-.26*fascia+.126*fine)
    dye = blend(dye,(.306,.127,.064),elastic*.41*fascia)
    dye *= 1.+np.outer(fine*elastic,[.126,.145,.123])
    return z, dye, np.clip(wet,.23,1.), np.clip(mineral,0.,1.), marrow


# 348 is the sheath, 356 a tendon, 357 a vessel, 358 a fat lobule,
# 359 a short muscle slip. Sweep closed, separately bound volumes into
# the BVH of the bed. Only free tissue can travel under flexion.
def bundles(n, height, emit):
    rng = np.random.default_rng(1781+731*n)
    fibril = np.random.default_rng(177+n)

    def cord(name, tag, curve, widths, coat, radius=.61, motor=0, ends=None):
        # Thin divided fascicles and branches follow a local curve around
        # the compartment. Transport the frame, never project a flat strip.
        roll = fibril.uniform(0.,6.28)
        controls = np.asarray(curve)
        steps, sides = 25, 10
        u = np.linspace(0.,1.,steps)[:,None]
        v = 1.-u
        line = (v**3*controls[0]+3*v*v*u*controls[1]+3*v*u*u*controls[2]+u**3*controls[3])
        if ends is None:
            # Both ends return to the actual section, even when it slopes.
            depths = np.array([height(*site[:2]) for site in line])
            track = np.convolve(np.pad(depths,(2,2),mode="edge"),[.12,.22,.32,.22,.12],mode='valid')
            line[:,2] += track
            line[0,2] = depths[0]+.69
            line[-1,2] = depths[-1]+.69
            free = ramp(np.minimum(u,1.-u),.07,.41).ravel()
        else:
            free = np.interp(u.ravel(),[0.,.43,.86,1.],ends)
        tangent = np.gradient(line,axis=0)
        tangent /= np.linalg.norm(tangent,axis=1)[:,None]
        phi = np.arange(sides)*2.*np.pi/sides
        tangent0 = tangent[0]
        frame = np.eye(3)[np.argmin(np.abs(tangent0))]
        verts, faces, tone = [],[],[]
        colour = np.asarray(coat)
        width = np.interp(u.ravel(), [0.,.36,.81,1.],widths)
        for j,(t,loc) in enumerate(zip(tangent,line)):
            frame -= t*np.dot(t,frame)
            frame /= np.linalg.norm(frame)
            across = np.cross(t,frame)
            twist=.39*u[j,0]+.15*roll
            r = width[j]*(1.+.071*np.cos(phi*3.+u[j,0]+roll))
            points = loc + np.outer(r*np.cos(phi+twist),frame)+np.outer(r*radius*np.sin(phi+twist),across)
            verts.extend(points)
            tone.extend(np.outer(.74+.23*free[j]+.097*np.cos(phi*2.-twist)+.081*fibril.uniform(-1.,1.,sides),colour))
            if j:
                for k in range(sides):
                    a,b=j*sides+k,j*sides+(k+1)%sides
                    faces.append((a-sides,b-sides,b,a))
        for j in (0,steps-1):
            pole=len(verts)
            verts.append(line[j]+tangent[j]*(.041 if j else -.041))
            tone.append(.82*colour)
            for k in range(sides):
                a,b=j*sides+k,j*sides+(k+1)%sides
                faces.append((b,a,pole) if j else (a,b,pole))
        emit(name,verts,faces,tone,tag,np.r_[np.repeat(free,sides),free[0],free[-1]],motor)

    def slip(name, tag, origin, drift, rise, width, tilt, pigment, crush=.74, hook=0., lumen=0., motor=0):
        x, y = origin
        dx, dy = drift
        root = height(x,y)
        # Irregular elliptical cross sections, eased at the buried end.
        # The last rings on vessels turn back into a recessed dark lumen.
        m = 24 if lumen else 20
        t = np.arange(m)*2.*np.pi/m
        twist, skive = rng.uniform(-.32,.32,2)
        roll = rng.uniform(0.,6.28)
        core = rng.uniform(.17,.42)
        rag = rng.uniform(-.16,.16,m)
        rag = (np.roll(rag,1)+rag+np.roll(rag,-1))/3.
        edge = (.27*np.cos(t+roll)+.091*np.sin(3.*t-roll)+rag
                + .081*np.cos(5.*t+roll)) * (.39 if tag==358 else 1.)
        shoulder = (.68 if tag==358 else .38 if tag==359 else .33+abs(skive) if tag==356 else .21)
        if tag==356:
            edge += .37*np.sin(roll+t)+.14*np.sin(t*4.+tilt)+.21*rag
            width *= .86
            crush *= .84
        rings = [(u, 1.-.32*(1.-u)**5-shoulder*u**4, 0., 0.) for u in np.linspace(0.,1.,15)]
        if lumen:
            rings += [(1.,.77,-.047,.12),(1.,lumen+.06,-.072,.28),
                      (1.,lumen,.013,.67),(1.,lumen*.86,.34,.92),
                      (1.,lumen*.76,.87,.98),(1.,lumen*.37,1.32,1.)]
        else:
            end = 1.-shoulder
            rings += [(1.,end*.89,-.086,.08),(1.,end*.62,-.13,.16),
                      (1.,end*.26,-.157,.23)]
        verts, faces, colour, free = [], [], [], []
        anchor = max(1.84,.93*width)
        if root + anchor > 21. or root < 0.:
            raise ValueError((name,"unseated wrist root",x,y,root))
        for j,(u,r,depth,inside) in enumerate(rings):
            curve = u*u*(2.-u)
            pullback = max(u-.48,0.)**2
            if tag in (356,348):
                curve = curve + pullback*(1.4*np.cos(roll))
            if tag == 358:
                curve *= .79
            phi = tilt+twist*u+.084*np.sin(4.*u+roll)
            # Offset of the centreline, then local rotation and eccentricity.
            centre_x = x+dx*curve + hook*np.sin(u*np.pi)
            centre_y = y+dy*curve + skive*np.sin(u*np.pi)
            centre_z = root+anchor-u*(anchor+rise)+width*depth
            shell = r*(1.+.083*np.cos(3.*t+roll+u)+rag+.033*np.sin(5.*t+roll+2.*u))
            first = width*shell*np.cos(t)
            second = width*shell*crush*np.sin(t)*(1.+.13*np.cos(t+u))
            if tag in (356,359,348):
                second += .22*width*shell*u*(np.cos(t+roll)**2-.51)
                first += (.14*width*u*np.sin(3.*t+roll)+.12*width*rag)*shell
            px = centre_x+first*np.cos(phi)-second*np.sin(phi)
            py = centre_y+first*np.sin(phi)+second*np.cos(phi)
            pz = centre_z + width*u**3*edge*(1.-inside*.71)*min(1., r*2.6)
            pts = np.stack((px,py,pz),axis=1)
            # Connective film at the seat. Keep the recessed rim dark.
            collagen = np.clip(.89+.063*np.cos(t-roll+u)+.46*rag+.046*np.sin(7.*t+roll+u*1.2),.4,1.28)
            axial = (.57+.56*ramp(u,.08,.69)-core*ramp(u,.88,1.))*(1.-.953*inside)
            tones = np.outer(collagen*axial,pigment)
            if tag in (348,356):
                pigment_seat = (.159,.048,.023) if tag == 356 else (.136,.026,.031)
                tones = blend(tones,pigment_seat,
                              np.clip(1.1-.93*u+.17*np.sin(t+roll)+rag,0.,1.))
            elif tag == 357:
                tones = blend(tones,(.294,.085,.053),np.full(m, .46*fall(inside-.16,.17)*u**4))
            verts.extend(pts)
            colour.extend(tones)
            free.extend([float(ramp(u,.31,1.))]*m)
            if j:
                for k in range(m):
                    a = j*m+k
                    b = j*m+(k+1)%m
                    faces.append((a-m,b-m,b,a))
        for j in [0, len(rings)-1]:
            start = j*m
            pole = len(verts)
            point = np.mean(verts[start:start+m],axis=0)
            if j:
                point[2] += (.13 if lumen else -.038)*width
            verts.append(point)
            colour.append(np.mean(colour[start:start+m],axis=0))
            free.append(float(bool(j)))
            for k in range(m):
                a,b = start+k,start+(k+1)%m
                faces.append((b,a,pole) if j else (a,b,pole))
        emit(name,verts,faces,colour,tag,np.array(free),motor)
        # A few ruptured bundles separate within a shared sleeve. Track
        # points are taken from the actual ring. The split roots stay
        # buried and the arcing free tips share that tendon's ray.
        if tag == 356 and (rise>2.18 or (n and motor==3)):
            start = np.asarray(verts[8*m:9*m])
            attach = start.mean(axis=0)
            lip = np.asarray(verts[14*m:15*m])
            edge = lip.mean(axis=0)
            count = int(fibril.integers(2,5))
            for f in range(count):
                sector = (f*3+motor*7+3*n)%m
                a = .63*attach+.37*start[sector]
                b = .36*attach+.64*lip[sector]
                c = lip[sector]+np.array([.08*dx,-.071*dy,-.12])
                e = c+.42*(c-edge)+np.array([-.17+.38*fibril.random(),
                        -.28+.65*fibril.random(),-.17-.61*fibril.random()])
                c[2] -= .17+.19*fibril.random()
                c[1] += .27*np.sin(f+roll)
                radius = width*fibril.uniform(.067,.19)
                cord(f"{name} divided slip {f}",356,[a,b,c,e],
                     [1.12*radius,radius,.64*radius,radius*.14],
                     np.array(pigment)*fibril.uniform(.74,1.13),.81,motor,
                     [float(free[8*m]),float(free[12*m]),1.,1.])
        if tag == 357 and width>.9:
            # Small branching adventitial vessel rejoins the cut sheath.
            base = np.asarray(verts[11*m:12*m])
            left = base.mean(axis=0)
            sector = int(fibril.integers(0,m))
            e = base[sector]
            direction = e-left
            a = left+.73*direction
            c = e+direction*1.42+np.array([.61,-.59,.024])
            b = e+direction*.78-np.array([.27,-.18,.58])
            d = e+direction*2.74+np.array([.12,-1.21,0.])
            height_at_d=height(*d[:2])
            d[2]=height_at_d+.74
            c[2]=min(c[2],height_at_d-.25)
            cord(f"{name} returning fork",357,[a,b,c,d],[.31,.227,.14,.09],
                 (.163,.036,.029),.68,0,[float(free[11*m]),.46,.224,0.])


    # FPL and the two offset rows sharing the flexor recess. Individual
    # excursion follows that finger's proximal flexion. Leave a deep gap
    # between the two irregular banks. A torn slip drapes over the edge.
    flexors = [(10.26,49.98, 1.14,-1.16, 2.65,1.29, .68,4),
               (12.44,54.82,-.58, .72, 3.31,1.41,1.11,0),
               (11.92,58.17,-1.69,-.21,4.52,1.17,.93,1),
               (11.55,61.81,-.25,.94,2.17,1.33,1.23,2),
               (11.66,64.68,-.83,.85,1.67,.97,1.26,3),
               (15.19,54.16,-1.25,-1.13, 4.87,1.23,.79,0),
               (15.61,57.79,-.61, .47, 2.45,1.52,1.12,1),
               (14.66,60.17, 1.15, .55, 3.8,1.26,1.49,2),
               (14.93,63.63,.94,-.82,2.19,1.12,1.22,3)]
    for i,(x,y,dx,dy,rise,width,tilt,ray) in enumerate(flexors):
        key = "Pollicis longus" if i==0 else ("Profundus" if i<5 else "Superficialis")
        length = rise+(rng.uniform(-.64,.91) if n else rng.uniform(-.7,.9))
        if (not n and i in (1,3,6)) or (n and i in (0,2,4,6)):
            length *= .44
        elif n and i in (3,7):
            dx -= 1.62
            dy += 1.53
            length += 1.28
        slip(f"{key} {ray}",356,(x,y),(dx*(1. if n else -.58),dy),length,
             width,tilt,(.488,.36,.246) if (n+i)%3 else (.393,.236,.15),
             crush=.61+.18*rng.random(),hook=.39*(-1.)**i,motor=ray)
    # The smaller extensor slips sit deep in the grooves on the back
    # of the bones. One trailing piece has buckled back on itself.
    ext = [(-4.33,46.91,1.13,1.2,4),(-6.91,51.12,2.18,1.46,4),
           (-7.61,54.84,3.14,.84,0),(-7.24,56.96,2.43,.91,1),
           (-7.41,59.07,1.35,.88,2),(-7.68,61.22,1.73,.67,3),
           (-6.79,68.01,3.21,1.09,3),(-4.01,73.21,1.81,1.27,3)]
    for i,(x,y,rise,width,ray) in enumerate(ext):
        roll = (i==6 and not n) or (i==1 and n)
        slip(f"Dorsal compartment {i}",356,(x,y),
             (2.44 if roll else rng.uniform(-.48,1.22),rng.uniform(-1.18,1.44)),
             rise*(1.06 if roll else .78)+.53*roll,width,1.23-.48*(i==0),(.407,.239,.166),
             crush=.61,hook=-1.32 if roll else .24,motor=ray)
    # A few short amber lobules under the dermis. Keep them in recesses
    # rather than ringing the entire wound with a necklace of beads.
    for j,(x,y) in enumerate([(9.1,43.56),(14.12,74.31),(-6.73,65.32)]):
        for i in range(4-j):
            angle=i*2.241+n
            ox,oy=(1.27*np.cos(angle),1.38*np.sin(angle))
            slip(f"Adipose island {j} lobule {i}",358,(x+ox,y+oy),(-.38*ox,-.46*oy),
                 rng.uniform(.42,1.44),rng.uniform(.81,1.37),angle,
                 (.331,.143,.053) if i%2 else (.274,.092,.043),crush=.86)
    # Folded fascia and short slips overlap the flexor bed, distinct
    # from the unbroken muscle remaining behind the pair of bones.
    for i,(x,y,dx,dy,rise,width,tilt) in enumerate([
            (7.9,61.3, -.92,1.8,2.92,2.89,.89),
            (17.5,70.1, -.32,-1.34,1.9,3.15,1.17),
            (14.1,48., -.49,1.74,2.11,2.75,.87),
            (-5.52,62.8,.78,-.52,2.1,2.18,1.39)]):
        slip(f"Retracted compartment {i}",359,(x,y),(dx,dy),rise*(1. if n else .62),width,
             tilt,(.232,.042,.033),crush=.48,hook=.61)
        if (i+n)%2 == 0:
            slip(f"Perimysial return {i}",348,(x+1.34,y-.39),(dx-.59,dy-.22),rise+.39,
                 .77*width,tilt,(.302,.123,.079),crush=.24,hook=.83)
    # Paired vessels are much smaller than the musculotendinous mass.
    # Wider, compressed return and a smaller, more open, warmer lumen.
    for j,(x,y) in enumerate([(11.51,45.38),(11.47,70.97)]):
        u = 1 if j else -1
        sign = (1 if n else -1)*u
        slip(f"Volar artery {j}",357,(x,y),(.46*sign,-.68*u),
             2.83 if sign>0 else 1.37,1.018,.63*u,(.226,.052,.031),.78,
             hook=.47*sign,lumen=.52)
        slip(f"Deep venous return {j}",357,(x-1.96,y+.59*u),(-.48*sign,.89*u),
             1.62 if sign>0 else 3.14,1.25,1.21*u,(.084,.029,.039),.46,
             hook=-.62*sign,lumen=.61)
        slip(f"Returning branch {j}",357,(x-3.71,y+1.28*u),(1.41,.27*u),
             .94,.55,1.32,(.11,.026,.027),.61,hook=.35,lumen=.41)


    # Small vessels over the exposed fascial plane. The wider returns
    # stay below the rolled dermal rim. Each route has a different bed.
    trunks = [
        [(7.78,44.4,.45),(7.26,47.11,-2.77),(9.32,50.6,-.73),(13.02,52.8,.71)],
        [(10.36,67.62,.38),(8.73,66.5,-1.49),(7.94,65.27,-2.2),(8.84,61.93,.6)],
        [(-6.79,62.4,.8),(-4.12,64.76,-1.4),(-4.68,64.87,-2.34),(-6.71,70.7,.74)],
        [(3.66,73.2,.71),(5.12,70.8,-1.42),(5.98,71.5,-1.27),(8.65,70.,.73)]]
    for j,course in enumerate(trunks):
        line = np.array(course)
        line[1:3,0] += (n-.5)*1.41
        cord(f"Carpal vascular bed {j}",357,line,[.32,.43,.285,.17],
             (.186,.031,.021) if (j+n)%2 else (.083,.022,.033),.73)
        fork=line.copy()
        fork[1] += np.array([-.47,.76,.32])
        fork[2] += np.array([1.6,-.86,.53])
        fork[-1] += np.array([2.2,-1.77,0.])
        cord(f"Carpal tributary {j}",357,fork,[.18,.201,.14,.07],(.164,.028,.031),.76)
    # Connective tissue grounded on either side of the narrow interosseous
    # gap. Separate from the load-bearing flexor tips.
    strand = ([(-4.07,60.84,.42),(-2.53,58.1,-.96),(.74,61.46,-1.49),(2.88,64.4,.73)]
              if n else [(-3.4,61.63,.31),(-1.43,63.52,-1.14),(1.94,64.76,-1.21),(5.76,62.11,.9)])
    cord("Interosseous strand",348,strand,
         [.27,.21,.086,.122],(.293,.143,.086),.61)
