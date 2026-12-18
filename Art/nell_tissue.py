"""Blender corrective shapes for Nell. Coordinates are sculpt millimetres.
Keys move the actual surface. The game receives the same local fields,
sparsely indexed by the split topology from the studio mesh.
"""
from pathlib import Path
import math
import struct
import numpy as np

# Curves are the upper boundary of the lower lip and the lower boundary
# of the upper lip. They were ray-sampled from NellCage after sculpting,
# 1 mm apart from the centre out. The aperture is not a horizontal line.
SILL=[2,2,2.05,2.10,2.15,2.25,2.30,2.40,2.45,2.45,2.35,2.2,1.95,1.65,1.40,1.05,.70,.30,-.15,-.45,-.55,-.36]
ROOF=[2.60,2.65,2.7,2.7,2.75,2.95,3.35,3.85,4.25,4.5,4.55,4.40,4.05,3.55,2.95,2.35,1.9,1.50,1.15,.70,.15,-.36]
ART=Path(__file__).resolve().parent
CACHE=ART.parent/'AliceSlop/Content/Orra/nell_tissue.orra'
def g(a):return np.exp(-a*a)
def ramp(a,b,x):
    u=np.clip((x-a)/(b-a),0.,1.)
    return u*u*(3-2*u)
def fold(d,b):
    # Compression raises the tissue on both banks of a trough.
    return .61*g(d/(2.12*b))-1.48*g(d/b)

