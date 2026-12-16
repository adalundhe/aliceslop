"""Generate 2K materials in a millimetre chart with Blender -b -P."""
from pathlib import Path
from random import Random
import struct,zlib
import numpy as np

OUT=Path(__file__).resolve().parent/'Surfaces'
SIZE=2048
SPAN=180
TOP=1658
pitch=SPAN/SIZE

def grooves():
    r=Random(2046)
    for sign in (-1,1):
        for i in range(-15,16):
            off=1.22*i+r.uniform(-.5,.5)
            yield sign,off,r.uniform(-.17,.15)+off*.012,r.uniform(.07,.24),r.uniform(2,7),r.uniform(.02,.077),r.uniform(0,6.28)

def write(name,*channels):
    rgb=np.stack(channels,-1)
    assert rgb.shape==(SIZE,SIZE,3) and np.isfinite(rgb).all()
    scan=np.rint(np.clip(rgb,0,1)*255).astype('u1').reshape(SIZE,-1)
    def chunk(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    raw=np.pad(scan,((0,0),(1,0))).tobytes()
    header=struct.pack('>IIBBBBB',SIZE,SIZE,8,2,0,0,0)
    (OUT/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(raw,4))+chunk(b'IEND',b''))
    print(name,rgb.min(),rgb.max())

def g(t):return np.exp(-t*t)
def sat(t):return np.clip(t,0,1)
def step(a,b,x):
    u=sat((x-a)/(b-a))
    return u*u*(3-2*u)

