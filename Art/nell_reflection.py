"""Separate the iris pigment from reflections on Nell's two moving eyes.

Call install(scene) once on Detail or its live rig. All shading then runs
in native nodes. Lamp selection, visibility and lid shadows belong to the
renderer. No hooks, new light sources, edits to the atlas or view drivers.
"""
import numpy as np

from nell_fixation import PUPILS


RETURN = 'Iris · clean fibres'
MASK = 'Iris · remove studio reflection'


def _sample_coordinates(mesh):
    # Rest is also used for fixation. Leave both that UV and the actual
    # geometry (including the existing corneal dome) in their bind pose.
    uv = np.empty((len(mesh.loops), 2), 'f')
    mesh.uv_layers['Rest'].data.foreach_get('uv', uv.ravel())
    pixel = uv * (1254., -1254.) + (0., 1254.)
    centres = np.where(pixel[:, :1] < 627., PUPILS['.R'], PUPILS['.L'])
    x, y = (pixel - centres).T

    # Only replace the cool rectangular studio glint above each pupil.
    # Read iris fibres at the same radius on the clean lower meridian.
    # Keep the pupil diameter, radial colour changes and outer limbus.
    def fade(t):
        s = np.clip(t, 0., 1.)
        return s*s*(3.-2.*s)

    mask = fade((17.-abs(x))/7.) * fade((7.-y)/6.) * fade((23.+y)/7.)
    angle = .29 + .81*np.arctan2(abs(y), x)
    r = np.hypot(x, y)
    clean = centres + np.column_stack((-r*np.cos(angle), r*np.sin(angle)))
    lookup = (clean - (0., 1254.)) / (1254., -1254.)
    layer = mesh.uv_layers.get(RETURN) or mesh.uv_layers.new(name=RETURN)
    layer.data.foreach_set('uv', lookup.astype('f').ravel())
    mesh.uv_layers.active = mesh.uv_layers['Rest']
    mesh.uv_layers['Rest'].active_render = True
    attr = mesh.attributes.get(MASK) or mesh.attributes.new(MASK, 'FLOAT', 'CORNER')
    attr.data.foreach_set('value', mask.astype('f'))
    mesh.update()


def install(scene):
    mesh = scene.objects['head · Cornea'].data
    material = mesh.materials[0]
    tree = material.node_tree
    nodes = tree.nodes
    if nodes.get(RETURN):
        return material
    surface = nodes['Principled BSDF']
    base = surface.inputs['Base Color'].links[0].from_node
    atlas = base.inputs[2].links[0].from_node
    iris_mask = base.inputs[0].links[0].from_socket
    if tuple(atlas.image.size) != (1254, 1254):
        raise ValueError('Expected NellComplexion atlas at original scale')
    _sample_coordinates(mesh)

    def add(kind, label, x, y):
        node = nodes.new('ShaderNode' + kind)
        node.name = node.label = label
        node.location = x, y
        return node

    wire = tree.links.new
    surface.location = 120, 320
    nodes['Material Output'].location = 490, 320
    base.location = -180, 320
    iris_mask.node.location = -740, 390
    atlas.location = -990, 110
    source = add('UVMap', 'Original gaze coordinates', -1240, 110)
    source.uv_map = 'Rest'
    wire(source.outputs[0], atlas.inputs['Vector'])
    remap = add('UVMap', RETURN, -1240, -240)
    remap.uv_map = RETURN
    colour = add('TexImage', 'Return sample · same radius', -990, -240)
    colour.image = atlas.image
    colour.interpolation = atlas.interpolation
    wire(remap.outputs[0], colour.inputs['Vector'])
    patch = add('Attribute', MASK, -745, -280)
    patch.attribute_name = MASK
    pigment = add('MixRGB', 'Iris without fixed glint', -465, 95)
    wire(patch.outputs['Fac'], pigment.inputs[0])
    wire(atlas.outputs['Color'], pigment.inputs[1])
    wire(colour.outputs['Color'], pigment.inputs[2])
    wire(pigment.outputs[0], base.inputs[2])

    # A broad underlying response plus one tight, dielectric tear film.
    # Both use the globe's curved normals. Soften the highlight at the
    # conjunctiva rather than painting a second dot into the sclera.
    for name, value in [('IOR', 1.395), ('Roughness', .235),
                        ('Specular IOR Level', .29), ('Coat IOR', 1.376),
                        ('Coat Weight', 1.)]:
        surface.inputs[name].default_value = value
    film = add('MapRange', 'Moisture · sclera to cornea', -180, -165)
    film.inputs['To Min'].default_value = .127
    film.inputs['To Max'].default_value = .055
    wire(iris_mask, film.inputs['Value'])
    wire(film.outputs[0], surface.inputs['Coat Roughness'])
    return material