def sculpt(rest):
    x,y,z=rest.T
    w=np.abs(y)
    face=ramp(31,61,x)
    sign=np.tanh(.45*y)
    shapes={}
    def put(name,dx=0,dy=0,dz=0,mask=face):
        d=np.column_stack([mask*a for a in (dx,dy,dz)])
        d[np.abs(d)<.0015]=0
        shapes[name]=d
    center=1520+np.interp(w,np.arange(len(SILL)),SILL)
    upper=1520+np.interp(w,np.arange(len(ROOF)),ROOF)
    high=ramp(center-.12,upper+.12,z)
    low=1-high
    h=z-(center+upper)*.5
    edge=1-ramp(17.3,22.1,w)
    roll=g((h+2.75)/4.45)*low
    top=g((h-2.4)/4.6)*high
    span=1-ramp(1.,21.,w)
    # Relax the two open lateral pockets. Preserve Cupid's bow, the
    # central tubercle and the asymmetry at the corners.
    line=1522.13-.0055*w*w+.40*g((w-8.5)/4.4)+.07*sign
    opening=.12+.95*span
    lower_target=line-.53*opening
    upper_target=line+.47*opening
    fit=(lower_target-center)*low+(upper_target-upper)*high
    put('Lip seam',-.32*roll+.34*top,0,fit*g(h/5.1)*edge*.94)
    # The lower red lip rolls out as the throat opens, while the upper
    # rim lifts much less. Retreat below the roll preserves a chin groove.
    chin=g((z-1501.)/10)*g(y/24.)
    groove=g((z-1509.-.004*w*w)/2.2)*g(y/16)
    put('Lower lip roll',1.13*roll*span-.34*groove+.28*top*span,
        -.64*sign*g((w-13.)/7.)*g(h/7.),
        (-2.35*roll+.76*top)*span-.49*groove-.26*chin)
    # Contact rolls the inner margins together. Pressure on an already
    # closed mouth is a separate action which bunches the chin pad.
    closing=(.81*low-.46*high)*g(h/4.1)
    reach=(.38+.62*span+.24*g((w-10.)/4.5)+.26*g((w-18.6)/2.65))*edge
    put('Lip contact',-.12*roll*edge,0,closing*reach)
    for side,suffix in [(1,'.L'),(-1,'.R')]:
        flank=face*ramp(-2,3,y*side)
        u=w-19
        corner=g(u/7.9)*g((h+.4)/5.6)
        # A small corner turn pulls a much larger field of cheek skin.
        tether=g((w-24)/10)*g((z-1522-.27*u)/8.6)
        dimple=fold(w-23-.26*(z-1522),1.35)*g((z-1522)/5)
        put('Commissure'+suffix,-.74*corner+.37*tether+.35*dimple,
            -side*(1.13*corner+.36*tether),-.96*corner-.42*tether,flank)
        a=z-1593
        furrow=fold(w-5.7-.16*a-.32*np.sin(a*.46),1.52)*g((a-3)/8.6)
        pad=g((w-10.6)/5.9)*g((a-.65)/6.6)
        put('Brow gather'+suffix,.73*furrow+.93*pad,-side*.89*pad,.56*pad,flank)
        forehead=z-1608-.11*(w-21)+.004*(w-21)**2-.47*np.sin(.38*w+side)
        put('Forehead'+suffix,(.28*fold(forehead,1.7)+.19*fold(forehead-5.2,1.63))*g((w-23)/17),
            0,.34*g((w-21)/18)*g((z-1605)/8),flank)
        # Short divergent compression lines start outside the canthus.
        t=w-44
        fan=ramp(0,4,t)*(1-ramp(8,16,t))
        rays=sum(strength*fold(z-1581-shift-slope*t-.29*np.sin(.64*t+side),.91)
                 for strength,slope,shift in [(.26,.26,1.3),(.35,-.16,-.9),(.26,-.52,-2.4)])
        under=z-1570.2-.020*(w-30)**2+.25*side
        bag=g((w-32)/12)*(fold(under,1.23)+.72*g((under-2.25)/2.2))
        cheek=g((w-40)/15)*g((z-1558-.26*(w-32))/11)
        put('Eye compression'+suffix,rays*fan+.54*bag+.98*cheek,
            side*(.45*cheek+fan*rays*.43),1.56*cheek+.74*g((w-33)/11)*g((under-1.5)/3.1),flank)
        l=1546-z
        path=16.1+.69*l-.010*l*l+.34*np.sin(.31*l+.5*side)
        around=fold(w-path,1.49)*ramp(-4,5,l)*(1-ramp(16,28,l))
        mound=g((w-path-4.4)/5.6)*g((l-10)/10)
        put('Cheek fold'+suffix,.53*around+.68*mound,side*(.28*around-.48*mound),
            .84*mound+.72*g((w-13)/6.5)*g((l-4)/7),flank)
    # A rest correction, separate from the animated jaw hinge. Lift the
    # submental plane toward the throat and let the angle continue round
    # to the ramus. Fade out below it to leave the neck base undisturbed.
    pad=g((z-1497)/10.5)*g(y/20)*ramp(56,85,x)
    hollow=g((z-1508.8)/3.5)*g(y/18)*ramp(58,83,x)
    plane=g((z-1485-.004*w*w)/27)
    # Keep a nearly straight run under the jaw. Bring soft tissue
    # forward below the throat instead of excavating the root of the neck.
    angle=(64-x)*.188*ramp(7,42,x)*(1-ramp(77,95,x))
    jaw=(1-ramp(1489,1516,z))*plane
    side=sign*1.36*g((w-24)/15)*g((z-1494)/15)*ramp(37,65,x)
    throat=g((z-1476)/16)*g((x-30)/15)*g(y/21)
    put('Mandible contour',1.54*pad-.18*hollow+1.85*throat,
        side,(angle*g(y/24)-1.72*g((w-25)/12)*ramp(23,58,x))*jaw-.27*pad,
        np.ones_like(x))
    put('Pressure',(-.58*roll-.49*top)*edge+.60*chin-.48*groove,
        -.32*sign*g((w-12.)/9.)*g(h/6.),1.13*chin+.47*groove)
    return shapes

# Use simple driver expressions so no code execution is required on open.
def driver(key,arm,expression,**properties):
    d=key.driver_add('value').driver
    d.type='SCRIPTED'
    for name,prop in properties.items():
        v=d.variables.new()
        v.name=name
        v.type='SINGLE_PROP'
        v.targets[0].id=arm
        v.targets[0].data_path=f'["{prop}"]'
    d.expression=expression

