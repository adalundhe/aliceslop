"""Surface response for Nell's Night portraits. All scales in the bind chart are millimetres."""
import bpy
import numpy as np
from nell_admission_fit import coordinates
from nell_rain import FACE, drive

GROUP = 'Nell · Skin response'
BIND = 'Dermal coordinates'
REGIONS = 'Dermal zones'
WEIGHTS = {'Warmth': .91, 'Flush': .65, 'Surface relief': 1.36, 'Film': 1.44, 'Scatter': 1.16}
TIPS = {
    'Warmth': 'Warm undertone shared along the skin and lip boundary.',
    'Flush': 'Variation over the cheeks, nose, lids and mouth.',
    'Surface relief': 'Middle scale relief of the skin. Leaves the lip furrows independent.',
    'Film': 'Amount of broken surface film over the oil and retained water maps.',
    'Scatter': 'Strength of subsurface scattering on face and lips.',
}


def controls(scene):
    owner = scene.objects['Nell · Exposure']
    for key, default in WEIGHTS.items():
        if key not in owner:
            owner[key] = default
            owner.id_properties_ui(key).update(min=0., max=2., default=default, description=TIPS[key])
    for name in ('Complexion', 'Vermilion'):
        tree = bpy.data.materials[name].node_tree
        node = tree.nodes[GROUP]
        paths = {fc.data_path for fc in tree.animation_data.drivers} if tree.animation_data else set()
        for key in WEIGHTS:
            pin = node.inputs[key]
            if name == 'Vermilion' and key in ('Film', 'Surface relief'):
                pin.hide = True
            elif pin.path_from_id('default_value') not in paths:
                drive(owner, 'default_value', pin, key)
    owner.update_tag()
    bpy.context.view_layer.update()


def map_regions(scene, ob):
    _, mm, _ = coordinates(ob, scene.objects[FACE])
    x, y, z = mm.T
    w = np.abs(y)
    front = np.clip((x-11.)/32., 0., 1.)

    def oval(centre, height, rx, rz, slope=0.):
        return front*np.exp(-((w-centre)/rx)**2-((z-height-slope*(w-centre))/rz)**2)

    cheeks = oval(36, 1554, 22, 18, .24)
    lids = oval(31, 1581, 18, 9, .10)
    nose = oval(0, 1549, 13, 10)
    bridge = oval(0, 1568, 10, 24)
    chin = oval(0, 1501, 21, 11)
    forehead = oval(0, 1610, 36, 20)
    mouth = oval(0, 1522, 25, 11)
    flush = .69*cheeks+.63*nose+.16*bridge+.23*lids+.22*chin+.31*mouth
    relief = (.54+.31*cheeks+.27*nose+.14*chin-.43*lids-.32*mouth)
    dry = .31+.44*cheeks+.20*chin-.21*bridge-.21*nose-.12*forehead-.19*lids
    zones = np.clip(np.column_stack((flush, relief, dry)), 0., 1.)
    for name, field in [(BIND, mm-[0., 0., 1550.]), (REGIONS, zones)]:
        attr = ob.data.attributes.get(name) or ob.data.attributes.new(name, 'FLOAT_VECTOR', 'POINT')
        attr.data.foreach_set('vector', np.ascontiguousarray(field, dtype='f').ravel())
    ob.data.update()


