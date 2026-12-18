"""Night platform in metres. A slow dolly beside Nell under the canopy."""
from pathlib import Path
import sys, bpy, random
from math import radians, cos, sin, pi
from mathutils import Vector
art=Path(__file__).resolve().parent
sys.path.insert(0,str(art))
from nell_acting_take import scene,cam
def world(x,d,z):
    return R*x+D*d+Vector((0,0,z))
az=radians(53)
D=Vector((cos(az),sin(az),0))
R=Vector((-sin(az),cos(az),0))
# +R is screen right when looking along -D.
def material(name,color,roughness,metal=0,emit=0):
    ma=bpy.data.materials.new(name)
    ma.use_nodes=True
    shader=ma.node_tree.nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value=(*color,1)
    shader.inputs['Roughness'].default_value=roughness
    shader.inputs['Metallic'].default_value=metal
    if emit:
        shader.inputs['Emission Color'].default_value=(*color,1)
        shader.inputs['Emission Strength'].default_value=emit
    return ma
def place(ob,x,d,z,ma):
    ob.location=world(x,d,z)
    ob.rotation_euler.z=az+pi/2
    ob.data.materials.append(ma)
    return ob
def box(x,d,z,l,w,h,ma):
    bpy.ops.mesh.primitive_cube_add(size=1)
    ob=bpy.context.object
    ob.scale=(l,w,h)
    return place(ob,x,d,z,ma)
def column(x,d,z,r,h,ma):
    bpy.ops.mesh.primitive_cylinder_add(vertices=20,radius=r,depth=h)
    return place(bpy.context.object,x,d,z,ma)
def light(name,loc,power,col,size,ratio=1):
    l=bpy.data.lights.new(name,'AREA')
    l.energy=power
    l.shape='RECTANGLE'
    l.size=size
    l.size_y=size*ratio
    l.color=col
    ob=bpy.data.objects.new(name,l)
    scene.collection.objects.link(ob)
    ob.location=world(*loc)
    ob.rotation_euler=(Vector((.06,0,1.50))-ob.location).to_track_quat('-Z','Y').to_euler()
    return ob
