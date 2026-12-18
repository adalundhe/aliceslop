"""Bind adjacent trunk sheets to common local frames on the Night spine."""
import numpy as np
import bpy
from nell_torso_layers import flank, ease, profile


def bind(rig, origin, basis, chain, objects, sites, mat):
    frame=np.array(basis)
    pivot=np.array(origin)
    bones=rig.data.bones
    levels=['pelvis']+chain+['neck']+[f'cervical.{i:02}' for i in range(6,0,-1)]
    levels=[k for k in levels if bones[k].use_deform]
    heights=np.array([((np.array(bones[k].head_local)-pivot) @ frame)[2]*1000 for k in levels])
    assert np.all(np.diff(heights)>0)

    def wrap(obj,xyz,owner=None,weight=None,base=None):
        # Interpolate in local height, keeping adjacent surface boundaries
        # together when the lumbar and thoracic links move in opposition.
        z=xyz[:,2]
        h=np.interp(z,heights,np.arange(len(levels)))
        weights={k:np.maximum(0.,1.-np.abs(h-i)) for i,k in enumerate(levels)}
        if base:
            assert bones[base].use_deform
            weights={base:np.ones_like(h)}
        if owner:
            assert owner in bones and bones[owner].use_deform,owner
            for k in weights:
                weights[k]*=1.-weight
            weights[owner]=weight
        assert np.allclose(np.sum(list(weights.values()),axis=0),1.)
        for name,samples in weights.items():
            bins=np.rint(255*samples).astype(int)
            if not np.any(bins):
                continue
            group=obj.vertex_groups.new(name=name)
            for index in np.unique(bins):
                if index:
                    group.add(np.flatnonzero(bins==index).tolist(),index/255.,'REPLACE')
        obj.parent=rig
        modifier=obj.modifiers.new('Distributed attachment','ARMATURE')
        modifier.object=rig
        modifier.use_deform_preserve_volume=True
        obj['distributed']=True

    def membrane(name,points):
        rows,cols,_=points.shape
        coords=(points.reshape(-1,3) @ frame.T)*.001+pivot
        quads=[]
        for r in range(rows-1):
            for c in range(cols-1):
                k=r*cols+c
                quads.append((k,k+1,k+cols+1,k+cols))
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(coords.tolist(),[],quads)
        mesh.materials.append(mat)
        mesh.polygons.foreach_set('use_smooth',np.ones(len(quads),bool))
        obj=bpy.data.objects.new(name,mesh)
        sheets.objects.link(obj)
        wrap(obj,points.reshape(-1,3))

    sheets=bpy.data.collections.new('05 · Fascial connections')
    bpy.context.scene.collection.children.link(sheets)
    # A common fascial seam at the linea alba and beneath the lower back.
    t,s=np.meshgrid(np.linspace(0.,1.,62),np.linspace(-1.,1.,32),indexing='ij')
    z=-164.+369.*t
    y=(7.+7.*np.exp(-((z-85.)/100.)**2))*s
    angle=np.arcsin(y/profile(z,[113,123,109,94,103,115,119,112,92,66]))
    membrane('Linea alba',flank(z,angle,-1.+5.*ease((z-122.)/80.)))
    for sign in (1,-1):
        z=-102.+245.*t+25.*s
        membrane('Oblique aponeurosis '+str(sign),flank(z,sign*(.39+.37*s),-4.))
    z=-38.+240.*t
    membrane('Thoracolumbar fascia',flank(z,np.pi+.48*s,6.))
    z=123.+345.*t
    x=-79.+36.*ease((z-328.)/76.)+44.*ease((z-401.)/68.)
    membrane('Trapezius midline aponeurosis',np.stack((x,s*6.,z),axis=-1))
    # Keep the line-of-pull gauge distinct from the mesh. A single stretch
    # between two distant bones would lift an entire sheet off the rib cage.
    for obj,targets,rest in objects:
        group=obj.name.split('.')[0]
        cuff=group in ('Subscapularis','Infraspinatus','Supraspinatus')
        if not cuff and not group.startswith('Transversus ') and group not in ('Levator','Rhomboid','External oblique','Internal oblique','Rectus abdominis',
                         'Flank','Erector','Latissimus','Serratus','Pectoral','PecMinor','Trapezius'):
            continue
        m=obj.matrix_world.copy()
        gauge=bpy.data.objects.new('Gauge · '+obj.name,None)
        sites.objects.link(gauge)
        gauge.empty_display_size=.002
        gauge.rotation_mode='QUATERNION'
        gauge.rotation_quaternion=obj.rotation_quaternion
        gauge.constraints.new('COPY_LOCATION').target=targets[0]
        stretch=gauge.constraints.new('STRETCH_TO')
        stretch.target=targets[1]
        stretch.rest_length=rest*.001
        stretch.volume='VOLUME_XZX'
        stretch.keep_axis='SWING_Y'
        obj['gauge_name']=gauge.name
        for con in list(obj.constraints):
            obj.constraints.remove(con)
        obj.matrix_world=m
        xyz=np.empty(len(obj.data.vertices)*3,dtype=np.float32)
        obj.data.vertices.foreach_get('co',xyz)
        xyz=((xyz.reshape(-1,3) @ np.array(m.to_3x3()).T+np.array(m.translation)-pivot) @ frame)*1000
        w=owner=None
        if group=='Levator':
            from nell_myology import N, M
            w=np.tile(np.repeat(ease((np.linspace(0.,1.,N+1)-.27)/.71),M),4)
            wrap(obj,xyz,targets[1].parent_bone,w)
            continue
        if cuff:
            from nell_myology import N, M
            w=np.tile(np.repeat(ease((np.linspace(0.,1.,N+1)-.67)/.33),M),len(xyz)//(M*(N+1)))
            wrap(obj,xyz,targets[1].parent_bone,w,targets[0].parent_bone)
            continue
        if group in ('Latissimus','Pectoral','PecMinor','Trapezius','Serratus','Rhomboid'):
            owner=targets[1].parent_bone
            if group=='Rhomboid':
                w=ease((np.abs(xyz[:,1])-23.)/41.)
            elif group=='Serratus':
                from nell_myology import N,M
                w=np.tile(np.repeat(ease((np.linspace(0.,1.,N+1)-.59)/.41),M),8)
            elif group=='Trapezius':
                w=ease((np.abs(xyz[:,1])-60.)/75.)
            else:
                shoulder=(np.array(bones['upper_arm'+obj.name[-2:]].head_local)-pivot) @ frame*1000
                span=np.linalg.norm(xyz-shoulder,axis=1)
                w=ease((112.-span)/62.)*ease((np.abs(xyz[:,1])-88.)/53.)
        wrap(obj,xyz,owner,w)
    return wrap
