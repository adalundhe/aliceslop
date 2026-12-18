"""Render bind or motion study in three orthographic views, without saving changes."""
import sys, math
from pathlib import Path
import bpy
from mathutils import Matrix, Vector
from math import radians

args=sys.argv[sys.argv.index('--')+1:]
scene=bpy.context.scene
rig=bpy.data.objects['Nell · Bell Street']
if len(args)>1:
    scene.frame_set(int(args[1]))
basis=Matrix.Rotation(radians(34.6),3,'Z')
target = rig.matrix_world @ rig.pose.bones['pelvis'].head
scene.render.engine='BLENDER_WORKBENCH'
shade=scene.display.shading
shade.light='STUDIO'
shade.studio_light='paint.sl'
shade.color_type='VERTEX'
shade.show_specular_highlight=True
shade.show_cavity=True
shade.cavity_type='BOTH'
shade.curvature_ridge_factor=.68
shade.curvature_valley_factor=.82
scene.display.render_aa='16'
scene.view_settings.view_transform='Standard'
scene.world=scene.world or bpy.data.worlds.new('Study')
scene.world.color=(.012,.021,.033)
scene.render.resolution_x=780
scene.render.resolution_y=1440
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGB'
cam=bpy.data.objects.new('Review',bpy.data.cameras.new('Review'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.type='ORTHO'
cam.data.ortho_scale=1.84
for i,vec in enumerate(((4,.4,.12),(1.6,4,.16),(-4,-.5,.18))):
    cam.location=target+basis@Vector(vec)
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(Path(args[0])/('angle-%d.png'%i))
    bpy.ops.render.render(write_still=True)
for obj in scene.objects:
    if 'rest_mm' in obj and '.L' in obj.name and 'Multifidus' not in obj.name:
        print('SECTION',obj.name,round(obj['volume_ml'],1),[round(obj[k],2) for k in obj.keys() if 'mid depth' in k])

# Hold the view through three abdominal layers, then look from behind for the deep lumbar fibres.
# Camera looks at the right flank. Remove the arm so no bones obscure it.
if '--layers' in args:
    scene.render.resolution_x=720
    scene.render.resolution_y=1024
    cam.data.ortho_scale=.618
    target=rig.matrix_world @ rig.pose.bones['lumbar.03'].head
    cam.location=target+basis@Vector((2.55,-4.,.31))
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    for o in scene.objects:
        if o.type!='MESH': continue
        if (o.name.startswith(('Forearm','Biceps','Brachialis','Triceps','Deltoid','Coracobrachialis','Mammary')) or
                o.parent_bone.startswith(('hand','forearm','upper_arm','Thumb','Index','Middle','Ring','Little')) or
                any('Hands and feet' in c.name for c in o.users_collection)):
            o.hide_render=True
    pale=bpy.data.materials.new('Ink')
    pale.diffuse_color=(.91,.925,.94,1.)
    muted=bpy.data.materials.new('Caption')
    muted.diffuse_color=(.36,.73,.7,1.)
    def caption(name,y,h,material):
        f=bpy.data.curves.new('Tag','FONT')
        f.body,f.size=name,h
        f.materials.append(material)
        o=bpy.data.objects.new('Tag',f)
        scene.collection.objects.link(o)
        o.parent=cam
        o.location=(-.192,y,-1.)
        return f
    panel=bpy.data.meshes.new('Caption band')
    panel.from_pydata([(-.222,.231,0.),(.222,.231,0.),(.222,.311,0.),(-.222,.311,0.)],[],[(0,1,2,3)])
    bar=bpy.data.objects.new('Caption band',panel)
    scene.collection.objects.link(bar)
    bar.parent=cam
    bar.location.z=-1.01
    panel.materials.append(muted)
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    import nell_fibre_display
    nell_fibre_display.assign(panel,(.007,.016,.027))
    number=caption('',.276,.011,muted)
    name=caption('',.250,.0195,pale)
    for i,(title,remove) in enumerate((
         ('External oblique',()),
         ('Internal oblique',('External oblique','Oblique aponeurosis')),
         ('Transversus abdominis',('Internal oblique',)),
         ('Quadratus lumborum',('Transversus','Latissimus','Thoracolumbar','Posterior raphe','Erector','Serratus','Lower rectus')))):
        for o in scene.objects:
            if o.type=='MESH' and o.name.startswith(remove):
                o.hide_render=True
        number.body='N E L L     /     R I G H T   F L A N K       ·       0'+str(i+1)
        if i==3:
            number.body='N E L L     /     P O S T E R I O R       ·       04'
            cam.location=target+basis@Vector((-4.,-1.85,.16))
            cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
            for o in scene.objects:
                if o.type=='MESH' and o!=bar and not o.name.startswith(('Bone ·','Flank','Quadratus iliac attachment')):
                    o.hide_render=True
                if o.name.startswith(('Bone · Humerus','Bone · Radius','Bone · Scapular')):
                    o.hide_render=True
        name.body=title
        scene.render.filepath=str(Path(args[0])/('layer-%d.png'%i))
        bpy.ops.render.render(write_still=True)