def stage():
    rng=random.Random(1721)
    for ob in scene.objects:
        if ob.type=='LIGHT' or ob.name=='Slate sweep':ob.hide_render=True
    scene.world=bpy.data.worlds.new('A gap above the roof')
    scene.world.color=(.015,.025,.038)
    scene.view_settings.exposure=-.52
    ma=material('Basalt',(.025,.038,.041),.53)
    steel=material('Cast iron',(.025,.037,.039),.31,.66)
    copper=material('Bronzed fillets',(.23,.106,.035),.37,.77)
    glass=material('High windows',(.13,.275,.31),.36,emit=.23)
    wick=material('Station gas',(.94,.365,.092),.19,emit=8)
    weak=material('Light through smoked glass',(.60,.265,.09),.41,emit=.19)
    recede=material('Distant platform',(.095,.21,.24),.45,emit=.14)
    box(0,-5.8,1.8,16,.1,6,recede)
    for i in range(-7,8):
        x=.53*i
        box(x,-5.,1.75,.48,.03,1.59,glass if i%3 else recede)
        box(x,-4.9,1.7,.039,.1,2.15,steel)
        for j in range(3):box(x,-4.91,1.22+j*.42,.5,.07,.04,steel)
        box(x,-4.61,.75,.57,.42,.52,ma)
        if i%4 in (1,2):
            box(x,-4.68,1.21,.37,.15,.31,weak)
            box(x,-4.57,1.21,.035,.09,.48,steel)
    for i in [-2,-1,1,2]:
        x=.59*i
        column(x,-1.66,1.4,.068,3.1,steel)
        for z,r,m in [(1.18,.085,steel),(1.22,.075,copper),(1.71,.076,copper),(1.79,.082,steel),(1.84,.092,copper)]:column(x,-1.66,z,r,.025,m)
        for k in range(12):
            a=k*pi/6
            column(x+.068*cos(a),-1.66+.068*sin(a),1.47,.005,1.65,steel)
    # A glazed lamp on a nearby bracket. The distant lamps get smaller.
    for x,d,z,s in [(-.442,-1.7,1.59,.77),(1.23,-3.6,1.51,.64),(.92,-3.5,1.45,.38),(-1.5,-4.3,1.56,.45)]:
        column(x,d,z,.036*s,.19*s,wick)
        for a in range(6):column(x+.043*s*cos(a*pi/3),d+.043*s*sin(a*pi/3),z,.004*s,.2*s,steel)
        for j in (-1,1):column(x,d,z+.102*s*j,.06*s,.02*s,steel)
        column(x,d,z+.23*s,.009,.26*s,steel)
    # Thin rain in the open space behind the canopy. Slanted segments
    # represent a short shutter interval. Layers cross at different depths.
    rain=material('Backlit rain',(.3,.54,.58),.25,.12,emit=.23)
    for j in range(3):
        c=bpy.data.curves.new('Platform rain','CURVE')
        c.dimensions='3D'
        c.bevel_depth=.00053+.00015*j
        c.bevel_resolution=0
        for _ in range(2050):
            x,d,z=rng.uniform(-2.5,2.5),rng.uniform(-2.6,-.47),rng.uniform(.1,14)
            length=rng.uniform(.026,.089)
            s=c.splines.new('POLY');s.points.add(1)
            for point,p in zip(s.points,[world(x,d,z),world(x-length*.23,d,z-length)]):point.co=(*p,1.)
        ob=bpy.data.objects.new('Rain',c);scene.collection.objects.link(ob);c.materials.append(rain)
        for f in range(1,scene.frame_end+1):
            t=(f-1)/scene.render.fps
            fall=(t*(4.9+1.19*j))%11.1
            ob.location=world(-fall*.18,0,-fall)
            ob.keyframe_insert(data_path='location',frame=f)
    # Cool overhead glazing and a warm practical seen across the track.
    light('Window · unlit platform',(-.99,.43,2.13),19,(.55,.80,.97),.85,1.58)
    light('Sky along the hair',(.52,-.59,2.07),15,(.5,.72,1),.83,.43)
    light('Gas lamp edge',(-.77,-.77,1.88),23,(1,.41,.14),.31,.92)
    light('Eyes · long reflection',(.34,1.31,1.77),3.6,(.75,.91,1),.92,.21)
    light('Wet flagstones',(-.03,.72,.39),1.3,(.34,.64,.82),1.6,.55)
    train=light('Last carriage',(.87,.56,1.63),7,(.98,.53,.3),.46,1.94)
    for t,p in [(0,2),(.61,2),(1.37,11.5),(1.94,9.6),(2.12,5.1),(2.63,8.3),(3.11,4.6),(3.94,8.1),(5.,4.7),(5.38,6.3),(6.27,3.2),(7.49,1.9),(8.6,2)]:
        train.data.energy=p;train.data.keyframe_insert('energy',frame=1+scene.render.fps*t)
    scene.render.resolution_x=864
    scene.render.resolution_y=540
    scene.cycles.samples=6
    cam.data.lens=84
    cam.data.dof.use_dof=True
    cam.data.dof.aperture_fstop=4.2
    cam.data.dof.aperture_blades=9
    cam.data.dof.aperture_ratio=1.07
    for t,offset,dist,height in [(0,-.018,1.26,1.493),(2,.022,1.17,1.51),(4.7,.012,1.09,1.507),(8.6,-.022,1.028,1.50)]:
        f=1+t*scene.render.fps
        target=world(offset-.036,.064,height)
        cam.location=world(.05-t*.026,dist,1.511+t*.002)
        cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
        cam.data.dof.focus_distance=(cam.location-world(-.036,.105,1.519)).length
        cam.keyframe_insert('location',frame=f);cam.keyframe_insert('rotation_euler',frame=f)
        cam.data.dof.keyframe_insert('focus_distance',frame=f)
if __name__=='__main__':
    stage()
    for n in [1,44,91,176]:
        scene.frame_set(n)
        scene.render.filepath='/tmp/nellReach/light%d.png'%n
        bpy.ops.render.render(write_still=True)
