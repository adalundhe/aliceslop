"""In-memory dry exposures from the original cameras, without adjacent-frame processing."""
import bpy
import json
import sys
from pathlib import Path
ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
import nell_rain

scene = bpy.context.scene
take = Path(bpy.data.filepath).stem.split('-')[-1]
label, first, last = {
    'Listening': ('Listening', 97, 288),
    'Glove': ('Glove', 1, 168),
    'Turn': ('Strands', 129, 180),
}[take]
if take == 'Turn':
    import nell_drape_turn
    nell_drape_turn.close(scene)
if take == 'Listening':
    import nell_listen_study
    nell_listen_study.settings(scene)
out = ART.parent/'AliceSlop/Saved/NellDry'/label
out.mkdir(parents=True, exist_ok=True)
weather = scene.objects['Nell · Exposure']
weather['Rain'] = weather['Coal smoke'] = 0.
# Keep natural sebum independent from ambient rain.
weather['Surface oil'] = .60
weather.update_tag()
hidden = []
for item in scene.objects:
    if item.name.lower().startswith(('rain', 'shelter · rain', 'nell · water beads', 'cinder')):
        item.hide_render = True
        hidden.append(item.name)
nell_rain.metal(scene)
r = scene.render
r.use_motion_blur = False
r.use_persistent_data = True
r.resolution_percentage = 100
r.use_border = False
r.use_sequencer = False
r.image_settings.file_format = 'PNG'
r.image_settings.color_mode = 'RGB'
r.image_settings.color_depth = '8'
r.image_settings.compression = 12
scene.cycles.use_animated_seed = False
scene.cycles.use_denoising = True
args = sys.argv[sys.argv.index('--')+1:]
scene.frame_set(first)
settings = dict(scene=take,camera=scene.camera.name, size=[r.resolution_x,r.resolution_y], samples=scene.cycles.samples,
                transform=scene.view_settings.view_transform,look=scene.view_settings.look,exposure=scene.view_settings.exposure,
                weather={k: weather[k] for k in ('Rain','Surface oil','Coal smoke')}, hidden=hidden)
print('Dry camera',settings,flush=True)
(out/'source.json').write_text(json.dumps(settings,indent=2))
for frame in range(first,last+1) if args == ['all'] else map(int,args):
    assert first <= frame <= last
    scene.frame_set(frame)
    assert weather['Rain']==0 and weather['Coal smoke']==0
    path = out/f'take{frame:04d}.png'
    if args == ['all'] and path.exists() and path.stat().st_mtime>=Path(__file__).stat().st_mtime:
        continue
    r.filepath = str(path)
    bpy.ops.render.render(write_still=True)
