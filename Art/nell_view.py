"""Fixed acting camera for the upper body plus a full-height recovery view."""
from pathlib import Path
import bpy,sys
from mathutils import Vector

s=bpy.context.scene
scene=Path(bpy.data.filepath).stem
assert scene in ('Nell-Station','Nell-Standing')
standing=scene=='Nell-Standing'
if not standing:
    view=bpy.data.objects.new('Listening · fixed',bpy.data.cameras.new('Upper body'))
    s.collection.objects.link(view)
    s.camera=view
    s.timeline_markers.clear()
    focus=Vector((.055,-.038,1.258))
    view.location=focus+Vector((1.30,1.57,.165))
    view.rotation_euler=(focus-view.location).to_track_quat('-Z','Y').to_euler()
    view.data.lens=75
    view.data.dof.use_dof=True
    view.data.dof.aperture_fstop=5.4
    view.data.dof.focus_distance=1.949
    s.render.resolution_x=720
    s.render.resolution_y=824
s.render.use_sequencer=False
s.render.use_persistent_data=True
s.render.use_motion_blur=False
s.render.resolution_percentage=100
s.render.use_border=False
s.frame_end=288 if standing else 192
s.cycles.samples=4 if standing else 5
s.cycles.max_bounces=3
p=bpy.context.preferences.addons['cycles'].preferences
p.compute_device_type='METAL'
p.refresh_devices()
for d in p.devices:d.use=d.type=='METAL'
s.cycles.device='GPU'
if '--test' in sys.argv:
    s.frame_set(157 if standing else 52)
    s.render.filepath='/tmp/nellArc/'+scene+'.png'
    bpy.ops.render.render(write_still=True)
else:
    s.render.use_overwrite='--resume' not in sys.argv
    bpy.ops.render.render(animation=True)