def group():
    tree = bpy.data.node_groups.new(GROUP, 'ShaderNodeTree')
    io = tree.interface
    for key in WEIGHTS:
        socket = io.new_socket(name=key, in_out='INPUT', socket_type='NodeSocketFloat')
        socket.default_value, socket.min_value, socket.max_value = WEIGHTS[key], 0., 2.
    channels = {'Base Color':'Color', 'Roughness':'Float', 'Specular IOR Level':'Float',
                'Coat Weight':'Float', 'Subsurface Weight':'Float', 'Normal':'Vector',
                'Coat Normal':'Vector'}
    for key, kind in channels.items():
        for side in ('INPUT','OUTPUT'):
            io.new_socket(name=key, in_out=side, socket_type='NodeSocket'+kind)
    rows = {}

    def node(kind, column, label, height=175):
        n = tree.nodes.new(kind)
        n.label = label
        n.location = (column*250, -rows.get(column, 0))
        rows[column] = rows.get(column, 0)+height
        n.width = 198
        return n

    def put(pin, value):
        if isinstance(value, bpy.types.NodeSocket):
            tree.links.new(value, pin)
        else:
            pin.default_value = value

    def math(op, a, b, col, name='', bias=None, clamp=False):
        n = node('ShaderNodeMath', col, name, 215)
        n.operation, n.use_clamp = op, clamp
        put(n.inputs[0], a)
        put(n.inputs[1], b)
        if bias is not None:
            put(n.inputs[2], bias)
        return n.outputs[0]

    def remap(a, k, offset, col, name='', clamp=False):
        return math('MULTIPLY_ADD', a, k, col, name, offset, clamp)

    def mul(a, b, col, name=''):
        return math('MULTIPLY', a, b, col, name)

    def tint(colour, weight, ratio, col, name):
        n = node('ShaderNodeMixRGB', col, name, 240)
        n.blend_type = 'MULTIPLY'
        for i, value in enumerate((weight, colour, (*ratio, 1.))):
            put(n.inputs[i], value)
        return n.outputs[0]

    def attr(key):
        a = node('ShaderNodeAttribute', 0, key, 240)
        a.attribute_name = key
        return a.outputs['Vector']

    ins = node('NodeGroupInput', 0, 'Incoming maps', 370).outputs
    out = node('NodeGroupOutput', 9, 'Epidermis').inputs
    rest = attr(BIND)
    zones = node('ShaderNodeSeparateXYZ', 1, 'Perfusion, relief, dryness')
    put(zones.inputs[0], attr(REGIONS))
    blood, grain, dry = zones.outputs

    def pattern(spacing, name):
        n = node('ShaderNodeTexNoise', 1, name, 425)
        put(n.inputs['Vector'], rest)
        n.inputs['Scale'].default_value = 1./spacing
        n.inputs['Detail'].default_value = 1.7
        n.inputs['Roughness'].default_value = .57
        n.inputs['Distortion'].default_value = .15
        return n.outputs['Fac']

    mottling = pattern(8.3, 'Fine colour transitions')
    islands = pattern(2.6, 'Patchy moisture')
    ridge = pattern(1./1.36, 'Break up reflected light')

    # Change hue separately from the existing melanin, freckles and soot.
    tint_weight = remap(mottling, .68, .29, 2, 'Warm undertone')
    base = tint(ins['Base Color'], mul(tint_weight, ins['Warmth'], 3), (1.175,1.058,.942), 4, 'Warm skin')
    flow = remap(islands, 1.24, .31, 2, 'Capillary variation')
    local = mul(mul(blood, flow, 3), ins['Flush'], 4)
    put(out['Base Color'], tint(base, local, (1.205,.829,.78), 5, 'Local flush'))
    scatter = remap(ins['Subsurface Weight'], 1.28, .16, 4, 'Dermal scatter')
    put(out['Subsurface Weight'], mul(ins['Scatter'], scatter, 5))

    # Preserve the previous rain, soot, sebum and compression fields as inputs.
    coverage = remap(islands, 3.63, -1.40, 2, 'Intermittent film', True)
    coat = mul(ins['Coat Weight'], remap(coverage, .87, .09, 3), 4)
    put(out['Coat Weight'], mul(coat, ins['Film'], 5))
    spread = remap(dry, .112, -.036, 2, 'Dry patches')
    micro = remap(islands, .28, -.14, 3, 'Local spread')
    rough = math('ADD', ins['Roughness'], math('ADD', spread, micro, 4), 5, clamp=True)
    put(out['Roughness'], rough)
    level = remap(dry, -.25, 1.18, 3, 'Oil distribution')
    put(out['Specular IOR Level'], mul(ins['Specular IOR Level'], level, 4))
    amount = mul(grain, ins['Surface relief'], 6)
    for channel, depth in [('Normal', .00013965), ('Coat Normal', .0000567)]:
        bump = node('ShaderNodeBump', 7, channel+' over existing grain', 310)
        put(bump.inputs['Strength'], amount)
        put(bump.inputs['Distance'], depth)
        put(bump.inputs['Height'], ridge)
        put(bump.inputs['Normal'], ins[channel])
        put(out[channel], bump.outputs[0])
    return tree, channels


def wire(scene, material, tree, channels):
    t = bpy.data.materials[material].node_tree
    if GROUP in t.nodes:
        return t.nodes[GROUP]
    map_regions(scene, scene.objects['head · '+material])
    bs = t.nodes['Principled BSDF']
    n = t.nodes.new('ShaderNodeGroup')
    n.name = n.label = GROUP
    n.node_tree = tree
    n.width = 240
    n.location = bs.location.x-315, bs.location.y+560
    for key in channels:
        # Continue the skin hue and scatter across the shared edge. The
        # inner lip has its own wet margin, furrows and strain response.
        if material == 'Vermilion' and key not in ('Base Color', 'Subsurface Weight'):
            continue
        pin = bs.inputs[key]
        t.links.new(pin.links[0].from_socket, n.inputs[key])
        t.links.new(n.outputs[key], pin)
    bs.subsurface_method = 'RANDOM_WALK_SKIN'
    bs.inputs['Subsurface Scale'].default_value = .00146
    bs.inputs['Subsurface Radius'].default_value = (1., .36, .19)
    bs.inputs['IOR'].default_value = 1.47
    bs.inputs['Diffuse Roughness'].default_value = .18
    if material == 'Complexion':
        bs.inputs['Sheen Weight'].default_value = .018
        bs.inputs['Sheen Roughness'].default_value = .54
        bs.inputs['Sheen Tint'].default_value = (.87,.51,.34,1.)
        next(v for v in t.nodes if v.label=='Soot').inputs[2].default_value = (.40,.34,.33,1.)
    # Keep the original spot layout. Reduce the contrast of its darkest marks.
    next(v for v in t.nodes if v.label=='Freckles').inputs[1].default_value = .765
    return n


def apply(scene):
    nodes = bpy.data.materials['Complexion'].node_tree.nodes
    if GROUP in nodes:
        controls(scene)
        return nodes[GROUP]
    tree, channels = group()
    n = wire(scene, 'Complexion', tree, channels)
    wire(scene, 'Vermilion', tree, channels)
    controls(scene)
    return n

