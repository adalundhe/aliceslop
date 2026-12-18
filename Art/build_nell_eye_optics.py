"""Blender -b Art/Nell-Eye-Layers.blend -t 1 --python-exit-code 1 -P Art/build_nell_eye_optics.py

Build the single-surface counterpart of the physical layer study from Nell's
actual Night globe. A separate file avoids refracting the iris twice.
"""
from pathlib import Path
import json
import sys

import bpy
import numpy as np

art = Path(__file__).resolve().parent
sys.path.insert(0,str(art))
from nell_blink import fibres
from nell_eye_optics import graphs, export
from nell_shader_math import reject_osl

source=bpy.context.scene
if 'Cornea.L' not in source.objects:
    raise ValueError('Open the derived Nell-Eye-Layers.blend first')
with bpy.data.libraries.load(str(art/'Nell-Night-Listening.blend')) as (library, data):
    data.objects=['head · Cornea','Nell | Face controls','head · Chestnut']
eye,face,lashes=data.objects
study=bpy.data.scenes.new('Nell · projected optics')
study.world=source.world
study.render.engine='CYCLES'
study.cycles.samples=24
for item in source.objects:
    if item.type in ('LIGHT','CAMERA'):
        study.collection.objects.link(item)
study.camera=source.camera
for field in ('resolution_x','resolution_y','resolution_percentage'):
    setattr(study.render,field,getattr(source.render,field))

mesh=eye.data.copy()
globe=bpy.data.objects.new('Nell · projected Rest globe',mesh)
study.collection.objects.link(globe)
globe.shape_key_clear()
bind=face.matrix_basis.inverted()
mesh.transform(bind @ eye.matrix_basis)
xyz=np.array([v.co[:] for v in mesh.vertices])*1000
assert len(xyz)==23647 and xyz[:,0].max()>74 and abs(xyz[:,1].mean())<5.
# Capture the same signed distances to the two physical lid rims, at rest.
lash_xyz=np.array([(bind @ lashes.matrix_basis @ v.co)[:] for v in lashes.data.vertices])*1000
indices=np.array([l.vertex_index for l in lashes.data.loops])
rails=[r[np.argsort(r[:,1])].reshape(41,6,3).mean(axis=1) for _,r in fibres(lash_xyz,indices) if len(r)==246]
assert len(rails)==4
gaps=np.zeros((len(xyz),2))
exposure=np.zeros(len(xyz))
for sign in (-1,1):
    subset=np.where(xyz[:,1]*sign>0)[0]
    x,y,z=xyz[subset].T
    rims=sorted([r for r in rails if r[:,1].mean()*sign>0],key=lambda r:r[:,2].mean())
    assert len(rims)==2
    for i,rim in enumerate(rims):
        gap=(np.interp(y,rim[:,1],rim[:,2])-z)*(1 if i else -1)
        depth=np.maximum(0.,np.interp(y,rim[:,1],rim[:,0])-x)
        gaps[subset,i]=gap
        exposure[subset]+=.5*gap/np.sqrt(gap*gap+depth*depth+4.)
for label,values in [('BelowMm',gaps[:,0]),('AboveMm',gaps[:,1]),('Lid',np.clip(1.-exposure,0.,1.))]:
    mesh.attributes.new(label,'FLOAT','POINT').data.foreach_set('value',values.astype('f'))

plate=next(n.image for n in source.objects['Iris.L'].data.materials[0].node_tree.nodes if n.type=='TEX_IMAGE')
assert plate.packed_file
params=json.loads((art/'Surfaces/NellOptics.json').read_text())['cornea']
ppm=json.loads((art/'Surfaces/NellEyeLayers.json').read_text())['pxPerMm']
groups=graphs()
lib={g.name:g.blender() for g in groups}
material=bpy.data.materials.new('Nell · projected optical film')
mesh.materials.clear()
mesh.materials.append(material)
material.use_nodes=True
tree=material.node_tree
nodes=tree.nodes
wire=tree.links.new
surface=nodes['Principled BSDF']
surface.location=(2900,0)
nodes['Material Output'].location=(3210,0)
for k,v in [('Roughness',params['Roughness']),('IOR',params['IOR']),
            ('Specular IOR Level',params['Specular IOR Level']*.39),('Coat IOR',1.5)]:
    surface.inputs[k].default_value=v

# Place conversion nodes by dependency column. All nonlinear optical
# response is in editable groups shared with the Unreal material.
rows={}
def node(kind, col, label):
    n=nodes.new('ShaderNode'+kind)
    n.label=label
    n.location=(col*245,-rows.get(col,0))
    rows[col]=rows.get(col,0)+(460 if kind=='Group' else 260)
    return n


def setpin(pin,value):
    if isinstance(value,bpy.types.NodeSocket):
        wire(value,pin)
    else:
        pin.default_value=value


def apply(name,col,*values):
    n=node('Group',col,name)
    n.node_tree=lib['NellEye'+name]
    for pin,value in zip(n.inputs,values,strict=True):
        setpin(pin,value)
    return n.outputs


