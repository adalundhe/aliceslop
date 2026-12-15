"""London plane leaf, torn distal lobe and split flag tip in cm, Z up.

The underside is real geometry. Each stock is watertight across the
colour seams and centred on the dry tissue. No full-size collision proxy.
"""
from math import sin, cos, radians, fsum
from collections import defaultdict

# Distinct standardSurface slots remain independently editable in Maya.
FINISH = {}
for group, colours in enumerate((
        ((.287,.272,.039),(.309,.281,.040),(.165,.116,.019),(.427,.358,.111),(.241,.196,.044)),
        ((.163,.091,.028),(.179,.093,.034),(.079,.037,.012),(.255,.151,.071),(.123,.071,.024)),
        ((.104,.079,.028),(.156,.119,.049),(.089,.045,.022),(.249,.169,.068),(.054,.033,.012))), 1):
    for section, colour in zip(("Blade","Flank","Rim","Vein","Back"),colours):
        FINISH["Blade%d%s" % (group,section)] = (40,colour,.51 if section=="Vein" else .69,0.,group)


def component(group, points, faces, output):
    # Faces are the upper lamina in counterclockwise plan order. The local
    # thickness is in the Z direction. Matching perimeter strips finish
    # the butt, torn edge and petiole as a single closed two-sided piece.
    total = 0.
    moment = [0.]*3
    border = {}
    for colour, tri in faces:
        a,b,c = (points[i] for i in tri)
        area = ((b[0]-a[0])*(c[1]-a[1]) - (c[0]-a[0])*(b[1]-a[1]))*.5
        if area <= 1.e-6:
            raise ValueError((group,colour,area,tri,a,b,c))
        total += area
        for axis in range(3):
            moment[axis] += area*(a[axis]+b[axis]+c[axis])/3.
        for i,j in zip(tri,tri[1:]+tri[:1]):
            if (j,i) in border:
                del border[j,i]
            elif (i,j) in border:
                raise ValueError("Repeated directed edge")
            else:
                border[i,j]=1
    centre = tuple(v/total for v in moment)
    coords = [(x-centre[0],y-centre[1],z-centre[2]+side*t*.5)
              for side in (1,-1) for x,y,z,t in points]
    n = len(points)
    front = list(faces)
    back = [("Back",tuple(k+n for k in reversed(f))) for _,f in front]
    edge = [("Rim",(i,i+n,j+n,j)) for i,j in border]
    slots = defaultdict(dict)
    for name,face in front + back + edge:
        part = "Blade%d%s"%(group,name)
        indices = slots[part]
        vertices,polygons = output.setdefault(part,([],[]))
        for i in face:
            if i not in indices:
                indices[i]=len(vertices)
                vertices.append(coords[i])
        polygons.append(tuple(indices[i] for i in face))


