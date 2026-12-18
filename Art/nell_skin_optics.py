"""Shared optical response of Nell's Complexion and Vermilion materials.

Run this file in a clean background Blender instance. The generated library
is editable in Blender. No source shot or local material edit is overwritten.
"""
from pathlib import Path
import random
import sys

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_shader_math import Graph

SHADER = ART.parent / 'AliceSlop/Shaders/Private/NellSkinOptics.ush'


LOBES = (.54, 1., .76)


def interface(vermilion):
    shared = ['SourceWidth', 'SourceLevel', 'ChartWeight', 'ProfileOpacity']
    if vermilion:
        g = Graph('NellVermilionFilm', shared + ['WetMargin', 'RainLevel'])
        width, level, chart, opacity, margin, rain = g.inputs
        margin = .76 * margin
        base = (width - .037) * (1.08 - .285 * margin) + .037
        coat = .86 * (.252 - .151 * margin) + .044
        weight = .66 * (.52 * (.115 + .34 * rain) + .54 * margin)
        ior = 1.35
    else:
        g = Graph('NellComplexionFilm', shared + [
            'Cheek', 'SkinFilm', 'Moisture', 'Sediment', 'ToneFilm', 'FilmGain'])
        width, level, chart, opacity, cheek, oil, water, dust, tone, gain = g.inputs
        support = (width - .085) / .89
        base = .89 * (support * (1. - .217 * oil) + .35 * dust) + .085
        coat = .74 * (.097 + .174 * (1. - oil)) + .137
        weight = .43 * (g.clamp(.213 - .37 * support) + .88 * oil) * (1. - dust) * gain * tone
        ior = 1.45 - .117 * water

    reflection = (ior - 1.) / (ior + 1.)
    wet = g.clamp(weight * chart) * reflection * reflection
    dry = 2. * (.47 / 2.47)**2 * level * (1. - wet) * (1. - wet)
    def peak(f0, roughness):
        r = g.clamp(roughness, .02, 1.)
        slope = r * r
        return f0 / (slope * slope)
    top = peak(wet, coat)
    total = g.max(1.e-6, top + peak(dry, base))
    separation = g.clamp((opacity - .10) * 10.)
    narrow = g.mix(1., LOBES[0], separation)
    broad = g.mix(1., LOBES[1], separation)
    # Burley profile with 24% of the energy in the narrow lobe. Invert
    # the GGX peak so the two surfaces conserve normal reflectance.
    compensation = peak(1.-LOBES[2], narrow) + peak(LOBES[2], broad)
    rough = g.sqrt(g.sqrt(compensation * (dry + wet) / total))
    if not vermilion:
        rough = rough * (1. - .31 * cheek * g.sqrt(g.clamp(oil)))
    g.output('Roughness', g.clamp(rough))
    g.output('Specular', g.clamp((dry + wet) / .08))
    g.output('CoatShare', top / total)
    return g


def freckles():
    g = Graph('NellFreckleCoverage', ['RestDensity','EdgeDensity','FreckleStrength'])
    rest, edge, strength = g.inputs
    # Both samples contain the same physical marks. Restore a little of
    # their central absorption only where the footprint resolves them.
    # Tiny marks average to their integrated pigment with distance.
    centre = g.smooth(.046, .31, edge)
    value = g.mix(rest, edge, .92) * (1. + .16 * centre)
    g.output('Coverage', g.clamp(strength * value))
    return g


def diffusion():
    g = Graph('NellSkinDiffusion', ['Source', 'Sediment', 'Freckle', 'Compression', 'Fold'])
    source, dust, freckle, compression, fold = g.inputs
    # Confine the change to the deposited melanin. Restoration is gradual
    # in the transition and fades as the sampled core becomes subpixel.
    local = 1. - .76 * g.smooth(.012, .292, freckle)
    scatter = source * (1. - .075 * dust) * local * (1. - .23 * compression)
    g.output('Scatter', g.min(scatter, g.max(.12, scatter * (1. - fold))))
    return g


def lid_fold():
    """Warm upper fold on the skin, independent of the globe and tear film.

    Distances from the live upper tarsal rim in the skull frame. The
    outer makeup stays on Rest while the exposed fold changes with the
    surface. A closed lid is taut, retaining the authored Night pigment.
    """
    g = Graph('NellLidFold', ['Orbit', 'AboveMm', 'DescentMm', 'ApertureMm'])
    mask, height, down, aperture = g.inputs
    exposed = g.smooth(.45,2.85,down)*g.smooth(2.3,7.6,aperture)
    roll = g.smooth(2.25,6.,height)*(1.-g.smooth(9.6,15.8,height))
    depth = g.clamp(mask*1.14)*roll*exposed
    for key, absorption in zip(('Warm','Green','Cool'),(.59,.68,.71)):
        g.output(key,1.-absorption*depth)
    return g


