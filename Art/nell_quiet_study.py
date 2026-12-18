"""Matched Cycles close-ups from the two saved performances at twice the linear resolution."""
import bpy
from pathlib import Path

base=Path(bpy.data.filepath)
out=base.parent.parent/'AliceSlop/Saved/NellQuiet'
prefix={'Nell-Quiet':'revised','Nell-Arc':'original'}[base.stem]
s=bpy.context.scene
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='METAL'
prefs.refresh_devices()
for dev in prefs.devices:
    dev.use=dev.type=='METAL'
s.cycles.device='GPU'
s.render.use_persistent_data=True
s.render.use_sequencer=False
s.cycles.samples=12
s.render.resolution_percentage=200
s.render.use_border=True
s.render.use_crop_to_border=True
s.render.border_min_x=.259
s.render.border_max_x=.696
s.render.border_min_y=.144
s.render.border_max_y=.849
for fr in ((107,41,110) if prefix=='original' else (107,41,110,77,156,1)):
    s.frame_set(fr)
    s.render.filepath=str(out/f'{prefix}{fr}.png')
    bpy.ops.render.render(write_still=True)
