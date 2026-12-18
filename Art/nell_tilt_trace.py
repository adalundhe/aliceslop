"""Render the joint centres and measured attachment lines in the study camera.

Draw actual posed positions. No animation data or materials on the character
are changed. The screen overlay is a diagram, not a rendering of soft tissue.
"""
import sys
from pathlib import Path
from math import pi,cos,sin
import bpy
from mathutils import Vector
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_spine import CHAIN,SEGMENTS
from nell_controls import BODY, FACE

s=bpy.context.scene
body=s.objects[BODY]
face=s.objects[FACE]
s.frame_set(1)
s.timeline_markers.clear()
out=ART.parent/'AliceSlop/Saved'/('NellStation' if Path(bpy.data.filepath).stem=='Nell-Station' else 'NellTilt')
for o in s.objects:
    if o.type not in ('EMPTY','ARMATURE'):o.hide_render=True
view=bpy.data.objects.new('Structure',bpy.data.cameras.new('Fixed at the sternum'))
s.collection.objects.link(view)
s.camera=view
view.data.type='PERSP'
view.data.lens=78
focus=Vector((.014,-.020,1.348))
view.location=focus+Vector((1.29,1.12,.135))
view.rotation_euler=(focus-view.location).to_track_quat('-Z','Y').to_euler()
s.render.resolution_x=680
s.render.resolution_y=760
s.render.resolution_percentage=100
s.render.use_sequencer=False
s.render.use_border=False
s.render.use_persistent_data=True
s.render.threads_mode='FIXED'
s.render.threads=3
s.cycles.device='CPU'
s.cycles.samples=4
s.cycles.use_denoising=False
s.cycles.max_bounces=0
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_mode='RGBA'
s.render.film_transparent=True
s.render.use_motion_blur=False
s.view_settings.view_transform='Standard'
s.view_settings.look='None'
s.view_settings.exposure=0.
s.view_settings.gamma=1.
# Base geometry runs along local Z. The thickest girth sits at midspan.
bank={}
def bar(name,tint,taper=False):
    key=tint,taper
    if key not in bank:
        mesh=bpy.data.meshes.new(name)
        v=[]
        faces=[]
        rings=[(0,.4),(.22,.82),(.5,1.),(.78,.82),(1,.4)] if taper else [(0,1.),(1,1.)]
        steps=12
        for z,r in rings:
            for j in range(steps):
                t=2*pi*j/steps
                v.append((r*cos(t),r*sin(t),z))
        for i in range(1,len(rings)):
            for j in range(steps):
                a,b=(i-1)*steps+j,(i-1)*steps+(j+1)%steps
                faces.append((a,b,b+steps,a+steps))
        faces.extend([tuple(reversed(range(steps))),tuple(range(len(v)-steps,len(v)))])
        mesh.from_pydata(v,[],faces)
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        e=mat.node_tree.nodes.new('ShaderNodeEmission')
        e.inputs[0].default_value=(*tint,1)
        mat.node_tree.links.new(e.outputs[0],mat.node_tree.nodes['Material Output'].inputs[0])
        mesh.materials.append(mat)
        bank[key]=mesh
    obj=bpy.data.objects.new(name,bank[key])
    s.collection.objects.link(obj)
    obj.rotation_mode='QUATERNION'
    def place(a,b,width,gap=0.):
        axis=b-a
        obj.location=a+gap*axis
        obj.rotation_quaternion=axis.to_track_quat('Z','Y')
        obj.scale=(width,width,axis.length*(1.-2*gap))
    return place

ivory=(.95,.86,.67)
aqua=(.11,.79,.83)
coral=(1.,.285,.097)
segments={n:bar(n,ivory,False) for n in CHAIN+SEGMENTS}
clavs={n:bar(n,aqua) for n in ['clavicle.R','clavicle.L','scapula.R','scapula.L'] if n in body.pose.bones}
glance=bar('Orbit line',aqua)
head_bar=bar('Skull',ivory)
pulls={}
for o in s.objects:
    if o.name.startswith('Origin · '):
        name=o.name.split(' · ',1)[1]
        pulls[name]=(o,s.objects['Insertion · '+name],bar(name,coral,True))

def draw(fr):
    s.frame_set(fr)
    def place(dic,width,gap):
        for name,fn in dic.items():
            pb=body.pose.bones[name]
            fn(body.matrix_world@pb.head,body.matrix_world@pb.tail,width,gap)
    place(segments,.00375,.083)
    place(clavs,.00175,0.)
    head=body.pose.bones['head']
    M=body.matrix_world@head.matrix@head.bone.matrix_local.inverted()@body.matrix_world.inverted()@face.matrix_world
    a,b=(M@face.data.bones['Globe.'+suf].head_local for suf in 'RL')
    glance(a-.30*(b-a),b+.30*(b-a),.00168)
    head_bar(body.matrix_world@body.pose.bones['skull cradle'].tail,.5*(a+b),.00115)
    for name,(lo,hi,place) in pulls.items():
        a=lo.matrix_world.translation
        b=hi.matrix_world.translation
        # Width responds only to attachment spacing. No decorative pulsing.
        r=.0029*(lo['span']/(b-a).length)**.5
        place(a,b,r)
    s.render.filepath=str(out/f'axis{fr:04}.png')
    bpy.ops.render.render(write_still=True)

for fr in ([52] if '--test' in sys.argv else range(1,s.frame_end+1)):draw(fr)

