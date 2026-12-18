"""Exercise all groups in an unsaved copy of Nell-Live.blend. No scene write."""
from pathlib import Path
import sys,bpy
import numpy as np
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_controls as ui
from check_nell_load import s,body,face,pupil_miss,aim
macro=s.objects[ui.POSTURE]
assert all(not o.animation_data or not o.animation_data.action for o in (body,face,macro,aim))
assert not any(o.name.startswith('Wind ') for o in s.objects['Nell · Free fibres'].data.shape_keys.key_blocks)
ui.register()
print('Total properties',[(o.name,len([v for v in o.values() if isinstance(v,float)])) for o in (macro,body,face)])
def update(o):
    o.update_tag()
    bpy.context.view_layer.update()
def point():
    pb=body.pose.bones
    return np.array([list(b.head)+list(b.tail) for b in pb])
start=point()
for k in macro.keys():
    macro[k]=.54;update(macro)
    travel=np.max(abs(point()-start))*1000
    print(k,'mm',round(travel,4))
    assert travel>.5,k
    macro[k]=0.
update(macro)
# Isolate the brace contribution from the new voluntary rest tension.
if 'Nell · Attention' in s.objects:
    assert abs(face['Jaw tension']-.108)<.0001
    face['Jaw tension']=0.
    update(face)
for key,value in [('Yield',.32),('Shift',.44),('Inhale',.76),('Brace',.55),('Face turn',.37),('Curl.L',.42)]:
    macro[key]=value
update(macro)
print('Driven contraction',s.objects['head · Complexion'].data.shape_keys.key_blocks['Jaw tension'].value)
# Brace enters the masseter separately from voluntary jaw tension.
expected=.55*.69
assert abs(s.objects['head · Complexion'].data.shape_keys.key_blocks['Jaw tension'].value-expected)<.001
for t in [(1.04,1.38,1.5),(.8,1.6,1.44),(1.2,1.1,1.3)]:
    aim.location=t;update(aim)
    print('Reposed, pupil miss in mm',pupil_miss())
    assert pupil_miss()<.25
# Check for edits through drivers across a fresh load.
invalid=[(o.name,d.data_path) for o in [*s.objects,*bpy.data.shape_keys] if o.animation_data for d in o.animation_data.drivers if not d.driver.is_valid or (d.driver.type=='SCRIPTED' and not d.driver.is_simple_expression)]
print('Invalid or non-native drivers',invalid[:8])
assert not invalid
assert bpy.ops.nell.neutral()=={'FINISHED'}
if 'Nell · Attention' in s.objects:assert abs(face['Jaw tension']-.108)<.0001
for o in (face,body,macro):
    for label in ui.channels(o):
        if label=='Gaze':continue
        assert bpy.ops.nell.key_group(control=o.name,group=label)=={'FINISHED'},label
assert bpy.ops.nell.key_group(control=aim.name,group='Gaze target')=={'FINISHED'}
s.frame_end=12
s.frame_set(12)
macro['Face turn']=-.18
assert bpy.ops.nell.key_group(control=macro.name,group='Head and neck')=={'FINISHED'}
assert bpy.ops.nell.settle_motion()=={'FINISHED'}
assert bpy.ops.nell.settle_motion(wind=-.45,drag=.83)=={'FINISHED'}
ks=s.objects['Nell · Free fibres'].data.shape_keys.key_blocks
assert len(ks)==13
print('Unkeyed rig, live focus, additive posture, channel keying and two secondary bakes passed')
ui.unregister()
