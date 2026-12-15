"""Bake Saint Orra's static substrate fields from the credited surface scans.

Run in Blender with --background --factory-startup --python-exit-code 1
--python Art/Foundry/quarry.py -- <output-dir>. No scene, network or renderer
required. The native build reads one typed, checksum-bound binary library.
"""
import bpy
from pathlib import Path
import sys, json, uuid, zlib, struct, hashlib
import numpy as np

ROOT = Path.cwd()
SRC = ROOT / "Art" / "Surfaces"
OUT = Path(sys.argv[sys.argv.index("--") + 1])
OUT.mkdir(parents=True, exist_ok=True)
DIM = 1024
SOURCES = {}
LAYERS = (
    ("Dressed", "beee5d4c-bc54-4fcb-ac85-5933877257d1", 100., 100.),
    ("RiverWall", "4e20e130-a815-4b9e-a63f-995f927f2938", 337., 337.),
    ("Countess", "608a3263-a6e8-44b4-b2e3-e2eedad32a37", 207.2, 203.2),
    ("Japanned", "56b40475-7c43-4d17-98d7-5016a53fcb6b", 100., 100.),
    ("Stock", "f0243cf5-8c4c-48cb-a17c-b13b1df76b21", 144., 200.),
    ("Track", "fdcc87a5-f577-4516-b20d-58a4b9d707c3", 450., 450.),
)
Y, X = np.mgrid[0:DIM,0:DIM].astype('f4')
Y = (Y + .5)/DIM
X = (X + .5)/DIM

def sat(x):
    return np.clip(x, 0., 1.)

def ramp(a, b, x):
    t = sat((x-a)/(b-a))
    return t*t*(3-2*t)

