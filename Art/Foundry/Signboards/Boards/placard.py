"""The signmaker's bench. Every dimension is in cm in the local sign frame.
X right, Y up, Z to reader. The writing face lies at zero, wall on the left
for projecting work, behind the backing for flat wall-mounted work.
"""
from math import sin, pi, ceil
from smith import Bench, X, Y, Z, rect, skin
from patterns import catalogue, select, SITES, PATTERNS
from register import fascia,plate
from reserve import reserve

# Display colours are scene-linear, indexed to the stock on each solid.
# The sign writer supplies a separate registered overprint.
STOCK = {
    'GreenOil':('Planed deal','Green linseed oil paint',(.033,.105,.072),.42,0.,0.),
    'Lampblack':('Wrought iron','Black oil paint',(.021,.025,.024),.44,0.,0.),
    'Forged':('Wrought iron','Hammered iron',(.188,.167,.139),.46,.76,0.),
    'Bronze':('Cast brass','Burnished return',(.57,.344,.138),.32,.93,0.),
    'OxideOil':('Pitch pine','Red oxide in linseed',(.241,.049,.026),.49,0.,0.),
    'TarOil':('Sawn deal','Black pitch paint',(.033,.03,.025),.58,0.,0.),
    'RoyalOil':('Pitch pine','Deep blue oil paint',(.024,.041,.086),.42,0.,0.),
    'IvoryOil':('Sawn deal','Cream oil paint',(.631,.553,.38),.45,0.,0.),
    'WineOil':('Oak','Wine lake varnish',(.128,.021,.018),.34,0.,0.),
    'Oak':('Oak','End sealed ledge',(.226,.132,.065),.58,0.,0.),
    'Slate':('Slate','Honed',(.082,.087,.099),.47,0.,0.),
    'Freestone':('Bath stone','Rubbed',(.384,.286,.19),.73,0.,0.),
    'BlueEnamel':('Sheet iron','Vitreous enamel',(.021,.048,.132),.23,0.,0.),
    'BlackCasting':('Cast iron','Black japan',(.021,.018,.018),.34,0.,0.),
    'Putty':('Whiting','Glazing putty',(.431,.367,.294),.79,0.,0.),
    'Lime':('Lime mortar','Bedding',(.373,.302,.213),.78,0.,0.),
    'GroundGlass':('Plate glass','Acid ground',(.71,.79,.769),.37,0.,.9),
    'ClearGlass':('Plate glass','Polished',(.72,.89,.83),.08,0.,.98),
    'Porcelain':('White porcelain','Glazed',(.827,.774,.633),.17,0.,0.),
    'Brass':('Sheet brass','Rubbed',(.721,.452,.162),.24,.95,0.),
    'Lead':('Rolled lead','Grey surface film',(.122,.138,.14),.62,.16,0.),
    'Rag':('Rag paper','Gelatine sized',(.71,.633,.492),.77,0.,0.),
    'Straw':('Straw paper','Uncoated',(.554,.398,.21),.85,0.,0.),
}


