"""Keep the animated facial features when native curves replace the solid groom."""
import bpy
import numpy as np

from nell_lock_guides import _sections


SOURCES = ('head · Chestnut', 'head · Chestnut.001')
OUTPUTS = ('Nell · Brows and lashes', 'Nell · Crown remainder')
MASK = 'Nell · Non-groom vertex'


def _remainder(scene, source, name):
    mesh = source.data
    rest = np.empty((len(mesh.vertices), 3), 'f')
    mesh.shape_keys.key_blocks[0].data.foreach_get('co', rest.ravel())
    sections, _, _ = _sections(mesh, rest)
    if not sections:
        raise ValueError(f'No groom surface found on {source.name}')
    keep = np.ones(len(rest), dtype=bool)
    for ids, sides, _ in sections:
        if sides > 3:
            keep[ids] = False
    attr = mesh.attributes.get(MASK) or mesh.attributes.new(MASK, 'BOOLEAN', 'POINT')
    attr.data.foreach_set('value', keep)
    mesh.update()

    # Keep the source topology intact for strand bindings that address it by index.
    obj = bpy.data.objects.new(name, bpy.data.meshes.new(name))
    scene.collection.objects.link(obj)
    for material in mesh.materials:
        obj.data.materials.append(material)
    tree = bpy.data.node_groups.new(name, 'GeometryNodeTree')
    for io in ('INPUT', 'OUTPUT'):
        tree.interface.new_socket(name='Geometry', in_out=io, socket_type='NodeSocketGeometry')
    ref = tree.nodes.new('GeometryNodeObjectInfo')
    ref.location = (-500, 200)
    ref.transform_space = 'RELATIVE'
    ref.inputs['Object'].default_value = source
    mask = tree.nodes.new('GeometryNodeInputNamedAttribute')
    mask.location = (-500, -100)
    mask.data_type = 'BOOLEAN'
    mask.inputs['Name'].default_value = MASK
    separate = tree.nodes.new('GeometryNodeSeparateGeometry')
    separate.location = (-200, 200)
    separate.domain = 'POINT'
    out = tree.nodes.new('NodeGroupOutput')
    out.location = (50, 200)
    tree.links.new(ref.outputs['Geometry'], separate.inputs['Geometry'])
    tree.links.new(mask.outputs['Attribute'], separate.inputs['Selection'])
    tree.links.new(separate.outputs['Selection'], out.inputs['Geometry'])
    obj.modifiers.new(name, 'NODES').node_group = tree
    return obj


def isolate(scene):
    """Hide solid locks but preserve facial features and triangular filaments.

    The crown retains individual hairs. The other output also carries lashes and brows.
    Object Info still reads the complete deformed source for the curve groom.
    """
    sources = [scene.objects[name] for name in SOURCES]
    outputs = []
    for source, name in zip(sources, OUTPUTS):
        obj = scene.objects.get(name)
        if obj is None:
            obj = _remainder(scene, source, name)
        outputs.append(obj)
    for source in sources:
        source.hide_render = True
        source.hide_viewport = True
    bpy.context.view_layer.update()
    return tuple(outputs)
