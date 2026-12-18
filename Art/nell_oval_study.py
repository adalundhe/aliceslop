"""Fixed skull-space cameras. Render on the unmodified Inquest source file."""
import bpy,sys
from pathlib import Path
from mathutils import Vector,Matrix
art=Path(__file__).resolve().parent
sys.path.insert(0,str(art))
from nell_admission_fit import oval
s=bpy.context.scene
f=s.objects['Nell | Face controls']
b=s.objects['Nell · Performance']
s.frame_set(1)
for ob in (b,f):ob.animation_data_clear()
for pb in b.pose.bones:pb.matrix_basis=Matrix.Identity(4)
for k in f.keys():f[k]=float(k=='Relief')
bpy.context.view_layer.update()
oval(f)
dest=art.parent/'AliceSlop/Saved/NellOval'
dest.mkdir(exist_ok=True,parents=True)
a=f.matrix_world.to_3x3()
cen=f.matrix_world@Vector((.012,0,.033))
s.render.engine='CYCLES'
s.render.resolution_x=530;s.render.resolution_y=624
s.cycles.samples=9
s.render.use_sequencer=False
s.render.use_persistent_data=True
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='METAL';prefs.refresh_devices()
for d in prefs.devices:d.use=d.type=='METAL'
s.cycles.device='GPU'
for ob in s.objects:
    if not ob.name.startswith(('head · ','body · ','armL · ','armR · ')):ob.hide_render=True
    if ob.name.startswith('head · ') and any(n in ob.name for n in ('Chestnut','brass','Moonstone')):ob.hide_render=True
s.world=bpy.data.worlds.new('Grey');s.world.color=(.14,.137,.13)
s.view_settings.exposure=.1
m=bpy.data.materials.new('Slip')
m.use_nodes=True
bs=m.node_tree.nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.52,.455,.395,1)
bs.inputs['Roughness'].default_value=.74
s.view_layers[0].material_override=m
cam=bpy.data.objects.new('Aligned',bpy.data.cameras.new('Aligned'))
s.collection.objects.link(cam);s.camera=cam
cam.data.type='ORTHO';cam.data.ortho_scale=.288
def light(v,pow,diam):
    l=bpy.data.lights.new('Plaster','AREA')
    l.energy=pow;l.shape='DISK';l.size=diam
    o=bpy.data.objects.new(l.name,l);s.collection.objects.link(o)
    o.location=cen+a@Vector(v)
    o.rotation_euler=(cen-o.location).to_track_quat('-Z','Y').to_euler()
light((.44,.32,.42),13,.45)
light((.45,-.35,0),3,.52)
light((-.46,-.14,.4),13,.32)
for direction,v in [('Front',(1,0,0)),('Oblique',(.79,.61,0)),('Side',(0,1,0))]:
    cam.location=cen+a@Vector(v)
    cam.rotation_euler=(a@Matrix([[-v[1],0,v[0]],[v[0],0,v[1]],[0,1,0]])).to_euler()
    for value in (0,1):
        for ob in s.objects:
            if ob.type=='MESH' and ob.data.shape_keys and 'Crown and temples' in ob.data.shape_keys.key_blocks:
                ob.data.shape_keys.key_blocks['Crown and temples'].value=value
        s.render.filepath=str(dest/(direction+str(value)+'.png'))
        bpy.ops.render.render(write_still=True)
