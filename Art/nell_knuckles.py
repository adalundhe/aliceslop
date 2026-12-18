"""Continuous, fitted leather from wrist to the four metacarpal heads.
The local axes come from the real finger roots and the wrist of each hand.
The underlying loft, displaced seam and motion keys all use this frame.
"""
from pathlib import Path
import sys
import numpy as np
import bpy

sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_hand_pose import landmarks,unit,ramp,points,fibres,linear_map,var,BODY,FINGERS,DIGITS
from nell_hands import gauss

N=160
M=121


def cubic(p,t,cycle=False):
    i=t.astype(int)
    q=t-i
    q=q.reshape((-1,)+(1,)*(p.ndim-1))
    a,b,c,d=(p[(i+k)%len(p) if cycle else np.clip(i+k,0,len(p)-1)] for k in [-1,0,1,2])
    return b+.5*q*((c-a)+q*(2*a-5*b+4*c-d+q*(3*(b-c)+d-a)))


def sample(grid):
    v=cubic(grid,np.linspace(0,40,M))
    return np.swapaxes(cubic(np.swapaxes(v,0,1),np.arange(N)*40./N,True),0,1)


def tuck(sleeves,xyz,faces):
    """Seat the turned undersides of the tubes inside the new palm.
    Feather over the first few rows. The open end of each cuff and all
    pressure shapes retain their original positions.
    """
    from mathutils.bvhtree import BVHTree
    surface=BVHTree.FromPolygons(xyz.reshape(-1,3).tolist(),faces)
    v=points(sleeves)
    start=0
    for count in (17,15,15,14,13):
        shell=v[start:start+106*80].reshape(106,80,3)
        for ring in (shell[:13],shell[::-1][:13]):
            tuck=np.zeros_like(ring[0])
            for j,p in enumerate(ring[0]):
                q,n,_,_=surface.find_nearest(p)
                dist=n.dot(p-q)
                tuck[j]=-np.array(n)*max(0.,dist+1.05)
            tuck=sum(np.roll(tuck,k,axis=0) for k in range(-2,3))/5.
            ring+=ramp(12.,0.,np.arange(13))[:,None,None]*tuck[None]
        # Roll the outside toward the tangent plane of its neighbour.
        # The edge of the tube crosses at a low angle, not at a vertical
        # cut. Carry both the lining and the grain with this correction.
        outer=shell[:26]
        radial=unit(outer-outer.mean(axis=1,keepdims=True))
        nvec=np.zeros_like(outer)
        depth=np.zeros(outer.shape[:2])
        for row in range(len(outer)):
            for j,p in enumerate(outer[row]):
                q,n,_,_=surface.find_nearest(p)
                nvec[row,j]=n
                depth[row,j]=n.dot(p-q)
        flat=ramp(.32,.74,(radial*nvec).sum(2))
        gain=ramp(0.,4.,np.arange(len(outer)))[:,None]*ramp(25.,18.,np.arange(len(outer)))[:,None]
        push=-.96*depth*gauss(depth/1.41)*flat*gain
        correction=push[...,None]*nvec
        for _ in range(2):
            correction=.62*correction+.19*(np.roll(correction,1,axis=1)+np.roll(correction,-1,axis=1))
            correction[1:-1]=.75*correction[1:-1]+.125*(correction[2:]+correction[:-2])
        outer+=correction
        shell[::-1][:len(outer)]+=correction
        start+=106*80+count*10*7+2*33*7
    assert start==len(v)
    k=sleeves.shape_key_add(name='Turned under the palm',from_mix=False)
    k.data.foreach_set('co',(v*.001).astype('f').ravel())
    k.value=1.


