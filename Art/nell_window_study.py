"""Shoot the same facial pose with the earlier and softened platform light."""
from pathlib import Path
import sys
import bpy
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_rain
import nell_idle_camera
import nell_window_light

def compare(s):
    assert bpy.app.background
    nell_rain.metal(s)
    nell_idle_camera.lightpath(s,True)
    s.frame_set(155)
    s.camera=s.objects['A breath at the station']
    s.render.resolution_x,s.render.resolution_y=1600,1496
    s.cycles.samples=105
    s.render.filepath=str(ART.parent/'Previews/Nell-Night-Window.png')
    bpy.ops.render.render(write_still=True)
    # Restore the earlier material inputs in memory only. Keep every hair.
    for name in ('Complexion','Vermilion'):
        graph=bpy.data.materials[name].node_tree
        for node in graph.nodes:
            if node.parent and node.parent.name==nell_window_light.FRAME:
                node.inputs[1].default_value=1.
                node.inputs[2].default_value=0.
    for name,(size,height,energy,colour) in {
        'Window · unlit platform':(.196,.565,18.6,(.59,.75,1.)),
        'Gas lamp edge':(.14,.247,15.6,(1.,.383,.142)),
        'Sky along the hair':(.41,.817,12.6,(.36,.57,1.)),
        'Wet flagstones':(1.60,1.02,.43,(.39,.53,.75))}.items():
        light=s.objects[name].data
        light.size=size
        light.size_y=height
        light.energy=energy
        light.color=colour
    for o in s.objects:
        if o.name.startswith('Paving reflection') and o.type=='LIGHT':
            o.data.size=.33
            o.data.size_y=.81
            o.data.energy=5.6
    s.render.filepath=str(nell_rain.OUT/'hardWindow.png')
    bpy.ops.render.render(write_still=True)

def portrait(s):
    nell_idle_camera.lightpath(s,True)
    s.camera=s.objects['A breath at the station']
    s.render.resolution_x,s.render.resolution_y=1368,1284
    s.cycles.samples=56
    s.frame_start,s.frame_end=140,199
    s.frame_set(140)

if __name__=='__main__':
    s=bpy.context.scene
    if '--motion' in sys.argv:
        nell_rain.metal(s)
        portrait(s)
        s.render.filepath=str(nell_rain.OUT/'window')
        bpy.ops.render.render(animation=True)
    else:
        compare(s)

