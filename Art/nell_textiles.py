"""Nell's fabric response in Cycles. Install on either Detail scene."""
from typing import NamedTuple

import numpy as np


class Cloth(NamedTuple):
    roughness: tuple
    anisotropy: tuple
    sheen: tuple
    tint: tuple
    sheen_roughness: float
    diffuse_roughness: float
    specular: float
    thread_scale: tuple
    brocade_strength: float
    thread_depth: float


# Paired values run from a smooth woven float to the duller ground.
FABRICS = {
    'Wine silk': Cloth((.325, .470), (.68, .42), (.145, .092), (.83, .43, .47),
                       .32, .10, .36, (360., 42., 1.), .24, .00016),
    'Jacquard': Cloth((.409, .625), (.44, .17), (.19, .135), (.51, .56, .74),
                      .50, .29, .41, (196., 71., 1.), .43, .00032),
    'Cotton lawn': Cloth((.569, .735), (.14, .065), (.114, .083), (.91, .76, .56),
                         .62, .42, .29, (263., 209., 1.), .24, .00015),
}
LACE = 'Standing lace'


def _lace_mask(mesh):
    # The placket ends at 1.3995 m. The two flounces and the picot threads
    # start at 1.4081 m. Mark them once in bind pose, before the body rig.
    points = np.empty((len(mesh.vertices), 3), 'f')
    mesh.vertices.foreach_get('co', points.ravel())
    mask = points[:, 2] > 1.404
    if mask.all() or not mask.any():
        raise ValueError('Missing placket or lace in the cotton mesh')
    attr = mesh.attributes.get(LACE) or mesh.attributes.new(LACE, 'FLOAT', 'POINT')
    attr.data.foreach_set('value', mask.astype('f'))
    mesh.update()


def _finish(mat, cloth):
    tree = mat.node_tree
    nodes, link = tree.nodes, tree.links.new
    bs = nodes['Principled BSDF']
    output = nodes['Material Output']
    cotton = mat.name == 'Cotton lawn'

    def node(kind, label, x, y, existing=None):
        n = nodes.get(existing) if existing else None
        if n is None:
            n = nodes.new('ShaderNode' + kind)
            n.name = label
        n.location = (x, y)
        n.label = label
        return n

    def remap(source, limits, values, label, x, y, existing=None):
        n = node('MapRange', label, x, y, existing)
        n.clamp = True
        for socket, v in zip(('From Min', 'From Max', 'To Min', 'To Max'), (*limits, *values)):
            n.inputs[socket].default_value = v
        link(source, n.inputs['Value'])
        return n.outputs[0]

    # Use the cut pattern for the thread grain and tangent. Object space
    # slides under armature deformation. The U direction crosses the warp.
    uv = node('UVMap', 'Pattern in rest pose', -1820, -133)
    uv.uv_map = 'Rest'
    for name in ('Image Texture', 'Image Texture.001'):
        link(uv.outputs[0], nodes[name].inputs['Vector'])
    scale = node('VectorMath', 'Thread spacing', -1510, -921)
    scale.operation = 'MULTIPLY'
    scale.inputs[1].default_value = cloth.thread_scale
    link(uv.outputs[0], scale.inputs[0])
    noise = node('TexNoise', 'Thread variation', -1270, -908, 'Noise Texture')
    noise.inputs['Scale'].default_value = 1.
    noise.inputs['Roughness'].default_value = .46
    noise.inputs['Detail'].default_value = 1.15
    link(scale.outputs[0], noise.inputs['Vector'])
    coord = nodes.get('Texture Coordinate')
    if coord and not any(sock.is_linked for sock in coord.outputs):
        nodes.remove(coord)

    # Keep the authored dye and brocade relief. Use the actual woven motif in
    # the packed roughness channel to vary the specular and fibre lobes together.
    weave = nodes['Map Range'].outputs[0]
    grain = node('Math', 'Ground and floats', -910, -864)
    grain.operation = 'MULTIPLY_ADD'
    link(noise.outputs[0], grain.inputs[0])
    grain.inputs[1].default_value = .46
    link(weave, grain.inputs[2])
    for socket, limits, y, old in (
        ('Roughness', cloth.roughness, -617, 'Map Range.001'),
        ('Anisotropic', cloth.anisotropy, -937, None),
        ('Sheen Weight', cloth.sheen, -1257, None),
    ):
        value = remap(grain.outputs[0], (.8, 1.76), limits, socket, -470, y, old)
        link(value, bs.inputs[socket])

    tangent = node('Tangent', 'Warp direction', -214, -645)
    tangent.direction_type = 'UV_MAP'
    tangent.uv_map = 'Rest'
    link(tangent.outputs[0], bs.inputs['Tangent'])
    bs.inputs['Anisotropic Rotation'].default_value = .25
    bs.inputs['Diffuse Roughness'].default_value = cloth.diffuse_roughness
    bs.inputs['Specular IOR Level'].default_value = cloth.specular
    bs.inputs['Sheen Roughness'].default_value = cloth.sheen_roughness
    bs.inputs['Sheen Tint'].default_value = (*cloth.tint, 1.)

    bump = nodes['Bump']
    bump.inputs['Strength'].default_value = cloth.brocade_strength
    fine = node('Bump', 'Fine yarn', -177, -265, 'Bump.001')
    fine.inputs['Distance'].default_value = cloth.thread_depth
    fine.inputs['Strength'].default_value = .185
    fine.inputs['Filter Width'].default_value = .72
    link(noise.outputs[0], fine.inputs['Height'])
    link(bump.outputs[0], fine.inputs['Normal'])
    link(fine.outputs[0], bs.inputs['Normal'])
    output.location = (1130, 380)
    if cotton:
        # The open loops are real geometry. Only the gathered collar passes
        # soft backlight. Mix scattering lobes so it keeps its full silhouette.
        lace = node('Attribute', LACE, 310, 899)
        lace.attribute_name = LACE
        weight = remap(lace.outputs['Factor'], (0., 1.), (0., .115),
                       'Light through the flounce', 573, 920)
        scatter = node('BsdfTranslucent', 'Lace fibres', 572, 282)
        link(bs.inputs['Base Color'].links[0].from_socket, scatter.inputs['Color'])
        link(fine.outputs[0], scatter.inputs['Normal'])
        mix = node('MixShader', 'Collar and placket', 850, 382)
        link(weight, mix.inputs[0])
        link(bs.outputs[0], mix.inputs[1])
        link(scatter.outputs[0], mix.inputs[2])
        link(mix.outputs[0], output.inputs['Surface'])


def install(scene):
    """Use only the costume materials. No changes to lighting or silhouette."""
    _lace_mask(scene.objects['body · Cotton lawn'].data)
    for name, cloth in FABRICS.items():
        mat = scene.objects['body · ' + name].active_material
        if 'Pattern in rest pose' not in mat.node_tree.nodes:
            _finish(mat, cloth)