def scan(stone, kind):
    path = SRC / (stone+"_"+kind+".jpg")
    SOURCES[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
    image = bpy.data.images.load(str(path), check_existing=False)
    try:
        image.colorspace_settings.name = 'Non-Color'
        width, height = image.size
        if width != height or width not in (1024, 2048):
            raise ValueError("unexpected scan extent " + str(image.size))
        raw = np.empty(height * width * 4, dtype='f4')
        image.pixels.foreach_get(raw)
        # Blender's first row is the bottom. The GPU chart is top-down.
        a = raw.reshape(height,width,4)[::-1,:,:3]
        if kind == 'diff':
            a = np.where(a <= .04045, a/12.92, ((a + .055)/1.055)**2.4)
        if width == 2048:
            a = a.reshape(DIM,2,DIM,2,3).mean(axis=(1,3))
        return a.copy()
    finally:
        bpy.data.images.remove(image)

def blend(x,y,t):
    return x+(y-x)*t

def response(name):
    c, n, a = (scan(name,k) for k in ("diff","nor_dx","arm"))
    # Preserve the local hue, removing only the scan's prevailing cast.
    relative = c / np.maximum(.003, c.mean(axis=(0,1),dtype=np.float64).astype('f4'))
    return relative, n[:,:,:2]*2-1, a[:,:,1], a[:,:,0]

def field(width, height, seed):
    # Periodic, fixed input to asset compilation. No shader random lookups.
    grid = np.random.Generator(np.random.PCG64(seed)).random((height,width),dtype='f4')
    y,x = Y*height,X*width
    i,j = x.astype('i4'),y.astype('i4')
    a,b = ramp(0,1,x-i),ramp(0,1,y-j)
    def row(k):
        return blend(grid[k%height,i%width],grid[k%height,(i+1)%width],a)
    return blend(row(j),row(j+1),b).astype('f4')

def pigment(c, n, rough, ao, mask):
    return np.dstack((c*.5,ao)), np.dstack((.5+.5*n,rough,mask))

def bed():
    c,n,rough,ao = response("Castle")
    porous = ramp(.16,.64,ao)
    c = (.43+.57*c)*(.74+.34*porous[:,:,None])
    return pigment(c,n,.55+.36*rough,ao,1-porous)

def seam_free_stone():
    # In a small, solid cut member remove the layout of the tiled paving
    # plate. Read only the centres of uninterrupted stone, retaining the
    # registered, measured diffuse, normal and roughness variation. Blend
    # patches with a partition of unity around the tile boundary.
    c,n,rough,ao = response("Slate")
    a = np.dstack((c,n,rough,ao))
    radius = 42
    # Search a coarse lattice for regions with flat stone and no bed joints.
    picks=[]
    for y in range(radius,DIM-radius,32):
        for x in range(radius,DIM-radius,32):
            crop = a[y-radius:y+radius,x-radius:x+radius]
            depth = crop[:,:,6]
            energy = np.square(crop[:,:,3:5]).sum(axis=2)
            score = np.percentile(depth,1)-2*np.percentile(energy,99)-.3*crop[:,:,:3].std()
            picks.append((score,y,x))
    faces=[]
    for score,y,x in sorted(picks,reverse=True):
        if all((cx-x)**2+(cy-y)**2>72**2 for cy,cx in faces):
            faces.append((y,x))
        if len(faces)==36:
            break
    if len(faces)<16:
        raise ValueError("Too few unbroken stone centres")
    rng = np.random.Generator(np.random.PCG64(1892))
    q = np.zeros_like(a)
    ym,xm = np.mgrid[-32:32,-32:32]
    a0 = .5+.5*np.cos(np.pi*(np.arange(-32,32)+.5)/32)
    gain = (a0[:,None]*a0[None,:])[:,:,None].astype('f4')
    for cy in range(0,DIM,32):
        for cx in range(0,DIM,32):
            y,x=faces[rng.integers(len(faces))]
            patch = a[y-32:y+32,x-32:x+32].copy()
            # Avoid rotating a perturbation independently of its chart.
            if rng.integers(2):
                patch=patch[:,::-1]
                patch[:,:,3]*=-1
            if rng.integers(2):
                patch=patch[::-1]
                patch[:,:,4]*=-1
            q[(cy+ym)%DIM,(cx+xm)%DIM]+=gain*patch
    return q

def cut(q):
    # Chisel lines interrupted by a rougher run of stone.
    rake=field(64,31,217)
    scour=field(6,13,218)*.62+field(31,41,219)*.38
    marks=np.sin(2*np.pi*(Y*176+X*31+rake*.33)) * ramp(.28,.77,scour)
    v=.73+.43*field(10,7,226)+.11*scour-.084*marks
    slope=q[:,:,3:5]*1.33+np.dstack((.015*marks,.064*marks))
    return pigment((.37+.63*q[:,:,:3])*v[:,:,None],slope,.53+.3*q[:,:,5],q[:,:,6],scour)

def countess(q):
    # 8 slates of 254 mm with 5 mm joints, 10 courses of 203.2 mm.
    # 508 mm long. 101.6 mm of headlap. Lower arrises are exposed.
    v=Y*10
    course=np.floor(v)
    u=8*X+course*.5
    h=np.floor(u)
    pieces=np.random.Generator(np.random.PCG64(1865)).random((10,8,4),dtype='f4')
    id=pieces[course.astype('i4'),h.astype('i4')%8]
    breakage=(field(87,115,7)-.5)*.019+field(249,216,8)*.005
    x=u-h; y=v-course
    bottom=1-y+breakage+.022*(id[:,:,0]-.5)+.02*(x-.5)*(id[:,:,2]-.5)
    bottom-=ramp(.69,.95,id[:,:,3])*.072*ramp(.57,.89,field(91,88,12))
    groove=np.minimum(x,1-x)+breakage*.34
    lap=ramp(.003,.025,bottom)*ramp(.001,.026,y)
    mask=lap*ramp(.002,.021,groove)
    edge=(1-ramp(.009,.041,bottom))*ramp(-.01,.013,bottom)
    slope=q[:,:,3:5]*.93
    slope+=np.dstack(((1-ramp(.007,.027,groove))*np.sign(x-.5)*.34,.41*edge+.021*mask))
    tint=(.66+.57*id[:,:,1])*(.36+.64*mask)
    c=(.48+.52*q[:,:,:3])*tint[:,:,None]
    c[:,:,2]*=.92+.17*id[:,:,0]
    return pigment(c,slope,.32+.34*q[:,:,5]+.15*(1-mask),mask,edge)

def japan():
    c,n,r,ao=response('Metal')
    rust=ramp(.21,.81,r*.84+.4*(c[:,:,0]-c[:,:,2])+.28*(1-ao))
    return pigment(.67+.33*c,n,r,ao,rust)

def stock():
    # The full resolution diffuse and brick normal stay in their original
    # slots. Separate auxiliary records use the same independent charts.
    brick=scan('Brick','arm')
    wood=scan('Wood','arm')
    slope=scan('Wood','nor_dx')
    grime=field(4,3,117)*.46+field(17,5,118)*.32+field(66,23,119)*.22
    streak=field(93,5,120)*.42+field(218,13,121)*.25+field(19,3,122)*.33
    return np.dstack((brick[:,:,:2],grime,streak)),np.dstack((slope[:,:,:2],wood[:,:,1],wood[:,:,0]))

def track(q):
    # Fines, sandy silt and clean crushed shell occur together. Keep the
    # ridge direction and particle contours available to the optical path.
    field0=field(8,9,57)*.47+field(39,27,49)*.32+field(194,111,51)*.21
    grit=field(207,192,5)
    gravel=ramp(.67,.91,grit)*ramp(.44,.74,field0)
    tint=.45+.46*field0+.39*grit+.87*gravel
    c=(.61+.39*q[:,:,:3])*tint[:,:,None]
    p=.14*grit+.38*gravel
    a=.5*(np.roll(p,1,axis=1)-np.roll(p,-1,axis=1))
    b=.5*(np.roll(p,1,axis=0)-np.roll(p,-1,axis=0))
    return pigment(c,q[:,:,3:5]+np.dstack((a,b)),.78+.11*field0-.3*gravel,field0,gravel)

def bake():
    q=seam_free_stone()
    fields, rows = {'slot':'uint','crc':'uint','widthCm':'float','heightCm':'float'},[]
    functions=(lambda:cut(q),bed,lambda:countess(q),japan,stock,lambda:track(q))
    with (OUT/'Quarry.orra').open('wb') as file:
        file.write(struct.pack('<4sII',b'QRY1',DIM,len(LAYERS)))
        for i,((name,key,width,height),fn) in enumerate(zip(LAYERS,functions,strict=True)):
            file.write(uuid.UUID(key).bytes)
            crc=0
            for f in fn():
                if f.shape != (DIM,DIM,4) or not np.all(np.isfinite(f)):
                    raise ValueError(name)
                data=np.rint(255*sat(f)).astype('u1').tobytes()
                crc=zlib.crc32(data,crc)
                file.write(data)
            rows.append(dict(id=name,uuid=key,values=dict(slot=i,crc=crc,widthCm=width,heightCm=height)))
            print("Quarry",name,i,crc,flush=True)
    (OUT/'Quarry.json').write_text(json.dumps(dict(version=1,name="Quarry",fields=fields,resources=rows),indent=2)+'\n')
    (OUT/'Quarry.sha256').write_text(''.join(f"{h}  Art/Surfaces/{k}\n" for k,h in sorted(SOURCES.items())))
    print("Baked",len(rows),"layers from",len(SOURCES),"source planes",bpy.app.version_string)

if __name__=='__main__':
    bake()
