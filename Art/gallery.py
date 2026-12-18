"""Saint Orra contact sheets. Run Blender --background --factory-startup --python Art/gallery.py.

Append -- Enemies --proof --output /tmp/OrraProof to inspect one sheet
without replacing the full-resolution gallery in Previews.
"""
from math import radians, sin, cos, tau
from random import Random
from pathlib import Path
from mathutils import Vector, Matrix
import bpy
import sys

ART = Path(__file__).resolve().parent
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
OUT = Path(args[args.index('--output')+1]) if '--output' in args else ART.parent/'Previews'
PROOF='--proof' in args
OUT.mkdir(exist_ok=True)
W = 2160
CAST = [
    ('nell', 'Nell', '', -24),
    ('paper', 'The Understudy', '', 19),
    ('vesper', 'Edmund Vesper', 'The Accompanist', -26),
    ('vale', 'Mrs. Vale', 'The Unfinished Mother', 21),
    ('widow', 'Miss Bell', 'The Glasshouse Widow', -17),
    ('hearse', 'The Late Hearse', '', 40),
]
ENEMIES = [
    ('watch','The Night Beadle','',21),
    ('caller','Bell Widow','',-23),
    ('warden','The Bearer','',23),
    ('penitent','The Penitent','',-27),
    ('sweep','The Chimney Sweep','',18),
    ('plate','The Photographer','',-23),
    ('usher','The Usher','',19),
    ('knell','The Sexton','',-17),
    ('shade','The Uninvited','',-25),
    ('mimic','False Coffin','',-14),
    ('veil','The Bridal Veil','',16),
    ('moth','The Lamplighter','',-19),
    ('crawler','The Stitchling','',34),
    ('gutter','The Eavesdropper','',-25),
    ('choir','Choir of Wax','',11),
    ('drowned','The Drowned','',-39)
]

def emitter(name, color):
    mat=bpy.data.materials.new(name)
    if mat.node_tree is None: mat.use_nodes=True
    tree=mat.node_tree
    em=tree.nodes.new('ShaderNodeEmission')
    em.inputs[0].default_value=(*color,1.)
    tree.links.new(em.outputs[0],tree.nodes.get('Material Output').inputs[0])
    return mat

def noise(tree,point,scale,rough=.59,detail=4.,distort=.0):
    node=tree.nodes.new('ShaderNodeTexNoise')
    node.inputs['Scale'].default_value=scale
    node.inputs['Roughness'].default_value=rough
    node.inputs['Detail'].default_value=detail
    node.inputs['Distortion'].default_value=distort
    tree.links.new(point,node.inputs[0])
    return node.outputs[0]

def combine(tree,op,a,b):
    node=tree.nodes.new('ShaderNodeMath')
    node.operation=op
    for i,term in enumerate((a,b)):
        if isinstance(term,(int,float)):
            node.inputs[i].default_value=term
        else:
            tree.links.new(term,node.inputs[i])
    return node.outputs[0]

def grade(tree,source,values):
    node=tree.nodes.new('ShaderNodeValToRGB')
    ramp=node.color_ramp
    ramp.interpolation='EASE'
    stops=[ramp.elements[0],ramp.elements[1]]
    for i,(pos,color) in enumerate(values):
        stop=stops[i] if i<2 else ramp.elements.new(pos)
        stop.position=pos
        stop.color=(*color,1.)
    tree.links.new(source,node.inputs[0])
    return node.outputs[0]

def smoke():
    # A common fog bank crosses the entire cast. Each vignette picks out a
    # different portion of it. Generated coordinates set only its falloff.
    mat=emitter('Coal smoke',(0.,0.,0.))
    tree=mat.node_tree
    point=tree.nodes.new('ShaderNodeNewGeometry').outputs['Position']
    fog=noise(tree,point,.0056,.61,5.5,.47)
    dust=noise(tree,point,.39,.67,1.)
    dist=tree.nodes.new('ShaderNodeVectorMath')
    dist.operation='DISTANCE'
    tree.links.new(tree.nodes.new('ShaderNodeTexCoord').outputs['Generated'],dist.inputs[0])
    dist.inputs[1].default_value=(0,.49,.551)
    r=dist.outputs['Value']
    clouds=combine(tree,'MULTIPLY',fog,.65)
    clouds=combine(tree,'ADD',clouds,combine(tree,'MULTIPLY',dust,.14))
    clouds=combine(tree,'ADD',clouds,combine(tree,'MULTIPLY',r,-.94))
    clouds=combine(tree,'ADD',clouds,.471)
    colour=grade(tree,clouds,[
        (.165,(.004,.005,.008)),(.294,(.014,.02,.027)),(.495,(.066,.098,.108)),
        (.682,(.186,.243,.253)),(.89,(.297,.311,.294))])
    tree.links.new(colour,tree.nodes.get('Emission').inputs[0])
    return mat