def response():
    """Map an existing dry surface to the fitted Rest chart.

    Motion is supplied by the local posed/rest area ratio. It is a proxy
    for stretch, so this response is scalar. It cannot resolve shear.
    """
    g = Graph('NellTissueResponse', ['SourceWidth', 'WidthField', 'ChartWeight',
              'Compression', 'Extension', 'Vermilion', 'WetMargin'])
    base, field, weight, press, pull, lip, wet = g.inputs
    field = (field - 128./255.) / .485
    width = base + field*(.086-.038*lip) + .017*press - .012*pull
    g.output('Width', g.mix(base, g.clamp(width, .145, .825), weight))
    # Compression gathers relief, extension reduces the finest returns.
    # The inner pad becomes smoother as film occupies narrow recesses.
    g.output('Relief', weight*(1.+.31*press-.52*pull)*(1.-.28*lip*wet))
    return g


def complexion():
    g = Graph('NellTissueColour', ['WarmField', 'ChartWeight', 'Compression', 'Vermilion'])
    field, weight, press, lip = g.inputs
    warmth = (field - 128./255.) / .485
    amount = weight*(warmth*(1.+.19*lip)-.17*press)
    for channel, response in zip(('Red','Green','Blue'), (.102,-.054,-.065)):
        g.output(channel, 1.+response*amount)
    return g


def micro_normal():
    """Return positive V for Blender. Both input maps are top down."""
    g = Graph('NellTissueNormal', ['RestU', 'RestV', 'SlopeU', 'SlopeV',
                                   'ChartWeight', 'Relief', 'Vermilion'])
    u, v, du, dv, weight, response, lip = g.inputs
    scale = .92*(.95-.18*lip)
    fine = (.105/.485)*response
    x = scale*((2.*u-1.)*weight + fine*(du-128./255.))
    y = scale*((1.-2.*v)*weight - fine*(dv-128./255.))
    # The Blender Normal Map node and Metal's localNormal each normalize
    # once, after these slopes reach the local basis.
    for channel, value in zip(('Red','Green'), (x,y)):
        g.output(channel, .5+.5*value)
    return g


def attenuation():
    # The companion and the Rest chart describe exactly the same spots.
    # Retain the original, softer perimeter in the face. Keep the old
    # response for the finger strips and pass all distinct marks through.
    g = Graph('NellFacialFreckle', ['Coverage', 'RestDensity', 'FreckleStrength'])
    coverage, rest, strength = g.inputs
    g.output('Density', g.mix(coverage, strength*rest, .43))
    return g


def library_graphs():
    return (interface(False), interface(True), diffusion(), freckles(), lid_fold(),
            response(), complexion(), micro_normal(), attenuation())


def source():
    graphs = library_graphs()
    return ('#pragma once\n// Generated by Art/nell_skin_optics.py\n' +
            '\n'.join(g.hlsl() for g in graphs))


