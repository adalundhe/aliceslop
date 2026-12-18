"""Derive a separate editable optical assembly and export its section profile.

Run with Blender -b Art/Nell-Night-Listening.blend -t 1 -P Art/nell_eye_layers.py.
The supplied rig stays untouched. All geometry here lives in face bind space.
"""
from pathlib import Path
from math import pi, sin, cos
import json
import sys
import bpy
import numpy as np
from mathutils import Vector

art = Path(__file__).resolve().parent
sys.path.insert(0, str(art))
from nell_fixation import PUPILS, pupil_positions
from nell_blink import fibres

scene = bpy.context.scene
face = scene.objects['Nell | Face controls']
eye = scene.objects['head · Cornea']
collection = bpy.data.collections.new('Nell · optical layers')
out = art/'Surfaces'
optics = json.loads((out/'NellOptics.json').read_text())['cornea']


def material(name, rgb, ior=1.4, rough=.4, clear=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = (*rgb, 1.)
    p.inputs['IOR'].default_value = ior
    p.inputs['Roughness'].default_value = rough
    if clear:
        p.inputs['Transmission Weight'].default_value = 1.
    return m


pigment = material('Stromal fibres', (.11,.12,.054))
tex = pigment.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = bpy.data.images.load(str(out/'NellWindowIris.png'))
tex.image.pack()
pigment.node_tree.links.new(tex.outputs[0],pigment.node_tree.nodes.get('Principled BSDF').inputs[0])
hole = material('Pupil cavity', (.002,.001,.001),rough=.89)
lens = material('Clear corneal cap',(1.,1.,1.),optics['Coat IOR'],optics['CorneaFilm'],True)
tear = material('Lower tear meniscus',(1.,1.,1.),1.336,.045,True)
white = material('Scleral seat',(.48,.39,.36),rough=.42)


def mesh(name, verts, polys, mat):
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts, [], polys)
    data.materials.append(mat)
    for poly in data.polygons:
        poly.use_smooth = True
    ob = bpy.data.objects.new(name, data)
    collection.objects.link(ob)
    return ob


def rest(ob):
    points = np.array([v.co[:] for v in ob.data.vertices])
    bind = np.array(face.matrix_world.inverted() @ ob.matrix_world)
    return (points @ bind[:3,:3].T + bind[:3,3])*1000


# Fit the projected Rest chart in the face bind plane. Using the curved
# surface length here would underestimate density on the steeper cornea.
def chart_scale():
    xyz=rest(eye)[np.array([edge.vertex_index for edge in eye.data.loops])]
    uv=(np.array([loop.uv[:] for loop in eye.data.uv_layers['Rest'].data])*[1.,-1.]+[0.,1.])*1254
    scales=[]
    for c in PUPILS.values():
        sel=(np.linalg.norm(uv-c,axis=1)<15)&(xyz[:,0]>70.)
        chart=np.c_[uv[sel]-c,np.ones(sel.sum())]
        fit=np.linalg.lstsq(chart,xyz[sel,1:3],rcond=None)[0]
        scales.extend((1./fit[0,0], -1./fit[1,1]))
    assert max(scales)-min(scales)<.12 and 6.<np.mean(scales)<10.,scales
    return round(float(np.median(scales)),3)


