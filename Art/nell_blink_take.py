"""Check the eyelid edge head on and across the cheek without changing the pose."""
from pathlib import Path
from mathutils import Vector
import sys,bpy
art=Path(__file__).resolve().parent
out=art.parent/'AliceSlop/Saved/NellBlink'
out.mkdir(exist_ok=True,parents=True)
sys.path.insert(0,str(art))
from nell_acting_take import scene,cam
scene.frame_set(1)
body=bpy.data.objects['Nell · Performance']
body.animation_data_clear()
bone=body.pose.bones['head']
mat=bone.matrix@bone.bone.matrix_local.inverted()
rotation=mat.to_3x3()
front=(rotation@Vector((.818111,.564329,-.110575))).normalized()
side=(rotation@Vector((-.553305,.824861,.116012))).normalized()
eye=bpy.data.objects['Nell | Face controls']
aim=mat@(eye.matrix_world@Vector((.077,0,.0312)))
scene.render.resolution_x=752
scene.render.resolution_y=300
scene.cycles.samples=4 if '--draft' in sys.argv else 9
for angle in ['front','side']:
    target=aim+(side*.028 if angle=='side' else Vector((0,0,0)))
    cam.location=target+((front*.64+side*.77).normalized() if angle=='side' else front)
    cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=435 if angle=='side' else 273
    for n in ([28,30,32,36] if '--draft' in sys.argv else range(27,43)):
        scene.frame_set(n)
        scene.render.filepath=str(out/f'{angle}{n:02d}.png')
        bpy.ops.render.render(write_still=True)
