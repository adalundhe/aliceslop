"""Isolate the corneal return under the same light at four gaze settings.
The saved performance, time, head and lights are left alone. No file save.
"""
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector

s=bpy.context.scene
out=Path(bpy.data.filepath).parent.parent/'AliceSlop/Saved/NellQuiet'
f=s.objects['Nell | Face controls']
b=s.objects['Nell · Performance']
t=s.objects['Nell · Gaze target']
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='METAL'
prefs.refresh_devices()
for d in prefs.devices:d.use=d.type=='METAL'
s.cycles.device='GPU'
s.render.use_persistent_data=True
s.render.use_sequencer=False
s.cycles.samples=16
s.render.resolution_percentage=270
s.render.use_border=True
s.render.use_crop_to_border=True
s.render.border_min_x=.302
s.render.border_max_x=.591
s.render.border_min_y=.423
s.render.border_max_y=.594
s.frame_set(107)
ref=np.array(b.pose.bones['head'].matrix)
t.animation_data.action=None
lids=['["'+key+side+'"]' for key in ('Blink','Lower lid','Blink support') for side in ('.L','.R')]
a=f.animation_data
for track in a.action.layers[0].strips[0].channelbag(a.action_slot).fcurves:
    if track.data_path in lids:track.mute=True
for index,(point,close) in enumerate([
        ((1.44,.95,1.54),0.), ((1.10,1.38,1.57),0.),
        ((.78,1.56,1.59),0.), ((.78,1.56,1.59),1.)]):
    t.location=Vector(point)
    for name in lids:f[name[2:-2]]=close
    t.update_tag()
    f.update_tag()
    s.frame_set(107)
    assert np.allclose(ref,np.array(b.pose.bones['head'].matrix))
    assert np.allclose(t.location,point) and f['Blink.R']==close
    print('eye',index,list(t.location),f['Blink.R'],f['Look across'],flush=True)
    s.render.filepath=str(out/f'eye{index}.png')
    bpy.ops.render.render(write_still=True)
