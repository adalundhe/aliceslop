"""Full-length inspection cameras on Art/Nell.blend. No edits to the mesh.
blender -b Art/Nell.blend -P Art/nell_full.py -- [--draft]
"""
from math import radians, sin, cos
from pathlib import Path
from mathutils import Vector
import bpy
import sys

ART=Path(__file__).resolve().parent
draft='--draft' in sys.argv
out=Path('/tmp') if draft else ART.parent/'Previews'
scene=bpy.context.scene
bpy.context.preferences.filepaths.save_version=0
scene.timeline_markers.clear()
scene.render.resolution_percentage=100
scene.cycles.samples=6 if draft else 18
scene.cycles.use_adaptive_sampling=True
scene.cycles.adaptive_threshold=.024
scene.cycles.use_denoising=True
scene.cycles.max_bounces=5
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='METAL'
    prefs.refresh_devices()
    if any(d.type=='METAL' for d in prefs.devices):
        for device in prefs.devices: device.use=device.type=='METAL'
        scene.cycles.device='GPU'
except (TypeError,RuntimeError):
    pass

# Per-fibre highlights vary across the nap. Break up the polished surfaces
# with the existing surface coordinates and a finer scale on the metalwork.
def surface(mat,noise_scale,limits,depth):
    nodes=mat.node_tree.nodes
    links=mat.node_tree.links
    bs=nodes.get('Principled BSDF')
    coord=nodes.new('ShaderNodeTexCoord')
    coord.location=(-1190,-720)
    noise=nodes.new('ShaderNodeTexNoise')
    noise.location=(-945,-720)
    noise.inputs['Scale'].default_value=noise_scale
    noise.inputs['Detail'].default_value=3.5
    noise.inputs['Roughness'].default_value=.68
    links.new(coord.outputs['Object'],noise.inputs['Vector'])
    sheen=nodes.new('ShaderNodeMapRange')
    sheen.location=(-693,-690)
    for slot,value in zip(['From Min','From Max','To Min','To Max'],[.27,.71,*limits]):
        sheen.inputs[slot].default_value=value
    links.new(noise.outputs[0],sheen.inputs['Value'])
    links.new(sheen.outputs[0],bs.inputs['Roughness'])
    bump=nodes.new('ShaderNodeBump')
    bump.location=(-225,-521)
    bump.inputs['Distance'].default_value=depth
    bump.inputs['Strength'].default_value=.34
    links.new(noise.outputs[0],bump.inputs['Height'])
    if bs.inputs['Normal'].is_linked:
        links.new(bs.inputs['Normal'].links[0].from_socket,bump.inputs['Normal'])
    links.new(bump.outputs[0],bs.inputs['Normal'])

for mat,frequency,limits,strength in [
        ('Wine silk',362,(.30,.66),.00061),('Jacquard',307,(.31,.74),.00072),
        ('Kid leather',186,(.22,.57),.00052),('Patinated brass',242,(.22,.46),.00041),
        ('Slate',17,(.272,.49),.0017)]:
    surface(bpy.data.materials[mat],frequency,limits,strength)
# Bring out the boot welt and glove edges without raising the sky.
def area(name,xyz,target,power,color,size,other):
    data=bpy.data.lights.new(name,'AREA')
    data.color=color
    data.energy=power
    data.shape='RECTANGLE'
    data.size=size
    data.size_y=other
    ob=bpy.data.objects.new(name,data)
    scene.collection.objects.link(ob)
    ob.location=xyz
    ob.rotation_euler=(Vector(target)-ob.location).to_track_quat('-Z','Y').to_euler()
area('Threshold',(.56,-1.22,.33),(0,0,.21),12,(1,.67,.46),.16,.86)
area('Transom',(.74,.79,2.06),(0,0,1.39),6,(.84,.9,1),.22,.76)
scene.world.color=(.013,.018,.025)
bpy.data.lights['Window'].energy=46
bpy.data.lights['Street lamp'].energy=95
bpy.data.lights['Sky'].energy=11
bpy.data.lights['Softbox'].energy=38
back=bpy.data.objects['Slate sweep']
angles=[('Nell-Figure',5,1.26),('Nell-Turn',-34,1.15),('Nell-Rear',-159,1.22)]
scene.frame_end=len(angles)
shots=[]
for i,(label,deg,h) in enumerate(angles):
    a=radians(deg)
    target=Vector((-.022,-.035,.86))+Vector((-sin(a),cos(a),0))*(-.127,.02,.172)[i]
    loc=target+Vector((5.45*cos(a),5.45*sin(a),h-target.z))
    bpy.ops.object.camera_add(location=loc)
    cam=bpy.context.object
    cam.name=label
    cam.data.lens=97
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    scene.timeline_markers.new(label,frame=i+1).camera=cam
    back.rotation_euler.z=a
    back.keyframe_insert(data_path='rotation_euler',frame=i+1)
    for lamp,power in [('Street lamp',(77,58,27)),('Sky',(11,17,12)),('Window',(46,37,31)),('Threshold',(12,8,1.7))]:
        key=bpy.data.lights[lamp]
        key.energy=power[i]
        key.keyframe_insert(data_path='energy',frame=i+1)
    shots.append((label,cam))
scene.frame_set(1)
scene.camera=shots[0][1]
if not draft:
    scene.render.resolution_x=2880
    scene.render.resolution_y=4320
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Figure.blend'),compress=True)
for i,(label,cam) in enumerate(shots):
    if '--only' in sys.argv and sys.argv[sys.argv.index('--only')+1]!=label: continue
    scene.frame_set(i+1)
    scene.camera=cam
    w=432 if draft else 2880 if i==0 else 1440
    scene.render.resolution_x=w
    scene.render.resolution_y=w*3//2
    scene.render.filepath=str(out/(label+'.png'))
    bpy.ops.render.render(write_still=True)