def build(*, freckles_only=False, verify_freckles=False):
    freckles_only = freckles_only or verify_freckles
    rng=np.random.default_rng(93171)
    a=np.arange(SIZE,dtype='f')+.5
    y=(a[None,:]-SIZE*.5)*pitch
    w=abs(y)
    z=TOP-a[:,None]*pitch
    def noise(scale):
        n=max(3,round(SPAN/scale))
        d=rng.standard_normal((n+1,n+1),dtype='f')
        p=a*(n/SIZE)
        i=p.astype('i')
        v=step(0,1,p-i)
        u=d[:,i]*(1-v)+d[:,i+1]*v
        return (u[i,:]*(1-v[:,None])+u[i+1,:]*v[:,None])*1.31
    fine=noise(.14)
    grain=noise(.33)
    medium=noise(1.52)
    mottling=noise(3.5)
    organic=noise(8)
    cheek=g((w-37)/22)*g((z-1555-.22*(w-30))/16)
    bridge=g(y/12)*g((z-1563)/25)
    nose=g(y/15)*g((z-1550)/10)
    brow=g((w-30)/18)*g((z-1595-.10*(w-22))/7)
    orbital=g((w-30)/19)*g((z-1581-.1*(w-26))/11)
    under=g((w-28)/16)*g((z-1571-.021*(w-27)**2)/5.8)
    lid=g((w-30)/17)*g((z-1584-.055*(w-24))/4.4)
    forehead=g(y/39)*g((z-1614)/20)
    chin=g(y/25)*g((z-1501)/11)
    top=1530.6+1.42*g((w-5)/3)-.022*w*w-.63*g(w/3.2)
    bottom=1512.1+.018*w*w
    lip=step(bottom-1.7,bottom+1.2,z+.13*grain)*step(top+1.55,top-.45,z+.15*medium)*step(23,19,w)
    fold=1522.45+.89*g(w/3)-.80*g((w-8)/4.2)-.0032*w*w
    wet=lip*g((z-fold)/4.46)
    # Pigment and fine capillary variation independent of height.
    d=(3.1*organic+2.73*mottling+2.32*medium+2.57*grain+1.95*fine)/255
    cut=orbital*.055+under*.046+lid*.089+.035*brow+.055*g((w-21.5)/5)*g((z-1522)/4)
    r=.761+d-cut+.023*cheek+.011*forehead
    b=.523+d-.57*cut+.026*under+.013*orbital+.023*forehead
    green=.588+d-.97*cut+.012*forehead
    r+=.012*medium+.007*noise(.59)
    # A narrow fringe of soft vellus hair and roots under the arched brows.
    root=1592.2+4.9*g((w-38)/14)-1.97*g((w-49)/5)+np.sign(y)*.22
    arch=g((z-root+.24*grain)/(2.48-.5*step(26,51,w)))*step(8,14,w)*step(53,42,w)
    arch*=sat(.68+.101*medium+.21*grain+.09*fine)
    if not freckles_only:
        write('NellPigment',r*(1-.64*arch),green*(1-.77*arch),b*(1-.73*arch))
    # Freckles have independent elliptical silhouettes, density, and falloff.
    rand=Random(8693)
    spots=np.zeros_like(fine)
    # Reuse each individual radius, shear, pigment density and noise sample.
    # Both ramps have the same midpoint in squared radius (1.065). Steepen
    # the transition before compositing ellipses, so even a pale freckle
    # retains its boundary without hardening the capillary field.
    defined=np.zeros_like(fine)
    count=0
    for i in range(2180):
        cy=rand.uniform(-64,64)
        cz=rand.uniform(1494,1632)
        if i<1100:cz=rand.gauss(1559+.18*abs(cy),5.4)
        if abs(cy)<22 and 1510<cz<1531:continue
        if abs(abs(cy)-30)<16 and 1574<cz<1587:continue
        rx=rand.uniform(.10,.58) if i%9 else rand.uniform(.35,.97)
        ry=rx*rand.uniform(.48,1.18)
        ix=int(SIZE*.5+cy/pitch); iz=int((TOP-cz)/pitch)
        region=np.s_[iz-21:iz+22,ix-21:ix+22]
        u=(y[:,ix-21:ix+22]-cy)/rx
        v=(z[iz-21:iz+22,:]-cz)/ry
        u=u+v*rand.uniform(-.43,.43)
        dist=u*u+v*v+.18*grain[region]+.11*fine[region]
        density=rand.uniform(.105,.59)
        mask=step(2.06,.07,dist)*density
        np.maximum(spots[region],mask,out=spots[region])
        np.maximum(defined[region],step(1.43,.70,dist)*density,out=defined[region])
        count+=1
    if freckles_only:
        # Compare to the actual Night chart before publishing a companion.
        import OpenImageIO as oiio
        im=oiio.ImageInput.open(str(OUT/'NellDetail.png'))
        original=im.read_image(format=oiio.UINT8)[:,:,0]
        im.close()
        if not np.array_equal(original,np.rint(spots*255).astype('u1')):
            raise RuntimeError('NellDetail.R differs from the Rest generator. Preserve the painted marks.')
        area=defined.sum()/spots.sum()
        def edge_energy(v):
            return sum(np.square(np.diff(v,axis=ax)).sum() for ax in (0,1))
        edge=edge_energy(defined)/edge_energy(spots)
        if not .975 < area < 1.025 or not 1.1 < edge < 3.:
            raise ValueError((area,edge))
        print(f'{count} ellipses. Matched Rest red exactly. Integrated density ratio {area:.6f}, squared-gradient ratio {edge:.4f}')
        if verify_freckles:
            companion=oiio.ImageInput.open(str(OUT/'NellFreckle.png'))
            actual=companion.read_image(format=oiio.UINT8)
            companion.close()
            expected=np.rint(defined*255).astype('u1')
            if actual.shape!=(SIZE,SIZE,3) or not (actual==expected[:,:,None]).all():
                raise ValueError('Regenerate the companion with --freckles-only')
            return
    # Channel replication avoids source PNG palette conversions. The game
    # stores one linear G8 channel and generates area-averaged mip levels.
    write('NellFreckle',defined,defined,defined)
    if freckles_only:
        return
    blush=sat(.125+.68*cheek+.93*nose+.41*bridge+.21*chin+.11*under+.084*mottling+.055*medium+.065*organic)
    write('NellDetail',spots,blush,lip)
    # Pores, fine lattice and expression lines, measured in mm.
    oil=sat(.67*nose+.64*bridge+.31*forehead+.28*chin+.28*cheek)
    pore=sat((noise(.23)-1.23)*.96)
    height=(.0031*fine+.0048*grain+.0055*noise(.8)+.011*mottling-
        (.014+.015*oil)*pore)*(1-.69*lip-.47*orbital)
    for i in range(3):
        center=1606.5+i*5.35+.0017*y*y+.62*np.sin(.176*y+i)+.2*medium
        height-=.056*g((z-center)/.49)*g((y+.98*i)/26)
    for i in range(2):
        center=1572-i*2.5+.021*(w-26)**2+.04*(w-27)+.105*medium
        height-=.044*g((z-center)/.36)*g((w-30)/13)
    for i in range(3):
        center=1580+(w-44)*(.14-.26*i)+.18*mottling+.15*medium
        height-=.043*g((z-center)/.39)*g((w-48)/5.1)
    rows=np.s_[1370:1690,724:1324]
    dx=y[:,724:1324]
    for sign,offset,slope,width,length,depth,phase in grooves():
        t=sign*(z[1370:1690]-fold[:,724:1324])
        h=dx-(offset+slope*t+.18*np.sin(t*1.05+phase)+.029*grain[rows])
        height[rows]-=depth*g(h/width)*step(-.4,1.6,t)*step(length+2,length*.64,t)*lip[rows]
    dv,du=np.gradient(height,pitch)
    mag=.5/np.sqrt(1+du**2+dv**2)
    write('NellRelief',.5-du*mag,.5-dv*mag,.5+mag)
    write('NellReliefGL',.5-du*mag,.5+dv*mag,.5+mag)
    rough=.533-.113*oil-.051*lid-.13*lip-.122*wet+.029*medium+.032*grain+.027*fine+.061*pore
    sss=.26+.132*cheek+.108*orbital+.16*lip+.072*nose+.029*mottling-.05*forehead
    level=.292+.071*oil+.077*wet+.023*grain+.009*fine
    write('NellResponse',np.clip(rough,.193,.685),np.clip(sss,.16,.54),np.clip(level,.24,.436))

if __name__=='__main__':
    import sys
    build(freckles_only='--freckles-only' in sys.argv, verify_freckles='--verify-freckles' in sys.argv)