def bind_correctives(objects, landmarks, arm):
    import bpy
    import mathutils
    for prop,helptext in [('Lip roll','Evert and release the lower lip separately from the jaw.'),
                           ('Lip contact','Bring the wet edges together with the jaw relaxed.'),
                           ('Relief','Intensity of compression ridges under expression.'),
                           ('Release.L','Left corner take-up.'),('Release.R','Right corner take-up.')]:
        arm[prop]=float(prop=='Relief')
        arm.id_properties_ui(prop).update(min=0.,max=1.,default=arm[prop],description=helptext)
    # Export sparse corrections, in original vertex order and local mm.
    rotation=np.array(arm.rotation_quaternion.to_matrix())
    from nell_blink import fields as eyelids
    from nell_articulation import labels,articulation
    output=bytearray(b'NTF5')
    for label in labels[:8]:
        arm[label]=0.
        arm.id_properties_ui(label).update(min=0.,max=1.)
    original=list(sculpt(np.empty((0,3))))
    for side in ('.L','.R'):
        for name in ('Lower lid','Blink support'):
            arm[name+side]=0.
            arm.id_properties_ui(name+side).update(min=0.,max=1.)
    for k,rest in landmarks.items():
        if k[0] not in (14,15,16): continue
        ob=objects[k]
        n=len(rest)
        fields=sculpt(rest) if k[0]!=16 else dict.fromkeys(original,np.zeros_like(rest))
        fields.update(eyelids(ob,rest,k[0]))
        fields.update(articulation(rest,k[0]))
        basis=ob.shape_key_add(name='Basis',from_mix=False)
        xyz=np.empty((n,3),dtype='f')
        basis.data.foreach_get('co',xyz.ravel())
        output.extend(struct.pack('<II',n,len(fields)))
        for label,delta in fields.items():
            changed=np.flatnonzero(np.any(delta!=0,axis=1))
            output.extend(struct.pack('<I',len(changed)))
            # Store a position check alongside each delta so a different
            # split order after remeshing is detected on load.
            record=np.empty(len(changed),dtype=[('id','<u4'),('rest','<f4',3),('d','<f4',3)])
            record['id']=changed
            record['rest']=rest[changed]
            record['d']=delta[changed]
            output.extend(record.tobytes())
            if not len(changed): continue
            key=ob.shape_key_add(name=label,from_mix=False)
            key.data.foreach_set('co',(xyz+delta@rotation.T*.001).astype('f').ravel())
            side=label[-2:]
            if label in ('Lip seam','Mandible contour'): key.value=1
            elif label.startswith('Follow.'):
                key.slider_min=-1.
                driver(key,arm,'v*(1-b)',v='Look across',b='Blink'+side)
            elif label in labels:
                if label in ('Vowel','Labiodental','Sibilant','Lift.L','Lift.R'):
                    driver(key,arm,'v*(1-c)',v=label,c='Lip contact')
                else:
                    driver(key,arm,'v',v=label)
            elif label.startswith('Upper.'):
                driver(key,arm,'b',b='Blink'+side)
            elif label.startswith('Lower.'):
                driver(key,arm,'b',b='Lower lid'+side)
            elif label.startswith(('Arc.','LashRoll.')):
                driver(key,arm,'4*b*(1-b)',b='Blink'+side)
            elif label=='Lower lip roll':
                driver(key,arm,'r*(1-c)',r='Lip roll',c='Lip contact')
            elif label=='Lip contact':
                driver(key,arm,'c',c='Lip contact')
            elif label=='Pressure':
                driver(key,arm,'max(0,p)',p='Lip pressure')
            elif label.startswith('Commissure'):
                driver(key,arm,'r',r='Release'+side)
            elif label.startswith('Brow'):
                driver(key,arm,'g*max(0,v)',g='Relief',v='Knit'+side)
            elif label.startswith('Forehead'):
                driver(key,arm,'g*max(0,v)',g='Relief',v='Brow'+side)
            elif label.startswith('Eye'):
                driver(key,arm,'g*min(1,max(0,v)+.23*b)',g='Relief',v='Cheek'+side,b='Blink support'+side)
            else:
                driver(key,arm,'g*min(1,max(0,c)*.7+abs(v)*.65+.4*max(0,p))',
                       g='Relief',v='Corner'+side,c='Cheek'+side,p='Lip pressure')
        assert np.max(np.abs(xyz))<2 and len(fields)==33
    CACHE.write_bytes(output)
    print('Tissue layers exported',len(output),'bytes')
