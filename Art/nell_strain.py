"""Use the deformed surface to drive fine relief and light response.
The stored scalar is area, so rigid head or camera motion cannot change it.
"""
import bpy
import numpy as np

REFERENCE='Nell resting area'
FIELD='Nell local compression'


def strain_nodes():
    tree=bpy.data.node_groups.new('Nell · Local skin strain','GeometryNodeTree')
    for direction in ('INPUT','OUTPUT'):
        tree.interface.new_socket(name='Geometry',in_out=direction,socket_type='NodeSocketGeometry')
    def node(kind,label,x,y):
        n=tree.nodes.new(kind)
        n.name=n.label=label
        n.location=(x,y)
        return n
    link=tree.links.new
    g=node('NodeGroupInput','Skinned surface',-960,200)
    out=node('NodeGroupOutput','Responsive surface',830,200)
    before=node('GeometryNodeInputNamedAttribute','Face area at rest',-960,-185)
    before.data_type='FLOAT'
    before.inputs['Name'].default_value=REFERENCE
    after=node('GeometryNodeInputMeshFaceArea','Deformed area',-960,5)
    ratio=node('ShaderNodeMath','Local area ratio',-730,-10)
    ratio.operation='DIVIDE'
    link(after.outputs[0],ratio.inputs[0])
    link(before.outputs['Attribute'],ratio.inputs[1])
    clip=node('ShaderNodeMapRange','Bound the strain',-515,-10)
    clip.clamp=True
    for i,v in enumerate((.76,1.24,1.,-1.)):
        clip.inputs[i+1].default_value=v
    link(ratio.outputs[0],clip.inputs[0])
    face=node('GeometryNodeFieldOnDomain','Evaluate per triangle',-280,-10)
    face.data_type='FLOAT'
    face.domain='FACE'
    link(clip.outputs[0],face.inputs['Value'])
    smooth=node('GeometryNodeBlurAttribute','Share across adjacent skin',-55,-10)
    smooth.data_type='FLOAT'
    smooth.inputs['Iterations'].default_value=3
    link(face.outputs['Value'],smooth.inputs['Value'])
    save=node('GeometryNodeStoreNamedAttribute','Bind response to vertices',410,200)
    save.data_type='FLOAT'
    save.domain='POINT'
    save.inputs['Name'].default_value=FIELD
    link(g.outputs[0],save.inputs['Geometry'])
    link(smooth.outputs['Value'],save.inputs['Value'])
    link(save.outputs['Geometry'],out.inputs[0])
    return tree


def install(s):
    s.frame_set(1)
    group=strain_nodes()
    for name in ('Complexion','Vermilion'):
        is_lip=name=='Vermilion'
        ob=s.objects['head · '+name]
        mesh=ob.data
        deformed=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        assert len(mesh.polygons)==len(deformed.polygons)
        areas=np.empty(len(deformed.polygons),dtype='f')
        deformed.polygons.foreach_get('area',areas)
        mesh.attributes.new(REFERENCE,'FLOAT','FACE').data.foreach_set('value',areas)
        mod=ob.modifiers.new('Nell · Surface response','NODES')
        mod.node_group=group
        tree=mesh.materials[0].node_tree
        bs=tree.nodes['Principled BSDF']
        normal=tree.nodes['Normal Map']
        attr=tree.nodes.new('ShaderNodeAttribute')
        attr.name=attr.label='Compression after posing'
        attr.location=(-2020,1790)
        attr.attribute_name=FIELD
        def adapt(destination,base,gain,label,x,y):
            factor=tree.nodes.new('ShaderNodeMath')
            factor.operation='MULTIPLY_ADD'
            factor.label=label
            factor.location=(x,y)
            tree.links.new(attr.outputs['Fac'],factor.inputs[0])
            factor.inputs[1].default_value=gain
            factor.inputs[2].default_value=base
            res=tree.nodes.new('ShaderNodeMath')
            res.operation='MULTIPLY'
            res.location=(x+210,y)
            res.label=label+' gain'
            tree.links.new(destination.links[0].from_socket,res.inputs[0])
            tree.links.new(factor.outputs[0],res.inputs[1])
            tree.links.new(res.outputs[0],destination)
        adapt(normal.inputs['Strength'],.77 if is_lip else .95,.42 if is_lip else .21,'Fine folds',-1480,1720)
        adapt(bs.inputs['Roughness'],1.01 if is_lip else .96,.115 if is_lip else .066,'Surface spread',-951,1790)
        adapt(bs.inputs['Specular IOR Level'],.97,-.046,'Skin glints',-448,1800)
        if is_lip:
            bs.inputs['Coat Weight'].default_value=.115
            bs.inputs['Coat Roughness'].default_value=.29
            tree.links.new(normal.outputs[0],bs.inputs['Coat Normal'])
        else:
            # A thin surface film follows the *deformed*, bumpy skin.
            # The existing oil and pore fields modulate the width of its lobe.
            film=tree.nodes.new('ShaderNodeMath')
            film.operation='MULTIPLY_ADD'
            film.use_clamp=True
            film.location=(90,1520)
            film.label='Break up surface sheen'
            tree.links.new(bs.inputs['Roughness'].links[0].from_socket,film.inputs[0])
            film.inputs[1].default_value=-.37
            film.inputs[2].default_value=.213
            tree.links.new(film.outputs[0],bs.inputs['Coat Weight'])
            tree.links.new(bs.inputs['Normal'].links[0].from_socket,bs.inputs['Coat Normal'])
            bs.inputs['Coat IOR'].default_value=1.39
            bs.inputs['Coat Roughness'].default_value=.23
    bpy.context.view_layer.update()