def plane(group, far, out):
    # Polar construction about the petiole insertion, running from the
    # lower right tooth to the left. Five major veins and their sinuses.
    # The smaller piece has lost four lobes, its basal fibres and stalk.
    whole = group == 1
    if whole:
        # A broad lamina with three long lobes and two basal returns.
        # Angles measured from the main vein of this invented specimen.
        outline = [
            (-178.85,6.37),(-160,.32),(-145,.46),(-126,.78),(-111,1.71),
            (-102,2.58),(-99,4.26),(-97,6.4),(-95,8.03),(-94,9.90),
            (-89,8.94),(-86,8.67),(-82,8.69),(-75,10.54),(-72,9.97),
            (-70,10.08),(-67,11.70),(-65,11.32),(-61,12.17),(-58,13.84),
            (-53,15.53),(-50,13.68),(-46,11.99),(-42,10.45),(-39,9.82),
            (-36,9.57),(-34,9.60),(-31,10.64),(-29,9.65),(-25,9.26),
            (-21,9.38),(-17,9.85),(-13,11.71),(-10,12.38),(-8,12.25),
            (-6,13.73),(-3,15.84),(0,17.61),(3,16.18),(6,14.48),
            (9,13.72),(12,13.54),(14,13.68),(16,12.72),(19,12.28),
            (22,12.33),(25,10.67),(29,9.41),(32,8.89),(35,8.84),
            (38,9.46),(42,10.73),(44,10.59),(46,11.51),(50,12.95),
            (54,14.35),(57,13.0),(61,11.81),(65,10.87),(68,10.44),
            (70,10.86),(73,10.02),(77,9.67),(80,9.62),(85,10.36),
            (89,8.25),(92,7.44),(96,7.24),(100,7.06),(103,7.68),
            (105,5.74),(108,4.37),(111,3.36),(117,2.59),(121,1.61),
            (132,.88),(146,.55),(164,.32),(178.85,6.37)]
        veins = (-94,-53,0,54,85)
    else:
        outline = [
            (-161,.39),(-137,1.25),(-119,.68),(-98,1.19),(-77,2.81),
            (-66,2.39),(-56,4.82),(-47,4.59),(-40,5.12),(-33,5.61),
            (-28,6.19),(-19,6.07),(-13,7.97),(-10,8.61),(0,11.38),
            (9,8.78),(16,7.63),(22,6.78),(28,7.17),(37,5.53),
            (49,4.43),(56,3.87),(61,3.31),(72,3.22),(84,2.82),
            (108,1.71),(129,1.03),(142,1.50),(160,.64)]
        veins = (-56,0,56)
    # The two distances have exactly the same perimeter. Narrow vein
    # shoulders are split only at close range, without changing outline.
    subdivided = []
    for j,(a,r) in enumerate(outline):
        subdivided.append((a,r,False))
        if far or j+1==len(outline):
            continue
        b,t = outline[j+1]
        # Split by a fixed fraction of the chord, never by radius.
        if a in veins:
            subdivided.append((a,r,(b,t,.038)))
        if b in veins:
            subdivided.append((a,r,(b,t,.962)))
    def shape(a,r):
        stalk = whole and abs(a)>170
        theta = radians(a)
        x,y = r*cos(theta),r*sin(theta)
        warp = (.19 if whole else .26)*sin(.62*x + .39*y) + (.57 if whole else .93)*sin(.28*y-.18*x)
        lift = .019*y*y + .005*x*x + warp - .17*x
        if a in veins:
            lift += .039
        if stalk:
            lift = .46
        return x,y,lift,(.131 if stalk else (.0139 if whole else .0133))
    def interp(a,b,t):
        return tuple(i+(j-i)*t for i,j in zip(a,b))
    pts = [(0.,0.,0.,.025)]
    facets = []
    rings = []
    for f in ((.21,.48,.75,1.) if far else (.08,.19,.34,.5,.65,.78,.90,1.)):
        order = []
        for index,(angle,r,extra) in enumerate(subdivided):
            p = shape(angle,r)
            if extra:
                p=interp(p,shape(*extra[:2]),extra[2])
            x,y,z,t=p
            xx,yy=f*x,f*y
            if whole and abs(angle)>170:
                h=.29*f+.27*f*f+.18*sin(3.14159*f)
                
                t=.116+.032*f
            elif whole:
                # Smooth curl independent of the number of edge notches.
                h=.0118*yy*yy-.0081*xx*xx+.037*xx
                h+=.42*sin(.335*yy-.112*xx)+.26*sin(.43*xx+.127*yy)
                h+=.093*f*f*sin(1.12*xx+.73*yy)
                if angle in veins and not extra:
                    h+=.056*sin(3.14159*f)**.65
            else:
                h = z*f + sin(3.14159265*f)*(.44+.043*y-.018*x)
            order.append(len(pts))
            pts.append((xx,yy,h,t if f>=.34 else max(t,.018)))
        rings.append(order)
    for i in range(len(subdivided)):
        j=(i+1)%len(subdivided)
        a=subdivided[i][0]
        b=subdivided[j][0]
        rib = (not far and (a in veins and subdivided[j][2] or b in veins and subdivided[i][2]))
        stem = whole and a>170
        field = "Vein" if rib or stem else ("Blade" if (i//3+group)%3 else "Flank")
        facets.append((field,(0,rings[0][i],rings[0][j])))
        for k in range(1,len(rings)):
            l,r=rings[k-1],rings[k]
            tone = "Rim" if k==len(rings)-1 and not rib and (i+group)%7<2 else field
            facets.extend(((field,(l[i],r[i],r[j])),(tone,(l[i],r[j],l[j]))))
    component(group,pts,facets,out)


def flag(far,out):
    # Long rolled fragment with a weathered, torn end and a midrib.
    pts,faces=[],[]
    steps=6 if far else 16
    w=2 if far else 6
    for i in range(steps+1):
        t=i/steps
        span=(.90-.54*t**1.71)*(1.-.67*t**8)
        for j in range(w+1):
            v=2*j/w-1
            split=((.31 if v<0 else .65) if abs(v)>.3 else 0.) if i==0 else 0.
            x=t*14.94+split
            y=v*span+.48*sin(3.14*t)
            z=.43*sin(5.9*t)+.92*t**5+.31*v*(2*t-1)+.19*(1.-abs(v))
            pts.append((x,y,z,.0155+.006*(1.-abs(v))))
            if i and j:
                d=len(pts)-1
                a=d-w-2
                tone="Rim" if j==w or j==1 and i<4 else "Vein" if j==w//2 else "Blade"
                faces.extend(((tone,(a,d-1,d)),(tone,(a,d,a+1))))
    component(3,pts,faces,out)


def casting(lod):
    out={}
    for k in (1,2):
        plane(k,lod,out)
    flag(lod,out)
    return out



