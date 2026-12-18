"""Silhouette, tissue and volume controls in sculpt space, before skinning."""
import bpy
import numpy as np
from nell_tissue import driver, g, ramp, fold

def coordinates(ob,face):
    a=np.empty((len(ob.data.vertices),3),dtype='f')
    ob.data.vertices.foreach_get('co',a.ravel())
    m=np.array(face.matrix_world.inverted()@ob.matrix_world)
    return a,(a@m[:3,:3].T+m[:3,3])*1000+[0,0,1550],m[:3,:3]

def add(ob,xyz,delta,label,arm=None):
    if not ob.data.shape_keys:ob.shape_key_add(name='Basis',from_mix=False)
    k=ob.shape_key_add(name=label,from_mix=False)
    k.data.foreach_set('co',(xyz+delta*.001).astype('f').ravel())
    if arm:
        k.slider_min=-1.
        driver(k,arm,'v',v=label)
    else:k.value=1.
    return k

def control(arm,name,desc):
    assert name not in arm
    arm[name]=0.
    arm.id_properties_ui(name).update(min=-1.,max=1.,description=desc)

def oval(face):
    # Warp the scalp, hairline and flyaways with a common field. Fix the eye sockets.
    for name in ['Complexion','Chestnut','Chestnut.001','Skin','Patinated brass','Moonstone']:
        ob=bpy.data.objects['head · '+name]
        p,d,R=coordinates(ob,face)
        x,y,z=d.T
        w=abs(y)
        s=np.tanh(y/12)
        crown=ramp(1597,1654,z)
        forehead=ramp(8,68,x)*ramp(1598,1631,z)
        dz=(9.2-2.1*g((w-70)/24))*crown+5.25*forehead*g((z-1626)/30)
        dx=1.85*g((z-1624)/27)*ramp(40,74,x)-.85*crown
        dy=-y*.037*crown+1.18*s*g((z-1609)/24)*ramp(37,68,w)
        if 'Chestnut' in name:
            exposure=ramp(26,53,x)*ramp(1599,1620,z)*(1-ramp(1634,1657,z))
            dy+=s*3.6*exposure*g((w-35)/20)
            dz+=1.7*exposure
        if name=='Complexion':
            dy+=s*1.65*g((z-1588)/22)*ramp(44,67,w)*ramp(-22,33,x)
            dy+=s*.95*g((z-1520)/17)*ramp(33,51,w)*ramp(0,42,x)
            dx+=1.05*g((z-1551)/16)*g((w-37)/17)*ramp(45,70,x)
        if 'brass' in name or 'Moonstone' in name:
            pin=z>1560
            dx=0.*x;dy=pin*1.08;dz=pin*1.8
        add(ob,p,np.column_stack([dx,dy,dz])@R,'Crown and temples')

