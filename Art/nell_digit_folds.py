"""Articulate the skin at the interphalangeal joints on Nell's fitted hands.

Apply after nell_hand_response. All deformations and shading survive a reload
with Python execution disabled. Lengths used when constructing the fields are
in bind-space mm. No new topology or edits to the skeleton are required.
"""
from pathlib import Path
import sys

import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_hand_pose import ROWS, SIDES, STRIDE, SPAN, DIGITS, linear_map, var
from nell_hands import gauss, ramp, points, unit
from nell_hand_response import OUTPUT
from nell_strain import FIELD

LABEL='Nell · Interphalangeal skin'
ROW=np.arange(ROWS)[:,None]
A=np.arange(SIDES)*2.*np.pi/SIDES
BACK=np.maximum(0.,np.cos(A))
PAD=np.maximum(0.,-np.cos(A))
Y=np.sin(A)


def furrows(z,i,j):
    """Three interrupted arcs and three shorter branches, with separate
    palmar paths. Give the creases a signed distance even between mesh
    rows so their narrow cores follow the skin under stretch."""
    phase=1.53*i+2.28*j
    skew=.61*np.sin(phase-.41)
    size=(1.12,1.,1.04,.97,.88)[i]*(.81 if j==64 else 1.)
    side=Y*(1. if i<3 else -1.)
    trace=z/size+skew*Y-.83*Y*Y+.16*np.sin(4*A+phase)+.08*np.sin(11*A+phase)
    # Palmar creases sit a little proximal to their centres of rotation.
    trace+=PAD*(1.16+.37*side)
    dorsal=BACK**1.35
    volar=PAD**1.75
    pos=np.stack([trace+1.63+.55*side-.77*side**2+.25*np.sin(phase),
                  trace-.16+.32*np.cos(5*A+.8*phase),
                  trace-2.04-.44*side-.42*np.sin(2*A+phase)],axis=-1)
    # Keep one principal dorsal line and let its neighbours peter out
    # either side of the extensor tendon. The palmar pair stays continuous.
    break1=1.-.81*gauss((side-.22*np.sin(phase))/.21)
    break2=1.-.79*gauss((side-.38*np.cos(.8*phase))/.19)
    gain=np.stack([.88*dorsal*(1.-.68*side)*break1+.26*volar,
                   1.06*dorsal+1.22*volar,
                   .83*dorsal*(1.+.62*side)*break2+.74*volar],axis=-1)
    split=np.stack([trace+3.56-2.19*side,
                    trace-1.22+2.72*side,
                    trace-3.46-2.25*side],axis=-1)
    strength=np.stack([.78*dorsal*gauss((side+.25)/.63),
                       .93*dorsal*gauss((side-.37)/.43)+.53*volar*gauss((side+.54)/.31),
                       .73*dorsal*gauss((side+.19)/.45)],axis=-1)
    return ((pos, gain*size),(split,strength*size))


def sculpt(ob,side,ctrl):
    mesh=ob.data
    if LABEL in mesh.shape_keys.key_blocks:return
    base=points(ob)
    assert base.shape==(5*STRIDE,3)
    digits=base.reshape(5,STRIDE,3)[:,:SPAN].reshape(5,ROWS,SIDES,3)
    at_rest=np.zeros_like(base)
    attrs={k:np.zeros_like(base) for k in ('Knuckle arcs','Knuckle depth','Fold branches','Branch depth')}
    heat=np.zeros(len(base))

    def add(name,delta):
        key=ob.shape_key_add(name=name,from_mix=False)
        key.data.foreach_set('co',((base+delta)*.001).astype('f').ravel())
        return key

    for i,ring in enumerate(digits):
        ids=np.arange(SPAN).reshape(ROWS,SIDES)+i*STRIDE
        centre=ring.mean(1)
        arc=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(centre,axis=0),axis=1))]
        vector=ring-centre[:,None,:]
        normal=unit(vector)
        radial=np.linalg.norm(vector,axis=-1)
        tangent=unit(np.gradient(centre,axis=0))[:,None,:]
        # Relax the old, abrupt shelf along each shaft while retaining its
        # transverse section, joint position, pad and fingertip attachment.
        padded=np.pad(radial,((6,6),(0,0)),mode='edge')
        kernel=gauss(np.arange(-6,7)/3.85)
        blurred=sum(k*padded[n:n+ROWS] for n,k in enumerate(kernel/kernel.sum()))
        # Match the actual cut on the corresponding sleeve, including its
        # slope around the finger. Leave the turned-in edge seated.
        edge=((26.8,17.55,18.75,19.15,18.2) if side=='L'
              else (26.2,18.8,19.8,19.8,18.8))[i]
        cut=edge+.78*np.cos(A)+.38*np.sin(2.*A+i)+.21*np.sin(3.*A+.43*i)
        free=ramp(.48,2.15,ROW*(arc[-1]/(ROWS-1))-cut)*ramp(69.,66.,ROW)
        for j,hinge in ([(53,'Tip')] if not i else [(36,'Middle'),(64,'Tip')]):
            z=(arc-arc[j])[:,None]
            zone=free*ramp(11.,7.,abs(ROW-j))
            window=zone*gauss((z+.55)/4.7)
            crest=zone*gauss((z+.83)/3.7)
            heat[ids]+=window*(.56+.44*BACK)
            roll=np.zeros_like(radial)
            for field,names in zip(furrows(z,i,j),
                                   [('Knuckle arcs','Knuckle depth'),('Fold branches','Branch depth')]):
                dist,weight=field
                # A separate amplitude field prevents stray zero crossings
                # in the gap between neighbouring clusters.
                q=abs(ROW-j)<13
                attrs[names[0]][ids]=np.where(q[...,None],dist,attrs[names[0]][ids])
                attrs[names[1]][ids]+=zone[...,None]*weight
                roll+=np.sum(weight*(.068*gauss(dist/.99)-.184*gauss(dist/.55)),axis=-1)
            # Keep the extensor side flatter. As the pad folds in, let
            # the dorsal pleats open and its skin slide towards the shaft.
            shape=.84*window*(blurred-radial)-crest*(.28*Y*Y+.15*BACK)
            at_rest[ids]+=(shape+zone*roll)[...,None]*normal
            change=zone*roll*(-.60*BACK+.65*PAD)
            change+=window*(.09*BACK-.12*PAD+.066*Y*Y)
            slide=window*(.18*BACK-.085*PAD)*np.tanh(z/2.2)
            shift=np.zeros_like(base)
            shift[ids]=normal*change[...,None]+slide[...,None]*tangent
            name=DIGITS[i]+' '+hinge+'.'+side
            key=add('Skin glide · '+name,shift)
            key.slider_min=-1.
            fc=key.driver_add('value')
            linear_map(fc)
            d=fc.driver
            d.type='SCRIPTED'
            var(d,'bend',ctrl,name)
            d.expression='bend if bend>0 else .34*bend'
            assert d.is_simple_expression
    add(LABEL,at_rest).value=1.
    for name,values in attrs.items():
        a=mesh.attributes.new(name,'FLOAT_VECTOR','POINT')
        a.data.foreach_set('vector',values.astype('f').ravel())
    a=mesh.attributes.new('Knuckle flush','FLOAT','POINT')
    a.data.foreach_set('value',heat.astype('f'))
    mesh.update()