def cover(s,side):
    name='arm'+side+' · Fitted palm'
    if s.objects.get(name):return
    arm=s.objects[BODY]
    controls=s.objects[FINGERS]
    spec=list(landmarks(s,side))
    leather=spec[0][8]
    original=points(leather)
    islands=sorted(fibres(leather,original),key=min)
    idx=next(i for i,j in enumerate(islands) if len(np.unique(original[j],axis=0))==1640)
    glove=islands[idx]
    f=np.empty((len(leather.data.polygons),3),dtype='i')
    leather.data.loops.foreach_get('vertex_index',f.ravel())
    rows=f[(f[:,0]>=glove.min())&(f[:,0]<=glove.max())][:3200].reshape((40,40,2,3))
    rows=np.vstack([rows[:,:,0,0],rows[-1,:,1,2]])
    if side=='R':rows=rows[:,(-np.arange(40))%40]
    # Align a local hand frame. Positive transverse runs toward the index.
    roots=np.stack([v[2][0] for v in spec[1:]])
    centre=np.array(arm.data.bones['hand.'+side].head_local)*1000.
    along=unit(roots.mean(0)-centre)
    cross=roots[0]-roots[-1]
    across=unit(cross-along*cross.dot(along))
    up=np.cross(across,along)
    if up.dot(spec[2][3][0])<0:up=-up
    axes=np.stack([across,along,up]).T
    roots=(roots-centre)@axes
    orig=(sample(original[rows])-centre)@axes
    # The finger ends of the glove are a rounded transverse arch. Shorten
    # its outer side where the little finger leaves the palm first.
    t,a=np.meshgrid(np.linspace(0.,40.,M),np.arange(N)*2.*np.pi/N,indexing='ij')
    w=np.cos(a)
    arc=np.sin(a)
    sign=np.sign(arc)
    dorsal=ramp(-.18,.31,arc)
    sx=.5+w*(36.4-1.8*gauss((t-13.)/5.)-3.4*np.exp(-t/1.8))
    edge=np.polyval(np.polyfit(roots[:,0],roots[:,1],2),sx)
    scallop=sum(gauss((sx-rx)/6.45) for rx,_,_ in roots)
    sy=edge+5.2-1.55*t-.030*t*t-1.6*w**4+(scallop-.66)*4.2*gauss(t/6.)
    crown=2.98-.0067*sx*sx
    # Flatten the old swollen barrel shape as leather crosses the heads.
    pad=9.45+3.45*ramp(5,16,t)-5.05*np.exp(-t/3.2)
    z=crown+sign*pad*abs(arc)**.72-(1-dorsal)*ramp(2,14,t)*5.1
    fit=ramp(22.,12.,t)
    shape=orig+(np.stack((sx,sy,z),axis=-1)-orig)*fit[...,None]
    x,y,h=shape.transpose(2,0,1)
    pc=ramp(29,16,t)*dorsal
    back=gauss((x-1.6)/33.)*gauss((t-16.)/8.0)
    shape[:,:,2]-=pc*back*1.32
    responses=[]
    # The widening heads and the long, narrowing ridges have different
    # excursions in flexion and extension. Each key remains local to its ray.
    for i,(rx,ry,rz) in enumerate(roots):
        u=ry-y
        width=(7.9,8.5,7.7,6.9)[i]
        line=rx-(rx*.56-1.4)*ramp(0.,74.,u)
        lateral=x-line
        head=gauss(lateral/width)*gauss((u-6.75)/9.2)
        valley=(gauss(lateral/(width*1.85))-gauss(lateral/width))*gauss((u-4.5)/12.)
        tendon=(gauss(lateral/3.85)-.31*gauss(lateral/7.2))*gauss((u-28.)/23.)
        zhead=(2.8,3.15,2.62,2.17)[i]*head
        shape[:,:,2]+=pc*(zhead-1.65*valley+1.26*tendon)
        pull=np.zeros_like(shape)
        pull[:,:,2]=pc*(1.98*head-1.02*valley+1.29*tendon)
        pull[:,:,1]=pc*(-1.57*head-.54*tendon)
        pull[:,:,0]=pc*(-.54*lateral/width*head)
        responses.append(pull)
    # Reduce the diameter of the leather at the webs between adjacent
    # knuckles. The leading edge continues over the base of each digit.
    shape[:,:,2]-=sign*gauss((t-2.15)/3.25)*(.45+2.60*(1.-scallop))*abs(arc)
    # Cup the two mobile ulnar rays. Leave the base of the middle ray stable.
    cup=ramp(-2.,-31.,x)*ramp(21.,4.,t)
    responses.append(np.stack((.76*cup,-.64*cup,-1.27*cup),-1))
    # Impressed narrow double seam at the wrist. The pattern deforms with
    # the actual shell, so no loose trim or studs can detach from the back.
    seam=t-24.25-.71*np.sin(a*2+.3)
    stitch=gauss((seam+.42)/.163)*ramp(-.42,.04,np.cos(40*a))
    welt=gauss(seam/.235)+.56*gauss((seam+.83)/.17)
    toe=t-4.18-(scallop-.75)*1.36
    roll=gauss(toe/.54)
    bed=gauss((toe-.67)/.27)+gauss((toe+.73)/.29)
    binding=gauss(toe/.23)*ramp(-.42,.04,np.cos(45*a+.6))
    relief=.14*stitch-.21*welt+.25*roll-.16*bed+.15*binding
    shape[:,:,0]+=relief*w
    shape[:,:,2]+=relief*arc
    xyz=shape@axes.T+centre
    mesh=bpy.data.meshes.new(name)
    ids=np.arange(M*N).reshape(M,N)
    a0=ids[:-1].ravel()
    a1=np.roll(ids[:-1],-1,axis=1).ravel()
    faces=np.stack((a0,a1,a1+N,a0+N),1)
    if side=='R':faces=faces[:,::-1]
    faces=faces.tolist()
    cap=ids[0].tolist()
    faces.extend([cap[::-1] if side=='L' else cap,ids[-1].tolist()[::1 if side=='L' else -1]])
    mesh.from_pydata((xyz*.001).reshape(-1,3),[],faces)
    mesh.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
    sleeves=s.objects['arm'+side+' · Leather fingers']
    tuck(sleeves,xyz,faces)
    mesh.materials.append(sleeves.data.materials[0])
    uv=mesh.uv_layers.new(name='Rest')
    corners=np.empty(len(mesh.loops),'i')
    mesh.loops.foreach_get('vertex_index',corners)
    uv.data.foreach_set('uv',np.stack([a.ravel()[corners]/(2*np.pi),t.ravel()[corners]/40.],1).astype('f').ravel())
    color=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
    shade=(.0415+.0028*np.sin(2.42*a+.38*t)+.005*pc+.071*stitch-.011*welt
           +.007*roll-.009*bed+.101*binding)
    color.data.foreach_set('color',(shade[...,None]*[1.,.554,.493,0.]).astype('f').ravel())
    grain=mesh.attributes.new('Hide grain','FLOAT_VECTOR','POINT')
    grain.data.foreach_set('vector',(xyz*.001).astype('f').ravel())
    mesh.update()
    ob=bpy.data.objects.new(name,mesh)
    leather.users_collection[0].objects.link(ob)
    mod=ob.modifiers.new('Hand and cuff','ARMATURE')
    mod.object=arm
    mod.use_deform_preserve_volume=True
    # Match the surviving wrist exactly, then follow the hand rigidly at
    # the knuckles. Dorsal undulation follows the independent flex controls.
    hgroup=leather.vertex_groups['hand.'+side].index
    hand=np.array([sum(g.weight for g in v.groups if g.group==hgroup) for v in leather.data.vertices])
    mix=np.clip(sample(hand[rows]),0.,1.)
    mix=np.rint((mix+(1.-mix)*ramp(23.,15.,t))*255.).astype(int)
    for label,weights in [('hand.',mix),('forearm.',255-mix)]:
        vg=ob.vertex_groups.new(name=label+side)
        for level in np.unique(weights):
            if level:vg.add(ids[weights==level].tolist(),int(level)/255.,'REPLACE')
    ob.shape_key_add(name='Basis',from_mix=False)
    for i,delta in enumerate(responses):
        label='Cup' if i==4 else 'Extensor · '+DIGITS[i+1]
        key=ob.shape_key_add(name=label,from_mix=False)
        key.data.foreach_set('co',((xyz+delta@axes.T)*.001).astype('f').ravel())
        key.slider_min=-1.
        fc=key.driver_add('value')
        linear_map(fc)
        d=fc.driver
        d.type='SCRIPTED'
        if i==4:
            var(d,'outer',controls,'Little Base.'+side)
            var(d,'ring',controls,'Ring Base.'+side)
            d.expression='.62*outer+.38*ring'
        else:
            prefix=DIGITS[i+1]+' '
            var(d,'base',controls,prefix+'Base.'+side)
            var(d,'curl',controls,prefix+'Middle.'+side)
            d.expression='max(-.52,min(1,1.15*base+.42*curl))'
        assert d.is_simple_expression
    # Suppress the original palm, protruding tubes and rails. The thumb
    # gusset remains underneath. Reuse the original sleeve replacement mask.
    old=leather.vertex_groups['Original glove cut']
    old.add(glove.tolist(),1.,'REPLACE')
    old.add(np.concatenate(islands[idx+2:idx+47]).tolist(),1.,'REPLACE')
    # Thin the old thenar insert where it closed over the thumb.
    # Its shape stays behind the newly fitted thumb leather.
    gusset=islands[idx+1]
    local=(original[gusset]-centre)@axes
    inset=ramp(24.,39.,local[:,0])
    local[:,0]-=4.5*inset
    local[:,1]-=2.*inset
    local[:,2]+=(.2-local[:,2])*.19*inset
    fitted=original.copy()
    fitted[gusset]=local@axes.T+centre
    gusset_key=leather.shape_key_add(name='Under thumb',from_mix=False)
    gusset_key.data.foreach_set('co',(fitted*.001).astype('f').ravel())
    gusset_key.value=1.
    metal=s.objects['arm'+side+' · Patinated brass']
    v=points(metal)
    studs=[]
    for island in fibres(metal,v):
        xx,yy,zz=(v[island].mean(0)-centre)@axes
        if abs(xx)<32 and 12<yy<37 and 3<zz<28 and len(island)<80:studs.extend(island)
    assert len(studs)==153,len(studs)
    unused=metal.vertex_groups.new(name='Raised old studs')
    unused.add(np.array(studs).tolist(),1.,'REPLACE')
    mask=metal.modifiers.new('Recessed seam','MASK')
    mask.vertex_group=unused.name
    mask.invert_vertex_group=True
    bpy.context.view_layer.update()


