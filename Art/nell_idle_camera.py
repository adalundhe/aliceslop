"""Two locked lenses on the same performance. No optical flow or frame blending."""
import bpy, sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_rain as rain
import nell_station_rain

def lightpath(scene,portrait=False):
    scene.render.engine='CYCLES'
    scene.render.resolution_x,scene.render.resolution_y=(1280,1196) if portrait else (1316,1680)
    scene.render.resolution_percentage=100
    scene.render.use_persistent_data=True
    scene.render.use_motion_blur=False
    scene.render.use_sequencer=False
    scene.render.use_border=False
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.render.image_settings.compression=12
    c=scene.cycles
    c.samples=24
    c.max_bounces=5 if portrait else 4
    c.use_animated_seed=False
    c.use_adaptive_sampling=False
    c.sample_clamp_indirect=.98
    c.sample_clamp_direct=7.
    c.blur_glossy=1.
    c.use_denoising=True
    c.denoising_input_passes='RGB_ALBEDO_NORMAL'
    c.denoising_prefilter='ACCURATE'
    c.denoising_use_gpu=True

def install(scene):
    nell_station_rain.apply(scene)
    scene.frame_set(150)
    original=scene.camera
    close=scene.objects.get('A breath at the station')
    if not close:
        face=scene.objects['head · Complexion']
        from nell_spine import BODY
        arm=scene.objects[BODY]
        h=arm.pose.bones['head']
        f=scene.objects[rain.FACE]
        ref=arm.matrix_world@h.matrix@h.bone.matrix_local.inverted()@f.matrix_world
        center=ref@Vector((.060,.0,-.012))
        close=bpy.data.objects.new('A breath at the station',bpy.data.cameras.new('Listening'))
        scene.collection.objects.link(close)
        v=Vector((.735,.826,.026))
        close.location=center+v
        close.rotation_euler=(-v).to_track_quat('-Z','Y').to_euler()
        close.data.lens=96.
        close.data.dof.use_dof=True
        close.data.dof.aperture_fstop=7.1
        close.data.dof.focus_distance=v.length-.027
        close.data.dof.aperture_blades=9
    scene.frame_set(1)
    scene.camera=original
    lightpath(scene)
    scene.render.filepath='//../AliceSlop/Saved/NellRain/full'
    return close

def record(s,portrait):
    close=install(s)
    rain.metal(s)
    print('Active device',s.cycles.device,flush=True)
    lightpath(s,portrait)
    s.frame_start=97 if portrait else 1
    s.frame_end=288
    if portrait:
        s.camera=close
    branch='breath' if portrait else 'full'
    s.render.filepath=str(rain.OUT/branch)
    s.render.use_overwrite='--resume' not in sys.argv
    if '--proof' in sys.argv:
        for f in (150,151):
            s.frame_set(f)
            s.render.filepath=str(rain.OUT/(branch+'test'+str(f)+'.png'))
            bpy.ops.render.render(write_still=True)
    else:
        bpy.ops.render.render(animation=True)

if __name__=='__main__':
    scene=bpy.context.scene
    record(scene,'--close' in sys.argv)