def boards(b,count):
    """Edge-joined planks, sawn in X. The YZ contours share a concealed
    slip dovetail with two small expansion allowances. Keep the writing faces
    coplanar between cuts. A nib torn off an edge changes the actual section."""
    w,h,d = b.w,b.h,b.d
    x0,x1 = -w*.5,w*.5
    measure = b.rng('marks')
    ends = [-h*.5]+[h*((i+measure.uniform(-.09,.09))/count-.5)
                     for i in range(1,count)]+[h*.5]
    phase = [measure.uniform(-pi,pi) for i in ends]
    knots = [x0,-.28*w,0.,.28*w,x1]
    def cut(i,x):
        # Cant kept smaller than the edge easing. Both halves use one datum.
        off = (.027*sin(phase[i]+x*.094)+.011*sin(phase[i]*2.2+x*.19))
        return ends[i]+(off if 0<i<count else (.04+off)*(1 if i==0 else -1))
    def edge(i,x):
        for l,r in zip(knots,knots[1:]):
            if x<=r:
                return cut(i,l)+(cut(i,r)-cut(i,l))*(x-l)/(r-l)
        raise ValueError(x)
    for i,(y0,y1) in enumerate(zip(ends,ends[1:])):
        name = f'Leaf{i+1}'
        rng = b.rng(name)
        chart = b.chart(name,(x0,y0,x1,y1),'quartered' if rng.random()<.45 else 'straight')
        chart['seam'] = [[(x,edge(j,x)) for x in knots]
                         for j in (i,i+1) if 0<j<count]
        split = {}
        stations = set(knots)
        for side in (0,1):
            j = i+side
            if j not in (0,count) and rng.random()<.55:
                continue
            length = min(4.,w*.049)*rng.uniform(.53,1.13)
            centre = rng.uniform(.329,.394)*w*(-1 if side else 1)
            width = min(.6,.215*d)*rng.uniform(.43,.95)
            if j not in (0,count):
                width *= .48
            profile = []
            for t,f in ((-.61,0.),(-.41,.38),(-.14,.49),(.13,1.),(.29,.16),(.39,0.)):
                x = centre+length*t
                stations.add(x)
                value = f*width
                split[x,side] = value
                ease = min(.098,.078*d)+(.015 if j not in (0,count) else 0.)
                profile.append((x,edge(j,x)+(value+ease)*(1-2*side)))
            chart['cuts'].append(dict(edge='top' if side else 'bottom',
                                      profile=profile,depth=width*.6))
        rows = []
        for x in sorted(stations):
            def half(side):
                j = i+side
                outer = j in (0,count)
                sign = 1-2*side
                y = edge(j,x)+sign*(.0 if outer else .015)
                loss = split.get((x,side),0.)
                t = min(.098,.078*d)
                result = [(y+sign*t,-d),(y,-d+t)]
                if not outer:
                    result.extend([(y,-.61*d),(y+d*.16,-.662*d),
                                   (y+d*.16,-.338*d),(y,-.39*d)])
                result.extend([(y,-t-loss*.6),(y+sign*(t+loss),0.)])
                return [(x,v,z) for v,z in result]
            # Positive Y on the back, positive Z on top.
            rows.append(half(0)[:1]+half(1)+half(0)[:0:-1])
        vertices,faces = skin(rows)
        # Cuts move an arris in Y and Z. Split those bevels explicitly.
        triangles = []
        for face in faces:
            if len(face)==4:
                a,c,e,f = face
                triangles.extend(([a,c,e],[a,e,f]))
            else:
                triangles.append(face)
        b.part(name,b.face,(vertices,triangles),'blank')
    return ends


