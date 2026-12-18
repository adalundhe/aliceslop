"""Show the independent live pose layer with a single fixed target and camera."""
import bpy
from pathlib import Path
from mathutils import Vector
art=Path(__file__).resolve().parent
out=art.parent/'AliceSlop/Saved/NellLive'
out.mkdir(exist_ok=True,parents=True)
s=bpy.context.scene
macro=s.objects['Nell · Posture'];face=s.objects['Nell | Face controls']
camera=s.camera
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='METAL';prefs.refresh_devices()
for dev in prefs.devices:dev.use=dev.type=='METAL'
s.cycles.device='GPU'
s.render.use_persistent_data=True
s.render.resolution_x=584;s.render.resolution_y=808
s.cycles.samples=8
s.render.resolution_percentage=100
def look(loc,aim,lens):
    camera.location=loc
    camera.rotation_euler=(Vector(aim)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
    camera.data.lens=lens
    camera.data.dof.use_dof=False
target=s.objects['Nell · Gaze target']
target.location=(1.076,1.334,1.487)
for i,(pose,expr) in enumerate([
    (dict(Shift=-.25,Incline=.15,Inhale=.11,Nod=.05),
      {'Lip contact':.86,'Brow.L':.17,'Lid tension.L':.12}),
    ({'Face turn':.52,'Head roll':-.29,'Inhale':.94,'Shift':.62,'Nod':-.57,'Reach.L':.16,'Shoulder.R':.21},
     {'Jaw open':.21,'Lip roll':.49,'Vowel':.25,'Inner brow.L':.66,'Inner brow.R':.45,'Brow.R':.17,'Lift.L':.19,'Nostrils':.45}),
    ({'Face turn':.68,'Head roll':-.66,'Nod':-.18,'Shift':-.47,'Yield':.53,'Incline':.51,'Brace':.83,'Curl.R':.55,'Reach.R':.54,'Shoulder.L':.57,'Curl.L':.22},
     {'Lip contact':1.,'Lip pressure':.73,'Knit.L':.76,'Knit.R':.82,'Brow tail.L':-.35,'Brow tail.R':-.24,'Lid tension.L':.64,'Lid tension.R':.68,'Lid aperture.L':-.32,'Lid aperture.R':-.38,'Corner.R':-.51,'Cheek.R':.27,'Nose wrinkle.R':.28})]):
    for ob,values in [(macro,pose),(face,expr)]:
        for k in ob.keys():
            if k not in ('Look across','Near focus','Focus tilt','Look up'):
                ob[k]=float(values.get(k,k=='Relief'))
        ob.update_tag()
    bpy.context.view_layer.update()
    for kind in ('Pose','Focus'):
        if kind=='Pose':look((1.072,1.396,1.406),(.06,0,1.27),61)
        else:look((.82,1.02,1.605),(.067,.017,1.524),114)
        s.render.filepath=str(out/f'{kind}{i}.png')
        bpy.ops.render.render(write_still=True)
