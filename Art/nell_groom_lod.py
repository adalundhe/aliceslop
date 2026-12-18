"""Filter highlight widths using the projected size of Nell's hair.
Native Cycles nodes and simple drivers. Simulation and collision stay in metres.
"""
from pathlib import Path
import sys
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_rain import FREE
SCALE='Projected groom scale'
ROOT='Nell · Feathered roots'


def surfaces(s):
    return [bpy.data.materials['Chestnut'],*s.objects[FREE].data.materials]


def install(s):
    for material in surfaces(s):
        graph=material.node_tree
        if graph.nodes.get(SCALE):continue
        bs=next(n for n in graph.nodes if n.type=='BSDF_PRINCIPLED')
        frame=graph.nodes.new('NodeFrame')
        frame.label='Hair · filter by image footprint'
        frame.location=bs.location.x-1860,bs.location.y+990
        def node(kind,label,col,row):
            n=graph.nodes.new('ShaderNode'+kind)
            n.label=label
            n.parent=frame
            n.location=col*236,-row*238
            return n
        def put(pin,v):
            if isinstance(v,bpy.types.NodeSocket):graph.links.new(v,pin)
            else:pin.default_value=v
        def calc(op,label,x,y,col,row):
            n=node('Math',label,col,row)
            n.operation=op
            put(n.inputs[0],x)
            put(n.inputs[1],y)
            return n.outputs[0]
        f=node('Value','Pixels per mm at one metre',0,0)
        f.name=SCALE
        d=f.outputs[0].driver_add('default_value').driver
        d.type='SCRIPTED'
        # Reference the active camera through the scene so changing shots
        # does not leave the portrait lens driving the gameplay camera.
        for name,path in [('fl','camera.data.lens'),('sw','camera.data.sensor_width'),
                          ('w','render.resolution_x'),('h','render.resolution_y')]:
            var=d.variables.new()
            var.name=name
            var.type='SINGLE_PROP'
            var.targets[0].id_type='SCENE'
            var.targets[0].id=s
            var.targets[0].data_path=path
        # Native delivery size. The oversampling pass only changes percentage.
        d.expression='max(w,h)*fl/(1000*sw)'
        depth=node('CameraData','View depth in metres',0,1).outputs['View Z Depth']
        scale=calc('DIVIDE','Projected px per mm',f.outputs[0],depth,1,0)
        fading=node('MapRange','Wide to close · smooth transition',2,0)
        fading.interpolation_type='SMOOTHERSTEP'
        fading.clamp=True
        for sock,v in zip(fading.inputs,[scale,.5,2.6,1.,0.]):put(sock,v)
        far=fading.outputs[0]
        # Broaden unresolved glints. Preserve the rain input, base pigment,
        # individual paths, occlusion and silhouette at all distances.
        fly=material.name!='Chestnut'
        for j,(name,gain) in enumerate([('Roughness',.105 if fly else .061),
                                        ('Coat Roughness',.184 if fly else .119),
                                        ('Coat Weight',-.52 if fly else -.23)]):
            inlet=bs.inputs[name]
            original=inlet.links[0].from_socket if inlet.is_linked else inlet.default_value
            change=calc('MULTIPLY',name+' response',gain,far,3,j)
            if name=='Coat Weight':
                keep=calc('ADD','Retained coat',1.,change,4,j)
                val=calc('MULTIPLY','Filtered '+name,original,keep,5,j)
            else:val=calc('ADD','Filtered '+name,original,change,5,j)
            put(inlet,val)
    import nell_fibre_finish, nell_fibre_surface
    nell_fibre_finish.install(s,surfaces(s))
    nell_fibre_surface.install(s)
    bpy.context.view_layer.update()

