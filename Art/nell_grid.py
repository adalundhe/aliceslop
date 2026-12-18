"""A diagnostic render of the evaluated facial rig in skull space.
The 5 mm grid is a reference chart on the bind skin, not an edge overlay.
Uses the existing face deformers, material drivers and normal map. No file save.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from nell_detail import coordinates,UV,BASE,SPAN
s=bpy.context.scene
body=s.objects['Nell · Performance']
face=s.objects['Nell | Face controls']
s.frame_set(1)
s.render.use_sequencer=False
s.render.use_persistent_data=True
s.render.resolution_x=s.render.resolution_y=600
s.render.resolution_percentage=100
s.render.use_border=False
s.render.threads_mode='FIXED'
s.render.threads=9
s.cycles.device='CPU'
s.cycles.use_denoising=False
s.cycles.samples=7
s.cycles.max_bounces=0
s.render.film_transparent=False
s.world=bpy.data.worlds.new('Grid · void')
s.world.color=(.008,.013,.02)
focus=face.matrix_world@Vector((.08,0,.018))
rotation=face.matrix_world.to_quaternion()
view=bpy.data.objects.new('Grid · fixed camera',bpy.data.cameras.new('Facial reference'))
s.collection.objects.link(view)
view.data.type='ORTHO';view.data.ortho_scale=.145
view.location=focus+rotation@Vector((.5,0,0))
view.rotation_euler=(rotation@Vector((-1,0,0)).to_track_quat('-Z','Y')).to_euler()
view.data.clip_start=.05
s.camera=view
s.timeline_markers.clear()
tilt=Path(bpy.data.filepath).stem=='Nell-Tilt'
station=Path(bpy.data.filepath).stem=='Nell-Station'
quiet=Path(bpy.data.filepath).stem=='Nell-Quiet' or tilt or station
strain='--strain' in sys.argv
wide='--wide' in sys.argv
profile='--profile' in sys.argv or wide
if profile:
    # Observe the whole chain from the same stationary point on both takes.
    s.render.resolution_x=540
    s.render.resolution_y=616
    s.cycles.samples=5
    s.world.color=(.046,.062,.073)
    focus=Vector((.045,-.008,1.471))
    view.data.ortho_scale=.366
    view.location=focus+rotation@Vector((.059,-.51,.061))
    view.rotation_euler=(focus-view.location).to_track_quat('-Z','Y').to_euler()

if wide:
    s.render.resolution_x=680
    s.render.resolution_y=760
    s.render.threads=6
    view.data.type='PERSP'
    view.data.lens=78
    focus=Vector((.014,-.020,1.348))
    view.location=focus+Vector((1.29,1.12,.135))
    view.rotation_euler=(focus-view.location).to_track_quat('-Z','Y').to_euler()

def shade(ob,tint,grid=False):
    mat=ob.data.materials[0]
    tree=mat.node_tree
    output=next(v for v in tree.nodes if v.type=='OUTPUT_MATERIAL')
    source=next((v for v in tree.nodes if v.type=='BSDF_PRINCIPLED'),None)
    def new(typ):return tree.nodes.new('ShaderNode'+typ)
    def set_socket(n,key,socket):
        if isinstance(socket,bpy.types.NodeSocket):tree.links.new(socket,n.inputs[key])
        else:n.inputs[key].default_value=socket
    def maths(op,a,b=0.):
        n=new('Math');n.operation=op
        set_socket(n,0,a);set_socket(n,1,b)
        return n.outputs[0]
    def mix(a,b,c):
        m=new('MixRGB')
        for i,x in enumerate([a,b,c]):set_socket(m,i,x)
        return m.outputs[0]
    normal=new('NewGeometry').outputs['Normal']
    if source and source.inputs['Normal'].is_linked:normal=source.inputs['Normal'].links[0].from_socket
    light=new('VectorMath');light.operation='DOT_PRODUCT'
    set_socket(light,0,normal)
    set_socket(light,1,(rotation@Vector((.56,-.55,.72))).normalized())
    strength=maths('ADD',.18,maths('MULTIPLY',1.22,maths('MAXIMUM',.0,light.outputs['Value'])))
    if wide:
        def dot(vec):
            d=new('VectorMath')
            d.operation='DOT_PRODUCT'
            set_socket(d,0,normal)
            set_socket(d,1,(rotation@Vector(vec)).normalized())
            return maths('MAXIMUM',d.outputs['Value'],0.)
        fill=maths('MULTIPLY',.17,dot((.42,.81,.11)))
        edge=maths('POWER',dot((-.60,.88,.3)),3.)
        strength=maths('ADD',maths('ADD',strength,fill),maths('MULTIPLY',1.17,edge))
    if grid and strain:
        attr=new('Attribute')
        attr.attribute_name='Nell local compression'
        def level(gain):
            return maths('MINIMUM',.91,maths('MAXIMUM',0.,maths('MULTIPLY',gain,attr.outputs['Fac'])))
        tint=mix(level(1.48),tint,(.97,.162,.038,1.))
        tint=mix(level(-1.48),tint,(.018,.327,.61,1.))
    if grid and not strain:
        if UV not in ob.data.uv_layers:
            _,p,_=coordinates(ob,face)
            uv=ob.data.uv_layers.new(name=UV,do_init=False)
            ix=np.empty(len(ob.data.loops),dtype='i')
            ob.data.loops.foreach_get('vertex_index',ix)
            chart=(p[:,1:]-[0.,BASE])/SPAN+[.5,0.]
            uv.data.foreach_set('uv',chart[ix].astype('f').ravel())
            ob.data.uv_layers.active=ob.data.uv_layers['Rest']
            ob.data.uv_layers['Rest'].active_render=True
        uv=new('UVMap');uv.uv_map=UV
        split=new('SeparateXYZ');set_socket(split,0,uv.outputs[0])
        def gridline(component):
            phase=maths('MULTIPLY',component,SPAN*np.pi/5.)
            dist=maths('ABSOLUTE',maths('SINE',phase))
            return maths('MAXIMUM',0.,maths('SUBTRACT',1.,maths('MULTIPLY',dist,6.)))
        ink=maths('MAXIMUM',gridline(split.outputs[0]),gridline(split.outputs[1]))
        tint=mix(ink,tint,(.015,.029,.049,1.))
    if ob.name=='head · Cornea':
        base=source.inputs['Base Color']
        if base.is_linked:tint=mix(.19,base.links[0].from_socket,(.13,.16,.19,1.))
    em=new('Emission')
    set_socket(em,'Color',tint);set_socket(em,'Strength',strength)
    set_socket(output,'Surface',em.outputs[0])

seen=set()
for ob in s.objects:
    if ob==view:continue
    if profile:
        if wide and quiet and (ob.name.startswith(('skirt · ','head · Chestnut','head · Moonstone','head · Patinated')) or ob.name=='Nell · Free fibres'):
            for slot in ob.material_slots:
                mat=slot.material
                if mat in seen:continue
                seen.add(mat)
                if ob.name=='Nell · Free fibres':
                    nodes=mat.node_tree.nodes
                    em=nodes.new('ShaderNodeEmission')
                    em.inputs[0].default_value=(.029,.019,.018,1.)
                    mat.node_tree.links.new(em.outputs[0],nodes['Material Output'].inputs['Surface'])
                else:
                    tone=(.069,.046,.04,1.) if 'Chestnut' in ob.name else (.248,.193,.159,1.)
                    shade(ob,tone)
            continue
        if ob.type in ('EMPTY','ARMATURE'):continue
        if ob.type!='MESH' or not ob.name.startswith(('body · ','head · ','armL · ','armR · ')) or ob.name.startswith(('head · Chestnut','head · Moonstone','head · Patinated')):
            ob.hide_render=True
            continue
        mat=ob.data.materials[0]
        if mat not in seen:
            seen.add(mat)
            tone=(.70,.59,.51,1.) if ob.name.startswith('head · ') else (.22,.27,.34,1.)
            if wide:
                tone={'Jacquard':(.138,.168,.207,1.),'Wine silk':(.247,.228,.238,1.),
                      'Cotton lawn':(.52,.45,.36,1.),'Patinated brass':(.41,.325,.205,1.),
                      'Kid leather':(.105,.096,.092,1.),'Skin':(.545,.466,.382,1.)}.get(ob.name.split(' · ')[1],tone)
            shade(ob,tone)
        continue
    if not ob.name.startswith('head · ') and ob.name!='Nell · Tongue':
        if ob.type not in ('EMPTY','ARMATURE'):ob.hide_render=True
        continue
    name=ob.name.split(' · ')[1]
    if name not in ('Vermilion','Complexion','Skin','Chestnut','Cornea','Tongue'):
        ob.hide_render=True;continue
    for mod in ob.modifiers:
        if getattr(mod,'object',None)==body:mod.show_render=False
    if name in ('Complexion','Vermilion'):
        shade(ob,(.53,.63,.70,1.) if name=='Complexion' else (.40,.45,.52,1.),True)
    else:
        shade(ob,{'Skin':(.51,.53,.52,1.),'Cornea':(.31,.36,.39,1.),
                  'Chestnut':(.029,.039,.052,1.),'Tongue':(.17,.14,.15,1.)}[name])
out=ART.parent/'AliceSlop/Saved/NellDetail'
s.render.filepath=str(out/'grid')
if profile:
    out=ART.parent/('AliceSlop/Saved/NellQuiet' if quiet else 'AliceSlop/Saved/NellArc')
    s.render.filepath=str(out/('before' if Path(bpy.data.filepath).stem=='Nell-Detail' else 'after'))
if wide:s.render.filepath=str(out/'support')
if strain:
    out=ART.parent/('AliceSlop/Saved/NellQuiet' if quiet else 'AliceSlop/Saved/NellArc')
    s.render.filepath=str(out/'strain')
    s.render.threads=5
    s.cycles.samples=5
    view.data.ortho_scale=.139
    view.location=focus+rotation@Vector((.5,0,-.001))

if tilt or station:
    out=ART.parent/'AliceSlop/Saved'/('NellStation' if station else 'NellTilt')
    s.render.filepath=str(out/Path(s.render.filepath).name)

if '--test' in sys.argv:
    s.frame_set(107)
    s.render.filepath=str(out/'test.png')
    bpy.ops.render.render(write_still=True)
else:
    bpy.ops.render.render(animation=True)
