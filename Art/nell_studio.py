"""Relight the exact Unreal Bell Street pose in Cycles.
Run with Blender in background after 'bash Tools/motion-mac.sh --portrait'.
Nell.blend is a packed, static study. The editable rest meshes live in cast.blend.
"""
from pathlib import Path
from math import cos, sin, pi
from mathutils import Matrix,Vector
from struct import unpack
import bpy
import numpy as np
import sys

ART=Path(__file__).resolve().parent
POSE=ART.parent/'AliceSlop'/'Saved'/'OrraPortrait'/'Nell.pose'
OUT=ART.parent/'Previews'
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.render.engine='CYCLES'
scene.cycles.samples=24
scene.cycles.use_adaptive_sampling=True
scene.cycles.adaptive_threshold=.024
scene.cycles.use_denoising=True
scene.cycles.max_bounces=6
scene.cycles.diffuse_bounces=2
scene.cycles.glossy_bounces=3
scene.cycles.sample_clamp_indirect=3
scene.render.resolution_percentage=100
scene.world=bpy.data.worlds.new('Overcast')
scene.world.color=(.013,.018,.03)
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='METAL'
    prefs.refresh_devices()
    if any(d.type=='METAL' for d in prefs.devices):
        for device in prefs.devices: device.use=device.type=='METAL'
        scene.cycles.device='GPU'
except (TypeError,RuntimeError):
    pass

