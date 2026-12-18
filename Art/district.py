"""Saint Orra | modular scenery for the playable district.
Rebuild with blender --background --factory-startup --python Art/district.py
Dimensions in metres. Local +X forward, +Y left. No external textures.
"""
import math
from pathlib import Path
import random
import sys
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
pi, sin, cos, tau = math.pi, math.sin, math.cos, math.tau
rng = random.Random(1896)
V = Vector
mats = {}

PALETTE = {
    'Slate': '373D49', 'SlateDry': '4A5059', 'Lead': '5C6369',
    'Iron': '252A30', 'IronBlue': '354657', 'Tin': '869095',
    'Glass': '16212A', 'Fog': '3B535D', 'Dawn': '58727B',
    'Glaze': '72989D', 'Ink': '10121A', 'Tar': '1B1921',
    'Ashlar': '696563', 'DarkAshlar': '464442', 'Moss': '494F42',
    'Travertine': '938677', 'Stone': '79756F', 'Salt': 'B8AA95',
    'Soot': '392E2F', 'Brick': '6A4543', 'Clay': '885950',
    'Weathered': '573B3D', 'Kiln': '9C6553', 'Blackened': '462C2B',
    'Oak': '604234', 'Burl': '976747', 'Sapwood': 'BC9673',
    'Varnish': '432B28', 'Walnut': '362029', 'Ebony': '251D21',
    'Copper': '9F6146', 'Patina': '417269', 'Oxide': '2F514D',
    'Gold': 'DAA251', 'Or': 'F9D881', 'Brass': 'B57935',
    'Tarnish': '755031', 'Pall': '1E1B26', 'Fold': '323143',
    'Fringe': '696276', 'Lace': 'E5D6BD', 'Rain': '5A7177',
    'Maroon': '5A1629', 'Velvet': '892033', 'Damask': 'B53843',
    'Wine': '451327', 'Shadow': '260E1B', 'Briar': '243D32',
    'Fern': '4C6743', 'Laurel': '356344', 'Leaf': '68914B',
    'Petal': 'E4D6BA', 'Bloom': 'F4EDD4', 'Amber': 'FFF0B4',
    'Flame': 'FFB856', 'Pear': 'A9AF68', 'Blush': 'B78B74',
    'Porcelain': 'F3E1CE', 'Dress': '5B5861'
}


def material(name):
    if name not in mats:
        lamp = name in ('Amber', 'Flame')
        m = bpy.data.materials.new(('Lit.' if lamp else 'Orra.') + name)
        def linear(n):
            s = n / 255.
            return s / 12.92 if s<.04045 else ((s + .055) / 1.055) ** 2.4
        m.diffuse_color = tuple(linear(v) for v in bytes.fromhex(PALETTE[name])) + (1.,)
        if name in ('Or','Gold','Brass','Tin','Patina','Iron','Tarnish','Copper'):
            m.metallic, m.roughness = .55, .33
        elif name in ('Glass','Glaze','Fog','Dawn','Rain','Varnish'):
            m.roughness = .21
        else:
            m.roughness = .73
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get('Principled BSDF')
        bsdf.inputs['Base Color'].default_value = m.diffuse_color
        bsdf.inputs['Roughness'].default_value = m.roughness
        bsdf.inputs['Metallic'].default_value = m.metallic
        if lamp:
            bsdf.inputs['Emission Color'].default_value = m.diffuse_color
            bsdf.inputs['Emission Strength'].default_value = 3.
        mats[name] = m
    return mats[name]