def follow(sleeves,palm):
    import bpy
    m=sleeves.modifiers.new('Leather roll at the knuckles','NODES')
    graph=bpy.data.node_groups.new('Transfer the leather tangent','GeometryNodeTree')
    m.node_group=graph
    for io in ['INPUT','OUTPUT']:
        graph.interface.new_socket(name='Geometry',in_out=io,socket_type='NodeSocketGeometry')
    def make(kind,x,y):
        v=graph.nodes.new(kind)
        v.location=(x,y)
        return v
    link=graph.links.new
    src=make('NodeGroupInput',230,400)
    ref=make('GeometryNodeObjectInfo',-820,0)
    ref.inputs['Object'].default_value=palm
    ref.transform_space='RELATIVE'
    proximity=make('GeometryNodeProximity',-582,36)
    sample=make('GeometryNodeSampleNearestSurface',-582,-220)
    sample.data_type='FLOAT_VECTOR'
    link(ref.outputs['Geometry'],proximity.inputs[0])
    link(ref.outputs['Geometry'],sample.inputs[0])
    normal=make('GeometryNodeInputNormal',-821,-310)
    link(normal.outputs[0],sample.inputs['Value'])
    fade=make('ShaderNodeMapRange',-322,224)
    fade.interpolation_type='SMOOTHSTEP'
    link(proximity.outputs['Distance'],fade.inputs[0])
    fade.inputs[1].default_value=.00026
    fade.inputs[2].default_value=.0032
    fade.inputs[3].default_value=.97
    fade.inputs[4].default_value=0.
    dot=make('ShaderNodeVectorMath',-318,-158)
    dot.operation='DOT_PRODUCT'
    link(normal.outputs[0],dot.inputs[0])
    link(sample.outputs[0],dot.inputs[1])
    smooth=make('ShaderNodeMapRange',-109,-110)
    smooth.interpolation_type='SMOOTHSTEP'
    link(dot.outputs['Value'],smooth.inputs[0])
    smooth.inputs[1].default_value=-.14
    smooth.inputs[2].default_value=.55
    strength=make('ShaderNodeMath',118,124)
    strength.operation='MULTIPLY'
    link(fade.outputs[0],strength.inputs[0])
    link(smooth.outputs[0],strength.inputs[1])
    combine=make('ShaderNodeMix',332,118)
    combine.data_type='VECTOR'
    link(strength.outputs[0],combine.inputs[0])
    link(normal.outputs[0],combine.inputs[4])
    link(sample.outputs[0],combine.inputs[5])
    out=make('GeometryNodeSetMeshNormal',537,255)
    out.mode='FREE'
    out.domain='POINT'
    link(src.outputs[0],out.inputs[0])
    link(combine.outputs[1],out.inputs['Custom Normal'])
    dst=make('NodeGroupOutput',745,252)
    link(out.outputs[0],dst.inputs[0])