def tarnish(mat):
    # A presentation finish only. Working on the locally appended materials
    # leaves all source art, gameplay colours and exported part IDs untouched.
    if mat.node_tree is None:return
    tree=mat.node_tree
    bsdf=tree.nodes.get('Principled BSDF')
    if not bsdf:return
    if mat.name.startswith('Lit '):
        bsdf.inputs['Emission Strength'].default_value=3.5
        return
    col=bsdf.inputs['Base Color'].default_value[:3]
    metal=bsdf.inputs['Metallic'].default_value>.4
    warm=col[0]>col[2]*1.18 and col[0]>.087
    point=tree.nodes.new('ShaderNodeNewGeometry').outputs['Position']
    mottle=noise(tree,point,.038,.63,4.,.28)
    pores=noise(tree,point,.292,.66,2.)
    dye=combine(tree,'ADD',combine(tree,'MULTIPLY',mottle,.79),combine(tree,'MULTIPLY',pores,.21))
    decay=(.032,.105,.097) if metal else tuple(v*f for v,f in zip(col,(.34,.142,.19) if warm else (.22,.21,.21)))
    mid=tuple(v*.84 for v in col)
    bright=tuple(v*1.28+.021 for v in col)
    colour=grade(tree,dye,[(.34,decay),(.548,mid),(.678,bright)])
    tree.links.new(colour,bsdf.inputs['Base Color'])
    bump=tree.nodes.new('ShaderNodeBump')
    bump.inputs['Distance'].default_value=1.39
    bump.inputs['Strength'].default_value=.49 if metal else .4
    tree.links.new(pores,bump.inputs['Height'])
    tree.links.new(bump.outputs[0],bsdf.inputs['Normal'])
    rough=combine(tree,'ADD',combine(tree,'MULTIPLY',dye,-.56),.695 if metal else .803)
    tree.links.new(rough,bsdf.inputs['Roughness'])
    if warm and not metal:
        bsdf.inputs['Coat Weight'].default_value=.19
        bsdf.inputs['Coat Roughness'].default_value=.34

def add(ob,material):
    bpy.context.scene.collection.objects.link(ob)
    ob.data.materials.append(material)
    ob.visible_shadow=False
    return ob

def rect(x,y,w,h,material,depth=-760):
    mesh=bpy.data.meshes.new(material.name)
    mesh.from_pydata([(depth,x+u*w/2,y+v*h/2) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))],[],[(0,1,2,3)])
    add(bpy.data.objects.new(material.name,mesh),material)