def example(film, diffuse, marks, fold, tissue, tint, normal, perimeter, lip):
    import bpy
    mat = bpy.data.materials.new('Nell · '+ ('Vermilion' if lip else 'Complexion')+' · film calibration')
    mat.use_nodes = True
    tree = mat.node_tree
    bsdf = tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = (.31,.081,.072,1.) if lip else (.51,.247,.172,1.)
    bsdf.inputs['IOR'].default_value = 1.5
    def place(group, x, values):
        n = tree.nodes.new('ShaderNodeGroup')
        n.node_tree, n.location, n.width = group, (x, 60), 230
        for key, val in values.items():
            n.inputs[key].default_value = val
        return n
    settings = dict(SourceWidth=.43, SourceLevel=.45, ChartWeight=1., ProfileOpacity=.6)
    if lip:
        settings.update(WetMargin=.72, RainLevel=0.)
    else:
        settings.update(Cheek=.55, SkinFilm=.46, Moisture=0., Sediment=0., ToneFilm=1., FilmGain=1.)
    f = place(film, -350, settings)
    # Sample the packed dry Rest maps independently of the actor's scene
    # state. The swatches expose compression/extension as editable inputs.
    uv = tree.nodes.new('ShaderNodeUVMap')
    uv.uv_map = 'Rest'
    uv.location = (-2850, -750)

    def sample(filename, x, y, colour=False):
        tex = tree.nodes.new('ShaderNodeTexImage')
        tex.location = (x, y)
        image = bpy.data.images.load(str(ART/'Surfaces'/(filename+'.png')),check_existing=True)
        image.colorspace_settings.name = 'sRGB' if colour else 'Non-Color'
        if not colour:
            image.alpha_mode = 'CHANNEL_PACKED'
        if not image.packed_file:
            image.pack()
        tex.image = image
        tree.links.new(uv.outputs['UV'], tex.inputs['Vector'])
        split = tree.nodes.new('ShaderNodeSeparateColor')
        split.location = (x+315,y)
        tree.links.new(tex.outputs['Color'],split.inputs['Color'])
        return tex, split

    def scale(socket, value, x, y):
        node = tree.nodes.new('ShaderNodeMath')
        node.operation = 'MULTIPLY'
        node.location = (x, y)
        node.inputs[1].default_value = value
        tree.links.new(socket, node.inputs[0])
        return node.outputs[0]

    def combine(node, x, y, channels):
        rgb = tree.nodes.new('ShaderNodeCombineXYZ')
        rgb.location = (x, y)
        rgb.inputs[2].default_value = 1.
        for i, key in enumerate(channels):
            tree.links.new(node.outputs[key], rgb.inputs[i])
        return rgb.outputs[0]

    micro, encoded = sample('NellMicrorelief',-2490,-930)
    _, base = sample('NellWindowResponse',-2490,-1260)
    _, pores = sample('NellWindowRelief',-2490,-1590)
    film_map, oil = sample('NellWindowFilm',-2490,-1920)
    src, _ = sample('NellPigment',-2490,1590,True)
    _, paint = sample('NellDetail',-2490,1220)
    colour = src.outputs['Color']
    for index,(port,strength,tone) in enumerate((
            ('Green',.30,(.552,.181,.138,1.)),('Blue',.74,(.323,.063,.067,1.)))):
        layer = tree.nodes.new('ShaderNodeMixRGB')
        layer.location = (-1630+315*index, 1560)
        tree.links.new(scale(paint.outputs[port],strength,-1930,1400-225*index),layer.inputs[0])
        tree.links.new(colour,layer.inputs[1])
        layer.inputs[2].default_value = tone
        colour = layer.outputs[0]

    defaults = dict(ChartWeight=1., Vermilion=float(lip))
    surface = place(tissue,-1750,defaults)
    surface.location.y = -1110
    tree.links.new(base.outputs['Red'],surface.inputs['SourceWidth'])
    tree.links.new(micro.outputs['Alpha'],surface.inputs['WidthField'])
    tree.links.new(surface.outputs['Width'],f.inputs['SourceWidth'])
    tree.links.new(scale(base.outputs['Blue'],.97,-1430,-1630),f.inputs['SourceLevel'])
    if lip:
        tree.links.new(film_map.outputs['Alpha'],surface.inputs['WetMargin'])
        tree.links.new(film_map.outputs['Alpha'],f.inputs['WetMargin'])
    else:
        tree.links.new(scale(oil.outputs['Red'],.54*.60,-1430,-1930),f.inputs['SkinFilm'])

    warm = place(tint,-1740,defaults)
    warm.location.y = -540
    tree.links.new(encoded.outputs['Blue'],warm.inputs['WarmField'])
    slopes = place(normal,-1060,defaults)
    slopes.location.y = -1150
    for name, fields in (('Rest',pores),('Slope',encoded)):
        for axis, channel in zip(('U','V'),('Red','Green')):
            tree.links.new(fields.outputs[channel],slopes.inputs[name+axis])
    tree.links.new(surface.outputs['Relief'],slopes.inputs['Relief'])
    nm = tree.nodes.new('ShaderNodeNormalMap')
    nm.location = (-490,-1110)
    nm.uv_map = 'Rest'
    tree.links.new(combine(slopes,-780,-1140,('Red','Green')),nm.inputs['Color'])
    tree.links.new(nm.outputs['Normal'],bsdf.inputs['Normal'])
    tree.links.new(nm.outputs['Normal'],bsdf.inputs['Coat Normal'])
    toned = tree.nodes.new('ShaderNodeMixRGB')
    toned.location = (-960,1470)
    toned.blend_type = 'MULTIPLY'
    toned.inputs[0].default_value = 1.
    tree.links.new(colour, toned.inputs[1])
    tree.links.new(combine(warm,-1280,-540,('Red','Green','Blue')), toned.inputs[2])
    if not lip:
        d = place(diffuse, -650, dict(Source=.6))
        m = place(marks, -950, dict(FreckleStrength=.765))
        _, defined = sample('NellFreckle',-1660,-40)
        tree.links.new(paint.outputs['Red'],m.inputs['RestDensity'])
        tree.links.new(defined.outputs['Red'],m.inputs['EdgeDensity'])
        density = place(perimeter,-680,dict(FreckleStrength=.765))
        density.location.y = 370
        tree.links.new(m.outputs['Coverage'],density.inputs['Coverage'])
        tree.links.new(paint.outputs['Red'],density.inputs['RestDensity'])
        tree.links.new(density.outputs['Density'],d.inputs['Freckle'])
        tree.links.new(base.outputs['Green'],d.inputs['Source'])
        pigment = tree.nodes.new('ShaderNodeMixRGB')
        pigment.location = (-315,380)
        pigment.blend_type = 'MULTIPLY'
        tree.links.new(toned.outputs[0], pigment.inputs[1])
        pigment.inputs[2].default_value = (.48,.31,.26,1.)
        tree.links.new(density.outputs['Density'], pigment.inputs[0])
        # Exercise the real orbital chart in a lowered-gaze calibration.
        _, split = sample('NellOrbit',-1660,680)
        lid = place(fold,-950,dict(AboveMm=7.2,DescentMm=3.1,ApertureMm=8.4))
        lid.location.y = 680
        tree.links.new(split.outputs['Green'],lid.inputs['Orbit'])
        absorb = tree.nodes.new('ShaderNodeCombineXYZ')
        absorb.location = (-650,670)
        for i, key in enumerate(('Warm','Green','Cool')):
            tree.links.new(lid.outputs[key], absorb.inputs[i])
        tinted = tree.nodes.new('ShaderNodeMixRGB')
        tinted.location = (-80,580)
        tinted.blend_type = 'MULTIPLY'
        tinted.inputs[0].default_value = 1.
        tree.links.new(pigment.outputs[0], tinted.inputs[1])
        tree.links.new(absorb.outputs[0], tinted.inputs[2])
        tree.links.new(tinted.outputs[0], bsdf.inputs['Base Color'])
        tree.links.new(d.outputs['Scatter'], f.inputs['ProfileOpacity'])
        tree.links.new(d.outputs['Scatter'], bsdf.inputs['Subsurface Weight'])
    else:
        tree.links.new(toned.outputs[0],bsdf.inputs['Base Color'])
        tree.links.new(base.outputs['Green'],bsdf.inputs['Subsurface Weight'])
        tree.links.new(base.outputs['Green'],f.inputs['ProfileOpacity'])
    # This calibration surface models the profile-equivalent lobe. The
    # native Night material retains its own physical coat and SSS.
    tree.links.new(f.outputs['Roughness'], bsdf.inputs['Roughness'])
    tree.links.new(f.outputs['Specular'], bsdf.inputs['Specular IOR Level'])
    return mat