ppm=chart_scale()
# Recover the four existing margin curves from their six-vertex sections.
lashes = scene.objects['head · Chestnut']
indices = np.array([l.vertex_index for l in lashes.data.loops])
rims = [group for _,group in fibres(rest(lashes),indices) if len(group)==246]
assert len(rims)==4
N=128
profiles={}
for suffix, pole in pupil_positions(face):
    pivot=face.data.bones['Globe'+suffix].head_local
    axis=(pole-pivot).normalized()
    lateral=Vector((0.,0.,1.)).cross(axis).normalized()
    up=axis.cross(lateral).normalized()
    centre=PUPILS[suffix]
    def shell(name, rings, mat):
        verts=[]; polys=[]; uv=[]
        for k,(r,depth) in enumerate(rings):
            r,depth=float(r),float(depth)
            for i in range(N):
                a=2*pi*i/N
                # Slight stromal corrugation vanishes at both boundaries.
                groove=.021*sin(47*a)*sin(pi*k/(len(rings)-1)) if mat==pigment else 0.
                verts.append(pole+.001*((lateral*cos(a)+up*sin(a))*r-axis*(depth+groove)))
                uv.append(((centre[0]-115+r*ppm*cos(a))/1024,1.-(centre[1]-245-r*ppm*sin(a))/256))
                j=k*N+i; n=k*N+(i+1)%N
                if k: polys.append((j-N,j,n,n-N))
        ob=mesh(name+suffix,verts,polys,mat)
        if mat==pigment:
            chart=ob.data.uv_layers.new(name='Rest')
            for loop in ob.data.loops:
                chart.data[loop.index].uv=uv[loop.vertex_index]
            ob.shape_key_add(name='Basis',from_mix=False)
            for label,scale in [('Constrict',.72),('Dilate',1.28)]:
                key=ob.shape_key_add(name=label,from_mix=False)
                key.value=0.
                for i,v in enumerate(key.data):
                    a=2*pi*(i%N)/N
                    v.co = verts[i]+.001*float(rings[0][0])*(scale-1)*(1-i//N/(len(rings)-1))*(lateral*cos(a)+up*sin(a))
        return ob
    cap=shell('Cornea',[(r,8.-(64.-r*r)**.5) for r in np.linspace(.001,6.35,40)],lens)
    iris=shell('Iris',[(r,3.08+.34*(1.-(r/6.2)**2)) for r in np.linspace(9.24/ppm,6.2,35)],pigment)
    shell('Pupil',[(.001,4.65),(2.2,4.6)],hole)
    shell('Sclera',[(6.15,3.08),(6.4,3.22),(9.,4.25),(13.,7.5),(15.1,13.)],white)
    lower=min((r for r in rims if r[:,1].mean()*pivot.y>0),key=lambda r:r[:,2].mean())
    rail=lower[np.argsort(lower[:,1])].reshape(41,6,3).mean(axis=1)
    film=mesh('Meniscus'+suffix,[(p+np.array((.19*sin(pi*f),0.,.272*f)))*.001 for p in rail for f in np.linspace(0,1,7)],
              [(i,i+7,i+8,i+1) for i in range(40*7) if i%7<6],tear)
    def section(ob):
        values=[]
        for v in list(ob.data.vertices)[::N]:
            delta=v.co-pole
            values.append([round(1000*delta.dot(lateral),4),round(-1000*delta.dot(axis),4)])
        return values
    profile={'centrePx':centre,'cap':section(cap),'iris':section(iris),
             'tearMm':round(1000*(film.data.vertices[6].co-film.data.vertices[0].co).length,4)}
    assert 3.2<profile['iris'][0][1]<3.6 and 0.269<profile['tearMm']<.28
    profiles[suffix]=profile
# Give the independent layer study a usable camera and scene on opening.
study=bpy.data.scenes.new('Nell · ocular assembly')
study.collection.children.link(collection)
study.render.engine='CYCLES'
study.cycles.samples=24
study.render.resolution_x=1800
study.render.resolution_y=740
study.render.resolution_percentage=100
study.world=bpy.data.worlds.new('Gallery fill')
study.world.color=(.14,.16,.19)
focus=(face.data.bones['Globe.L'].head_local+face.data.bones['Globe.R'].head_local)*.5
for name,delta,power,size in [('Key',(.14,.08,.095),.44,.063),('Fill',(.18,-.14,.08),.21,.11),
                              ('Camera',(.22,0,.003),0.,.109)]:
    data=bpy.data.lights.new(name,'AREA') if power else bpy.data.cameras.new(name)
    item=bpy.data.objects.new(name,data)
    study.collection.objects.link(item)
    item.location=focus+Vector(delta)
    item.rotation_euler=(focus-item.location).to_track_quat('-Z','Y').to_euler()
    if power:
        data.energy=power
        data.size=size
    else:
        data.type='ORTHO'
        data.ortho_scale=size
        data.clip_start=.001
        study.camera=item
bpy.data.libraries.write(str(art/'Nell-Eye-Layers.blend'),{study},fake_user=True,compress=True)
payload=json.dumps(dict(eyes=profiles,ior=lens.node_tree.nodes.get('Principled BSDF').inputs['IOR'].default_value,pxPerMm=ppm),indent=2)+'\n'
profile_path=out/'NellEyeLayers.json'
if not profile_path.exists() or profile_path.read_text()!=payload:profile_path.write_text(payload)
print('Optical assemblies',len(collection.objects),profiles['.L']['iris'][0],profiles['.R']['tearMm'])
