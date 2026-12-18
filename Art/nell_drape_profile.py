"""Render a matched profile with and without the free drape from two saved takes."""
from pathlib import Path
import sys
import bpy
from mathutils import Vector

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_spine import BASIS
import nell_rain
import nell_idle_camera

def profile(folder, stem):
    bpy.ops.wm.open_mainfile(filepath=str(folder/'Nell-Night-Listening.blend'), use_scripts=False)
    s = bpy.context.scene
    nell_rain.metal(s)
    nell_idle_camera.lightpath(s)
    s.frame_set(150)
    s.render.resolution_x, s.render.resolution_y = 780, 900
    s.cycles.samples = 48
    camera = s.camera
    camera.data.lens = 68
    target = Vector((-.04,-.05,1.32))
    camera.location = target + BASIS @ Vector((.28,-1.56,.095))
    camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
    s.render.filepath = str(nell_rain.OUT/(stem+'.png'))
    bpy.ops.render.render(write_still=True)

if __name__=='__main__':
    assert bpy.app.background
    profile(nell_rain.OUT/'BeforeDrape', 'oldDrape')
    profile(ART, 'newDrape')
