"""Re-cut Nell's finger openings, distal pads and ten keratin plates in mm.
Install after nell_closure. No new joints or texture coordinates are needed.
"""
import sys
from pathlib import Path
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_hands import points,ramp,unit,gauss,ROWS,SIDES
from nell_hand_pose import landmarks,weights,STRIDE,SPAN
from nell_fitted_glove import Leather,sleeve,LABEL
from nell_digit_folds import LABEL as SKIN

CUT='Recessed leather edge'
EDGE='Oval free edge'
FIT='Proximal taper'

def mm(key):
    a=np.empty((len(key.data),3),'f')
    key.data.foreach_get('co',a.ravel())
    return a.astype(float)*1000.

def setmm(key,a):
    key.data.foreach_set('co',(a*.001).astype('f').ravel())

def add(ob,label,a):
    k=ob.shape_key_add(name=label,from_mix=False)
    setmm(k,a)
    k.value=1.

def nail(c,d,i,plate,color):
    """Keep the seated root. Continue the arch past the pad and round
    back under the end. Give the short underside its own edge pigment."""
    axis=unit(c[90]-c[74])
    wide=unit(np.cross(axis,d[79]))
    up=unit(np.cross(wide,axis))
    frame=np.stack((axis,wide,up),1)
    base=(plate-c[-1])@frame
    # The last three sections now turn under the plate.
    v=np.minimum(1.,np.arange(19)[:,None]/15.)
    u=np.linspace(-1.,1.,17)[None,:]
    extension=(1.38,1.83,1.92,1.71,1.36)[i]
    half=np.linalg.norm(plate[7,-1]-plate[7,0])*.49
    shoulder=half*(.44*u*u+.26*u**4+.18*u**8)
    q=base[0,:,0]*(1.-v)+v*(extension-shoulder)
    taper=ramp(-6.8,extension,q)
    w=u*half*(1.-.34*taper)
    mid=base[7,8,1]
    w+=mid*(1.-.58*taper)
    height=base[7,8,2]-.075*(q-base[7,8,0])-.005*np.maximum(0.,q+6.2)**2
    height-=half*(.332*u*u+.068*u**6)*(1.-.48*taper)
    # The lateral edge sinks flush in the side wall until the free edge.
    height-=.44*gauss((abs(u)-1.)/.09)*(1.-ramp(-5.1,-2.8,q))
    new=np.stack((q,w,height),axis=-1)
    top=base+(new-base)*ramp(.04,.63,v)[...,None]
    top[16:]=top[15]
    top[16:,:,0]-=np.array([.055,.225,2.26])[:,None]
    top[16:,:,2]-=np.array([.185,.33,.45])[:,None]
    # Set the last row into the top of the pulp.
    top[18,:,2]-=.74*(1.-.4*u[0]**2)
    warm=.5+.5*np.cos(8.*u+1.91*i)
    edge=ramp(-1.34,-.18,q-.3*warm+.52*u*u)
    rose=np.array([.431,.194,.159])
    keratin=np.array([.538,.383,.284])
    grain=.006*np.sin(19.6*u+1.8*v+i)+.008*np.sin(13*u-.8*v+2*i)
    shade=rose+edge[...,None]*(keratin-rose)+(.014*warm+grain-.071*u*u)[...,None]
    shade+=.05*gauss((v-.102+.115*u*u)/.055)[...,None]
    color[:,:,:3]+=ramp(0.,.27,v)[...,None]*(shade-color[:,:,:3])
    color[16:,:,:3]*=np.array([.90,.73,.61])[:,None,None]
    return c[-1]+top@frame.T

def fit(s,side):
    spec=list(landmarks(s,side))
    skin=spec[0][7]
    glove=s.objects['arm'+side+' · Leather fingers']
    keys=skin.data.shape_keys.key_blocks
    if CUT in glove.data.shape_keys.key_blocks:return
    data=points(skin)
    pressure=mm(keys[LABEL])
    reshaped=mm(keys[SKIN])
    delta=np.zeros_like(data)
    tips=data.copy()
    pigment=skin.data.color_attributes['Pigment']
    color=np.empty((len(data),4),'f')
    pigment.data.foreach_get('color',color.ravel())
    for digit in spec:
        name,_,c,d,knots,*_=digit
        i=digit[-1]
        rows=slice(i*STRIDE,i*STRIDE+SPAN)
        end=slice(rows.stop,rows.stop+17*19)
        a=reshaped[rows].reshape(ROWS,SIDES,3)
        r=np.arange(ROWS)[:,None]
        ang=np.arange(SIDES)*2*np.pi/SIDES
        # Blend the width into the shaft on either side of the hinge.
        # The hinge, surface creases and long axis retain their registration.
        z=r-knots[1]
        shrink=(.81 if i else .68)*gauss((z+2.)/7.1)+.19*gauss((z+10.)/9.)
        shrink*=ramp(17,24,r)
        radial=unit(a-c[:,None])
        a-=radial*(shrink*(.74+.26*np.sin(ang)**2))[...,None]
        # Broad, softly flattened pad under the projecting plate.
        tip=tips[rows].reshape(ROWS,SIDES,3)
        t=ramp(80.,91.,r)
        shaft=unit(c[90]-c[74])
        tip+=radial*(.43*t*ramp(92.,90.,r)*(.22+.78*np.sin(ang)**2))[...,None]
        tip-=shaft*(.34*ramp(86.,92.,r)*np.maximum(np.cos(ang),0.))[...,None]
        plate=nail(c,d,i,data[end].reshape(19,17,3),color[end].reshape(19,17,4))
        if side=='R' and i==2:
            plate-=.59*np.minimum(1,np.arange(19)[:,None,None]/15.)*unit(c[90]-c[74])
        tips[end]=plate.reshape(-1,3)
    pigment.data.foreach_set('color',color.ravel())
    add(skin,EDGE,tips)
    out=Leather()
    for digit in spec:sleeve(out,digit,reshaped,delta,True)
    # Replace the original indentation and retain the live glide fields.
    add(skin,FIT,data+(reshaped-mm(keys[SKIN]))-(pressure-data))
    base=points(glove)
    change=np.array(out.verts)-base
    for start,stop,i,name,knots,names in out.ranges:
        alpha=ramp(13.,32.,np.arange(48))
        fade=np.r_[alpha,np.ones(10),alpha[::-1]]
        change[start:start+106*80]*=np.repeat(fade,80)[:,None]
        a=slice(i*STRIDE,i*STRIDE+SPAN)
        k=keys['Press · '+name]
        v=pressure.copy()
        v[a]+=delta[a]
        setmm(k,v)
        k=glove.data.shape_keys.key_blocks['Press · '+name]
        v=base.copy()
        v[start:stop]+=np.asarray(out.reaction[start:stop])
        setmm(k,v)
        # Outer and inner leather, stitching and the skin below use the
        # same continuous joint coordinate. Clear stale influences first.
        ids=np.arange(start,stop)
        labels=[name+' '+part+'.'+side for part in names]
        for label in labels:
            group=glove.vertex_groups.get(label)
            if group:group.remove(ids.tolist())
        weights(glove,ids,np.asarray(out.rows[start:stop]),side,labels,knots)
    add(glove,CUT,base+change)
    skin.update_tag()
    glove.update_tag()

def apply(s):
    # nell_closure.rig installs the matching joint limits from NellHand.json.
    for side in 'LR':
        fit(s,side)
    bpy.context.view_layer.update()