materials={}
def dye(idx):
    if idx in materials:return materials[idx]
    label,texture,rough,relief={
       7: ('Kid leather','Hide',.4,.23),8: ('Patinated brass','Metal',.28,.27),
       9: ('Skin',None,.52,.084),11: ('Jacquard','Cloth',.57,.58),
       12: ('Wine silk','Cloth',.52,.46),13: ('Cotton lawn','Cloth',.66,.52),
       14: ('Complexion',None,.41,.09),15: ('Vermilion',None,.32,.073),
       16: ('Chestnut',None,.39,.21),17: ('Cornea',None,.132,0.),
       18: ('Moonstone',None,.17,0.)}[idx]
    mat=bpy.data.materials.new(label)
    mat.use_nodes=True
    graph=mat.node_tree
    shader=graph.nodes.get('Principled BSDF')
    shader.location=(220,380)
    def node(typ,x,y):
        a=graph.nodes.new('ShaderNode'+typ)
        a.location=(x,y)
        return a
    def link(s,d):graph.links.new(s,d)
    def plate(name,x,y):
        im=bpy.data.images.load(str(ART/'Surfaces'/name),check_existing=True)
        t=node('TexImage',x,y)
        t.image=im
        return t.outputs[0]
    def mix(amount,a,b,x,y,mode='MIX'):
        n=node('MixRGB',x,y)
        n.blend_type=mode
        for i,t in enumerate((amount,a,b)):
            if isinstance(t,(int,float,tuple)):n.inputs[i].default_value=t
            else:link(t,n.inputs[i])
        return n.outputs[0]
    color=node('VertexColor',-1300,500)
    color.layer_name='Pigment'
    base=color.outputs['Color']
    if idx==17:
        base=mix(color.outputs['Alpha'],base,plate('NellComplexion.png',-1360,847),-990,661)
    if idx in (14,15):
        # Separate pigmentation, tissue, scattering, oil and actual relief.
        # The masks stay on the rest surface through the runtime's pose.
        def field(file,label,x,y):
            t=plate('Nell'+file+'.png',x,y)
            t.node.label=label
            if file=='Pigment':return t
            t.node.image.colorspace_settings.name='Non-Color'
            if file=='ReliefGL':return t
            n=node('SeparateColor',x+315,y)
            link(t,n.inputs[0])
            return n.outputs
        def amount(channel,factor,label,x,y):
            n=node('Math',x,y)
            n.label=label
            n.operation='MULTIPLY'
            link(channel,n.inputs[0])
            n.inputs[1].default_value=factor
            return n.outputs[0]
        pigment=field('Pigment','Basal skin tone',-2160,1450)
        masks=field('Detail','Freckles · blood · lips',-2170,970)
        resp=field('Response','Oil · scatter · specular',-1710,-110)
        normal=field('ReliefGL','Pores · lip grooves · creases',-1360,-868)
        art=mix(amount(masks[1],.30,'Flush',-1560,985),pigment,(.552,.181,.138,1),-1230,1520)
        art=mix(amount(masks[2],.74,'Lip pigment',-1260,1026),art,(.323,.063,.067,1),-920,1460)
        art=mix(amount(masks[0],1.,'Freckles',-944,923),art,(.48,.31,.26,1),-681,1230,'MULTIPLY')
        alpha=color.outputs['Alpha']
        base=mix(alpha,base,art,-430,897)
        for i,slot,v in [(0,'Roughness',.52),(1,'Subsurface Weight',.215),(2,'Specular IOR Level',.29)]:
            link(mix(alpha,(v,v,v,1),resp[i],-620+50*i,335-265*i),shader.inputs[slot])
        n=node('NormalMap',-462,-728)
        n.uv_map='Rest'
        link(normal,n.inputs['Color'])
        link(amount(alpha,.92,'Skin relief',-825,-701),n.inputs['Strength'])
        link(n.outputs[0],shader.inputs['Normal'])
    if texture:
        tex=plate(texture+'_diff.jpg',-1310,190)
        height=node('RGBToBW',-955,110)
        link(tex,height.inputs[0])
        if texture=='Cloth':
            brocade=plate('Cloth_arm.jpg',-1310,-401)
            brocade.node.image.colorspace_settings.name='Non-Color'
            channel=node('SeparateColor',-942,-384)
            link(brocade,channel.inputs[0])
            relief_map=channel.outputs[1]
            warp=node('MapRange',-765,-458)
            warp.inputs['From Min'].default_value=.62
            warp.inputs['From Max'].default_value=.89
            warp.inputs['To Min'].default_value=.57
            warp.inputs['To Max'].default_value=1.53
            link(relief_map,warp.inputs[0])
            base=mix(.8 if idx==11 else .42,base,warp.outputs[0],-806,508,'MULTIPLY')
        bump=node('Bump',-382,57)
        bump.inputs['Strength'].default_value=relief
        bump.inputs['Distance'].default_value=.0013 if idx in (11,12,13,7,8) else .00033
        link(relief_map if texture=='Cloth' else height.outputs[0],bump.inputs['Height'])
        link(bump.outputs[0],shader.inputs['Normal'])
        if idx in (7,8,11,12,13,16):
            gain={7:11.,8:3.9,11:12.,12:10.,13:10.,16:7.5}[idx]
            mask=node('Math',-737,204)
            mask.operation='MULTIPLY'
            mask.inputs[1].default_value=gain
            link(height.outputs[0],mask.inputs[0])
            base=mix(.72 if idx==11 else .42,base,mask.outputs[0],-492,532,'MULTIPLY')
    if idx in (9,14,15):
        shader.inputs['Subsurface Weight'].default_value=.185
        shader.inputs['Subsurface Scale'].default_value=.00128
        shader.inputs['Subsurface Radius'].default_value=(1.,.42,.23)
    if idx in (11,12,13,16):
        shader.inputs['Sheen Weight'].default_value=.11 if idx==11 else .065
        shader.inputs['Sheen Roughness'].default_value=.39
        shader.inputs['Anisotropic'].default_value=.55 if idx==16 else .22
    if idx in (8,18,17):
        shader.inputs['Metallic'].default_value=.82 if idx==8 else .18 if idx==18 else 0
        shader.inputs['Coat Weight'].default_value=.16 if idx==8 else .11 if idx==17 else .69
        shader.inputs['Coat Roughness'].default_value=.11
    if idx==17:
        shader.inputs['Specular IOR Level'].default_value=.33
    if idx in (12,13,14,15,16):
        shader.inputs['Specular IOR Level'].default_value=.39 if idx==14 else .31
    link(base,shader.inputs['Base Color'])
    shader.inputs['Roughness'].default_value=rough
    materials[idx]=mat
    return mat

