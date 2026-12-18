"""Resting drape, unobstructed hand, wet platform and fixed full-body camera."""
from pathlib import Path
from math import tau, sin, radians
from mathutils import Matrix, Quaternion, Vector
import numpy as np
import bpy
from nell_spine import BASIS, ROT, pose_tracks
from nell_tissue import ramp
from nell_support import _read,_write
from humanoid_effort import ease
from nell_controls import BODY


def drape(s):
    # Relax the windswept bind drape about the waist. Carry the borders,
    # lining and embroidery with the outer cloth. Keep the belt fixed.
    for o in s.objects:
        if not o.name.startswith('skirt · '):continue
        p=np.empty((len(o.data.vertices),3),'f')
        o.data.vertices.foreach_get('co',p.ravel())
        q=p@ROT
        x,y,z=q.T
        w=(1.-ramp(.84,1.033,z))
        a=radians(16.7)*w*(1.-ramp(-.29,.005,y))
        b=radians(10.)*w*(1.-ramp(-.33,-.06,x))
        yy=y+.024
        zz=z-1.041
        y1=yy*np.cos(a)-zz*np.sin(a)
        z1=zz*np.cos(a)+yy*np.sin(a)
        x1=x*np.cos(b)-z1*np.sin(b)
        z2=x*np.sin(b)+z1*np.cos(b)
        if not o.data.shape_keys:o.shape_key_add(name='Basis',from_mix=False)
        key=o.shape_key_add(name='Standing drape',from_mix=False)
        fit=np.column_stack([x1,y1-.024,z2+1.041])@ROT.T
        key.data.foreach_set('co',fit.astype('f').ravel())
        key.value=1.


def platform(s):
    az=radians(53.)
    # A single beveled flagstone mesh, with small mortar gaps.
    verts=[];faces=[]
    for i in range(-15,9):
        for j in range(-9,10):
            start=len(verts)
            for dz in (-.046,-.0003):
                for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                    verts.append((.417*i+.207*dx,.595*(j+.5*(i%2))+.296*dy,dz))
            for f in ((0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)):
                faces.append(tuple(start+j for j in f))
    mesh=bpy.data.meshes.new('Slate')
    mesh.from_pydata(verts,[],faces)
    floor=bpy.data.objects.new('Slate underfoot',mesh)
    s.collection.objects.link(floor)
    floor.rotation_euler.z=az
    bevel=floor.modifiers.new('Worn arris','BEVEL')
    bevel.width=.0035
    bevel.segments=3
    mat=bpy.data.materials.new('Rain on slate')
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    shader=nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value=(.035,.046,.053,1.)
    xyz=nodes.new('ShaderNodeTexCoord').outputs['Object']
    def grain(scale):
        n=nodes.new('ShaderNodeTexNoise')
        link(xyz,n.inputs['Vector'])
        n.inputs['Scale'].default_value=scale
        n.inputs['Detail'].default_value=5.
        return n.outputs['Fac']
    rough=nodes.new('ShaderNodeMapRange')
    for j,v in enumerate([.29,.68,.13,.51],1):rough.inputs[j].default_value=v
    link(grain(4.7),rough.inputs[0])
    link(rough.outputs[0],shader.inputs['Roughness'])
    n=nodes.new('ShaderNodeBump')
    n.inputs['Distance'].default_value=.0042
    n.inputs['Strength'].default_value=.47
    link(grain(79),n.inputs['Height'])
    link(n.outputs[0],shader.inputs['Normal'])
    mesh.materials.append(mat)
    # Give the practicals some reflected light under the canopy.
    for j,side in enumerate([-.88,.72]):
        data=bpy.data.lights.new('Light along the floor','AREA')
        data.shape='RECTANGLE'
        data.size=.33
        data.size_y=.81
        data.energy=(12.,13.)[j]
        data.color=[(1.,.46,.22),(.29,.58,.86)][j]
        ob=bpy.data.objects.new('Paving reflection',data)
        s.collection.objects.link(ob)
        ob.location=Matrix.Rotation(az,3,'Z')@Vector((-.74,side,.51))
        ob.rotation_euler=(Vector((.2,0.,.11))-ob.location).to_track_quat('-Z','Y').to_euler()
    # Whole periods of rainfall over the 8 s loop.
    for j,o in enumerate(sorted((o for o in s.objects if o.name.startswith('Rain') and o.type=='CURVE'),key=lambda ob:ob.name)):
        for fr in range(1,290):
            z=11.1*((fr-1)*(3+j)%192)/192.
            o.location=Matrix.Rotation(az,3,'Z')@Vector((0,-.18*z,-z))
            o.keyframe_insert('location',frame=fr)
    s.objects['Last carriage'].data.energy=2.4
    cam=s.camera
    focus=Vector((.081,-.119,.838))
    cam.location=focus+Vector((2.98,2.99,.36))
    cam.rotation_euler=(focus-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=78
    cam.data.dof.use_dof=True
    cam.data.dof.focus_distance=4.06
    cam.data.dof.aperture_fstop=3.2
    s.render.resolution_x=752
    s.render.resolution_y=960
    s.cycles.samples=5
    s.cycles.max_bounces=3
    s.render.use_motion_blur=False


def install(s):
    drape(s)
    b=s.objects[BODY]
    pb=b.pose.bones['upper_arm.R']
    local=pb.bone.matrix_local.to_quaternion().inverted()@BASIS
    track=sorted([c for c in pose_tracks(b) if c.data_path==pb.path_from_id('rotation_quaternion')],key=lambda c:c.array_index)
    q=[]
    for fr in range(1,290):
        t=(fr-1)/24
        release=ease((t-.21)/1.93)
        roll=3.3+5.4*release+.31*sin(tau*(t-4.)/8.-.5)
        angle=-18.+3.6*release+.42*sin(tau*(t-4.)/8.-.87)
        rot=Quaternion((1.,0.,0.),radians(roll))@Quaternion((0.,1.,0.),radians(angle))
        q.append(tuple(local@rot@local.inverted()))
    _write(track,np.array(q))
    hand=b.pose.bones['hand.R']
    local=hand.bone.matrix_local.to_quaternion().inverted()@BASIS
    hand.rotation_mode='QUATERNION'
    for fr in range(1,290):
        t=(fr-1)/24
        a=13.4+3.1*ease((t-.48)/1.86)+.44*sin(tau*(t-4.)/8.-1.09)
        hand.rotation_quaternion=local@Quaternion((1.,0.,0.),radians(a))@local.inverted()
        hand.keyframe_insert('rotation_quaternion',frame=fr,group=hand.name)
    wrist=[c for c in pose_tracks(b) if c.data_path==hand.path_from_id('rotation_quaternion')]
    _write(wrist,_read(wrist))
    platform(s)
    s.frame_set(1)