class Stock:
    """Accumulate closed solids and parameterized patches in one module."""
    def __init__(self):
        self.verts, self.faces, self.colors = [], [], []
        self.count = 0

    def add(self, pts, faces, mat):
        base = len(self.verts)
        self.verts.extend(tuple(p) for p in pts)
        for face in faces:
            self.faces.append(tuple(i + base for i in face))
            self.colors.append(mat)
            self.count += len(face) - 2

    def face(self, mat, *pts):
        self.add(pts, [tuple(range(len(pts)))], mat)

    def loft(self, mat, rows, caps=True):
        n = len(rows[0])
        faces = []
        for j in range(len(rows) - 1):
            for i in range(n):
                a = n * j + i
                b = n * j + (i + 1) % n
                faces.append((a,b,b+n,a+n))
        if caps:
            end = n * (len(rows) - 1)
            faces.append(tuple(reversed(range(n))))
            faces.append(tuple(range(end, end+n)))
        self.add([p for row in rows for p in row], faces, mat)

    def box(self, mat, x,y,z, dx,dy,dz, yaw=0.):
        c,s = cos(yaw),sin(yaw)
        p = [(dx*a/2,dy*b/2) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
        self.loft(mat,[[(x+c*u-s*v,y+s*u+c*v,h) for u,v in p]
                       for h in (z-dz/2,z+dz/2)])

    def taper(self, mat, levels):
        self.loft(mat, [[(x + a*w/2,y + b*d/2,z)
                        for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
                        for x,y,z,w,d in levels])

    def spindle(self, mat,x,y, profile,n=8,phase=0.,caps=True):
        self.loft(mat,[[(x+r*cos(tau*i/n+phase),y+r*sin(tau*i/n+phase),h)
                        for i in range(n)] for h,r in profile],caps=caps)

    def beam(self, mat, a,b, width,depth=None, sides=4):
        a, b = V(a), V(b)
        d = (b-a).normalized()
        u = d.cross(V((0,0,1)) if abs(d.z)<.99 else V((0,1,0))).normalized()
        v = d.cross(u)
        if sides == 4:
            p = [(u*(x*width) + v*(y*(depth or width)))*.5
                 for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
        else:
            p = [u*cos(tau*i/sides)*width/2 + v*sin(tau*i/sides)*(depth or width)/2
                 for i in range(sides)]
        self.loft(mat, [[a+q for q in p],[b+q for q in p]])

    def path(self, mat, pts, width, depth=None):
        for a,b in zip(pts,pts[1:]):
            self.beam(mat,a,b,width,depth)

    def panel(self,mat,x,depth,yz):
        # CCW outline seen from the front (+X).
        self.loft(mat,[[(u,y,z) for y,z in yz] for u in (x-depth/2,x+depth/2)])

    def arch(self,mat,x,y,z,r,h,depth,breadth,n=12,a=0,b=pi):
        rows = []
        for i in range(n+1):
            t = a + (b-a)*i/n
            rows.append([(x+dx/2,y+(r+dr/2)*cos(t),z+(h+dr/2)*sin(t))
                         for dx,dr in ((-depth,-breadth),(depth,-breadth),
                                       (depth,breadth),(-depth,breadth))])
        self.loft(mat, rows)

    def finish(self,name,origin):
        slots = {key:i for i,key in enumerate(dict.fromkeys(self.colors))}
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts, [], self.faces)
        for slot in slots:
            mesh.materials.append(material(slot))
        mesh.polygons.foreach_set('material_index', [slots[c] for c in self.colors])
        if mesh.validate():
            raise RuntimeError(f'{name} required mesh repair')
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        obj['asset'] = name
        obj['origin'] = origin
        obj.location = origin
        print(f'{name:20s} {self.count:7d} triangles  {len(slots)} materials '
              f'{tuple(round(v, 2) for v in obj.dimensions)}')
        return obj


def sash(m,x,y,z,w,h,shade,arched=False):
    """Tall two-leaf sash. Z is the sill."""
    r = w*.5
    m.box('Ink', x+.018,y,z+h*.5, .065,w+.16,h+.18)
    m.box(shade, x+.066,y,z+h*.5, .065,w,h)
    for dy in (-r, r):
        m.box('Stone',x+.09,y+dy,z+h*.5, .18,.113,h+.12)
    for dz in (.45,.84):
        m.box('Lead',x+.11,y,z+h*dz, .06,w,.05)
    m.box('IronBlue',x+.11,y,z+h*.5,.07,.047,h)
    m.box('Travertine',x+.13,y,z-.08,.38,w+.47,.155)
    if arched:
        m.panel(shade,x+.08,.05,[(y+r*cos(pi*i/9),z+h+.47*sin(pi*i/9))
                                for i in range(10)])
        m.arch('Ashlar',x+.095,y,z+h,r,.48,.18,.154,8)
        m.box('Travertine',x+.16,y,z+h+.45,.21,.175,.295)
        for u in (-1,1):
            m.beam('Lead',(x+.115,y,z+h),(x+.115,y+.38*u,z+h+.38),.045)
    else:
        m.box('Ashlar',x+.093,y,z+h+.046,.29,w+.35,.18)


    wink(m,x,y,z,w,h)

def chimney(m,x,y,z,h):
    m.box('Blackened',x,y,z+h/2,.74,1.07,h)
    m.box('Ashlar',x,y,z+h-.07,.87,1.24,.22)
    m.box('Soot',x,y,z+h+.065,.84,1.14,.095)
    for d in (.244,-.244):
        top=z+h+.68+rng.uniform(-.27,.13)
        m.spindle('Brick',x,y+d,[(z+h+.09,.195),(top-.11,.135),(top-.07,.165),
                                  (top,.165),(top,.115),(top-.15,.115)])


def wall_detail(m,zmax):
    # Common water goods on gable ends, weeds of soot in the masonry.
    for s in (-1,1):
        if zmax<12 and s>0:
            continue
        yp=s*4.79
        m.beam('Oxide',(3.65,yp,.31),(3.65,yp,zmax*.97),.14,sides=7)
        for j in range(1,int(zmax),3):
            m.spindle('Patina',3.65,yp,[(j,.105),(j+.09,.105)],7)
        for i in range(30):
            z=rng.randint(1,int(zmax/.202)-3)*.202
            m.box(rng.choice(('Brick','Clay','Blackened','Soot')),rng.uniform(-3.3,2.75),
                  4.887*s,z,rng.choice((.39,.59,.79)),.035,.176)


def terrace(m):
    x = 3.5
    m.box('Weathered',-.17,0,6.23,7.34,9.756,12.46)
    for z,h,mat,deep in ((.2,.4,'DarkAshlar',.17),(3.03,.24,'Travertine',.36),
                         (3.28,.11,'Soot',.12),(9.47,.19,'Ashlar',.12),
                         (12.14,.2,'DarkAshlar',.16),(12.37,.24,'Travertine',.39)):
        m.box(mat,-.17,0,z,7.34+deep,9.756+deep,h)
    for j in range(5):
        y=-4+j*2
        for k in range(3):
            z=3.68+3.065*k
            shade = ('Fog','Glass','Ink','Ink','Fog','Glass','Glass')[(3*j+2*k)%7]
            sash(m,x,y,z,1.16,1.91,shade,arched=k in (0,2))
            if (j,k) in ((1,1),(3,0),(0,2)):
                m.beam('Oak',(3.74,y-.68,z+.38),(3.74,y+.71,z+1.14),.098,.195)
            # Simple rear sashes, with deep sills.
            m.box('Glass',-3.86,y,z+.82,.12,1.17,1.79)
            m.box('DarkAshlar',-3.92,y,z+.91,.105,1.18,.09)
            m.box('Stone',-3.89,y,z-.08,.23,1.45,.12)
        m.box('Ashlar',x+.17,y,11.91,.39,.29,.31)
    # Florist's boarded-up street frontage and central fanlight.
    for j in range(6):
        y=-4.85+1.94*j
        m.box('Oxide',x+.21,y,1.34,.38,.235,2.64)
        m.box('Patina',x+.23,y,2.53,.46,.42,.27)
        m.box('DarkAshlar',x+.19,y,.375,.49,.45,.75)
    for y in (-3.88,-1.94,1.94,3.88):
        m.box('Glass',x+.076,y,1.53,.17,1.8,1.97)
        for i in range(4):
            m.box('Iron',x+.15,y-.69+i*.455,1.5,.108,.052,2)
        m.box('Patina',x+.2,y,2.08,.12,1.76,.102)
        m.box('Oxide',x+.19,y,.537,.28,1.86,.81)
        m.box('Tarnish',x+.19,y,.96,.395,1.83,.065)
    m.box('Varnish',x+.12,0,1.15,.22,1.86,2.22)
    for s in (-1,1):
        m.box('Oak',x+.245,.401*s,1.39,.055,.674,1.48)
        m.box('Fog',x+.281,.401*s,1.61,.052,.593,.91)
        m.box('Brass',x+.324,.132*s,.997,.09,.059,.31)
    m.box('Iron',x+.235,0,2.7,.418,9.89,.438)
    for h in (2.537,2.87):
        m.box('Brass',x+.441,0,h,.049,9.8,.048)
    for j in range(-4,5):
        m.panel('Tarnish',x+.444,.051,[(j+.245,2.699),(j,2.816),(j-.245,2.699),(j,2.582)])
    # Mansard, dormers and neglected chimney pots.
    m.taper('Slate',[(-.16,0,12.48,7.88,10.13),(-.16,0,14.868,4.685,9.55),
                     (-.16,0,15.56,.355,9.34)])
    for y in (-4,-2,0,2,4):
        m.beam('Lead',(3.797,y,12.51),(2.186,y,14.88),.062)
    for y in (-3,0,3):
        m.box('Lead',2.915,y,13.24,1.14,1.25,1.276)
        m.box('Ink',3.49,y,13.323,.139,.96,.989)
        m.box('Stone',3.56,y,13.323,.077,.065,1.02)
        m.panel('SlateDry',2.84,1.827,[(y-.808,13.865),(y+.808,13.865),(y,14.521)])
        for d in (-1,1):
            m.beam('Tin',(3.74,y,14.524),(3.74,y+d*.85,13.85),.085)
    for y in (4.19,-4.19):
        chimney(m,-.925,y,13.12,2.63)
    wall_detail(m,12.5)


def ruin(m):
    # A condemned terrace in section. The cellars and remains of the
    # wallpapered family rooms can be seen from the street.
    m.box('Soot',-3.648,0,5.99,.452,9.754,11.98)
    m.box('Blackened',-.135,-4.632,5.9,7.18,.49,11.8)
    m.box('Weathered',-1.62,4.625,4.75,4.38,.51,9.5)
    m.box('Brick',3.184,-2.615,5.862,.63,4.5,11.724)
    m.box('Blackened',-.12,-.46,5.825,6.58,.36,11.65)
    for i in range(4):
        z=i*2.925
        for y in (-3.65,-1.646):
            sash(m,3.5,y,z+.477,1.15,1.66,rng.choice(('Ink','Fog','Glass')),arched=i==1)
        m.box('Ashlar',3.41,-2.6,z+.17,.63,4.79,.189)
        m.box(('DarkAshlar','Dress','Moss','Brick')[i],-3.38,2.041,z+1.51,.105,4.61,2.772)
        for j in range(9):
            m.box('Weathered',-3.298,.18+j*.48,z+1.57,.088,.094,2.688)
        m.box('Stone',-3.142,1.865,z+1.55,.46,1.66,2.75)
        m.box('Ink',-2.902,1.868,z+.663,.115,1.167,1.27)
        m.box('Travertine',-2.772,1.865,z+1.385,.68,1.93,.135)
        for s in (-1,1):
            m.box('Ashlar',-2.774,1.866+s*.745,z+.734,.409,.24,1.331)
        # Floorboards and half collapsed exposed joists.
        for j in range(10):
            y=j*.46
            end=2.3-rng.random()*2 + (1 if i==0 else 0)
            height=z-rng.random()*.33
            m.beam('Varnish',(-3.31,y,z+.067),(end+.311,y,height+.081),.115,.19)
            m.beam('Oak',(-3.37,y,z+.161),(end,y,height+.19),.455,.09)
            m.beam('Burl',(end,y,height+.136),(end+.04,y,height+.127),.451,.085)
        for j in range(6):
            h=z+j*.452
            m.box('Weathered',3.168,-.348,h+.17,.65,rng.uniform(.47,1.1),.432)
        # broken lintels and shell of a window
        if i in (0,1,3):
            m.beam('Lead',(3.434,.31,z+.229),(3.15,1.72,z+.08),.141,.138)
            m.beam('Iron',(3.36,.604,z+.162),(3.291,1.059,z+1.968),.059)
        if i==1:
            m.beam('Ashlar',(3.523,.403,z+.007),(1.77,4.69,z-.552),.268,.20)
    m.box('Ashlar',3.351,-2.58,11.804,.911,4.925,.225)
    m.taper('Slate',[(-.13,-2.61,11.851,7.45,4.51),(-.601,-3.221,13.41,1.75,3.18)])
    for i in range(8):
        y = i * .61
        m.beam('Blackened',(-3.5,y,11.839),(rng.uniform(-1.811,1.657),y,12.91),.171,.188)
        m.box('Blackened',-3.657,y,12.138,.426,.598,rng.uniform(.4,1.48))
    chimney(m,-2.92,1.877,11.808,1.574)
    for i in range(28):
        x,y=rng.uniform(-.613,3.84),rng.uniform(.18,4.61)
        m.box(rng.choice(('Blackened','Clay','Ashlar')),x,y,.193,.48,.236,.22,rng.uniform(-pi,pi))
    wall_detail(m,11.43)


def viaduct(m):
    r = 4.64
    spring = 4.759
    top = 10.411
    n = 15
    for s in (-1,1):
        m.box('DarkAshlar',0,s*5.842,top/2,3.74,2.316,top)
        for j in range(9):
            m.box(('Stone','Ashlar')[j%2],0,s*5.815,.255+j*.53,3.84,2.337,.51)
        m.box('Travertine',0,s*5.751,spring-.206,4.,2.48,.265)
        m.box('Ashlar',0,s*5.867,.353,4.,2.427,.7)
    for j in range(n):
        a = j*pi/n
        b = (j+1)*pi/n
        y1,y2 = r*cos(a),r*cos(b)
        z1,z2 = spring+r*sin(a),spring+r*sin(b)
        m.panel(('Blackened','Weathered','Soot')[j%3],0,3.75,
                [(y2,z2),(y1,z1),(y1,top),(y2,top)])
        mat = ('Ashlar','Stone','DarkAshlar','Ashlar')[j%4]
        m.arch(mat,0,0,spring,r+.203,r+.203,3.902,.618,2,a+.002,b-.002)
    m.arch('Travertine',0,0,spring,r+.57,r+.57,3.898,.114,22)
    m.arch('Ashlar',0,0,spring,r-.095,r-.095,4.,.124,22)
    m.panel('Travertine',0,4.,[(-.245,9.128),(.245,9.128),(.431,10.2),(-.431,10.2)])
    m.box('Stone',0,0,10.444,3.84,14,.48)
    m.box('Travertine',0,0,10.78,4.,14,.205)
    for s in (-1,1):
        x=s*1.877
        m.box('Iron',x,0,11.49,.131,13.978,.102)
        for j in range(35):
            y=-6.81+j*.4
            m.box('Iron',x,y,11.225,.058,.058,.716)
            if j%5 == 2:
                m.spindle('Patina',x,y,[(10.819,.093),(11.5,.093),
                                       (11.596,.16),(11.794,.035)],6)
        for t in (-1,1):
            m.arch('Travertine',x,t*5.749,8.53,.681,.681,.15,.151,12,0,tau)
            m.box('DarkAshlar',x,t*5.749,8.53,.08,1.237,1.216)
            m.box('Ashlar',x,t*5.749,8.53,.19,.091,1.285)
            m.box('Ashlar',x,t*5.749,8.53,.19,1.285,.091)


def lantern(m,x,y,z,shade='Amber'):
    # The teardrop in the warm hexagonal lantern is bright in Unreal.
    m.spindle('Iron',x,y,[(z-.401,.083),(z-.296,.206),(z-.241,.204)],6)
    m.spindle('Brass',x,y,[(z-.288,.219),(z-.249,.219)],6)
    m.spindle(shade,x,y,[(z-.256,.18),(z+.211,.252)],6)
    for i in range(6):
        a=i*tau/6
        m.beam('Iron',(x+.19*cos(a),y+.19*sin(a),z-.268),
               (x+.266*cos(a),y+.266*sin(a),z+.218),.029)
    m.spindle('Oxide',x,y,[(z+.199,.341),(z+.24,.341),(z+.391,.14),
                            (z+.434,.118),(z+.451,.163),(z+.507,.027)],6)
    m.spindle('Brass',x,y,[(z+.212,.35),(z+.236,.352)],6)
    m.spindle('Gold',x,y,[(z+.482,.032),(z+.521,.055),(z+.608,.006)],6)


def lamp(m):
    m.spindle('Oxide',0,0,[(0,.245),(.087,.245),(.149,.172),(.483,.162),(.541,.19),
                           (.564,.19),(.628,.128),(.768,.084),(2.07,.062),(2.132,.123),
                           (2.22,.097),(2.432,.079),(2.56,.15)],10)
    for z in (.132,.533,.72,2.166,2.55):
        r=.177 if z<.62 else .103
        m.spindle('Brass',0,0,[(z,r),(z+.034,r+.008)],10)
    for i in range(8):
        c,s=cos(tau*i/8),sin(tau*i/8)
        m.beam('Patina',(.16*c,.16*s,.189),(.157*c,.157*s,.508),.024)
    m.box('Iron',0,0,2.032,.075,1.243,.07)
    for s in (-1,1):
        m.arch('Patina',0,s*.255,2.029,.224,.205,.041,.038,8,pi,tau)
        m.spindle('Gold',0,s*.594,[(1.974,.023),(2.019,.062),(2.095,.043)],7)
    lantern(m,0,0,2.91)


def lily(m,x,y,z,k=1.):
    m.beam('Briar',(x-.049*k,y,z-.23*k),(x,y,z),.019*k)
    m.spindle('Petal',x,y,[(z,.019*k),(z+.106*k,.041*k),(z+.15*k,.094*k),
                            (z+.154*k,.078*k),(z+.11*k,.018*k)],6)
    m.spindle('Or',x,y,[(z+.10*k,.015*k),(z+.171*k,.011*k)],5)


def flower_stall(m):
    # Market awning with hanging mourning trim.
    for s in (-1,1):
        for x in (-.68,.59):
            m.box('Iron',x,1.316*s,1.307,.115,.115,2.614)
            m.box('Brass',x,1.316*s,2.226,.161,.161,.092)
        m.beam('Varnish',(.601,1.311*s,1.861),(-.269,1.311*s,2.702),.083)
    for i in range(12):
        y=-1.35+i*.245
        mat=('Pall','Fold')[i%2]
        m.path(mat,[(-.974,y,2.563),(-.331,y,2.925),(.997,y,2.358)],.249,.09)
        m.panel(mat,.96,.08,[(y-.123,2.132),(y,2.049),(y+.123,2.132),
                              (y+.123,2.371),(y-.123,2.371)])
        m.beam('Gold',(.96,y-.114,2.161),(.96,y,2.08),.034)
        m.beam('Gold',(.96,y+.114,2.161),(.96,y,2.08),.034)
    m.box('Varnish',.27,0,.437,1.29,2.849,.874)
    m.box('Sapwood',.27,0,.91,1.376,2.92,.092)
    m.box('Maroon',.943,0,.709,.09,2.943,.494)
    m.box('Brass',1,0,.52,.033,2.92,.034)
    m.box('Gold',1,0,.585,.037,2.92,.016)
    for j in range(6):
        y=-1.165+j*.456
        x=rng.uniform(.21,.661)
        h=rng.uniform(.237,.457)
        m.spindle(('Patina','Tarnish','Iron')[j%3],x,y,
                  [(.947,.122),(1.0,.144),(.974+h,.176),(.977+h,.19),
                   (.999+h,.19),(.999+h,.146),(.963+h,.146)])
        m.spindle('Briar',x,y,[(.976+h,.154),(1.138+h,.121)])
        for i in range(6):
            a=tau*i/6
            m.beam('Fern',(x,y,1.+h),(x+.174*sin(a),y+.174*cos(a),1.233+h),.067,.025)
            lily(m,x+.119*cos(a),y+.12*sin(a),1.095+h+rng.uniform(0,.22),.815)
    m.box('Iron',.684,0,2.37,.094,2.86,.094)


def palm(m):
    # Split pennate foliage. Each leaflet has a folded upper and lower surface.
    m.spindle('Oxide',0,0,[(0,.52),(.154,.56),(.191,.392),(.292,.323),(.538,.646),
                            (.921,.714),(1.,.764),(1.048,.724)],12)
    for z,r in ((.132,.568),(.571,.667),(.953,.752)):
        m.spindle('Brass',0,0,[(z,r),(z+.035,r+.01)],12)
    m.spindle('Soot',0,0,[(1.,.69),(1.091,.619)],12)
    for i in range(9):
        a=i*tau/9
        m.beam('Patina',(.645*cos(a),.645*sin(a),.611),
               (.709*cos(a),.709*sin(a),.923),.065)
    m.spindle('Oak',0,0,[(1.,.151),(2.,.104),(2.7,.135)],9)
    for j in range(11):
        z=1.11+j*.137
        m.spindle('Burl',0,0,[(z,.15),(z+.064,.127)],8)
    for j in range(19):
        a=j*2.4
        out=V((cos(a),sin(a),0))
        side=V((-sin(a),cos(a),0))
        tip=V((0,0,3.23+rng.random()*.22))
        height=2.999-j*.054
        spread=1.812+j*.063
        def pt(t):
            return tip + V((0,0,t*height*1.23-t*t*(.754+j*.104)))+out*spread*t
        m.path('Fern',[pt(t/5) for t in range(6)],.027)
        for i in range(8):
            t=.11*i+.096
            for s in (-1,1):
                base=pt(t)
                reach=.581*sin(pi*t)**.63
                mid=pt(t+.125)+side*s*reach*.54
                end=pt(t+.202)+side*s*reach-V((0,0,.101))
                mat=('Laurel','Leaf','Fern','Briar')[(i+j)%4]
                m.loft(mat,[[base,pt(t+.082),end],[base+V((0,0,.036)),mid,end+V((0,0,.007))]])
    for j in range(7):
        a=j*tau/7
        lily(m,.43*cos(a),.43*sin(a),1.306+rng.uniform(.0,.25),1.)


def garden(m):
    # Ribbed palm house. No panes across entries, camera or playable ledges.
    extent, radius, spring, rise = 18.,16.18,6.36,7.5
    def point(x,t,off=0.):
        return (x,(radius+off)*cos(t),spring+(rise+off)*sin(t))
    for i in range(10):
        x=-extent+i*4
        m.arch('Oxide',x,0,spring,radius,rise,.21,.265,24)
        m.arch('Patina',x,0,spring,radius-.44,rise-.44,.098,.102,24)
        for j in range(1,24):
            a=pi*j/24
            m.beam('IronBlue',point(x,a,-.48),point(x,a+.052,.04),.095)
        for s in (-1,1):
            y=radius*s
            m.spindle('Oxide',x,y,[(0,.287),(1.49,.269),(1.65,.182),(5.86,.147),
                                     (6.08,.29),(6.15,.34),(6.37,.221)])
            for z,r in ((1.47,.312),(6.12,.375)):
                m.spindle('Tarnish',x,y,[(z,r),(z+.085,r)])
            m.path('Patina',[(x,y,4.368),(x,y-.487*s,5.693),
                              (x,y-1.395*s,6.569),(x,y-3*s,7.252)],.124)
    for j in range(25):
        a=pi*j/24
        m.beam('IronBlue',point(-extent,a,.092),point(extent,a,.092),.117)
    # Triangular remains of a barrel roof. Deliberate large gaps admit moonlight.
    for i in range(9):
        x=-extent+i*4
        for j in range(24):
            if rng.random()<( .28 if j<5 or j>=19 else .785):
                continue
            a,b=pi*j/24,pi*(j+1)/24
            p=[point(x,a),point(x+4,a),point(x+4,b),point(x,b)]
            if rng.random()<.61:
                del p[rng.randint(0,3)]
            mat=rng.choice(('Fog','Glass','Dawn','IronBlue'))
            m.face(mat,*p)
            m.face(mat,*reversed(p))
    # A low tiled foundation and the remnants of side windows.
    for s in (-1,1):
        y=radius*s
        for z,h,d,mat in ((.624,1.247,.392,'Weathered'),(1.301,.186,.53,'Ashlar'),
                          (2.867,.135,.177,'Patina'),(4.721,.093,.118,'Iron'),
                          (5.881,.106,.152,'Patina'),(6.348,.272,.391,'Oxide')):
            m.box(mat,0,y,z,36,d,h)
        for j in range(36):
            x=j-18
            m.box('IronBlue',x,y,3.744,.066,.094,4.875)
            if rng.random()>.4:
                m.box(rng.choice(('Dawn','Fog','Glass')),x+.5,y,2.119,.968,.035,1.47)
            if rng.random()>.56:
                m.box(rng.choice(('Dawn','IronBlue','Fog')),x+.5,y,5.302,.968,.032,1.169)
        # Heritage ironwork end fanlights and bar portals.
        x=s*18.
        m.box('Patina',x,0,6.298,.214,32.42,.207)
        m.arch('Oxide',x,0,6.38,5.22,4.138,.29,.255,18)
        m.arch('Patina',x,0,6.38,4.686,3.867,.192,.102,18)
        m.spindle('Tarnish',x,0,[(6.332,.18),(10.381,.113)])
        for j in range(1,12):
            t=j*pi/12
            m.beam('IronBlue',(x,0,spring),point(x,t,-.125),.108)
        for t in (-1,1):
            y=t*5.31
            m.spindle('Oxide',x,y,[(0,.328),(.878,.302),(1.,.183),
                                      (5.725,.183),(6.,.339),(6.19,.339)])
            for j in range(1,11):
                m.box('Oxide',x,y+j*t,3.128,.125,.105,6.26)
            m.box('Weathered',x,10.712*t,.639,.288,10.71,1.278)
            m.box('Travertine',x,10.712*t,1.325,.44,10.71,.141)
            m.arch('Patina',x,t*10.667,6.381,3.73,2.166,.109,.143,12)
        # Corroded scrollwork centrepiece.
        m.arch('Tarnish',x,0,11.987,1.134,1.134,.336,.216,19,0,tau)
        for i in range(8):
            t=tau*i/8
            m.beam('Patina',(x,0,11.987),(x,cos(t),11.987+sin(t)),.077)
    m.box('Patina',0,0,13.985,36.327,1.083,.218)


def station(m):
    for y in (-5.83,-2.92,0,2.92,5.83):
        for x in (-1.63,1.624):
            m.spindle('IronBlue',x,y,[(0,.237),(.165,.197),(.23,.134),(4.65,.092),
                                        (4.986,.201),(5.288,.171)])
            for z in (.224,4.917):
                m.spindle('Tarnish',x,y,[(z-.074,.192),(z,.198)])
            m.beam('Patina',(x,y,4.094),(0,y,5.416),.113)
        m.beam('Iron',(-2.,y,5.147),(2.,y,5.147),.157)
        m.path('Patina',[(-1.98,y,5.268),(0,y,6.56),(1.98,y,5.268)],.19)
        m.spindle('IronBlue',0,y,[(5.18,.053),(6.57,.102),(6.764,.01)])
    for side in (-1,1):
        x=side*1.617
        for i in range(4):
            m.arch('Oxide',x,-4.37+2.912*i,4.08,1.416,1.003,.148,.114)
        for i in range(10):
            y=-5.4+i*1.194
            if (side>0 and i in (2,8,9)) or (side<0 and i==1):
                continue
            m.beam(('Slate','SlateDry','IronBlue')[i%3],(0,y,6.518),(1.95*side,y,5.323),
                   1.205,.089)
        m.box('Oxide',side*1.943,0,5.218,.183,12.,.321)
        m.box('Tarnish',side*1.968,0,5.152,.223,12.,.052)
    # Bench pairs face out toward the railcars.
    for y in (-4.36,4.36):
        for z in (.649,.915,1.149):
            m.box('Burl',-1.293,y,z,.119,2.48,.172)
        for x in (-1.187,-.966,-.744):
            m.box('Oak',x,y,.505,.173,2.48,.1)
        for dy in (-1.127,1.127,0):
            m.box('Iron',-1.084,y+dy,.219,.561,.1,.465)
            m.box('Iron',-1.363,y+dy,.84,.121,.128,.811)
    # Downward-facing canopy lights and period station clock.
    for y in (-3.419,3.419):
        lantern(m,0,y,4.066)
        m.box('Iron',0,y,4.961,.072,.072,.972)
    m.box('Tarnish',1.627,1.436,4.954,.146,.114,.654)
    def clock(mat,x,r,d):
        m.panel(mat,x,d,[(1.436+r*cos(i*tau/24),3.905+r*sin(i*tau/24)) for i in range(24)])
    clock('Tarnish',1.667,.791,.28)
    clock('Porcelain',1.802,.689,.084)
    for j in range(12):
        t=j*tau/12
        a=.449 if j%3==0 else .53
        m.beam('Ink',(1.864,1.436+a*cos(t),3.905+a*sin(t)),
               (1.864,1.436+.625*cos(t),3.905+.625*sin(t)),.038)
    for y,z in ((1.29,4.448),(1.071,4.04)):
        m.beam('Ink',(1.88,1.436,3.905),(1.88,y,z),.055)


def house_box(m,width):
    # Tall gilded viewing loges. Unit faces +X; origin at bottom-centre.
    r=width*.5
    m.box('Shadow',-1.69,0,2.16,.18,width,4.32)
    m.box('Walnut',-.79,0,.141,1.67,width,.282)
    for s in (-1,1):
        # Half-width pilasters become double pilasters across adjacent boxes.
        y = s*(r-.176)
        m.box('Brass',-.376,y,2.108,.46,.31,4.087)
        m.box('Gold',-.134,y,2.061,.118,.131,3.366)
        m.box('Tarnish',-.26,y,3.854,.53,.388,.47)
        m.box('Or',-.22,y,3.817,.53,.434,.085)
        m.box('Maroon',-.932,s*(r-.474),2.189,.36,.814,4.03)
    # A carved oaken balcony with beaded edging.
    m.box('Maroon',-.04,0,.622,.221,width,1.044)
    for h,mat,d,b in ((.123,'Gold',.408,.117),(.23,'Brass',.296,.169),
                      (1.03,'Or',.397,.069),(1.151,'Velvet',.448,.162)):
        m.box(mat,0,0,h,d,width,b)
    for i in range(7):
        y = (i-3)*width/7.
        m.panel('Gold',.091,.119,[(y+.22,.628),(y,.859),(y-.22,.628),(y,.411)])
        m.box('Tarnish',.164,y,.625,.068,.125,.224)
    # Draped pelmet with little gilt border and a skewed mask at centre.
    m.arch('Velvet',-.183,0,4.146,r-.198,.646,.24,.439,8,pi,tau)
    m.arch('Gold',-.011,0,4.053,r-.177,.827,.131,.09,8,pi,tau)
    m.panel('Brass',.039,.242,[(.16,3.891),(0,4.266),(-.16,3.891),(0,3.53)])
    m.box('Flame',.178,0,3.901,.128,.185,.203)
    # Small silent human profiles beyond the balustrade, ivory dress gloves.
    for j in (-1,0,1):
        y=j*(width-.992)*.271
        h=rng.uniform(1.82,2.064)
        m.taper('Ink',[(-.712,y,1.,.501,.691),(-.712,y,h-.223,.359,.482),
                       (-.712,y,h-.149,.312,.202)])
        m.box('Blush',-.624,y,h,.21,.212,.297)
        m.box('Soot',-.736,y,h+.118,.263,.284,.162)
        m.beam('Lace',(-.419,y+.119,h-.19),(-.446,y,h-.05),.092,.117)


def curtain(m,x,y,width,top,bottom,folds):
    """Vertical box pleats with lit edges and deep recesses."""
    n=folds*4
    for i in range(n):
        def pt(j,k):
            t=tau*(j%4)/4.
            return (x-.116*k+.216*cos(t)+.06*cos(j*.226),y-width/2+j*width/n,
                    bottom+(top-bottom)*k+.094*cos(t)*(1-k))
        mat=('Maroon','Velvet','Damask','Wine')[i%4]
        m.face(mat,pt(i,0),pt(i,1),pt(i+1,1),pt(i+1,0))


def opera(m):
    # Front at X=20, stage and orchestra fill the playable interior.
    # Royal boxes span the side walls and rear, minus an 8m passage.
    def place(x,y,yaw,width):
        for level in range(3):
            i=len(m.verts)
            house_box(m,width)
            z=1.513+level*4.302
            for j in range(i,len(m.verts)):
                a,b,c = m.verts[j]
                m.verts[j]=(x+a*cos(yaw)-b*sin(yaw),y+a*sin(yaw)+b*cos(yaw),z+c)
    for s in (-1,1):
        for i in range(6):
            place(-20+(i+.5)*40/6,18.316*s,-s*pi/2,40/6)
        for i in range(2):
            place(-20.288,(7.583+i*7.)*s,0,7.)
        m.box('Walnut',0,18.514*s,.721,40.52,.978,1.499)
        m.box('Tarnish',0,18.31*s,1.29,40.52,.618,.161)
        m.box('Maroon',0,18.778*s,15.697,40.65,1.422,2.912)
        m.box('Walnut',-20.48,11.1*s,.731,.913,14.17,1.521)
        m.box('Brass',-20.258,11.1*s,1.304,.606,14.169,.149)
        m.box('Gold',0,18.21*s,14.438,40.238,.476,.327)
        m.box('Brass',0,18.14*s,14.706,40.351,.289,.211)
        m.box('Gold',0,18.142*s,16.548,40.18,.212,.152)
    m.arch('Gold',-20.13,0,8.781,4.,4.625,.458,.388,20)
    m.arch('Brass',-20.128,0,8.782,4.431,4.989,.448,.256,20)
    m.box('Wine',-20.707,0,15.739,1.172,36.4,3.002)
    m.box('Brass',-20.176,0,14.55,.387,36.42,.403)
    m.box('Shadow',0,0,17.763,43.4,38.,.584)
    # Vaulted mouldings, overhead crown, and the house chandeliers.
    for x in (-16.,-8.,0.,8.,16.):
        m.arch('Brass',x,0,14.519,18.213,2.898,.504,.326,24)
        m.arch('Gold',x,0,14.365,18.117,2.863,.241,.168,24)
    for x in (-11.,7.):
        m.spindle('Tarnish',x,0,[(13.72,.202),(16.522,.164),(17.17,.586),
                                    (17.46,2.583)],12)
        for r,z,n in ((2.035,13.719,16),(1.149,12.548,12)):
            m.spindle('Brass',x,0,[(z-.33,.22),(z-.116,r),(z,r)],n)
            m.spindle('Gold',x,0,[(z-.04,r+.08),(z+.142,r+.08)],n)
            for j in range(n):
                t=tau*j/n
                a,b=x+r*cos(t),r*sin(t)
                m.spindle('Amber',a,b,[(z+.029,.137),(z+.295,.193),(z+.57,.073)],6)
                m.beam('Brass',(a,b,z),(x,0,z+1.155),.067)
                m.spindle('Or',a,b,[(z-.815,.028),(z-.432,.145),(z-.053,.045)],5)
    m.box('Wine',21.08,0,8.719,.104,38.91,17.63)
    for s in (-1,1):
        m.box('Shadow',20.492,s*18.52,8.701,2.402,.753,17.597)
    curtain(m,20.787,0,36.,16.823,-.132,40)
    for s in (-1,1):
        m.spindle('Tarnish',20.8,15.965*s,[(0,.827),(.69,.789),(1.,.573),(12.4,.496),
                                            (13.,.937),(14.427,.937)],12)
        m.spindle('Gold',20.8,15.965*s,[(.49,.896),(.668,.896)],12)
        for k in range(5):
            t=k*pi/6+pi*.67
            m.box('Gold',20.833+.58*cos(t),15.965*s+.58*sin(t),6.719,.109,.176,11.411,t)
        for j in range(6):
            z=j*2.166
            m.box('Brass',20.22,15.955*s,z+.807,.128,.816,.071)
            m.box('Flame',20.152,15.955*s,z+.845,.077,.268,.317)
        # Side tails are drawn back into a knot, in five swooping folds.
        for j in range(5):
            y=s*(11.898+j*.471)
            m.path(('Maroon','Wine','Velvet','Damask','Maroon')[j],
                   [(20.195,y,0),(20.231,y+.476*s,2.431),(20.174,14.761*s,5.07),
                    (20.233,y-.876*s,8.119),(20.346,y-2.988*s,11.449),
                    (20.312,y-5.176*s,14.476)],.328,.667)
        m.box('Gold',20.254,14.729*s,5.243,.74,.811,.545)
        m.spindle('Or',20.152,14.681*s,[(3.682,.162),(4.18,.043),(5.172,.056)])
        for i in range(6):
            radius=i*2.112+1.27
            m.spindle('Amber',20.122,radius*s,[(.031,.102),(.111,.173),(.261,.134)],7)
    for j in (-1,0,1):
        m.arch('Wine',20.157,j*9.91,15.795,5.13,2.387,.19,2.058,22,pi,tau)
        for k in range(3):
            m.arch(('Gold','Velvet','Or')[k],20.014,j*9.91,15.013-k*.202,
                   5.014,2.241,.119,.15,18,pi,tau)
    m.arch('Brass',20.182,0,14.296,1.628,1.617,.29,.591,22,0,tau)
    m.arch('Or',20.043,0,14.296,1.902,1.911,.239,.092,24,0,tau)
    # Central scallop with fluting.
    for i in range(13):
        t=pi*i/12
        m.beam('Gold',(20.017,.327*cos(t),13.573),
               (20.017,1.322*cos(t),14.002+1.424*sin(t)),.112,.16)


def dress_form(m,x,y,h,cloth):
    m.spindle('Varnish',x,y,[(0,.298),(.098,.238),(.146,.056),(1.51,.033)])
    m.spindle('Tarnish',x,y,[(.143,.104),(.241,.054),(.258,.084),(.312,.042)])
    levels=[(.798,.185,.243),(.927,.19,.246),(1.086,.116,.157),
            (1.218,.14,.181),(1.311,.19,.213),(1.446,.126,.263),
            (1.51,.115,.247),(1.57,.069,.075),(1.642,.065,.071)]
    m.loft(cloth, [[(x+w*cos(j*tau/12),y+d*sin(j*tau/12),z*h)
                    for j in range(12)] for z,w,d in levels])
    m.spindle('Gold',x,y,[(1.638*h,.072),(1.687*h,.079),(1.738*h,.029)])
    for t in (.848,-.848):
        m.path('Burl',[(x+w*cos(t),y+d*sin(t),z*h) for z,w,d in levels[1:-1]],.014)
    # Measuring tape.
    m.path('Salt',[(x+.21,y-.07,.889*h),(x+.142,y-.063,1.076*h),
                   (x+.197,y-.081,1.346*h),(x+.116,y-.111,1.53*h),
                   (x-.07,y-.07,1.575*h)],.045,.024)


def workshop(m):
    # Plastered bays and a shared intake of cold light.
    m.box('Moss',-1.369,0,2.5,.262,10,5.0)
    for i in range(3):
        y=3.271*(i-1)
        m.box('DarkAshlar',-1.18,y,2.5,.19,3.015,4.61)
        sash(m,-1.072,y,1.376,2.16,2.501,'Fog',arched=True)
        m.box('Oak',-1.018,y,.689,.341,3.058,1.286)
        m.box('Varnish',-1.038,y,.723,.388,2.783,1.017)
        for s in (-1,1):
            m.box('Varnish',-1.119,y+1.571*s,2.489,.316,.234,4.921)
            m.beam('IronBlue',(-.979,y+1.571*s,3.85),(-.979,y+.823*s,4.684),.133)
    m.box('Burl',-1.026,0,4.902,.416,10,.232)
    m.box('Oak',-.926,0,1.147,.421,10,.133)
    # Treadle sewing machine and handwheel on a worn oak worktable.
    m.box('Oak',.161,-.376,.913,1.262,3.342,.133)
    for i in range(4):
        x=.631 if i%2 else -.299
        y=1.117 if i//2 else -1.834
        m.spindle('Varnish',x,y,[(0,.076),(.17,.04),(.51,.092),(.829,.055),(.881,.085)])
    m.box('Varnish',.142,-.423,.228,.11,3.,.115)
    m.box('Tarnish',.176,-.362,1.005,.478,.948,.055)
    m.box('Iron',.176,-.362,1.051,.423,.89,.062)
    m.box('Iron',.163,-.621,1.252,.175,.156,.38)
    m.box('Iron',.163,-.364,1.41,.176,.656,.109)
    m.box('Iron',.163,-.072,1.34,.136,.131,.242)
    m.box('Brass',.163,-.072,1.132,.028,.037,.194)
    m.arch('Tarnish',.261,-.63,1.344,.183,.183,.051,.042,16,0,tau)
    for j in range(3):
        a=j*pi/3
        m.beam('Iron',(.26,-.63+.187*cos(a),1.344+.187*sin(a)),
               (.26,-.63-.187*cos(a),1.344-.187*sin(a)),.013)
    m.box('Maroon',.161,.76,.999,1.304,.523,.04)
    m.box('Velvet',.812,.76,.69,.039,.523,.617)
    m.box('Brass',.837,.76,.427,.023,.523,.017)
    for j in range(8):
        y=-1.79+.194*(j%4)
        x=.148+.297*(j//4)
        mat=('Velvet','Fold','Sapwood','Tarnish')[j%4]
        m.spindle('Lace',x,y,[(.978,.093),(1.018,.093),(1.018,.041),
                               (1.163,.041),(1.163,.093),(1.19,.093)])
        m.spindle(mat,x,y,[(1.018,.079),(1.165,.079)])
    dress_form(m,.172,-4.023,1.091,'Sapwood')
    dress_form(m,.817,-3.18,.97,'Lace')
    dress_form(m,.241,3.338,1.065,'Fold')
    for z,r in ((.212,.919),(.457,.876),(.692,.733),(.943,.529),(1.08,.377)):
        m.spindle('Tarnish',.241,3.338,[(z,r-.01),(z,r+.01),(z+.033,r+.01),
                                         (z+.033,r-.01),(z,r-.01)],13,caps=False)
    for j in range(9):
        a=tau*j/9
        m.path('Lead',[(.241+cos(a)*r,3.338+sin(a)*r,z) for z,r in
                      ((.217,.926),(.69,.737),(1.097,.391),(1.174,.122))],.029)
    # Pulley and the seam of the Pall.
    for s in (-1,1):
        m.beam('Oak',(-1.198,s*4.732,4.827),(1.342,s*4.732,4.827),.177,.142)
        m.arch('Brass',1.143,s*4.728,4.417,.277,.277,.15,.104,12,0,tau)
        m.box('Iron',1.141,s*4.727,4.587,.062,.106,.47)
        m.box('Burl',1.151,s*4.483,2.984,.036,.036,2.834)
    m.box('Oak',1.132,0,4.416,.179,9.572,.16)
    for j in range(20):
        y=-4.638+j*.4882
        h=3.691-.044*y*y
        m.box('Pall',1.16,y,4.36,.2,.5,.226)
        m.box(('Pall','Fold')[j%2],1.181,y,(4.411+h)*.5,.12,.5,4.411-h)
        m.box('Fringe',1.193,y,h+.064,.132,.5,.037)


# Stone masonry, ironwork and ornament. Each atelier projects its own
# relief from the blocked-out structural surfaces above.
PALETTE.update({
    "Damp": "303541", "Aegean": "486767", "Turquoise": "659085",
    "Blood": "5A2932", "Sanguine": "6B3741", "Carmine": "763F42",
    "Stock": "703C38", "OldStock": "593638", "Buff": "936765",
    "WetBrick": "54393F", "DirtyBrick": "503534", "Coal": "271F29",
    "Waxed": "231B18", "Lime": "B8B6A1", "Pitted": "786F64",
    "Storm": "4B4747", "Grime": "433A31", "Limestone": "9A9283",
    "Smoked": "2A2C39", "WetSlate": "394250", "Verdant": "2C5444",
    "Olive": "677B48", "Malachite": "266A56", "Wormwood": "849665",
    "Bruise": "583549", "Pollen": "B88140", "Sepal": "54704E",
    "Redbud": "94414D", "Nightshade": "412338", "Paper": "BCAB8A",
    "Frost": "9FAAB0", "Stain": "784F38", "Saffron": "DEA354",
})
stones = ('Storm','DarkAshlar','Ashlar','Stone','Pitted','Ashlar')
bricks = ('Brick','Stock','OldStock','WetBrick','Sanguine','DirtyBrick',
          'Weathered','Weathered','Blackened','Soot','Clay','Carmine')


def shard(m,mat,pts):
    """The two sides of a paper, leaf or piece of glass."""
    m.face(mat,*pts)
    m.face(mat,*reversed(pts))


def ball(m,mat,p,rad,n=8,h=5):
    x,y,z=p
    a,b,c=rad
    m.loft(mat,[[(x+a*cos(tau*j/n)*cos(k),y+b*sin(tau*j/n)*cos(k),z+c*sin(k))
                  for j in range(n)] for k in [-1.48+2.96*i/h for i in range(h+1)]])


def roll(m,mat,points,radii,n=6):
    # Sweep tubes and taper carved ridges along a bent centreline.
    points=list(map(V,points))
    rows=[]
    tangent=None
    for j,p in enumerate(points):
        fwd=(points[min(j+1,len(points)-1)]-points[max(j-1,0)]).normalized()
        if tangent is None or abs(tangent.dot(fwd))>.99:
            tangent=fwd.orthogonal().normalized()
        else:
            tangent=(tangent-fwd*tangent.dot(fwd)).normalized()
        left=fwd.cross(tangent)
        r=radii[j] if isinstance(radii,(tuple,list)) else radii
        rows.append([p+(tangent*cos(i*tau/n)+left*sin(i*tau/n))*r for i in range(n)])
    m.loft(mat,rows)


def flute(m,mat,x,y,z,r,h,n=6):
    m.spindle(mat,x,y,[(z,.79*r),(z+.061*h,1.19*r),(z+.151*h,r),
                      (z+.936*h,.76*r),(z+h,1.097*r)],n)


def facing(m,mat,x,y,z,w,h):
    # Hard weather lip, damp mortar joint below. Surface normals face +X.
    x1=x+rng.uniform(.003,.017)
    l=y+w/2
    r=y-w/2
    t=z+h/2
    b=z-h/2
    m.face(mat,(x1,r,b),(x1,l,b),(x1,l,t),(x1,r,t))
    if rng.random()<.33:
        m.face(rng.choice(('Soot','Damp','Storm')),(x,r,b-.014),(x,l,b-.014),(x1,l,b),(x1,r,b))


def wink(m,x,y,z,w,h):
    """Broken sashes, dark reflections in surviving sections."""
    for k,(lo,hi) in enumerate(((0,.45),(.45,.84),(.84,1))):
        for s in (-1,1):
            l=y+w*s*.454
            r=y+w*s*.028
            l,r=max(l,r),min(l,r)
            t=z+h*hi-.031
            b=z+h*lo+.031
            q=x+.111
            v=rng.uniform(.13,.87)
            m.face(rng.choice(('Ink','Glass','Damp','Smoked')),
                   (q,r,b),(q,l,b),(q,l,t),(q,r,t))
            if rng.random()<.22:
                q+=.004
                m.face('Ink',(q,r,b),(q,l,b),(q,l,b+(t-b)*v),(q,r+.174,t))
                m.face('Tin',(q,l,b+(t-b)*v),(q,l,b+(t-b)*v+.018),(q,r+.174,t))
            else:
                q+=.003
                m.face(rng.choice(('Fog','IronBlue','Slate','Glass')),
                       (q,r,b+(t-b)*v),(q,l,t-.013),(q,r,t))
    for s in (-1,1):
        m.box('DarkAshlar',x+.145,y+s*.478*w,z+h*.51,.078,.043,h)
        m.box('Storm',x+.125,y+s*.356*w,z-.218,.211,.181,.172)
        m.box('Limestone',x+.219,y+s*.36*w,z-.211,.058,.178,.047)
    m.box('Stone',x+.151,y,z-.016,.39,w+.51,.058)
    m.box('Slate',x+.181,y,z+.048,.19,w-.077,.045)


def dressing(m,ruined=False):
    # Accreted brick courses. Keep a straight running bond at party walls.
    pitch=.171
    for j in range(69):
        z=.104+j*pitch
        if not ruined and z<3.098:
            continue
        for k in range(21):
            y=(k-10)*.462+.213*(j%2)
            if ruined and y>-.645:
                continue
            bays=(-3.65,-1.646) if ruined else (-4,-2,0,2,4)
            phase=(z-.477)%2.925 if ruined else (z-3.68)%3.065
            if phase<(1.88 if ruined else 2.029) and min(abs(y-c) for c in bays)<.523:
                continue
            facing(m,rng.choice(bricks),3.501,y,z,.448,.161)
    # Cut and battered corner stones.
    for s in (-1,1):
        if ruined and s==1:
            continue
        for j in range(22):
            z=.32+.524*j
            w=.316+.112*(j%2)
            if not ruined and z<3.11:
                continue
            m.box(rng.choice(stones),3.384,s*(4.91-w*.5),z,.345,w,.506)
            m.face('Limestone',(3.56,(4.91-w)*s,z+.237),(3.56,4.91*s,z+.237),
                   (3.56,4.91*s,z+.255),(3.56,(4.91-w)*s,z+.255))
    if ruined:
        return
    # Copper downpipes and Gothic copper finials.
    for sign in (-1,1):
        y=sign*4.79
        m.path('Patina',[(3.66,y,11.98),(3.702,y,12.31),(3.811,y,12.51)],.17)
        m.spindle('Oxide',3.684,y,[(11.938,.101),(12.026,.187),(12.131,.204),
                                     (12.235,.234)],8)
        m.spindle('Tarnish',3.69,y,[(12.115,.237),(12.151,.237)],8)
        m.spindle('Iron',-.181,sign*4.533,[(15.431,.137),(15.896,.061),(16.076,.092),
                                         (16.23,.054),(16.733,.008)],7)
    # Projecting first floor bay window boxes and cast rail.
    for y in (-2.,2.):
        m.box('Stone',3.736,y,3.566,.771,2.341,.163)
        m.box('Storm',3.827,y,3.447,.56,2.156,.119)
        for dz in (.13,.617,.911):
            m.box('Iron',4.067,y,3.614+dz,.068,2.17,.064)
            for s in (-1,1):
                m.box('Iron',3.785,y+1.052*s,3.614+dz,.536,.062,.064)
        for j in range(12):
            y1=y+(j-5.5)*.189
            m.box('Oxide',4.06,y1,4.088,.042,.042,.95)
            if j%2:
                z=4.192
                m.panel('Brass',4.067,.06,[(y1+.07,z),(y1,z+.138),(y1-.07,z),(y1,z-.138)])
        for j in range(5):
            m.arch('Patina',4.07,y+(j-2)*.37,4.242,.167,.199,.041,.031,7,pi,tau)
    # Shop pilasters, door carving and hardware.
    for j in range(6):
        y=-4.85+1.94*j
        flute(m,'Patina',3.91,y,.647,.092,1.787)
        for z,r in ((.701,.138),(.806,.111),(2.347,.111),(2.429,.171)):
            m.spindle('Brass',3.91,y,[(z,r),(z+.046,r)],8)
        m.box('Oxide',3.92,y,.377,.093,.277,.439)
        m.box('Patina',3.991,y,.371,.061,.215,.369)
    for y in (-3.88,-1.94,1.94,3.88):
        m.box('Iron',3.839,y,.517,.035,1.495,.604)
        m.box('Oxide',3.869,y,.501,.033,1.385,.523)
        m.box('Patina',3.922,y,.842,.126,1.731,.048)
        for i in (-1,0,1):
            m.box('IronBlue',3.822,y+i*.455,2.297,.13,.435,.321)
            m.arch('Patina',3.872,y+i*.455,2.141,.21,.287,.042,.051,7)
            m.panel('Brass',3.931,.071,[(y+i*.455+.042,2.276),(y+i*.455,2.393),
                                       (y+i*.455-.042,2.276),(y+i*.455,2.179)])
        for s in (-1,1):
            m.box('Tarnish',3.892,y+s*.544,.506,.034,.013,.373)
            m.box('Tarnish',3.892,y,.507+s*.186,.034,1.11,.012)
    for z in (2.461,2.941):
        m.box('Patina',3.76,0,z,.596,9.896,.066)
    for j in range(24):
        y=(j-11.5)*.409
        m.box('DarkAshlar',3.581,y,3.247,.267,.172,.133)
        m.box('Pitted',3.583,y,12.093,.289,.174,.171)
    for s in (-1,1):
        m.box('Burl',3.827,.387*s,.591,.048,.644,.626)
        m.box('Walnut',3.846,.387*s,.591,.065,.521,.478)
        m.box('Tarnish',3.901,.141*s,.99,.086,.121,.396)
        m.arch('Gold',3.951,.14*s,.997,.079,.102,.029,.021,10,0,tau)
        m.box('Burl',3.845,.393*s,1.62,.047,.579,.049)
        m.box('Burl',3.845,.393*s,1.613,.047,.061,.987)
        # Painted shutter and leaking lintel.
        for i in range(4):
            m.beam('Varnish',(3.877,s*(3.011+.38*i),1.045),
                   (3.889,s*(3.177+.383*i),1.4+rng.random()*.67),.048,.302)
        m.beam('Oak',(3.991,s*2.994,1.311),(3.991,s*4.44,1.058),.076,.127)
    m.box('Pitted',3.781,0,.081,.923,2.183,.164)


def disrepair(m):
    # Shattered side rooms preserve cross-section of domestic life.
    for i in range(4):
        z=i*2.925
        for j in range(8):
            z1=z+j*.325
            l=.132+rng.random()*.217
            y=-.279+rng.uniform(-.091,.096)
            m.box(rng.choice(bricks),3.314,y,z1+.125,.453,l,.277)
            if j%2:
                m.box('Brick',3.054,y+.203,z1+.121,.307,.202,.265)
        # Iron grates with herringbone hearth brick.
        for j in range(7):
            m.box('Iron',-2.695,1.501+.116*j,z+.627,.033,.034,.707)
        m.box('IronBlue',-2.696,1.868,z+.463,.049,.901,.071)
        for s in (-1,1):
            flute(m,'DarkAshlar',-2.702,1.86+s*.587,z+.275,.093,.946)
        for j in range(10):
            m.box('Oak',-3.28,j*.43,z+.446,.131,.406,.456)
            m.box('Burl',-3.242,j*.43,z+.664,.164,.424,.065)
        # Forsaken chair under the mantel, overturned on one storey.
        x=-.823+.21*i
        y=2.31+.263*(i%2)
        first=len(m.verts)
        m.box('Oak',x,y,z+.671,.411,.457,.082)
        for s in (-1,1):
            m.box('Burl',x-.201,y+.19*s,z+.664,.054,.054,1.016)
            m.box('Burl',x+.179,y+.19*s,z+.407,.054,.054,.454)
        for j in range(3):
            m.box('Varnish',x-.193,y,z+.89+j*.123,.041,.413,.074)
        if i==1:
            for j in range(first,len(m.verts)):
                a,b,c=m.verts[j]
                m.verts[j]=(x+c-z-.54,b,z+.395-(a-x))
        # Unfinished wainscot, suspended joists and wallpaper scraps.
        for j in range(10):
            xx=rng.uniform(-1.844,1.73)
            yy=j*.388
            m.beam('Oak',(xx,yy,z+.167),(xx+.471,yy+.066,z-.112),.173,.102)
        for j in range(4):
            x1=rng.uniform(-1.014,2.761)
            h=rng.uniform(.26,1.195)
            m.beam('Iron',(x1,.21,z+2.691),(x1+.253,.61,z+2.691-h),.046)
        for j in range(9):
            y1=.161+j*.477
            shard(m,rng.choice(('Blush','Dress','Lace','Paper')),
                  [(-3.26,y1,z+2.658),(-3.26,y1+.278,z+2.658),
                   (-3.202,y1+.268,z+2.531),(-3.179,y1+.081,z+2.141+rng.uniform(-.721,.348))])
    # Broken, splintered timbers and patched boards.
    for i in range(7):
        a=rng.uniform(.112,1.822)
        m.beam('Varnish',(3.59,-.279,2.936+i*1.188),
               (2.256,a,2.461+i*1.188),.176,.109)
    m.beam('IronBlue',(-3.2,4.51,10.5),(2.831,3.008,7.386),.219,.214)
    m.beam('Burl',(-3.02,4.31,10.5),(2.961,2.812,7.474),.084,.149)
    for j in range(12):
        m.beam('Burl',(3.42,-.175,11.711),(-2.206,2.61+j*.168,12.35+j*.041),.052,.135)


def saint(m):
    """Worn winged keystone, in the language of the cemetery gargoyles."""
    # Separate planes for brow, a long fluted snout and deep-set sockets.
    m.taper('Storm',[(2.124,0,8.751,.294,.492),(2.261,0,9.142,.717,.79),
                    (2.26,0,9.723,.659,1.155),(2.066,0,10.452,.422,.667)])
    ball(m,'Stone',(2.562,0,9.515),(.314,.528,.678),12,9)
    for s in (-1,1):
        ball(m,'DarkAshlar',(2.784,.197*s,9.604),(.132,.193,.126))
        ball(m,'Tarnish',(2.901,.197*s,9.592),(.072,.098,.046))
        roll(m,'Limestone',[(2.925,.04*s,9.628),(2.94,.195*s,9.746),
                            (2.818,.41*s,9.79),(2.719,.552*s,9.872)],
             [.062,.098,.085,.013])
        roll(m,'Pitted',[(2.698,.136*s,9.976),(2.467,.411*s,10.289),
                        (2.342,.621*s,10.548),(2.42,.693*s,10.819)],
             [.14,.098,.066,.005])
        ball(m,'Pitted',(2.874,s*.158,9.272),(.254,.213,.177))
        # Relief beats of a broken halo merging into hooked wing ribs.
        for j in range(8):
            k=j/7
            fin=[(2.226,(.352+k*.108)*s,9.916-.893*k),
                 (2.153,(.955-.062*k)*s,10.129-.785*k),
                 (2.088,(1.469-.317*k)*s,10.388-.821*k),
                 (1.99,(2.063-.682*k)*s,10.509-1.084*k)]
            roll(m,('Stone','Travertine','Pitted')[j%3],fin,[.183,.146,.116,.013],6)
        # Worn cheeks.
        for j in range(6):
            y=(.321+.031*j)*s
            roll(m,stones[j],[(2.624,y,9.816),(2.779,y+.087*s,9.577),
                              (2.724,y+.12*s,9.233),(2.336,y+.022*s,8.779-.026*j)],
                              [.092,.114,.094,.013])
    roll(m,'Limestone',[(2.766,0,9.909),(2.822,0,9.664),(3.052,0,9.397),
                         (3.102,0,9.352)],[.103,.087,.145,.081])
    m.box('Storm',2.801,0,9.128,.693,.481,.151)
    m.box('Ink',3.156,0,9.117,.064,.375,.092)
    m.box('Oxide',3.166,0,9.044,.092,.444,.047)
    for i in range(7):
        m.beam('Grime',(2.64,(i-3)*.057,9.137),(2.572,(i-3)*.039,8.913-.082*cos(i)),
               .069,.055)


def rosace(m,x,y,z,r):
    """Flush pierced rose with six leaded petals."""
    m.panel('Ink',x,.098,[(y+r*cos(tau*j/24),z+r*sin(tau*j/24)) for j in range(24)])
    m.arch('Limestone',x+.101,y,z,r,r,.186,r*.126,24,0,tau)
    m.arch('Oxide',x+.132,y,z,r*.846,r*.846,.114,r*.056,24,0,tau)
    for j in range(6):
        t=tau*j/6
        def point(q,v=0):
            return (y+r*(cos(t)*q-sin(t)*v),z+r*(sin(t)*q+cos(t)*v))
        m.panel(('Saffron','Pollen','Stain')[j%3],x+.068,.032,
                [point(.123),point(.574,-.203),point(.82),point(.574,.203)])
        # Diamond-shaped seed of light inside each stained glass panel.
        m.panel('Flame',x+.094,.016,[point(.392),point(.59,-.046),
                                         point(.723),point(.59,.046)])
        roll(m,'Travertine',[(x+.11,*v) for v in (
             point(.123),point(.558,-.267),point(.811),point(.558,.267),point(.123))],
             r*.058,5)
    m.arch('Stone',x+.161,y,z,r*.213,r*.213,.157,r*.116,12,0,tau)
    ball(m,'Gold',(x+.176,y,z),(.125,r*.116,r*.116),8,4)


def vaulted_face(m):
    """One side of the high viaduct. Mirrored around Z to meet both streets."""
    # Wedge-shaped stones in two alternating bands and etched ribs.
    z=4.759
    for j in range(25):
        a,b=pi*j/25,pi*(j+1)/25
        m.arch(rng.choice(stones),1.951,0,z,4.864,4.864,
               rng.uniform(.188,.284),.428,2,a+.004,b-.004)
        m.arch(rng.choice(('Limestone','Travertine','Pitted')),2.033,0,z,
               5.221,5.221,.164,.137,2,a+.005,b-.005)
        if j%2==0:
            t=(a+b)*.5
            m.panel('Tarnish',2.151,.162,
                    [(r*cos(t+u),z+r*sin(t+u)) for r,u in
                     ((4.661,0),(4.882,-.023),(5.13,0),(4.871,.023))])
    for radius,mat in ((4.553,'Travertine'),(4.676,'Storm'),(5.339,'Storm')):
        m.arch(mat,2.096,0,z,radius,radius,.143,.107,42)
    saint(m)
    for s in (-1,1):
        y0=s*5.771
        # Massive stepped buttresses, hooded side niches, two spandrel windows.
        m.taper('DarkAshlar',[(2.031,y0,0,.698,1.574),(2.067,y0,.869,.811,1.486),
                            (1.974,y0,1.129,.581,1.361),(1.912,y0,7.07,.313,1.006)])
        for j in range(9):
            level=.16+.489*j
            for k in range(4):
                facing(m,rng.choice(stones),1.929,y0+(k-1.5)*.59,level,.566,.473)
        for v in (-1,1):
            t=y0+v*.716
            flute(m,'Stone',2.106,t,.934,.174,3.226,9)
            flute(m,'Pitted',2.085,t,4.781,.142,2.081,8)
            flute(m,'DarkAshlar',2.003,t,7.038,.107,.643,8)
            for h,r in ((1.107,.245),(4.061,.228),(4.926,.166),(6.839,.171)):
                m.spindle('Limestone',2.113,t,[(h,r),(h+.078,r)],8)
        for h,w,d in ((.131,2.29,1.),(.772,2.149,.931),(1.083,1.974,.728),
                      (4.162,2.061,.817),(4.533,2.34,.926),(4.751,2.101,.75),
                      (6.858,1.894,.746)):
            m.box('Ashlar',2.041,y0,h,d,w,.194)
            m.box('Travertine',2.081,y0,h+.077,d+.058,w+.058,.07)
        for k in range(13):
            h=5.411+.383*k
            for j in range(8):
                d=1.59+j*.682
                if d<6.89 and d**2+(h-4.759)**2>5.666**2:
                    facing(m,rng.choice(stones),1.886,d*s,h,.659,.353)
        # Lancet niche carved above the carved archivolts.
        m.panel('Damp',2.193,.101,[(y0-.63,1.266),(y0+.63,1.266),
                (y0+.63,3.327),(y0,3.997),(y0-.63,3.327)])
        for t in (-1,1):
            m.path('Travertine',[(2.227,y0+.543*t,1.321),(2.227,y0+.543*t,3.192),
                            (2.227,y0+.397*t,3.616),(2.227,y0,3.996)],.089)
        # Miniature cowled mourner, the Pall drawn across the face.
        m.taper('Stone',[(2.324,y0,1.286,.476,.711),(2.326,y0,2.387,.266,.479),
                         (2.274,y0,2.896,.337,.633),(2.269,y0,3.237,.212,.27)])
        ball(m,'Limestone',(2.34,y0,3.119),(.239,.235,.331))
        ball(m,'Coal',(2.47,y0,3.113),(.133,.166,.212))
        for t in (-1,1):
            roll(m,'Pitted',[(2.252,y0+.18*t,2.947),(2.394,y0+.312*t,2.618),
                              (2.544,y0,2.372)],[.17,.131,.079])
            for j in range(3):
                q=t*(.057+j*.046)
                roll(m,'Pitted' if j==1 else 'Limestone',
                     [(2.451,y0+q,2.604),(2.452,y0+q*1.31,2.05),
                      (2.523,y0+q*1.932,1.253)],[.053,.071,.092],5)
        rosace(m,2.057,y0,8.481,.995)
        for j in range(3):
            m.arch('Travertine',2.083,y0+(j-1)*.422,6.143,.179,.453,.181,.101,7)
            m.box('Stone',2.113,y0+(j-1)*.422,5.507,.193,.196,1.221)
        # Gothic crenellation with damaged pinnacles.
        for j in range(5):
            y1=s*(1.282*j+.663)
            m.box('Stone',1.909,y1,11.157,.64,.836,.941)
            m.taper('Pitted',[(1.909,y1,11.546,.719,.893),
                              (1.909,y1,11.757,.576,.754)])
            m.box('Limestone',1.907,y1,11.572,.771,.896,.116)
            m.box('Damp',2.233,y1,11.201,.027,.359,.493)
            m.box('Tarnish',2.252,y1,11.234,.042,.095,.349)
            m.box('Tarnish',2.251,y1,11.236,.042,.265,.071)
        y1=s*5.786
        for dy,k in ((-.427,.757),(0,1.),(.427,.744)):
            x,y=1.938,y1+dy
            m.spindle('SlateDry',x,y,[(11.433,.239),(11.772,.196),(11.823,.236),
                         (12.017,.178),(11.479+k*1.374,.017)],7)
            m.spindle('Oxide',x,y,[(11.671,.241),(11.773,.241)])
    # Dentil frieze and drip cap.
    for i in range(35):
        t=(i-17)*.396
        m.box(rng.choice(('Pitted','Limestone','Ashlar')),2.103,t,10.373,.373,.272,.282)
    m.box('DarkAshlar',2.014,0,10.601,.651,14,.198)
    m.box('Travertine',2.109,0,10.76,.643,14,.153)
    m.box('Tarnish',2.226,0,10.654,.474,14,.059)


def heraldry(m):
    for j in range(2):
        i=len(m.verts)
        vaulted_face(m)
        if j:
            for k in range(i,len(m.verts)):
                x,y,z=m.verts[k]
                m.verts[k]=(-x,-y,z)
    for x in (-1.647,-.353,.353,1.647):
        m.arch('DarkAshlar',x,0,4.759,4.532,4.532,.21,.193,27)
        m.arch('Travertine',x,0,4.759,4.441,4.441,.112,.046,27)
        for s in (-1,1):
            flute(m,'Stone',x,s*4.586,.093,.173,4.726,8)


def tracery(m):
    # Fluted foot, leaded panes, rain hood and knotted bracket.
    for s in (-1,1):
        for y in (.589,.375):
            m.spindle('Brass',0,s*y,[(1.929,.013),(2.013,.043),(2.093,.029),(2.177,.004)],7)
        for y,z in ((.266,2.049),(.264,1.986)):
            d=1 if z>2 else -1
            roll(m,'Oxide',[(0,s*(y+(.257-.152*i/13)*cos(.46*i)),
                           z+d*(.169-.085*i/13)*sin(.46*i)) for i in range(14)],.018,5)
        roll(m,'Brass',[(0,s*.065,1.529),(0,s*.104,1.744),(0,s*.241,1.882),
                         (0,s*.459,1.993),(0,s*.52,2.06)],[.018,.027,.017,.022,.003],6)
        roll(m,'Tarnish',[(0,s*.599,2.043),(0,s*.409,2.121),(0,s*.214,2.276),
                         (0,s*.143,2.435),(0,s*.068,2.52)],[.009,.027,.018,.034,.006])
        for i in range(5):
            y1=.128+.01*i
            t=2.331+i*.039
            roll(m,'Patina',[(0,s*.078,t-.066),(0,s*y1,t),(0,s*y1*1.232,t+.041)],
                       [.021,.036,.002],5)
    for i in range(6):
        a=i*tau/6
        c,s=cos(a),sin(a)
        m.spindle('Tarnish',.328*c,.328*s,[(3.06,.002),(3.11,.029),(3.189,.027),(3.286,.004)],5)
        m.beam('Brass',(.344*c,.344*s,3.158),(.126*c,.126*s,3.319),.017)
        m.beam('IronBlue',(.073*c,.073*s,.717),(.063*c,.063*s,1.913),.021)
        def pane(j,h):
            t=(.196+.076*h)
            x=cos(a+tau/6)*j+c*(1-j)
            y=sin(a+tau/6)*j+s*(1-j)
            return (x*t,y*t,2.643+.475*h)
        for j in range(2):
            roll(m,'Iron',[pane(.5,.57),pane(.2+.6*j,.808),pane(.5,.961)],.009,4)
            roll(m,'Tarnish',[pane(j,.804),pane(.5,.287),pane(1-j,.02)],.007,4)
    m.spindle('Tarnish',0,0,[(.841,.092),(.863,.099),(.891,.091)],12)
    m.spindle('DarkAshlar',0,0,[(.002,.291),(.038,.291),(.065,.24)],12)


def tropical(m,p,angle,w,reach,lift,droop,mat,frame=5):
    v=V(p)
    f=V((cos(angle),sin(angle),0))
    g=V((-sin(angle),cos(angle),0))
    h=V((0,0,1))
    tip=rng.uniform(-.29,.29)
    def leaf(t,s):
        span=w*(.035+sin(pi*t)**.79)
        return (v+f*reach*t+g*(span*s+tip*t*t)+h*(lift*t-droop*t*t+
                s*span*.52*cos(t*4)-abs(s)*span*.296))
    for j in range(frame):
        a=j/frame
        b=(j+1)/frame
        for s in (-1,1):
            shard(m,mat,[leaf(a,0),leaf(a,s),leaf(b,s),leaf(b,0)])


def thicket(m):
    # Cast iron public planter with a tangled border of aspidistra and lilies.
    m.box('Oxide',0,0,.735,2.894,2.797,1.451)
    for z,d,h,mat in ((.094,2.985,.18,'Iron'),(.223,2.941,.074,'Brass'),
                      (1.281,2.93,.077,'Tarnish'),(1.417,3.004,.154,'Patina'),
                      (1.49,3.011,.044,'Brass'),(1.527,2.894,.03,'Soot')):
        m.box(mat,0,0,z,d,d-.098,h)
    for s in (-1,1):
        for t in (-1,1):
            flute(m,'IronBlue',s*1.347,t*1.312,.089,.151,1.439)
            m.spindle('Brass',s*1.347,t*1.312,[(1.288,.157),(1.423,.172),(1.64,.049)])
        for i in range(-5,6):
            u=i*.232
            for x,y in ((u,s*1.399),(s*1.449,u)):
                m.spindle('Turquoise',x,y,[(.257,.021),(.682,.061),(.814,.045),(1.268,.011)],4)
        for x,y in ((0,s*1.44),(s*1.478,0)):
            ball(m,'Brass',(x,y,.754),(.112,.112,.247),7,4)
    m.spindle('Burl',0,0,[(2.517,.152),(2.993,.135),(3.464,.214)],9)
    for i in range(5):
        z=2.569+i*.18
        m.spindle('Oak',0,0,[(z,.147+i*.014),(z+.077,.126+i*.014)],9)
    foliage=('Laurel','Briar','Olive','Malachite','Verdant','Leaf','Sepal','Fern')
    for i in range(55):
        a=i*2.39996
        r=rng.uniform(.22,1.19)
        d=1.6 if r<.6 else .79
        tropical(m,(r*cos(a),r*sin(a),1.478),a+rng.uniform(-.32,.32),rng.uniform(.119,.269),
                 rng.uniform(.82,1.277),d+rng.uniform(.42,1.41),rng.uniform(.909,1.731),rng.choice(foliage))
        if i%4==1:
            v=V((.8*cos(a),.8*sin(a),1.505))
            w=V((1.18*cos(a),1.18*sin(a),rng.uniform(1.823,2.433)))
            m.beam('Fern',v,w,.032)
            lily(m,*w,rng.uniform(.92,1.693))
    for i in range(13):
        a=i*2.39996
        tropical(m,(0,0,3.334),a,.26,1.413,rng.uniform(1.14,2.614),1.569,rng.choice(foliage))


def orangery(m):
    # Verdigris brackets with entwining garlands and collapsed climbers.
    for s in (-1,1):
        for j in range(10):
            x=j*4-18
            y=s*16
            m.arch('Patina',x,y-s*1.606,5.76,1.562,1.514,.091,.098,8,0 if s>0 else pi/2,pi/2 if s>0 else pi)
            m.arch('Tarnish',x,y-s*.463,6.426,.346,.35,.146,.092,9,0,tau)
            m.spindle('Brass',x,y,[(5.337,.223),(5.881,.322),(5.942,.349)])
            if j<9:
                pts=[(x+i/2,y-s*.236,6.323-1.456*sin(pi*i/8)) for i in range(9)]
                roll(m,'Verdant',pts,.043,4)
                for i,(u,v,w) in enumerate(pts):
                    if rng.random()<.48:
                        continue
                    h=rng.uniform(.61,2.807)
                    roll(m,'Laurel',[(u,v,w),(u+.07,v,w-.5*h),(u-.24,v,w-h)], [.036,.024,.004],4)
                    for n in range(7):
                        a=rng.uniform(-.43,.43)-pi*.5*s
                        tropical(m,(u-.029*n,v,w-.125*n*h),a,.152,.234,.009,.215,rng.choice(('Leaf','Laurel','Verdant','Olive')),2)
    for x in (-17.89,17.89):
        for side in (-1,1):
            for n in range(6):
                y=side*(5.965+n*1.795)
                m.arch('Oxide',x,y,5.37,.898,.827,.13,.117,7)
                m.spindle('Brass',x,y-.898*side,[(.79,.092),(5.362,.092),(5.518,.153)],6)
        for n in range(10):
            a=tau*n/10
            m.arch('Patina',x,.883*sin(a),11.987+.883*cos(a),.296,.296,.134,.066,7,0,tau)


def slates(m):
    for row in range(10):
        z=12.494+.234*row
        x=3.793-.156*row
        w=9.683-.055*row
        for k in range(18):
            y=(k-9)*w/18
            v=y+w/18-.012
            mat=rng.choice(('Slate','WetSlate','WetSlate','Smoked','SlateDry'))
            m.face(mat,(x,y,z),(x,v,z),(x-.15,v,z+.23),(x-.15,y,z+.23))


def bake_relief():
    """Bake local ambient occlusion into non-emissive linear mesh colours.

    The source scenes remain editable with their original shared materials.
    Ray lengths stay short to preserve the dynamic sun and local gameplay lights.
    """
    from mathutils.bvhtree import BVHTree
    import struct
    path=HERE.parent/'AliceSlop/Content/Orra/district.orra'
    data=bytearray(path.read_bytes())
    magic,batches=struct.unpack_from('<4sI',data,0)
    assert magic==b'ORR1'
    offset=8
    axes=[]
    for i in range(9):
        t=i*2.39996
        r=math.sqrt((i+.45)/9)
        axes.append((cos(t)*r,sin(t)*r,math.sqrt(1.-r*r)))
    for _ in range(batches):
        name,part,count=struct.unpack_from('<32s16sI',data,offset)
        asset=name.split(b'\0')[0].decode()
        offset+=52
        mesh=bpy.data.objects[asset].data
        tree=BVHTree.FromPolygons([v.co for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
        cache={}
        for j in range(count):
            x,y,z,nx,ny,nz,r,g,b,lit=struct.unpack_from('<10f',data,offset)
            key=x,y,z,nx,ny,nz
            if lit:
                offset+=40
                continue
            if key not in cache:
                normal=V((nx,-ny,nz))
                u=normal.orthogonal().normalized()
                v=normal.cross(u)
                p=V((x,-y,z))*.01+normal*.005
                blocked=0.
                for a,b1,c in axes:
                    d=tree.ray_cast(p,u*a+v*b1+normal*c,1.359)[3]
                    if d is not None:
                        blocked+=(1.-d/1.36)
                # Slight mineral bloom on outward facing, unoccluded surfaces.
                factor=(1.046-.077*blocked)*(.87+.13*min(1,max(z,0)*.011))
                cache[key]=factor
            k=cache[key]
            struct.pack_into('<3f',data,offset+24,min(1,r*k),min(1,g*k),min(1,b*k))
            offset+=40
    assert offset==len(data)
    path.write_bytes(data)


def abandoned(m):
    # Water marks and missing bricks on the side wall of the cutaway.
    for side in (-1,1):
        for i in range(42):
            for j in range(13 if side<0 else 8):
                x=-3.202+j*.506-(i%2)*.253
                z=i*.266+.179
                if side>0 and (z>=9.51 or x>.306):
                    continue
                y=side*(4.883+rng.uniform(.001,.014))
                w=.238
                if rng.random()<.12:
                    continue
                m.face(rng.choice(bricks),(x+w*side,y,z-.12),(x-w*side,y,z-.12),
                       (x-w*side,y,z+.12),(x+w*side,y,z+.12))
    # Shredded waterlogged damask drapery. The sagging curtain rod
    # spans one room where only three walls survived.
    for story in (1,3):
        z=2.925*story
        end=3.763 if story==3 else 2.16
        m.beam('Brass',(-1.448,-.281,z+2.628),(-1.038,end+.234,z+2.366),.071)
        for k in range(14):
            y=-.172+.123*k
            h=rng.uniform(.168,.737)+2.097*(1-k/15)**.6
            if k in (5,9,11):
                h*=.492
            def remnant(t,j):
                v=(k+j)/14.
                return (-1.448+.418*(y+.124*j)/end+.088*cos((k+j)*pi)+.564*t*t,
                        y+.124*j-.518*t*v+.169*t*t,
                        z+2.564-.262*(y+.124*j)/end-h*t)
            col=('Maroon','Wine','Maroon','Shadow')[k%4]
            for i in range(5):
                shard(m,col,[remnant(i*.2,0),remnant(i*.2,1),
                            remnant((i+1)*.2,1),remnant((i+1)*.2,0)])
            if k%2==1:
                a=V(remnant(.992,0))
                m.beam('Tarnish',a,a+V((.033,0,-rng.uniform(.094,.27))),.027)
    for i in range(11):
        a=3.353-i*.282
        h=11.974+i*.132
        m.beam('Lead',(a,-4.64,h),(a,-.672,h),.064)
        for j in range(8):
            y=-4.571+j*.478
            z=11.861+(.25+i)*.141
            x=3.59-(.25+i)*.301
            if rng.random()<.29:
                continue
            shard(m,rng.choice(('Slate','WetSlate','SlateDry')),
                  [(x,y,z),(x,y+.471,z),(x-.28,y+.464,z+.135),(x-.279,y,z+.135)])
    # Remains of pendant lights hanging among the exposed joists.
    for k in range(3):
        h=k*2.925+2.917
        x=-.512
        y=2.713
        m.spindle('Tarnish',x,y,[(h-1.127,.019),(h-1.027,.094),
                              (h-.758,.026),(h-.734,.079),(h-.691,.028),(h,.019)],7)
        for i in range(5):
            a=i*tau/5
            u,v=cos(a),sin(a)
            roll(m,'Tarnish',[(x,y,h-.868),(x+.117*u,y+.117*v,h-.729),
                             (x+.292*u,y+.292*v,h-.88),(x+.37*u,y+.37*v,h-.821)],.022,5)
            m.spindle('Brass',x+.37*u,y+.37*v,[(h-.857,.041),(h-.776,.085),(h-.737,.068)],6)
            m.spindle('Lace',x+.37*u,y+.37*v,[(h-.737,.033),(h-.626,.026)],6)
    # Vigorous ivy beneath the outlet of the broken gutter.
    for k in range(10):
        y=-4.723+.168*k
        x=3.823
        h=rng.uniform(1.371,4.737)
        for j in range(10):
            z=11.99-h*j/10
            w=y+.067*sin(1.82*j)
            m.beam('Briar',(x,w,z),(x,y+.067*sin(1.82*(j+1)),z-h/10),.023)
            tropical(m,(x,w,z),.987*(-1)**j,rng.uniform(.079,.17),.184,.036,.244,
                     rng.choice(('Laurel','Briar','Verdant','Sepal')),2)


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    # Laid out in a library for inspection and editing in Blender.
    for asset,generate,origin in (
        ('house',terrace,(0,-29,0)),('ruin',ruin,(0,-18,0)),
        ('arch',viaduct,(0,-5,0)),('lamp',lamp,(8,2,0)),
        ('stall',flower_stall,(8,-2,0)),('palm',palm,(8,-7,0)),
        ('workshop',workshop,(0,8,0)),('station',station,(0,21,0)),
        ('garden',garden,(-33,20,0)),('opera',opera,(-33,-21,0))
    ):
        m=Stock()
        generate(m)
        if asset=='house': dressing(m)
        if asset=='ruin':
            dressing(m,True)
            disrepair(m)
        if asset=='ruin': abandoned(m)
        if asset=='arch': heraldry(m)
        if asset=='house': slates(m)
        if asset=='palm': thicket(m)
        if asset=='lamp': tracery(m)
        if asset=='garden': orangery(m)
        m.finish(asset,origin)
    bpy.context.view_layer.update()
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                view=area.spaces.active
                view.shading.color_type='MATERIAL'
                view.shading.show_cavity=True
                view.overlay.show_overlays=False
                view.region_3d.view_location=(-10,0,5)
                view.region_3d.view_distance=53
    from export_meshes import export_meshes
    export_meshes('district')
    bake_relief()
    bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'district.blend'),compress=True)


if __name__=='__main__':
    build()

