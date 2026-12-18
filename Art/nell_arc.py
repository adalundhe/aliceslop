"""Build the Arc dialogue and its independent, unkeyed posing rig."""
from pathlib import Path
import sys
import bpy
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_cervical, nell_controls, nell_soft_mouth, nell_vermilion
import nell_forehead, nell_malar, nell_strain, nell_reflection, nell_textiles


def build(s):
    filename=Path(bpy.data.filepath).name
    assert filename in ('Nell-Detail-Live.blend','Nell-Detail.blend')
    shot=filename=='Nell-Detail.blend'
    s.frame_set(1)
    nell_cervical.install(s,shot)
    for module in (nell_soft_mouth,nell_forehead,nell_malar,nell_vermilion,nell_textiles,nell_reflection,nell_strain):
        print('Installing',module.__name__,flush=True)
        module.install(s)
    if shot:
        print('Solving secondary motion',flush=True)
        nell_controls.settle_motion(s,s.objects[nell_controls.BODY],wind=.54,drag=.94,response=1.08,load=.35)
        s.render.filepath='//../AliceSlop/Saved/NellArc/shot'
        s.cycles.samples=9
    text=bpy.data.texts['nell_controls.py']
    text.clear()
    text.write((ART/'nell_controls.py').read_text())
    bpy.data.texts['Nell | How to pose'].write(
        '\nUse Head and neck for a nod, turn or glide. Folds are driven by regional facial controls. '
        'Lip softness and Corner softness adjust articulation. See Art/Nell-Arc.md.\n')
    s.frame_set(1)
    bpy.context.preferences.filepaths.save_version=0
    output='Nell-Arc.blend' if shot else 'Nell-Arc-Live.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/output),compress=True)

if __name__=='__main__':build(bpy.context.scene)