# Preserve split normals, seams and the original triangle winding. Unreal's
# Y reflection was undone by the pose writer. Blender uses metres.
parts={}
with POSE.open('rb') as f:
    assert unpack('<I',f.read(4))==(1,)
    while header:=f.read(28):
        label,idx,n,k=unpack('<16sIII',header)
        label=label.rstrip(b'\0').decode()
        if label not in parts:
            parts[label]=bpy.data.collections.new(label)
            scene.collection.children.link(parts[label])
        p=np.fromfile(f,dtype='<f4',count=12*n).reshape((-1,12))
        corners=np.fromfile(f,dtype='<i4',count=k)
        assert np.all(np.isfinite(p)) and 0<=corners.min()<=corners.max()<n and k%3==0
        material=dye(idx)
        mesh=bpy.data.meshes.new(label+' · '+material.name)
        mesh.vertices.add(n)
        mesh.vertices.foreach_set('co',p[:,:3].copy().ravel())
        mesh.loops.add(k)
        mesh.loops.foreach_set('vertex_index',corners)
        mesh.polygons.add(k//3)
        mesh.polygons.foreach_set('loop_start',np.arange(0,k,3,dtype=np.int32))
        mesh.polygons.foreach_set('use_smooth',np.ones(k//3,dtype=np.bool_))
        mesh.update(calc_edges=True)
        mesh.normals_split_custom_set_from_vertices(p[:,3:6].tolist())
        mesh.uv_layers.new(name='Rest').data.foreach_set('uv',p[corners,6:8].copy().ravel())
        pigment=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
        pigment.data.foreach_set('color',p[:,8:12].copy().ravel())
        mesh.materials.append(material)
        ob=bpy.data.objects.new(mesh.name,mesh)
        parts[label].objects.link(ob)
        if label=='head' and idx==17:
            # Material seams split vertices unevenly. Centre the two
            # globes by their extents in this near-frontal portrait pose.
            points=p[:,:3].astype(np.float64)
            divider=(points[:,1].max()+points[:,1].min())*.5
            groups=points[:,1]<divider
            assert np.all(groups[corners.reshape(-1,3)]==groups[corners[::3],None])
            a,b=[Vector((g.min(axis=0)+g.max(axis=0))*.5) for g in (points[groups],points[~groups])]
            gaze=(a+b)*.5
            eye_line=(b-a).normalized()
            assert eye_line.y>.8

def point(ob,target):
    ob.rotation_euler=(Vector(target)-ob.location).to_track_quat('-Z','Y').to_euler()

def lamp(name,xyz,focus,w,size,c,height=0):
    data=bpy.data.lights.new(name,'AREA')
    data.color=c
    data.energy=w
    data.shape='RECTANGLE' if height else 'DISK'
    data.size=size
    if height:data.size_y=height
    ob=bpy.data.objects.new(name,data)
    scene.collection.objects.link(ob)
    ob.location=xyz
    point(ob,focus)

lamp('Street lamp',(-.71,-1.02,2.21),(0,0,1.26),55,.32,(1,.54,.34),1.51)
lamp('Softbox',(1.04,-.68,2.20),(0,0,1.38),19,.65,(1,.84,.73),.96)
lamp('Window',(-1.4,1.31,1.86),(0,0,1.16),14,.57,(.52,.66,1),1.8)
lamp('Sky',(1.51,.75,1.92),(0,0,1.44),7.2,.85,(.73,.84,1))
# A narrow reflection at the top of the cornea survives the upper lid.
lamp('Fanlight',(1.03,-.06,1.81),(.117,-.022,1.562),.85,.065,(.92,.96,1),.125)
lamp('Bounce',(1.79,-.45,.14),(0,0,.34),2,1.5,(.72,.61,.54))
profile=[(9,-.002),(-2,-.002)]+[(-2-1.8*sin(j*pi/48),1.798-1.8*cos(j*pi/48)) for j in range(1,25)]+[(-3.8,11)]
sweep=bpy.data.meshes.new('Slate sweep')
sweep.from_pydata([(x,y,z) for x,z in profile for y in (-18,18)],[],
                 [(k,k+1,k+3,k+2) for k in range(0,2*len(profile)-2,2)])
for poly in sweep.polygons:poly.use_smooth=True
ground=bpy.data.objects.new(sweep.name,sweep)
scene.collection.objects.link(ground)
slate=bpy.data.materials.new('Slate')
slate.use_nodes=True
s=slate.node_tree.nodes.get('Principled BSDF')
s.inputs['Base Color'].default_value=(.009,.012,.019,1)
s.inputs['Roughness'].default_value=.43
ground.data.materials.append(slate)

def camera(name,location,focus,lens):
    bpy.ops.object.camera_add(location=location)
    cam=bpy.context.object
    cam.name=name
    point(cam,focus)
    cam.data.lens=lens
    return cam
full=camera('Standing',(5.07,.14,1.23),(0,-.028,.861),97)
focus=gaze+Vector((-.061,-.007,-.012))
head=camera('Portrait',focus+Vector((1.03,.095,.056)),focus,103)
side=camera('Profile',focus+Vector((-.297,1.11,.033)),focus,99)
angle=camera('Modelling',focus+Vector((.985,-.438,.048)),focus,93)
# Keep the posed head intact. The inspection camera looks straight
# across the eye line, with equal distance to the two globe centres.
outward=Vector((eye_line.y,-eye_line.x,0)).normalized()
up=outward.cross(eye_line).normalized()
centre=gaze-outward*.061-up*.012
front=camera('Face',centre+outward*1.04,centre,103)
front.rotation_euler=Matrix((eye_line,up,outward)).transposed().to_euler()
nape=camera('Nape',focus+Vector((-.98,-.76,.051)),focus,110)
oblique=camera('At the gate',focus+Vector((1.014,-.30,.018)),focus,105)
torso=camera('Construction',(1.66,-.315,1.42),(.03,-.016,1.282),68)
scene.camera=full
scene.render.resolution_x=1440
scene.render.resolution_y=2160
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.overlay.show_overlays=False
        space.shading.color_type='VERTEX'
        space.region_3d.view_perspective='CAMERA'
        space.region_3d.view_camera_zoom=3
scene.name='Nell | Bell Street pose'
# The camera cuts are inspection angles on one frozen mesh.
def cuts(cameras):
    scene.timeline_markers.clear()
    scene.frame_start=1
    scene.frame_end=len(cameras)
    for i,c in enumerate(cameras):
        mark=scene.timeline_markers.new(c.name,frame=i+1)
        mark.camera=c
    scene.frame_set(1)
    scene.camera=cameras[0]
cuts([full,head,oblique,side,torso,front])
bpy.ops.file.pack_all()
if '--draft' not in sys.argv and '--close' not in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell.blend'),compress=True)
scene.timeline_markers.clear()
for label,cam in [('Nell-Studio',full),('Nell-Studio-Portrait',head),
                  ('Nell-Oblique',oblique),('Nell-Level',front),('Nell-Clay',angle),('Nell-Profile',side),('Nell-Front',front),
                  ('Nell-Bodice',torso),('Nell-Nape',nape),('Nell-Matched',head)]:
    if '--close' in sys.argv:
        if label!='Nell-Studio-Portrait':continue
        label='Nell-Skin-Detail'
        cam.data.lens=148
        point(cam,gaze+Vector((-.015,0,-.019)))
    if cam==angle:
        # Inspect the sculpture without hair, jewellery, texture, bump or
        # vertex colours. The saved scene retains all the original materials.
        clay=bpy.data.materials.new('Warm grey plaster')
        clay.use_nodes=True
        plaster=clay.node_tree.nodes.get('Principled BSDF')
        plaster.inputs['Base Color'].default_value=(.28,.255,.226,1)
        plaster.inputs['Roughness'].default_value=.66
        for label_part,collection in parts.items():
            for ob in collection.objects:
                if label_part=='head' and ob.data.materials[0] in (materials[16],materials[18],materials[8]):
                    ob.hide_render=True
                    ob.hide_set(True)
                ob.data.materials[0]=clay
        ground.hide_render=True
        scene.world.color=(.041,.037,.037)
        for light in bpy.data.lights:
            light.color=(1,.965,.929)
            if light.name=='Street lamp': light.energy=39
        bpy.data.lights['Sky'].energy=6
        bpy.data.lights['Window'].energy=26
        bpy.data.lights['Fanlight'].energy=0
        bpy.data.objects['Softbox'].location=(1.46,.69,2.38)
        point(bpy.data.objects['Softbox'],focus)
        bpy.data.lights['Softbox'].energy=42
        if '--draft' not in sys.argv and '--close' not in sys.argv:
            scene.name='Nell | Form study'
            cuts([angle,front,side,torso,full,nape,head])
            for area in bpy.context.screen.areas:
                if area.type=='VIEW_3D':
                    area.spaces.active.shading.color_type='SINGLE'
            bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Clay.blend'),compress=True)
            scene.timeline_markers.clear()
    # A tailoring pass needs the packed scene but leaves facial studies alone.
    if '--assemble' in sys.argv: continue
    if '--tailor' in sys.argv and label not in ('Nell-Studio','Nell-Bodice'): continue
    scene.camera=cam
    scene.cycles.samples=22 if cam in (head,oblique) and not ground.hide_render else 14
    if '--draft' in sys.argv:
        scene.render.resolution_percentage=40
        scene.cycles.samples=9
    if '--close' in sys.argv:
        scene.render.resolution_percentage=80
        scene.cycles.samples=24
    scene.render.filepath=str((Path('/tmp') if '--draft' in sys.argv else OUT)/(label+'.png'))
    bpy.ops.render.render(write_still=True)
