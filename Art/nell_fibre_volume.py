"""Generate real filaments inside a moving cross-section. The shell is a cage only."""
import numpy as np
import bpy
from nell_rain import FACE,LOCKS
from nell_lock_guides import _rest,_sections,_grid
from nell_fibre_surface import bind
from nell_fibre_mask import isolate

TENSION='Nape · Tie tension'

def gather(source,face,groom):
    """Fit the five crossing locks into a compressed turn and release the tails.

    Work in the material frame so the packing travels with the head. Leave
    the root arc and the last freely simulated stations unconstrained.
    """
    from nell_lock_guides import extract
    if source.data.shape_keys.key_blocks.get(TENSION):return
    rest,xyz=_rest(source,face)
    delta=np.zeros_like(xyz)
    transforms=np.asarray(source.matrix_world.inverted()@face.matrix_world)[:3,:3]
    twists=[g for g in extract(source,face) if g.tag=='twist']
    assert len(twists)==5
    for index,g in enumerate(twists):
        p=g.centres
        station=np.arange(len(p))
        side=np.sign(p[0,1])
        # Each bank passes over the other at the pinch. The outer tail
        # rides up over the return section and drops down the other side.
        compression=np.exp(-((station-18.4)/4.7)**2)
        shoulder=np.exp(-((station-24.)/4.2)**2)
        shift=np.zeros_like(p)
        shift[:,0]=compression*(-.012-.004*side-.002*(index-2))
        shift[:,1]=shoulder*(side*.014+.0014*(index-2))
        shift[:,2]=compression*(-.003-.003*(index-2))+shoulder*(.001*(index-2))
        transverse=g.offsets.copy()
        pressure=compression[g.rings,None]
        # The cross section flattens under the crossing, with some lateral
        # escape into the direction of lower pressure.
        transverse*=np.array([.12,.035,-.36])*pressure
        delta[g.ids]=shift[g.rings]+transverse
    key=source.shape_key_add(name=TENSION,from_mix=False)
    key.data.foreach_set('co',(rest+delta@transforms.T).astype('f').ravel())
    key.value=1.
    groom['Tie tension']=1.
    groom.id_properties_ui('Tie tension').update(min=0.,max=1.,
        description='Pack the crossing locks at the nape. The tails retain their baked motion.')
    d=key.driver_add('value').driver
    v=d.variables.new()
    v.name='pinch'
    v.targets[0].id=groom
    v.targets[0].data_path='["Tie tension"]'
    d.expression='pinch'
    source.data.update_tag()

