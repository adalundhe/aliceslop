"""Review the posed lips from cameras attached to the skull in a disposable render."""
import sys
from pathlib import Path
import bpy
from mathutils import Vector,Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
import nell_rain as rain
import nell_idle_camera as studio


def shoot(s,tag,frames,angle=0.,samples=40):
    studio.lightpath(s,True)
    rain.metal(s)
    r=s.render
    r.resolution_x,r.resolution_y=920,560
    s.cycles.samples=samples
    cam=bpy.data.objects.new('Vermilion',bpy.data.cameras.new('Lip study'))
    s.collection.objects.link(cam)
    cam.data.lens=141.
    cam.data.clip_start=.005
    s.camera=cam
    body=s.objects['Nell · Performance']
    head=body.pose.bones['head']
    face=s.objects['Nell | Face controls']
    for f in frames:
        s.frame_set(f)
        h=body.matrix_world@head.matrix@head.bone.matrix_local.inverted()@body.matrix_world.inverted()@face.matrix_world
        target=h@Vector((.084,0.,-.028))
        offset=h.to_3x3()@Matrix.Rotation(angle,3,'Z')@Vector((.288,0.,.007))
        cam.location=target+offset
        cam.rotation_euler=(-offset).to_track_quat('-Z','Y').to_euler()
        r.filepath=str(rain.OUT/(tag+'%04d.png'%f))
        bpy.ops.render.render(write_still=True)

if __name__=='__main__':
    assert bpy.app.background
    scene=bpy.context.scene
    if '--speech' in sys.argv:
        assert Path(bpy.data.filepath).name=='Nell-Night.blend'
        shoot(scene,'lineLip',range(41,113),.19,32)
    elif '--before' in sys.argv:
        shoot(scene,'lipOld',[155])
    else:
        if '--fit' in sys.argv:
            import nell_labial
            nell_labial.install(scene)
        shoot(scene,'lipNew',[155,97],samples=64)
        shoot(scene,'lipTurn',[155],.73,64)

