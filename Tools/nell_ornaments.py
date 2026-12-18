"""Night hardware, kid leather and inner mouth, built by materials.py."""


from pathlib import Path
import re
import runpy


SHADER = Path(__file__).resolve().parents[1]/'AliceSlop/Shaders/Private/NellOrnaments.ush'
INCLUDE = '/Project/Private/'+SHADER.name
ENTRY = {
    'Leather slope and polish': ('NellLeatherFinish', 'Parameters, Luma, RestXY, RestZ, PosedCm'),
    'Patina slope and polish': ('NellPatinaFinish', 'Parameters, Luma, RestXY, RestZ, PosedCm'),
    'Kid leather wetting and contact dust': (
        'NellLeatherWeather', 'RestXY, RestZ, SoakLevel, Region, Steps, BootStep, Grime'),
    'Oral enamel and canthus tone': ('NellOralTone', 'AtlasUV, Pigment, Detail'),
    'Oral relief': ('NellOralNormal', 'AtlasUV, Detail'),
    'Oral substrate': ('NellOralSubstrate', 'AtlasUV, Response, BaseWidth'),
    'Oral film and tear lake': ('NellOralFilm', 'AtlasUV, Response, Pigment, Film'),
    'Oral film roughness': ('NellOralFilmWidth', 'AtlasUV, Response'),
}


def binding(label):
    name, args = ENTRY[label]
    source = SHADER.read_text()
    declaration = re.search(r'^float[23]? '+re.escape(name)+r'\(([^)]*)\)\s*\{', source, re.MULTILINE)
    if not declaration or '#pragma once' not in source:
        raise ValueError(f'{SHADER} missing {name}')
    if ', '.join(pin.split()[-1] for pin in declaration.group(1).split(',')) != args:
        raise ValueError(f'{SHADER} mismatched inputs for {name}')
    return f'return {name}({args});'


def verify(expression):
    label = expression.get_editor_property('description')
    if (list(expression.get_editor_property('include_file_paths')) != [INCLUDE] or
            expression.get_editor_property('code').strip() != binding(label)):
        raise ValueError('Incorrect ornament shader call on '+label)


def wire(expression):
    expression.set_editor_property('include_file_paths', [INCLUDE])
    expression.set_editor_property('code', binding(expression.get_editor_property('description')))
    verify(expression)


