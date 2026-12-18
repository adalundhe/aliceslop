"""Render the current keyed take at the same settings as the Watch preview."""
from pathlib import Path
import sys
import bpy
sys.path.insert(0, str(Path(__file__).resolve().parent))
import nell_rain as rain

s = bpy.context.scene
rain.metal(s)
if '--rest-pair' in sys.argv:
    # Change only the resting component of the face. Keep the actual body,
    # target, blink phase, camera and lighting from the same keyed instant.
    import nell_attention as a
    s.frame_set(53)
    face = s.objects[a.FACE]
    ctrl = s.objects[a.DIRECTOR]
    base = ctrl['Resting intent']
    graph = a.create(s)
    current = a.pose(graph, 0., ctrl)[a.FACE]
    ctrl['Resting intent'] = 0.
    quiet = a.pose(graph, 0., ctrl)[a.FACE]
    delta = {a.path(k): quiet[k]-v for k,v in current.items() if quiet[k]!=v}
    s.cycles.samples = 64
    for idx, label in enumerate(('intent', 'relaxed')):
        if idx:
            for fc in a.pose_tracks(face):
                if fc.data_path in delta:
                    for pt in fc.keyframe_points:
                        pt.co.y += delta[fc.data_path]
                    fc.update()
            face.update_tag()
            s.frame_set(53)
        assert abs(face['Corner.L']-(-.164*base if idx==0 else 0.))<.0001
        s.render.filepath=str(rain.OUT/(label+'.png'))
        bpy.ops.render.render(write_still=True)
else:
    s.frame_end = 288
    s.render.filepath = str(rain.OUT / 'watch')
    bpy.ops.render.render(animation=True)
