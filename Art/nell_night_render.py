"""Render review movies from the weather scenes without changing the assets."""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_rain as rain
s=bpy.context.scene
standing=Path(bpy.data.filepath).stem=='Nell-Night-Standing'
assert standing or Path(bpy.data.filepath).stem=='Nell-Night'
if standing:
    import nell_idle_camera
    nell_idle_camera.record(s, '--close' in sys.argv)
else:
    rain.metal(s)
    s.render.resolution_x,s.render.resolution_y=864,720
    s.render.resolution_percentage=100
    s.render.use_persistent_data=True
    s.render.use_overwrite='--resume' not in sys.argv
    s.render.use_sequencer=False
    s.render.use_motion_blur=False
    s.render.image_settings.file_format='PNG'
    s.frame_end=192
    s.cycles.samples=7
    s.cycles.max_bounces=5
    s.render.filepath=str(rain.OUT/'take')
    bpy.ops.render.render(animation=True)
