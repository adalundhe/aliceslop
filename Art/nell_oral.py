"""Intraoral geometry for the dialogue close-up. All dimensions in sculpt mm."""
import bpy
import numpy as np

def speaking_contact(face,scene):
    """Carry the lip corners through an M or B while the jaw and pucker overlap."""
    from nell_tissue import driver
    face['Bilabial support']=0.
    face.id_properties_ui('Bilabial support').update(min=0.,max=1.,
        description='Finish the outer lip seal during a rounded or spread closure.')
    for surface in ('Complexion','Vermilion'):
        ob=scene.objects['head · '+surface]
        keys=ob.data.shape_keys.key_blocks
        p=np.empty((len(ob.data.vertices),3),dtype='f')
        keys['Basis'].data.foreach_get('co',p.ravel())
        lip=np.empty_like(p)
        keys['Lip contact'].data.foreach_get('co',lip.ravel())
        x=np.array(face.matrix_world.inverted()@ob.matrix_world)
        w=np.abs(p@x[1,:3]+x[1,3])*1000
        gain=1.26*np.exp(-((w-19.5)/2.6)**2)+.16*np.exp(-((w-10.8)/3.55)**2)
        key=ob.shape_key_add(name='Bilabial support',from_mix=False)
        key.data.foreach_set('co',(p+gain[:,None]*(lip-p)).astype('f').ravel())
        driver(key,face,'c*s',c='Lip contact',s='Bilabial support')

def fit_mouth(face,scene):
    if 'Upper dental arch' in scene.objects['head · Skin'].vertex_groups:
        raise ValueError('Fit once to the base rig, before keying the speaking take.')
    speaking_contact(face,scene)
    ob=scene.objects['head · Skin']
    xyz=np.empty((len(ob.data.vertices),3),dtype='f')
    ob.data.vertices.foreach_get('co',xyz.ravel())
    basis=np.array(face.matrix_world)
    def world(p):return ((p-[0,0,1550])*.001@basis[:3,:3].T+basis[:3,3]).astype('f')
    p=((xyz-basis[:3,3])@basis[:3,:3])*1000+[0,0,1550]
    points,back=np.unique(p.round(3),axis=0,return_inverse=True)
    back=back.ravel()
    links={}
    for poly in ob.data.polygons:
        ids=back[list(poly.vertices)]
        for i in ids:links.setdefault(i,set()).update(ids)
    # Keep the existing six tooth meshes and their painted colour.
    count=0
    dental=ob.vertex_groups.new(name='Upper dental arch')
    while links:
        todo={next(iter(links))};done=set()
        while todo:
            i=todo.pop()
            if i not in done:done.add(i);todo.update(links.pop(i)-done)
        arr=points[list(done)]
        if not (5<np.ptp(arr[:,1])<7 and 1524<arr[:,2].mean()<1530):continue
        count+=1
        mask=np.isin(back,list(done))
        center=(arr.min(axis=0)+arr.max(axis=0))/2
        r=np.ptp(arr,axis=0)/2
        q=(p[mask]-center)/r
        # A rounded rectangle in each cross-section. The interproximal
        # walls remain nearly parallel all the way to the incisal edge.
        q/=np.maximum(np.sum(np.abs(q)**8,axis=1,keepdims=True),1.e-8)**.125
        level=round((abs(center[1])-3.1)/6.2)
        new=q*r+center
        new[:,1]=np.sign(center[1])*(3.15+6.26*level)+q[:,1]*3.108
        new[:,2]-=1.04+.48*level
        new[:,0]=81.55-.0125*new[:,1]**2+1.48*q[:,0]+.15*q[:,2]
        dental.add(np.flatnonzero(mask).tolist(),1.,'REPLACE')
        xyz[mask]=world(new)
    assert count==6
    ob.data.vertices.foreach_set('co',xyz.ravel())
    ob.data.update()
    # Tip remains behind the incisors at rest. It rises independently
    # for the alveolar closure and extends for the voiced dental fricative.
    bpy.ops.mesh.primitive_uv_sphere_add(segments=56,ring_count=32)
    tongue=bpy.context.object
    tongue.name='Nell · Tongue'
    v=np.asarray([tuple(pt.co) for pt in tongue.data.vertices])
    x,y,z=v.T
    p=v*[12.7,11.4,3.45]+[68,0,1516.9]
    p[:,2]-=.42*np.exp(-(y/.13)**2)*np.clip(z,0,1)
    tongue.data.vertices.foreach_set('co',world(p).ravel())
    for tri in tongue.data.polygons:tri.use_smooth=True
    mat=bpy.data.materials.new('Tongue · wet surface')
    mat.use_nodes=True
    bs=mat.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=(.26,.054,.048,1)
    bs.inputs['Roughness'].default_value=.35
    bs.inputs['Subsurface Weight'].default_value=.19
    bs.inputs['Subsurface Scale'].default_value=.001
    tongue.data.materials.append(mat)
    group=tongue.vertex_groups.new(name='head')
    group.add(list(range(len(p))),1.,'REPLACE')
    tongue.modifiers.new('Head motion','ARMATURE').object=scene.objects['Nell · Performance']
    tongue.shape_key_add(name='Basis')
    for name,xyz,prop in [('Jaw following',(0,0,-4.8),'Jaw open'),('Tongue tip',(5.82,0,3.18),'Tongue tip')]:
        gold=tongue.shape_key_add(name=name,from_mix=False)
        gold.data.foreach_set('co',world(p+np.array(xyz)*(.55+.45*x[:,None])).ravel())
        if prop not in face:
            face[prop]=0.
            face.id_properties_ui(prop).update(min=0.,max=1.)
        driver=gold.driver_add('value').driver
        driver.type='AVERAGE'
        src=driver.variables.new()
        src.type='SINGLE_PROP'
        src.targets[0].id=face
        src.targets[0].data_path=f'["{prop}"]'
