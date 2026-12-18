"""One wider view of the same character and lighting, leaving the acting camera alone."""
import bpy, sys
from pathlib import Path
from mathutils import Vector
s=bpy.context.scene
out=Path(__file__).resolve().parent.parent/'AliceSlop/Saved/NellQuiet'
view=bpy.data.objects.new('Station · waist',bpy.data.cameras.new('Shoulders'))
s.collection.objects.link(view)
s.camera=view
s.timeline_markers.clear()
focus=Vector((.032,-.012,1.334))
view.location=focus+Vector((1.14,1.39,.17))
view.rotation_euler=(focus-view.location).to_track_quat('-Z','Y').to_euler()
view.data.lens=83
view.data.dof.use_dof=True
view.data.dof.aperture_fstop=5.6
view.data.dof.focus_distance=1.698
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='METAL'
prefs.refresh_devices()
for dev in prefs.devices:dev.use=dev.type=='METAL'
s.cycles.device='GPU'
s.render.use_persistent_data=True
s.render.use_sequencer=False
s.render.use_border=False
s.render.resolution_x=1140
s.render.resolution_y=1380
test='--test' in sys.argv
s.cycles.samples=4 if test else 22
s.render.resolution_percentage=48 if test else 100
s.frame_set(107)
s.render.filepath=str(out/'waist.png' if test else out.parent.parent.parent/'Previews/Nell-Quiet-Portrait.png')
bpy.ops.render.render(write_still=True)