def shader(mat):
    if mat.get(LABEL):return
    g=mat.node_tree
    bs=g.nodes['Principled BSDF']
    frame=g.nodes.new('NodeFrame')
    frame.label=LABEL
    frame.location=(100.,-3620.)

    def feed(socket,value):
        if isinstance(value,bpy.types.NodeSocket):g.links.new(value,socket)
        else:socket.default_value=value

    def new(kind,x,y,label):
        node=g.nodes.new('ShaderNode'+kind)
        node.parent=frame
        node.location=(x,y)
        node.label=label
        return node

    def attr(name,y,vector=False):
        a=new('Attribute',0,y,name)
        a.attribute_name=name
        return a.outputs['Vector' if vector else 'Fac']

    def math(op,x,y,*args):
        n=new('Math',x,y,'')
        n.operation=op
        for socket,arg in zip(n.inputs,args):feed(socket,arg)
        return n.outputs[0]

    def vec(op,x,y,a,b):
        n=new('VectorMath',x,y,'')
        n.operation=op
        feed(n.inputs[0],a)
        feed(n.inputs[1],b)
        return n.outputs['Value' if op=='DOT_PRODUCT' else 'Vector']

    def profile(d,w,y,width):
        # A rounded valley whose fine core lies between the broader
        # shape-key shoulders. Physical spacing comes from skinned points.
        z=vec('DIVIDE',210,y,attr(d,y,True),width)
        z=vec('MULTIPLY',399,y,z,z)
        z=vec('ADD',588,y,z,(1.,1.,1.))
        u=vec('DIVIDE',777,y,(1.,1.,1.),z)
        return vec('DOT_PRODUCT',966,y,u,attr(w,y-240,True))

    roots=profile('Knuckle arcs','Knuckle depth',0,(.20,.226,.184))
    branches=profile('Fold branches','Branch depth',-515,(.13,.155,.147))
    pattern=math('ADD',1160,0,roots,branches)
    strain=attr(FIELD,-1030)
    load=math('MULTIPLY_ADD',260,-1030,strain,.48,1.)
    active=math('MULTIPLY',1370,0,pattern,load)
    height=math('MULTIPLY',1580,0,active,-1.)
    for j,name in enumerate(('Normal','Coat Normal')):
        target=bs.inputs[name]
        n=new('Bump',1790,-315*j,'Hinge grain · '+name)
        n.inputs['Strength'].default_value=.73 if j==0 else .52
        n.inputs['Distance'].default_value=.000138
        feed(n.inputs['Height'],height)
        feed(n.inputs['Normal'],target.links[0].from_socket)
        feed(target,n.outputs[0])

    # Couple blood tone to measured surface area, preserving the original
    # colour, freckles and scatter layers through a low-amplitude multiplier.
    warmth=math('MULTIPLY',690,-1040,attr('Knuckle flush',-1290),
                math('MULTIPLY_ADD',455,-1040,strain,.029,.083))
    flush=math('MULTIPLY_ADD',1620,-910,active,.26,warmth)
    tint=new('MixRGB',1830,-910,'Joint perfusion')
    tint.blend_type='MULTIPLY'
    target=bs.inputs['Base Color']
    feed(tint.inputs[0],flush)
    feed(tint.inputs[1],target.links[0].from_socket)
    tint.inputs[2].default_value=(.89,.44,.49,1.)
    feed(target,tint.outputs[0])
    mat[LABEL]=True


def apply(s):
    ctrl=s.objects[OUTPUT]
    for side in 'LR':
        ob=s.objects['arm'+side+' · Skin']
        sculpt(ob,side,ctrl)
        shader(ob.data.materials[0])
        ob.update_tag()
    bpy.context.view_layer.update()