def convert(op,a,b,col):
    n=node('Math',col,op.title())
    n.operation=op
    setpin(n.inputs[0],a)
    setpin(n.inputs[1],b)
    return n.outputs[0]


def vector(op,a,b,col):
    n=node('VectorMath',col,op.title())
    n.operation=op
    setpin(n.inputs[0],a)
    if b is not None:
        setpin(n.inputs[3 if op=='SCALE' else 1],b)
    return n.outputs['Value' if op in ('DOT_PRODUCT','LENGTH') else 'Vector']


def combine(x,y,z,col):
    n=node('CombineXYZ',col,'Chart')
    for i,v in enumerate((x,y,z)):
        setpin(n.inputs[i],v)
    return n.outputs[0]


def split(value,col):
    n=node('SeparateXYZ',col,'Components')
    wire(value,n.inputs[0])
    return n.outputs


def field(name):
    attr=node('Attribute',-4,name)
    attr.attribute_name=name
    return attr.outputs['Fac']


def control(label,value,col):
    n=node('Value',col,label)
    n.outputs[0].default_value=value
    return n.outputs[0]


uv=node('UVMap',-13,'Rest')
uv.uv_map='Rest'
attr=node('VertexColor',-2,'Pigment')
attr.layer_name='Pigment'
mask=attr.outputs['Alpha']
geom=node('NewGeometry',-13,'Incident frame')
v,n=geom.outputs['Incoming'],geom.outputs['Normal']
# The study is in face bind space. Blender's Rest chart grows toward
# +Y and -Z. The live rigs supply the corresponding posed optical basis.
direction=split(vector('NORMALIZE',v,None,-9),-8)
atlas=split(vector('ADD',vector('MULTIPLY',uv.outputs[0],(1254.,-1254.,0.),-12),(0.,1254.,0.),-11),-10)
cx,cy=apply('Centre',-9,atlas[0])
tx=convert('SUBTRACT',atlas[0],cx,-8)
ty=convert('SUBTRACT',atlas[1],cy,-8)
px,py,_=apply('Ray',-6,tx,ty,direction[1],convert('MULTIPLY',direction[2],-1.,-7),direction[0],control('Pupil radius multiplier',1.,-7))
sample=combine(convert('ADD',px,cx,-5),convert('ADD',py,cy,-5),0.,-4)
chart=vector('MULTIPLY',vector('SUBTRACT',sample,(115.,501.,0.),-3),(1./1024,-1./256,0.),-2)
tex=node('TexImage',-1,'Packed Rest iris')
tex.image=plate
wire(chart,tex.inputs['Vector'])
key=next(o for o in study.objects if o.type=='LIGHT' and o.name.startswith('Key'))
incident=vector('NORMALIZE',vector('SUBTRACT',key.location[:],geom.outputs['Position'],-5),None,-4)
cosl=vector('DOT_PRODUCT',n,incident,-3)
light_tangent=vector('SUBTRACT',vector('SCALE',n,cosl,-2),incident,-1)
radial=combine(0.,px,convert('MULTIPLY',py,-1.,-4),-3)
opposite=vector('DOT_PRODUCT',light_tangent,vector('NORMALIZE',radial,None,-1),0)
radius=vector('LENGTH',radial,None,0)
# Blender's texture node uses its own footprint. A 1-pixel inspection
# setting leaves the distance compensation neutral for this close-up.
gains=apply('Pigment',1,radius,control('Rest pixels per sample',1.,0),1.,opposite,cosl)
iris=vector('MULTIPLY',tex.outputs[0],combine(*gains,2),3)
iris=vector('SCALE',iris,1.12,4)
mix=node('MixRGB',5,'Iris and sclera')
sclera=combine(*apply('Sclera',1,atlas[0]),3)
for slot,v in enumerate((mask,sclera,iris)):
    wire(v,mix.inputs[slot])
low,high=field('BelowMm'),field('AboveMm')
shadow,=apply('Shade',1,field('Lid'),.92)
shelter,bounce=apply('Seat',1,low,high)
wet,=apply('Meniscus',1,low,high,control('Half pixel mm',.05,-1))
coat=params['Coat IOR']
weight=params['Coat Weight']*((coat-1.)/(coat+1.))**2/.04
film,=apply('Film',6,mask,weight,.71,.38,shelter,shadow,wet)
width,=apply('Width',6,mask,params['ScleraFilm'],params['CorneaFilm'],wet)
wire(film,surface.inputs['Coat Weight'])
wire(width,surface.inputs['Coat Roughness'])
gain,=apply('Diffuse',7,mask,shadow,shelter,bounce)
wire(vector('SCALE',mix.outputs[0],gain,9),surface.inputs['Base Color'])
reject_osl(material)
bpy.data.libraries.write(str(art/'Nell-Eye-Optics.blend'),{study},fake_user=True,compress=True)
export(groups)
print('Saved',len(mesh.vertices),'original globe vertices and',len(lib),'shared optical groups')