def aureole(cx,cy,number,metal,sparks,major):
    # Eroded gold leaf and pinpricks of light in the soot. Place the ink
    # on its own plane, well behind even the widest carriage silhouette.
    rng=Random(121*number+965)
    for gilded in (True,False):
        points=[]
        faces=[]
        def ruled(u,v,x,y,stroke):
            length=((x-u)**2+(y-v)**2)**.5
            vx,vy=(y-v)*stroke*.5/length,(u-x)*stroke*.5/length
            k=len(points)
            points.extend([(-672,cx+a,cy+b) for a,b in
               [(u+vx,v+vy),(x+vx,y+vy),(x-vx,y-vy),(u-vx,v-vy)]])
            faces.append((k,k+1,k+2,k+3))
        if gilded:
            radius=212 if major else 203
            for dr in (0,9):
                r=radius+dr
                for i in range(360):
                    if dr and (i//15)%2!=0: continue
                    if rng.random()<.074: continue
                    a,b=tau*i/360,tau*(i+1)/360
                    ruled(r*cos(a),r*sin(a),r*cos(b),r*sin(b),rng.uniform(.45,1.12))
            for i in range(72 if major else 36):
                a=tau*i/(72 if major else 36)
                r=radius+5
                edge=radius+(21 if i%3==0 else 13)
                ruled(r*cos(a),r*sin(a),edge*cos(a),edge*sin(a),1.32)
        else:
            for i in range(97 if major else 64):
                x=rng.uniform(-244,244)
                z=rng.uniform(-231,227)
                weight=rng.uniform(.36,1.54)
                ruled(x,z,x+weight*.9,z+weight*1.52,weight)
        obj=bpy.data.meshes.new('Remnants')
        obj.from_pydata(points,[],faces)
        add(bpy.data.objects.new('Remnants',obj),metal if gilded else sparks)

def label(string,x,y,height,material,tracking=1):
    text=bpy.data.curves.new(string,'FONT')
    text.body=string
    text.align_x='CENTER'
    text.align_y='CENTER'
    text.font=serif
    text.size=height
    text.space_character=tracking
    ob=add(bpy.data.objects.new(string,text),material)
    ob.rotation_euler=(radians(90),0,radians(90))
    ob.location=(550,x,y)

def light(position,color,energy,size):
    sun=bpy.data.lights.new('Portrait','SUN')
    ob=bpy.data.objects.new('Portrait',sun)
    bpy.context.scene.collection.objects.link(ob)
    sun.energy=energy
    sun.color=color
    sun.angle=radians(size)
    ob.rotation_euler=(-Vector(position)).to_track_quat('-Z','Y').to_euler()

def place(items,key,angle,width,height,cx,cy):
    pitch={'drowned':22,'crawler':19,'hearse':9,'choir':5,'widow':9}.get(key,4)
    rotation=Matrix.Rotation(radians(pitch),3,'Y')@Matrix.Rotation(radians(angle),3,'Z')
    verts=[rotation@v.co for o in items for v in o.data.vertices]
    lo=Vector(min(v[i] for v in verts) for i in range(3))
    hi=Vector(max(v[i] for v in verts) for i in range(3))
    scale=min(width/(hi.y-lo.y),height/(hi.z-lo.z))
    for ob in items:
        bpy.context.scene.collection.objects.link(ob)
        ob.location=Vector((0,cx,cy))-(hi+lo)*(.5*scale)
        ob.scale=(scale,)*3
        ob.rotation_euler=rotation.to_euler()

def sheet(name,cast):
    global serif
    columns=3 if name=='Cast' else 4
    H=148+641*(len(cast)//columns)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.engine='CYCLES'
    scene.cycles.device='CPU'
    scene.cycles.samples=4 if PROOF else 10
    scene.cycles.max_bounces=0
    scene.cycles.use_denoising=True
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_min_samples=2 if PROOF else 8
    scene.render.resolution_x=W
    scene.render.resolution_y=H
    scene.render.resolution_percentage=67 if PROOF else 100
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.world=bpy.data.worlds.new('Night')
    scene.world.color=(.055,.07,.083)
    bpy.ops.object.camera_add(location=(3300,0,0))
    cam=bpy.context.object
    scene.camera=cam
    cam.rotation_euler=(-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type='ORTHO'
    cam.data.ortho_scale=max(W,H)
    cam.data.clip_end=10000
    light((1,-1.15,1.66),(1,.702,.473),5.6,19)
    light((-1,.95,.52),(.41,.739,1),10.8,25)
    light((1,.36,-.08),(.655,.706,.915),.83,30)
    light((-.76,-.72,-.29),(1,.28,.089),2.1,27)
    serif=bpy.data.fonts.load('/System/Library/Fonts/Supplemental/Georgia.ttf')
    ivory=emitter('Ivory',(1.64,1.38,1.02))
    gold=emitter('Brass',(.98,.58,.24))
    trim=emitter('Lines',(.46,.25,.104))
    ink=emitter('Leather',(.005,.007,.014))
    fog=smoke()
    etching=emitter('Tarnished gold',(.215,.145,.077))
    sparks=emitter('Ash',(.56,.324,.19))
    rect(0,0,W,H,ink,-800)
    label('SAINT ORRA',-W/2+221,H/2-63,52,ivory,1.34)
    label('DRAMATIS PERSONAE' if name=='Cast' else 'ADVERSARIES',W/2-(250 if name=='Cast' else 188),H/2-62,32,gold,1.31)
    end=W/2-(500 if name=='Cast' else 378)
    rect((end-636)/2,H/2-63,end+636,1,trim)
    rect(0,-H/2+26,W-76,2,trim)
    models={key: [] for key,_,_,_ in cast}
    for source in (('cast',) if name=='Cast' else ('cast','chorus','lastcall','vigil')):
        with bpy.data.libraries.load(str(ART/(source+'.blend')),link=False) as (catalog,imports):
            imports.objects=[key for key in catalog.objects if key.partition('.')[0] in models]
        for ob in imports.objects:
            models[ob['asset']].append(ob)
    materials={m for items in models.values() for ob in items for m in ob.data.materials if m}
    for mat in materials:tarnish(mat)
    step=(W-64)/columns
    for i,(key,title,subtitle,angle) in enumerate(cast):
        cx=(i%columns-(columns-1)/2)*step
        cy=H/2-384-(i//columns)*641
        rect(cx,cy,step-9,531,fog)
        aureole(cx,cy+16,i,etching,sparks,name=='Cast')
        place(models[key],key,angle,step-29,489,cx,cy)
        label(title,cx,cy-(293 if subtitle else 306),43 if columns==3 else 39,ivory)
        if subtitle:
            label(subtitle,cx,cy-333,26,gold,1.075)
    scene.render.filepath=str(OUT/(name+'.png'))
    bpy.ops.render.render(write_still=True)

if __name__=='__main__':
    for filename,lineup in [('Cast',CAST),('Enemies',ENEMIES)]:
        if filename in args or not set(args).intersection({'Cast', 'Enemies'}):
            sheet(filename,lineup)