def rebuild(u, metal_scan, hide_scan):
    mel = u.MaterialEditingLibrary
    lib = u.EditorAssetLibrary
    tools = u.AssetToolsHelpers.get_asset_tools()
    for name in ('M_NellBrass', 'M_NellStone', 'M_NellLeather', 'M_NellMouth'):
        path = '/Game/Orra/' + name
        brass = name == 'M_NellBrass'
        leather = name == 'M_NellLeather'
        mouth = name == 'M_NellMouth'
        mat = (lib.load_asset(path) if lib.does_asset_exist(path) else
               tools.create_asset(name, '/Game/Orra', u.Material, u.MaterialFactoryNew()))
        mel.delete_all_material_expressions(mat)
        mat.set_editor_property('two_sided', True)
        mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_CLEAR_COAT)

        def node(cls, x, y):
            return mel.create_material_expression(mat, getattr(u, 'MaterialExpression'+cls), x, y)

        def parameter(key, value, x, y):
            result = node('ScalarParameter', x, y)
            result.set_editor_property('parameter_name', key)
            result.set_editor_property('default_value', value)
            return result

        def vector(key, rgba, x, y):
            result = node('VectorParameter', x, y)
            result.set_editor_property('parameter_name', key)
            result.set_editor_property('default_value', u.LinearColor(*rgba))
            return result

        def output(src, prop):
            assert mel.connect_material_property(src, '', getattr(u.MaterialProperty, 'MP_'+prop)), prop

        def link(src, dst, inlet='', channel=''):
            assert mel.connect_material_expressions(src, channel, dst, inlet), inlet

        def product(a, b, x, y):
            result = node('Multiply', x, y)
            link(a, result, 'A')
            link(b, result, 'B')
            return result

        def chart(index, y):
            result = node('TextureCoordinate', -2230, y)
            result.set_editor_property('coordinate_index', index)
            return result

        # OrraSurface preserves the original Pigment bytes in these sections.
        tint = vector('Tint', (1., 1., 1., 1.), -1330, -1200)
        color = product(node('VertexColor', -1330, -950), tint, -1030, -1080)
        if brass or leather:
            # Art/nell_studio.dye(7, 8) uses scan luminance both for dye
            # and as the first bump under the object-space grain.
            tex = node('TextureSample', -1950, -650)
            tex.set_editor_property('texture', hide_scan if leather else metal_scan)
            tex.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_COLOR)
            link(chart(0, -650), tex, 'UVs')
            weights = node('Constant3Vector', -1900, -280)
            weights.set_editor_property('constant', u.LinearColor(.2126, .7152, .0722, 1.))
            lum = node('DotProduct', -1500, -585)
            link(tex, lum, 'A')
            link(weights, lum, 'B')
            dye = node('LinearInterpolate', -860, -530)
            white = node('Constant', -1120, -795)
            white.set_editor_property('r', 1.)
            link(white, dye, 'A')
            finish = 'Leather' if leather else 'Patina'
            gain = parameter(finish+'Gain', 11. if leather else 3.9, -1490, -365)
            link(product(lum, gain, -1140, -540), dye, 'B')
            link(parameter(finish+'Blend', .42, -1160, -280), dye, 'Alpha')
            color = product(color, dye, -510, -730)
            field = node('Custom', -1310, 350)
            field.set_editor_property('description', finish+' slope and polish')
            field.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
            rest_xy, rest_z = chart(2, 160), chart(3, 360)
            for key, src in [('Luma', lum), ('RestXY', rest_xy), ('RestZ', rest_z),
                             ('PosedCm', node('WorldPosition', -2180, 630))]:
                mel.add_custom_input(field, key)
                link(src, field, key)
            wire(field)

            def channels(source, names, x, y):
                mask = node('ComponentMask', x, y)
                for ch in 'rgba':
                    mask.set_editor_property(ch, ch in names)
                link(source, mask)
                return mask
            slope = node('AppendVector', -710, 390)
            link(channels(field, 'rg', -960, 390), slope, 'A')
            link(white, slope, 'B')
            normal = node('Normalize', -490, 390)
            link(slope, normal)
            output(normal, 'NORMAL')
            roughness = channels(field, 'b', -960, 640)
            if leather:
                # UV1.y indexes the regional water balance. In particular
                # the fourth difference carries boot water, even if the
                # torso has dried. Keep dust separate from the water coat.
                steps = vector('MoistureSteps', (0., 0., 0., 0.), -2230, 1150)
                exposure = vector('YardExposure', (0., 0., 0., 0.), -2230, 1390)
                weather = node('Custom', -1670, 1090)
                weather.set_editor_property('description', 'Kid leather wetting and contact dust')
                weather.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT2)
                for key, src, channel in [('RestXY', rest_xy, ''), ('RestZ', rest_z, ''),
                                          ('SoakLevel', parameter('Soak', 0., -2230, 1620), ''),
                                          ('Region', chart(1, 930), ''), ('Steps', steps, ''),
                                          ('BootStep', steps, 'A'), ('Grime', exposure, 'B')]:
                    mel.add_custom_input(weather, key)
                    link(src, weather, key, channel)
                wire(weather)
                wet = channels(weather, 'r', -1240, 1150)
                dust = channels(weather, 'g', -1240, 1360)
                dusty = node('LinearInterpolate', -245, -670)
                soil = node('Constant3Vector', -640, -415)
                soil.set_editor_property('constant', u.LinearColor(.075, .064, .056, 1.))
                link(color, dusty, 'A')
                link(soil, dusty, 'B')
                link(product(dust, parameter('DustTint', .13, -985, 1680), -711, 1510), dusty, 'Alpha')
                color = dusty
                grit = node('Add', -420, 663)
                link(roughness, grit, 'A')
                link(product(dust, parameter('DustRoughness', .116, -979, 920), -720, 827), grit, 'B')
                roughness = grit
                output(product(parameter('CoatWeight', .43, -948, 1130), wet, -513, 1125), 'CUSTOM_DATA0')
                output(parameter('CoatWidth', .25, -421, 1340), 'CUSTOM_DATA1')
            output(roughness, 'ROUGHNESS')
        elif mouth:
            runpy.run_path(str(Path(__file__).with_name('nell_motion_material.py')))['bind'](
                u, mat, 'NellMouth', node, link, output, mel, None)
            # NP01 head · Skin also contains the two inner eye corners.
            # Their own coated islands are separate from the dental rows.
            # UV3 remains reserved for previous-frame deformation.
            uv = chart(2, -1670)

            def atlas(label, y):
                texture = lib.load_asset('/Game/Orra/Scans/'+label)
                assert texture, label
                tex = node('TextureSample', -1810, y)
                tex.set_editor_property('texture', texture)
                tex.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
                link(uv, tex, 'UVs')
                return tex

            def mapped(label, size, inputs, y):
                h = node('Custom', -760, y)
                h.set_editor_property('description', label)
                h.set_editor_property('output_type', getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT'+str(size)))
                for pin, value in [('AtlasUV', uv), *inputs]:
                    mel.add_custom_input(h, pin)
                    link(value, h, pin)
                wire(h)
                return h

            field = atlas('NellOralResponse', -430)
            relief = atlas('NellOralRelief', 230)
            dye = color
            color = mapped('Oral enamel and canthus tone', 3, [('Pigment', dye), ('Detail', relief)], -1550)
            output(mapped('Oral relief', 3, [('Detail', relief)], -1200), 'NORMAL')
            output(mapped('Oral substrate', 1, [('Response', field),
                          ('BaseWidth', parameter('MouthRoughness', .52, -1310, 315))], -790), 'ROUGHNESS')
            # LabialShadow updates pigment as the lips part. The canthi
            # have an independent coating even when the mouth closes.
            output(mapped('Oral film and tear lake', 1, [('Response', field), ('Pigment', dye),
                          ('Film', parameter('OralFilm', .76, -1320, 747))], 598), 'CUSTOM_DATA0')
            output(mapped('Oral film roughness', 1, [('Response', field)], 1032), 'CUSTOM_DATA1')
        else:
            output(parameter('StoneRoughness', .17, -420, 200), 'ROUGHNESS')
        output(color, 'BASE_COLOR')
        metal = .82 if brass else 0. if leather or mouth else .18
        output(parameter('MetalFraction', metal, -410, -390), 'METALLIC')
        output(parameter('DielectricLevel', .5, -410, -170), 'SPECULAR')
        if not (leather or mouth):
            output(parameter('CoatWeight', .16 if brass else .69, -410, 850), 'CUSTOM_DATA0')
            output(parameter('CoatWidth', .11, -410, 1030), 'CUSTOM_DATA1')
        assert lib.save_loaded_asset(mat, False), path
        u.log('ORRA_CREATED '+path)