def grow(source,face,seed):
    rest,xyz=_rest(source,face)
    parts,station,u=_sections(source.data,rest)
    rng=np.random.default_rng(seed)
    lengths,rows=[],[]
    for ids,k,n in parts:
        if k<=3:continue
        grid=_grid(ids,k,n,station,u)
        ring=xyz[grid]
        width=np.linalg.norm(ring-ring.mean(axis=1,keepdims=True),axis=-1)
        radius=np.percentile(width,74)
        count=int(np.clip(radius*87000,130,1660))
        t=np.linspace(0.,1.,n)[None,:]
        r=rng.uniform(size=(count,13,1))
        # Small families share curl and part of their angular journey. Each
        # member has its own departure and crossing, including in depth.
        family=rng.integers(0,max(8,count//16),size=count)
        roots=rng.uniform(size=(family.max()+1,5,1))[family]
        turns=np.pi*2.
        phase=turns*roots[:,2]
        spread=.42 if k==39 else 1.
        sweep=.14*np.sin(t*7+phase)+.055*np.sin(t*15+turns*roots[:,3])
        drift=(.055+.27*r[:,9]**5)*np.sin(t*(9+7*r[:,10])+r[:,6]*turns)
        wander=.024*np.sin(t*32+r[:,7]*turns)
        angle=k*(roots[:,0]+(r[:,0]-.5)*.105+spread*(sweep+drift+wander)/turns)
        depth=np.sqrt(.64*roots[:,1]+.36*r[:,1])
        depth=depth+spread*(.075*np.sin(7*t+r[:,3]*turns)+.056*np.sin(17*t+phase))
        # Some fibres emerge from deeper layers to lie just outside a bundle.
        envelope=np.sin(np.pi*t)**.75
        depth+=envelope*r[:,2]**7*(.33+.33*r[:,4])
        depth=np.clip(depth,.06,1.23)
        a=np.floor(angle).astype('i')%k
        b=(a+1)%k
        c=(a+k//2)%k
        d=(c+1)%k
        j=np.arange(n)
        side=angle%1
        if k==39:
            # These two regions are open scalp sheets, not circular ropes.
            strand=(k-1)*(.02+.96*r[:,0])+.47*np.sin(8*t+phase)+.20*np.sin(21*t+r[:,3]*turns)
            strand=np.clip(strand,0.,k-1.0001)
            a=strand.astype('i')
            b=a+1
            c,d=a,b
            side=strand-a
        near=(1.+depth)*.5
        far=1.-near
        end=1.-(.016 if k==39 or n==34 else .16)*r[:,8]**3
        tip=np.clip((end-t)/.16,0.,1.)**.72
        gauge=(.000027+.000022*r[:,11])*tip
        gauge*=.95+.05*np.cos(t*8+r[:,12]*turns)
        keep=np.maximum(5,np.ceil(end.ravel()*(n-1)).astype('i')+1)
        row=np.stack((grid[j,a],grid[j,b],grid[j,c],grid[j,d],
                      near*(1-side),near*side,far*(1-side),far*side,gauge),axis=-1)
        rows.append(row[j<keep[:,None]].astype('f'))
        lengths.extend(keep.tolist())
    return np.concatenate(rows),lengths

def install(scene):
    if scene.objects.get('Nell · Hair lengths'):return
    gather(scene.objects[LOCKS[0]],scene.objects[FACE],scene.objects['Nell · Free fibres'])
    m=bpy.data.materials.new('Nell · Chestnut hair')
    g=m.node_tree
    hair=g.nodes.new('ShaderNodeBsdfHairPrincipled')
    hair.parametrization='COLOR'
    hair.location=(-360,180)
    hair.inputs['Roughness'].default_value=.291
    hair.inputs['Radial Roughness'].default_value=.43
    hair.inputs['Random Roughness'].default_value=.17
    hair.inputs['Coat'].default_value=0.
    # Broaden unresolved highlights without ever resampling the groom.
    projected=g.nodes.new('ShaderNodeValue')
    projected.label='Projected size at one metre'
    projected.location=(-1030,-450)
    driver=projected.outputs[0].driver_add('default_value').driver
    for name,path in [('fl','camera.data.lens'),('sw','camera.data.sensor_width'),
                      ('w','render.resolution_x'),('h','render.resolution_y')]:
        var=driver.variables.new()
        var.name=name
        var.targets[0].id_type='SCENE'
        var.targets[0].id=scene
        var.targets[0].data_path=path
    driver.expression='max(w,h)*fl/(1000*sw)'
    depth=g.nodes.new('ShaderNodeCameraData')
    depth.location=(-1030,-650)
    ratio=g.nodes.new('ShaderNodeMath')
    ratio.location=(-825,-480)
    ratio.operation='DIVIDE'
    g.links.new(projected.outputs[0],ratio.inputs[0])
    g.links.new(depth.outputs['View Z Depth'],ratio.inputs[1])
    width=g.nodes.new('ShaderNodeMapRange')
    width.interpolation_type='SMOOTHERSTEP'
    width.clamp=True
    width.location=(-605,-465)
    g.links.new(ratio.outputs[0],width.inputs[0])
    for p,v in zip(list(width.inputs)[1:5],(.5,2.6,.375,.291)):p.default_value=v
    g.links.new(width.outputs[0],hair.inputs['Roughness'])
    strand=g.nodes.new('ShaderNodeHairInfo')
    strand.location=(-950,230)
    colour=g.nodes.new('ShaderNodeValToRGB')
    colour.location=(-720,230)
    colour.color_ramp.elements[0].color=(.006,.002,.001,1.)
    colour.color_ramp.elements[1].color=(.203,.088,.042,1.)
    colour.color_ramp.elements.new(.88).color=(.029,.009,.005,1.)
    g.links.new(strand.outputs['Random'],colour.inputs[0])
    g.links.new(colour.outputs[0],hair.inputs['Color'])
    g.links.new(hair.outputs[0],g.nodes['Material Output'].inputs['Surface'])
    for source,label,seed in zip(LOCKS,('Hair lengths','Hair crown'),(263,209)):
        obj=scene.objects[source]
        samples,lengths=grow(obj,scene.objects[FACE],seed)
        bind(obj,'Nell · '+label,m,samples,lengths,len(lengths))
    from nell_temples import install as seat_roots
    seat_roots(scene)
    isolate(scene)
    bpy.context.view_layer.update()