def ironwork(b,ends,cut):
    half,top,middle = b.w*.5,b.h*.5,-b.d*.5
    wall = -half-10.
    bar = top+9.
    eyes = []
    shoe = b.w*.5-1.06
    for i,s in enumerate((-1,1)):
        tag = 'Heel' if s<0 else 'Toe'
        x = s*shoe
        eyes.append((x,top+2.36,middle))
        # A folded saddle spans all three boards on both faces.
        for face,z in [('Front',-.012),('Reverse',-b.d-.35)]:
            b.profile(tag+face,'Lampblack',rect(x-.8,-top+.32,x+.8,top+.29,.31),
                      z,z+.362,'strap')
        b.box(tag+'Crown','Lampblack',(x-.78,top-.1,-b.d-.18),(x+.78,top+.24,.18))
        for j,(a,c) in enumerate(zip(ends,ends[1:])):
            y = (a+c)*.5 + b.rng(tag+str(j)).uniform(-.35,.35)
            b.charts[j]['pegs'].append((x,y,.31))
            b.axle(tag+'Pin'+str(j),'Forged',(x,y,0.),Z,
                   [(-b.d-.58,.44),(-b.d-.33,.44),(-b.d-.32,.27),
                    (.32,.27),(.35,.52),(.52,.49),(.64,.29)],6,phase=i+.18)
        b.axle(tag+'Stem','Forged',(x,top,middle),Y,[(.14,.54),(.55,.48),(.77,.35),(1.15,.37)],7)
        b.eye(tag+'Eye','Forged',eyes[-1],Z,1.56,.355)
        b.eye(tag+'Bail','Forged',(x,top+4.77,middle),X,1.56,.355)
        b.axle(tag+'Neck','Forged',(x,top,middle),Y,[(6.11,.35),(7.25,.4),(7.55,.89),(8.23,.89)],7)
    b.box('Cantilever','Lampblack',(wall+.54,bar-1.,middle-1.12),
          (half+3.,bar+1.,middle+1.12),'bracket')
    section = {'spear':[(0.,1.64),(.69,1.41),(1.,.83),(2.65,1.9),(8.04,.16)],
               'round':[(0.,1.61),(.39,.82),(1.41,1.52),(2.,1.57),(2.87,1.07),(3.2,.39)]}
    b.axle('Button','Bronze',(half+2.92,bar,middle),X,
           section.get(cut,[(0.,1.45),(.49,1.49),(.71,.96),(1.35,1.49),(2.41,.92),(2.8,.19)]),
           4 if cut=='spear' else 8)
    high = bar+24.
    b.box('Wallplate','Lampblack',(wall,bar-4.8,middle-3.),(wall+.71,high+2.7,middle+3.),'bracket')
    supports = []
    for j,y in enumerate((bar-2.64,high+.85)):
        supports.append((wall,y,middle))
        b.axle('Dog'+str(j),'Forged',supports[-1],X,
               [(.59,1.07),(.98,1.04),(1.,.79),(1.57,.73)],6)
    reach = shoe-wall-4.6
    curve = {'spear':1.22,'round':2.14}.get(cut,1.66)
    path = [(wall+.46+reach*t,high-1.-(high-bar-1.72)*(1.-(1.-t)**curve))
            for t in (0.,.08,.27,.51,.75,.93,1.)]
    b.band('Stay','Lampblack',path,[2.,1.6,1.5,1.5,1.45,1.52,2.1],1.6,middle)
    b.axle('HeelBoss','Bronze',(wall+.33,high-1.,middle),X,
           [(0.,1.72),(.78,1.64),(1.,1.46)],8)
    b.box('Clasp','Forged',(shoe-6.6,bar-1.2,middle-1.33),
          (shoe-4.,bar+1.25,middle+1.33))
    return dict(kind='hanging',sites=['hanging'],anchor=(wall,bar,middle),normal=X,
                supports=supports,eyes=eyes)


def make(key,seed=0,width=None,height=None):
    layout,media,finish,depth,cut = PATTERNS[key]
    default,low,high = SITES[layout]
    w = float(default[0] if width is None else width)
    h = float(default[1] if height is None else height)
    if not (low[0]<=w<=high[0] and low[1]<=h<=high[1]):
        raise ValueError('Dimensions outside '+layout+' range')
    b = Bench(key,seed,w,h,depth,finish)
    if layout=='hanging':
        ends = boards(b,max(2,ceil(h/(19. if cut=='saddle' else 25.))))
        mount = ironwork(b,ends,cut)
        line = rect(-w*.5,-h*.5,w*.5,h*.5)
        clear = [-w*.5+3.,-h*.5+2.5,w*.5-3.,h*.5-2.5]
    elif finish.endswith('Oil'):
        line,clear,mount = fascia(b,layout,cut,boards(b,ceil(h/24.)))
    else:
        line,clear,mount = plate(b,layout,cut)
    clear = reserve(b.parts,b.d,layout=='hanging',clear)
    xyz = [v for p in b.parts for v in p['vertices']]
    bounds = [[fn(v[i] for v in xyz) for i in range(3)] for fn in (min,max)]
    return dict(key=key,seed=seed,size=[w,h],depth=b.d,clear=clear,bounds=bounds,
                outline=line,mount=mount,reverse=layout=='hanging',surface=b.face,
                inscription=media.split(),transparent=layout=='window',
                parts=b.parts,charts=b.charts)
