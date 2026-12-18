"""Generate volume-calibrated anatomy in Nell's bind frame, in mm.

Each contractile compartment is a closed loft. Cross section samples specify
breadth, depth, centre offset and twist. A group can contain several bellies
that share a force line. No topology or measurements come from a movie.
"""
import numpy as np
from math import pi

# Body mass is an explicit estimate, distinct from the moving dressed mass.
BODY_KG = 54.
CARRIED_KG = 5.
# mL/kg from Miller et al., Table 2. Never sum a group and its children.
SPRINT = dict(GluteMax=[14.17], GluteMed=[4.94], GluteMin=[2.54], TFL=[.92], Sartorius=[2.03], Adductor=[9.3], Iliopsoas=[5.91],
              Vastus=[9.84,8.59,6.03], Hamstring=[4.,3.84,3.25,1.3], Calf=[6.07,4.40,2.62])
# Riem et al. Table 3, active women. Split fractions are illustrative.
ACTIVE = {'Biceps':106.72,'Brachialis':97.21,'Coracobrachialis':22.52,'Triceps':286.,'Deltoid':288.,'Latissimus':291.,
          'Brevis':77.,'Gracilis':71.98,'Fibularis':100.28,'TibPosterior':77.74,
          'Levator':33.05,'Rhomboid':53.92,'Subscapularis':97.42,'Infraspinatus':119.57,'Supraspinatus':44.27,
          'Serratus':137.,'Forearm':412.35,'Multifidus':160.6,'Flank':42.21,
          'Erector':370.,'Rectus abdominis':208.,'External oblique':146.}
# Ultrasound thickness is regional. Sample at middle, do not extrapolate
# a local thickness uniformly over the entire flank or over the raphe.
DEPTH = {'Internal oblique':(6.,5.9),'External oblique':(3.4,3.6),
         'Rectus abdominis':(9.05,8.95),'GluteMed':(23.8,22.1),'GluteMin':(17.4,16.7)}
for region in ('inferior','middle','superior'):
    DEPTH['Transversus '+region]=(2.7,2.6)
N, M = 54, 36
u = np.linspace(0.,1.,N+1)[:,None]
theta = np.arange(M)[None,:]*2*pi/M

def interp(values):
    x = np.linspace(0.,1.,len(values))
    # Ease through the sections with a cubic Hermite interpolant.
    y = np.asarray(values,dtype=float)
    slopes = np.gradient(y)
    h = u*(len(values)-1)
    i = np.minimum(h.astype(int),len(values)-2)
    t = h-i
    return y[i]+(y[i+1]-y[i])*t*t*(3.-2.*t)+t*(1.-t)*((1.-t)*slopes[i]-t*slopes[i+1])

def norm(x):
    return x/np.linalg.norm(x,axis=-1,keepdims=True).clip(1e-8)

def volume(v):
    # Triangle fans for both ends plus a quad strip, outward winding.
    v1 = np.roll(v,-1,axis=1)
    def tetra(a,b,c):
        return np.sum(a*np.cross(b,c))/6
    return (tetra(v[:-1],v1[:-1],v1[1:])+tetra(v[:-1],v1[1:],v[1:])+
            tetra(v[-1].mean(0),v[-1],v1[-1])+tetra(v[0].mean(0),v1[0],v[0]))/1000.