def apply(s):
    for side in 'LR':
        cover(s,side)
        sleeves=s.objects['arm'+side+' · Leather fingers']
        palm=s.objects['arm'+side+' · Fitted palm']
        # Sample the tangent of the posed shell at each contact after
        # skinning. Soften only outward-facing surfaces within 3.2 mm.
        if 'Leather roll at the knuckles' not in sleeves.modifiers:
            follow(sleeves,palm)
    bpy.context.view_layer.update()


def check(s):
    """Reopen the unkeyed study. Probe both hands through a range of flexes."""
    from mathutils.bvhtree import BVHTree
    control=s.objects[FINGERS]
    graph=bpy.context.evaluated_depsgraph_get()
    initial=dict(control.items())
    outer=[]
    peaks=[]
    try:
        for side in 'LR':
            palm=s.objects['arm'+side+' · Fitted palm']
            sleeves=s.objects['arm'+side+' · Leather fingers']
            assert sleeves.modifiers['Leather roll at the knuckles'].show_render
            assert len(palm.data.vertices)==M*N
            assert all(abs(sum(g.weight for g in v.groups)-1.)<1.e-6 for v in palm.data.vertices)
            reference=points(palm.evaluated_get(graph))
            for digit in DIGITS[1:]:
                k=digit+' Base.'+side
                control[k]=.46
                control.update_tag()
                bpy.context.view_layer.update()
                p=points(palm.evaluated_get(graph))
                peaks.append(np.linalg.norm(p-reference,axis=-1).max())
                control[k]=initial[k]
            for level in (0.,.29,.53,-.32):
                for digit in DIGITS:
                    control[digit+' Base.'+side]=level
                control.update_tag()
                bpy.context.view_layer.update()
                surface=BVHTree.FromObject(palm,graph)
                q=points(sleeves.evaluated_get(graph))*.001
                j=0
                for count in (17,15,15,14,13):
                    for p in q[j:j+80]:
                        contact,n,_,_=surface.find_nearest(p)
                        outer.append(n.dot(p-contact)*1000.)
                    j+=106*80+count*10*7+2*33*7
                assert j==len(q)
    finally:
        for key,v in initial.items():control[key]=v
        control.update_tag()
        bpy.context.view_layer.update()
    print('Dorsal excursion mm',np.round(peaks,3))
    print(len(outer),'sleeve roots, shallowest overlap mm',round(-max(outer),3))
    if 'Nell · Closure' in s.objects:
        # Broken-in leather draws toward the joint with less raised relief.
        assert min(peaks)>.6 and max(peaks)<.95
    else:
        assert min(peaks)>.8 and max(peaks)<2.5
    assert max(outer)<-.1


if __name__=='__main__':
    if '--check' in sys.argv:check(bpy.context.scene)
    else:apply(bpy.context.scene)
