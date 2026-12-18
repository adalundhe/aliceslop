"""Render the same orthographic rear view for Standing and Listening.
Run in a disposable background session only. The study files are never saved.
"""
from pathlib import Path
import sys
import bpy
from mathutils import Vector
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_spine import BASIS
from nell_rain import OUT


def study(shot,frames):
    bpy.ops.wm.open_mainfile(filepath=str(ART/('Nell-Night-'+shot+'.blend')),use_scripts=False)
    s=bpy.context.scene
    for o in s.objects:
        if o.name.startswith(('Slate underfoot','Shelter ·','Cube','Cylinder')) or o.type=='LIGHT':
            o.hide_render=True
    s.world=bpy.data.worlds.new('Paper')
    s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.84,.805,.738,1.)
    ink=bpy.data.materials.new('Silhouette')
    n=ink.node_tree
    flat=n.nodes.new('ShaderNodeEmission')
    flat.inputs['Color'].default_value=(.008,.009,.013,1.)
    n.links.new(flat.outputs[0],next(q for q in n.nodes if q.type=='OUTPUT_MATERIAL').inputs['Surface'])
    bpy.context.view_layer.material_override=ink
    camera=bpy.data.objects.new('Rear elevation',bpy.data.cameras.new('Elevation'))
    s.collection.objects.link(camera)
    camera.data.type='ORTHO'
    camera.data.ortho_scale=1.94
    target=Vector((.02,-.047,.849))
    s.render.engine='CYCLES'
    s.cycles.device='CPU'
    s.cycles.samples=3
    s.cycles.max_bounces=0
    s.cycles.use_denoising=False
    s.render.use_motion_blur=False
    s.render.use_sequencer=False
    s.render.use_compositing=False
    s.render.film_transparent=False
    s.render.resolution_percentage=100
    s.render.resolution_x,s.render.resolution_y=780,1280
    s.view_settings.view_transform='Standard'
    s.view_settings.look='None'
    s.view_settings.exposure=0.
    s.view_settings.gamma=1.
    for f in frames:
        s.frame_set(f)
        s.camera=camera
        for label,offset in [('rear',(-4.,0.,.20)),('profile',(.45,-4.,.15))]:
            camera.location=target+BASIS@Vector(offset)
            camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
            s.render.filepath=str(OUT/(label+shot+str(f)+'.png'))
            bpy.ops.render.render(write_still=True)


if __name__=='__main__':
    assert bpy.app.background
    OUT.mkdir(exist_ok=True,parents=True)
    study('Standing',[97])
    study('Listening',[97,205])
