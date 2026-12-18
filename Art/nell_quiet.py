"""New derivatives of the Arc pair. Playback is Blender-native."""
from pathlib import Path
import sys
import bpy

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_controls, nell_unlined, nell_restraint, nell_canthi
import nell_membrane, nell_individual


def main():
    path=Path(bpy.data.filepath)
    assert path.stem in ('Nell-Arc','Nell-Arc-Live')
    shot=path.stem=='Nell-Arc'
    s=bpy.context.scene
    s.frame_set(1)
    for name in ('nell_controls.py','nell_locks.py','nell_fibres.py'):
        t=bpy.data.texts.get(name) or bpy.data.texts.new(name)
        t.clear()
        t.write((ART/name).read_text())
    nell_unlined.install(s)
    nell_restraint.install(s,shot)
    nell_canthi.install(s)
    nell_membrane.install(s)
    nell_individual.install(s)
    if shot:
        nell_controls.settle_motion(s,s.objects[nell_controls.BODY],wind=.48,drag=.96,response=1.,load=.35)
        s.render.filepath='//../AliceSlop/Saved/NellQuiet/shot'
        s.cycles.samples=7
        s.render.use_sequencer=False
    f=s.objects[nell_controls.FACE]
    for k in ('Upper lip folds','Lower lip folds'):
        f.id_properties_ui(k).update(description='Adjust broad lip pad motion. Surface compression follows the moving lip.')
    guide=bpy.data.texts['Nell | How to pose']
    guide.write('\nQuiet revision. Speech effort controls larger jaw and lip movements. '
                'The local skin solver operates after skinning. '
                'Use the Nell sidebar to rebake loose hair after changing posture. See Art/Nell-Quiet.md.\n')
    s.frame_set(1)
    bpy.context.preferences.filepaths.save_version=0
    name='Nell-Quiet.blend' if shot else 'Nell-Quiet-Live.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/name),compress=True)


if __name__=='__main__':main()