def compartments(name,a,b,sites):
    group, side, *slip = name.split('.')
    sign = 1 if side=='L' else -1
    flip = np.array([1,sign,1])
    a,b = a*flip,b*flip
    hip,knee,ankle,shoulder,elbow,wrist,thumb = np.asarray(sites)*flip
    # Section coordinates relative to either the line of pull or the long
    # bone. The anatomical plane stays consistent on both asymmetric arms.
    parts = []
    def add(label, target, width, depth, lateral=0., front=0., axis=(0,1,0),
            twist=0., along=(0.,1.), line=None, tendon=(.06,.91), arch=0., groove=False, curved_center=None):
        def f(x):
            return interp(x) if isinstance(x,(list,tuple)) else np.full_like(u,x)
        start,end = (a,b) if line is None else line
        direction = norm(end-start)
        wide = norm(np.array(axis)-np.dot(axis,direction)*direction)
        deep = np.cross(direction,wide)
        rot = f(twist)*pi/180
        X = np.cos(rot)*wide+np.sin(rot)*deep
        Z = np.cos(rot)*deep-np.sin(rot)*wide
        mid = start+(along[0]+(along[1]-along[0])*u)*(end-start)+f(lateral)*wide+f(front)*deep
        if curved_center is not None:
            mid=np.asarray(curved_center)
            assert mid.shape==(N+1,3)
        w,d = f(width).clip(.4),f(depth).clip(.35)
        if groove:
            for knot in (.31,.55,.77):
                d *= 1.-.33*np.exp(-((u-knot)/.018)**2)
        # Round the corners of broad sheets. A shallow central aponeurosis
        # and fine longitudinal fascicles break up specular highlights.
        s,c = np.sin(theta),np.cos(theta)
        relief = 1.+.013*np.sin(19*theta+u*3.)+.008*np.sin(37*theta-u*4.)
        if group in DEPTH:
            # When both MRI volume and local depth are available, fit the
            # breadth independently. Do not inflate the measured depth.
            assert abs(d[N//2,0]*2-DEPTH[group][int(sign<0)])<.04
        profiles = (c*w*relief)[...,None]*X[:,None,:]+(s*d*relief)[...,None]*Z[:,None,:]
        center = mid[:,None,:]+(c*c*f(arch))[...,None]*Z[:,None,:]
        def loft(scale):
            if group in DEPTH:
                surface=center+(c*w*relief*scale**2)[...,None]*X[:,None,:]+(s*d*relief)[...,None]*Z[:,None,:]
            else:
                surface=center+profiles*scale
            return (surface if sign==1 else surface[:,::-1])*flip
        # Solve for transverse scale using the actual oriented mesh. Keep
        # longitudinal landmarks fixed. Internal oblique has depth data
        # instead of an independent whole-volume measurement.
        base = volume(loft(1.))
        assert base>0,(name,label,base)
        scale = 1. if target is None else np.sqrt(target/base)
        for k in range(4):
            v = loft(scale)
            vol = volume(v)
            if target is None or abs(vol/target-1)<.0001: break
            scale *= np.sqrt(target/vol)
        assert target is None or abs(vol/target-1)<.002,(name,vol,target)
        # Mirroring must preserve signed volume. Save the actual section.
        parts.append((label,v,tendon,vol,2*(1. if group in DEPTH else scale)*d[N//2,0]))
    ref = ACTIVE.get(group,0.)*BODY_KG/66.22
    volumes = [v*BODY_KG for v in SPRINT.get(group,())]
    depth = DEPTH.get(group,(0,0))[int(sign<0)]*.5
    if group in SPRINT or group in ('RectusFemoris','Tibialis','Brevis','Gracilis','Fibularis','TibPosterior'):
        import nell_lower_layers
        nell_lower_layers.compartments(group,add,a,b,hip,knee,ankle,volumes,depth,ref)
    elif group in ('Deltoid','Biceps','Triceps','Brachialis','Coracobrachialis','Forearm'):
        import nell_upper_layers
        nell_upper_layers.compartments(group,add,a,b,shoulder,elbow,wrist,ref,thumb)
    elif group=='Levator':
        # Four cervical origins converge towards the superior scapular angle.
        for j in range(4):
            root = a+np.array([3*j-3,2*j-2,19*j-27])
            add('C'+str(4-j),ref*.25,[2,4,5,6,4,2],[1,3,3,3,3,2],
                lateral=[0,2.,1.,0.],front=[0,4.,5.,0.],
                line=(root,b+np.array([3*j,3*j,-3*j])),twist=-32)
    elif group=='SCM':
        for i in (-1,1):
            add('sternal head' if i==-1 else 'clavicular head',44.15*BODY_KG/54.*(.43 if i==-1 else .57),
                [5,7,7,7,6,3],[3,5,5,5,4,3],[4+i*12,5+i*9,4+i*6,2+i*4],[0,3,3,0],twist=-14)
    elif group=='Erector':
        for i,label in enumerate(('longissimus','iliocostalis')):
            add(label,ref*(.59 if i==0 else .41),[7,14,16,15,14,9,4],
                [6,13,16,16,13,11,4],[-3,-4,-4,0] if i==0 else [10,17,20,27],
                [0,4,8,4,0],tendon=(.12,.94))
    elif group=='Multifidus':
        # The fifteen slips share a single mass budget, biased caudally.
        n=int(slip[0])-3
        add('segment '+slip[0],ref*(1.6-.6*n/7)/15,[4,7,8,7,4],[3,5,7,6,3],
            [0,2,0],[0,3,0],twist=25)
    elif group=='Flank':
        # Three interlacing layers. Their combined volume still belongs
        # to one quadratus lumborum per side.
        add('iliocostal',.51*ref,[9,14,14,11,7],[2,3,4,3,2],
            line=(np.array([-29.,72.,-8.]),np.array([-27.,69.,147.])),twist=-7)
        for j,z in enumerate((52.,85.,115.)):
            add('iliolumbar '+str(j+1),.12*ref,[7,11,8,5],[2,4,4,2],
                line=(np.array([-32.,59.+9*j,-9.]),np.array([-26.,33.,z])),twist=-20)
            add('lumbocostal '+str(j+1),.13*ref/3,[3,7,6,3],[1,2,2,1],
                line=(np.array([-18.,32.,z]),np.array([-21.,51.+10*j,146.])),twist=21)
    else:
        import nell_torso_layers
        parts.extend(nell_torso_layers.sheets(group,a,b,shoulder,sign,depth,ref))
    return parts