def cases_for(graphs):
    rng = random.Random(371)
    cases = []
    for g in graphs:
        n = len(g.inputs)
        rows = [(v,) * n for v in (0., .1, .2, .5, .9, 1.)]
        rows += [tuple(rng.random() for _ in range(n)) for _ in range(128)]
        if g.name == 'NellLidFold':
            rows.extend((mask,h,travel,gap) for mask in (0.,.7,1.)
                        for h in (0.,4.,8.,12.,18.) for travel in (0.,1.6,4.)
                        for gap in (0.,5.,9.))
        if g.name == 'NellTissueResponse':
            rows.extend((.43,w,a,c,e,l,m) for w in (0.,128./255.,1.) for a in (0.,.31,1.)
                        for c,e in ((0.,0.),(1.,0.),(0.,1.)) for l,m in ((0.,0.),(1.,0.),(1.,1.)))
        cases.append((g, rows))
    return cases


def build():
    import bpy
    from nell_shader_math import verify_graphs, reject_osl
    graphs = library_graphs()
    groups = [g.blender() for g in graphs]
    SHADER.parent.mkdir(parents=True,exist_ok=True)
    SHADER.write_text(source())
    verify_graphs(cases_for(graphs), SHADER)
    library = set(groups)
    for i in (0,1):
        mat = example(groups[i], *groups[2:], i)
        reject_osl(mat)
        library.add(mat)
    bpy.data.libraries.write(str(ART / 'Nell-Skin-Optics.blend'), library, fake_user=True, compress=True)


if __name__ == '__main__':
    build()
