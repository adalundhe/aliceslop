"""Build the reusable, unkeyed character from the assembled dialogue mesh."""
import bpy,sys
from pathlib import Path
from mathutils import Matrix,Vector
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_admission_fit import oval,tissue
from nell_load import bind_pendants,hair,supports,fine_hair
from nell_fixation import install_live
s=bpy.context.scene
b=s.objects['Nell · Performance']
f=s.objects['Nell | Face controls']
s.frame_set(1)
for ob in [b,f]:
    ob.animation_data.action=None
for pb in b.pose.bones:pb.matrix_basis=Matrix.Identity(4)
for k in f.keys():f[k]=float(k=='Relief')
s.sequence_editor_clear()
s.timeline_markers.clear()
s.sync_mode='FRAME_DROP'
bpy.context.view_layer.update()
oval(f)
tissue(f)
bind_pendants(b,f)
supports(b,f)
hair(b,f)
fine_hair(b,f)
from nell_posture import layer
macro=layer(b,f)
target=install_live(f,b)
target['nell_target']=1
target.location=(1.40,.99,1.40)
bpy.context.view_layer.update()
print('Channels on rig:',len(f.keys()),len(b.keys()),flush=True)
# Retain the lit stage and lens for continuity, clear all shot-specific animation.
for ob in s.objects:
    if ob.name in ('Acting','Last carriage') or ob.name.startswith('Rain'):
        ob.animation_data_clear()
        if ob.data:ob.data.animation_data_clear()
for text in list(bpy.data.texts):
    if text.name.startswith('Nell | How'):bpy.data.texts.remove(text)
guide=bpy.data.texts.new('Nell | How to pose')
guide.write('The armatures are unkeyed. Move Nell · Gaze target in front of Nell to change focus.\n'
    'Select Nell | Face controls for paired and regional actions. Select Nell · Performance for body Pose Mode, muscle and wind controls.\n'
    'In the Text Editor run nell_controls.py to show the optional Nell tab in the viewport sidebar. All essential drivers work without scripts.\n')
bpy.data.texts.load(str(ART/'nell_controls.py'),internal=True)
b['Notes']='Foot IK, FK torso and arms, three long hair chains, temple bends, pendant hinges, muscle and wind controls.'
b['Cycle']='Unkeyed character'
for ob in s.objects:
    if ob.name.startswith('Rain'):ob.hide_set(True)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        a=area.spaces.active
        a.region_3d.view_perspective='PERSP'
        a.region_3d.view_location=(.04,0,1.411)
        a.region_3d.view_distance=.81
        a.region_3d.view_rotation=s.camera.rotation_euler.to_quaternion()
        a.overlay.show_relationship_lines=False
        a.overlay.show_extras=True
        a.shading.color_type='VERTEX'
        a.show_region_ui=True
b.show_in_front=False
bpy.ops.object.select_all(action='DESELECT')
f.select_set(True);bpy.context.view_layer.objects.active=f
s.render.filepath='//../AliceSlop/Saved/NellLive/frame'
# Keep rig controls clear of the stage lights in solid view.
for o in s.objects:
    if o.type in ('LIGHT','CAMERA') or o.name in ('Slate sweep',):o.hide_set(True)
for o in [f,b,target,macro]:o.hide_set(False)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(ART/'Nell-Live.blend'),compress=True)