def tissue(face):
    for k in ['Throat','Chin pad','Jaw slide','Lip bias','Jaw tension','Upper tuck','Lower tuck','Lip funnel','Rib expansion']:
        control(face,k,'Regional motion. Zero restores the resting state.')
    for side in ('.L','.R'):
        for k in ('Inner brow','Brow tail','Lid tension','Lid aperture','Nose wrinkle','Smile crease','Upper curl','Depressor','Cheek air','Muzzle'):
            control(face,k+side,'Independent tissue motion, measured before head rotation.')
    for name in ('Complexion','Vermilion','Chestnut'):
        ob=bpy.data.objects['head · '+name]
        p,d,R=coordinates(ob,face)
        x,y,z=d.T
        w=abs(y)
        front=ramp(36,69,x)
        def shape(key,mask,dx=0,dy=0,dz=0,bind=True):
            disp=np.column_stack([a*mask for a in (dx,dy,dz)])
            if np.max(np.abs(disp))>.002:return add(ob,p,disp@R,key,face if bind else None)
        if name!='Chestnut':
            shape('Throat',g((z-1473)/14)*g(y/17)*ramp(8,33,x)*(1-ramp(53,71,x)),2.1,0,4.3)
            chin=g((z-1502)/11.2)*g(y/17)
            frown=g((z-1510)/2.6)*g(y/15.5)
            shape('Chin pad',front,1.82*chin-.97*frown,.35*np.tanh(y/8)*chin,2.48*chin+.58*frown)
            shape('Jaw slide',ramp(1456,1484,z)*(1-ramp(1516,1531,z))*ramp(7,68,x),-.48*np.tanh(y/30),1.75,.025*y)
            lip=g((z-1521.4)/8)*g((w/22.5)**2)*front
            shape('Lip bias',lip,-.53*np.tanh(y/8),1.77,.064*y)
            shape('Lip funnel',lip,3.12,-.10*y,.17*(z-1522))
            shape('Upper tuck',front*g((z-1525)/3.35)*g(y/15),-2.16,0,-.94)
            shape('Lower tuck',front*g((z-1518.65)/3.1)*g(y/15),-2.47,0,1.15)
            shape('Jaw tension',g((z-1532)/18)*g((x-27)/20)*ramp(34,57,w),.85,np.sign(y)*1.38,1.15)
        for s,side in ((1,'.L'),(-1,'.R')):
            flank=ramp(-2,7,s*y)*ramp(38,64,x)
            brow=flank*g((z-1595)/9)
            if name=='Chestnut':brow*=ramp(1587,1590,z)
            shape('Inner brow'+side,brow*g((w-14.7)/13.5),.56,-.85*s,4.8)
            shape('Brow tail'+side,brow*g((w-40)/12.8),.42,1.1*s,3.95)
            u=(w-30.45)/14.0
            high=ramp(1577.9+.15*s+1.08*u,1581.9+.15*s+1.08*u,z)
            follow=g((z-1579.9-.15*s-1.08*u)/10.4)*flank*np.maximum(0.,1-u*u)**.78
            squeeze=flank*g((w-34.)/15.3)*g((z-1573.2)/7.4)
            if name=='Chestnut':
                follow*=1-ramp(1587.4,1590.5,z)
                squeeze*=1-ramp(1583,1586,z)
            for lab,amt,prop in [('Gaze lid',4.65*high+1.22*(1-high),'Look up'),('Lid aperture',2.82*high,'Lid aperture'+side)]:
                k=shape(lab+side,follow,.29*(1-2*high),0,amt,False)
                if k:
                    k.slider_min=-1.
                    driver(k,face,'v*(1-b)',v=prop,b='Blink'+side)
            shape('Lid tension'+side,squeeze,.91,-.43*s,1.91*(1-high)-.6*high)
            if name!='Chestnut':
                pad=g((w-29)/14)*g((z-1538)/15)
                groove=fold(w-22+.39*(z-1534),1.9)*g((z-1535)/9)
                shape('Muzzle'+side,flank,pad+.93*groove,s*(1.36*pad+.41*groove),2.17*pad+.59*groove)
                shape('Smile crease'+side,flank*g((w-23)/5)*g((z-1522)/5),-1.76,1.26*s,1.28)
                shape('Upper curl'+side,flank*g((w-12)/8.4)*g((z-1526)/4.7),.83,.6*s,2.12)
                shape('Depressor'+side,flank*g((w-16)/9.5)*g((z-1517)/6.7),-.32,.45*s,-2.44)
                shape('Cheek air'+side,flank*g((w-37)/12)*g((z-1533)/13),2.31,3.18*s,.63)
                nose=g((w-10)/7.5)*g((z-1550)/10)
                shape('Nose wrinkle'+side,flank*nose,.84+.8*fold(z-1556+.19*w,1.36),-.43*s,2.13)
    for ob in bpy.context.scene.objects:
        if not ob.name.startswith('body · '):continue
        p,d,R=coordinates(ob,face)
        x,y,z=(p*1000).T
        u=.825*x+.565*y
        v=-.565*x+.825*y
        mask=ramp(1110,1220,z)*(1-ramp(1346,1432,z))
        push=(1.27+2.08*np.tanh(u/53))*mask
        side=1.8*np.tanh((v+5)/65)*mask
        delta=np.column_stack([.825*push-.565*side,.565*push+.825*side,1.6*mask])
        if np.max(mask)>.05:add(ob,p,delta,'Rib expansion',face)
