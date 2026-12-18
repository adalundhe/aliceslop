#!/usr/bin/env python3
"""Verify actual Yard draw sections and the saved material graphs that feed them.

Tools/check-nell-materials.sh --graphs-only     Read assets in a UE commandlet
Tools/check-nell-materials.sh                   Graphs plus default capture logs
python3 Tools/check-nell-materials.py --labels Hands Walk     Capture logs only
python3 Tools/check-nell-materials.py --widths --labels Listening Strands
python3 Tools/check-nell-materials.py --dash
python3 Tools/check-nell-materials.py --self-test

The graph inspection follows each connected pin upstream. A disconnected node,
a texture in some other output, or an unused default parameter cannot satisfy
that requirement. Runtime checks cover sampled visible sections, not pixels.
"""
import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path
import re
import sys
import runpy

GAME = Path(__file__).resolve().parents[1] / 'AliceSlop'
DEFAULT = ('Listening', 'Hands', 'Strands')
LENGTH = dict(Listening=720, Performance=1200, Strands=300, Hands=420, Walk=720)
# Stable identities from OrraSurface. The groom replaces Tress in slot 16.
# The second hand has a separate dynamic instance (Total + HandSkin).
PAINT = dict(Lace=57, NellBrass=74, NellStone=84, Tongue=-1, NellLeather=73, NellMouth=75, Wool=11, Silk=12, Cotton=13, NellFace=14,
             Lip=15, YardHair=16, Eye=17, HandSkin=19, Nail=20, Glove=21)
# Triangle coverage of the authored sections. NH01 replaces only the hand part
# of each arm. The final knuckle tessellation is deliberately larger than NH01.
PARTS = {
    'head': dict(Tongue=3472, NellFace=188586, Lip=135346, Eye=29568, NellMouth=6398, NellBrass=3958, NellStone=2596),
    'body': dict(Lace=20244, Cotton=14838, Silk=28444, Wool=18812, NellBrass=13218, NellLeather=1968, NellStone=432),
    'sword': dict(NellLeather=76, NellBrass=10218, NellStone=1296),
    'skirt': dict(Silk=125298, Wool=64464, Cotton=18228, NellBrass=7852, NellStone=424),
    'armL': dict(Wool=18796, Silk=3984, NellBrass=13584, NellLeather=8708, Glove=137320, HandSkin=173064, Nail=2880),
    'armR': dict(Wool=18796, Silk=3984, NellBrass=18436, NellLeather=7960, Glove=137320, HandSkin=170414, Nail=2880),
    'legL': dict(NellLeather=14382, Cotton=2144, NellBrass=1384, Wool=642),
    'legR': dict(NellLeather=14382, Cotton=2144, NellBrass=1384, Wool=642),
}
# These attribute streams are addressed by a fixed Blender vertex order.
# An unchanged index count would not catch welding texture seams at import.
CHART_POINTS = {
    'body': dict(NellBrass=15536, NellStone=331, NellLeather=2147),
    'sword': dict(NellBrass=10562, NellStone=880, NellLeather=88),
    'legL': dict(NellBrass=1991, NellLeather=13352),
    'legR': dict(NellBrass=1991, NellLeather=13346),
    'skirt': dict(NellBrass=10040, NellStone=351),
    'head': dict(Tongue=1738, NellFace=95735, Lip=68793, Eye=23647, NellMouth=4242),
    'armL': dict(HandSkin=93504, Glove=71255, Nail=1615, Wool=21718),
    'armR': dict(HandSkin=92133, Glove=71255, Nail=1615, Wool=21718),
}
# A symbol without a prefix is a material parameter, a texture, a UV channel
# or an expression class. A suffix such as .G is a required source output.
WINDOW = 'Custom NellWindowResponse.R NellWindowResponse.B UV1 VertexColor.A Soak YardExposure'
FACIAL_FILM = WINDOW+' UV0 NellWindowTone.A NellWindowFilm.R NellWindowFilm.G SurfaceOil CoalSmoke Film'
LIP_FILM = WINDOW+' NellWindowFilm.A'
FACE = dict(
    BASE_COLOR='NellPigment NellDetail.R NellFreckle.R NellDetail.G NellDetail.B NellWindowTone '
               'BlushStrength LipStrength FreckleStrength BlushTint LipTint WindowTone CoalSmoke UV1 YardExposure',
    NORMAL='NellWindowRelief ReliefStrength WorldPosition '+FACIAL_FILM,
    ROUGHNESS=FACIAL_FILM,
    SPECULAR=FACIAL_FILM,
    OPACITY='NellWindowResponse.G')
CLOTH = dict(BASE_COLOR='Cloth_diff DotProduct Cloth_arm.G UV0 UV2 Soak YardExposure',
             NORMAL='Cloth_arm.G Custom WorldPosition UV0 UV2 MoistureSteps',
             ROUGHNESS='Cloth_arm.G Custom UV0 UV2 MoistureSteps YardExposure',
             SUBSURFACE_COLOR='Constant3Vector', CUSTOM_DATA0='Cloth_arm.G Custom UV0 UV2')
DIRECTIONAL = {**{k:v for k,v in CLOTH.items() if k not in ('SUBSURFACE_COLOR','CUSTOM_DATA0')},
               'TANGENT':'Custom UV0 UV2 WorldPosition', 'ANISOTROPY':'Cloth_arm.G Custom UV0 UV2',
               'BASE_COLOR':CLOTH['BASE_COLOR']+' Custom CameraVectorWS'}
GRAPHS = {
    'Tongue': dict(BASE_COLOR='Constant3Vector',OPACITY='Constant'),
    'NellFace': dict(FACE, ROUGHNESS=FACE['ROUGHNESS']+' NellOrbit.B UV2 NellWindowResponse.G',
                     OPACITY=FACE['OPACITY']+' NellFreckle.R FreckleStrength NellOrbit.R UV1 UV2 LowerLidBalance',
                     NORMAL=FACE['NORMAL']+' UV2 NellOrbit.R PoreLip',
                     BASE_COLOR=FACE['BASE_COLOR']+' UV2 NellOrbit.R NellOrbit.G NellOrbit.B LowerLidBalance'),
    'Lip': dict(FACE, OPACITY=FACE['OPACITY']+' NellWindowFilm.A', BASE_COLOR=FACE['BASE_COLOR'].replace(' CoalSmoke UV1 YardExposure',''),
                NORMAL='NellWindowRelief ReliefStrength UV1',
                ROUGHNESS=LIP_FILM, SPECULAR=LIP_FILM),
    'Eye': dict(BASE_COLOR='WorldPosition CameraVectorWS EyeKeyDirection NellWindowIris UV0 IrisGain IrisContrast Custom ScleraGain VertexColor.A UV1 UV2 LidOcclusion',
                ROUGHNESS='GlobeRoughness', SPECULAR='GlobeSpecular UV2',
                CUSTOM_DATA0='TearFilm WindowReturn ScleraReturn VertexColor.A UV1 UV2 LidOcclusion', CUSTOM_DATA1='ScleraFilm CorneaFilm VertexColor.A UV2 Custom'),
    'HandSkin': dict(BASE_COLOR='NellPigment NellDetail.R NellDetail.G UV1 UV2 UV3',
                     NORMAL='NellWindowRelief SkinRelief UV0 UV1',
                     ROUGHNESS='NellWindowResponse.R HandOil YardExposure Soak UV1 UV2 UV3',
                     SPECULAR='NellWindowResponse.B UV1', OPACITY='NellWindowResponse.G',
                     AMBIENT_OCCLUSION='UV1'),
    'Nail': dict(NORMAL='NellWindowRelief KeratinGrain UV0', ROUGHNESS='PlateRoughness',
                 SPECULAR='PlateSpecular', CUSTOM_DATA0='PlateFilm YardExposure',
                 CUSTOM_DATA1='Soak'),
    'Glove': dict(BASE_COLOR='Hide_diff DotProduct GloveDye UV0 UV1 UV3',
                  NORMAL='Hide_diff UV0 UV1 UV2 UV3 HideRelief Custom WorldPosition',
                  ROUGHNESS='HideBase Custom UV2 UV3 YardExposure', SPECULAR='HideSpecular',
                  CUSTOM_DATA0='GloveCoat Soak UV2 UV3 Custom YardExposure', CUSTOM_DATA1='GloveCoatWidth'),
    'YardHair': dict(CUSTOM_DATA0='FibreCoat FibreFootprint UV2', CUSTOM_DATA1='DryFibre LashRoughness',
                     BASE_COLOR='FibreIncident Soak UV2 VertexColor CopperTransmission LightFibreReturn NG03Dye NG03Random NL01 UV3 UV1 FibreFootprint DyeIntegral', NORMAL='Custom CameraVectorWS UV2 NL01 UV3 UV1 FibreFootprint',
                     TANGENT='Constant3Vector', SPECULAR='FibreSpecular LashSpecular TearMarginSpecular UV2 NL01 UV3 UV1 FibreFootprint',
                     WORLD_POSITION_OFFSET='PreviousFrameSwitch Constant3Vector UV1 UV2 UV3 NG03History NP01History FibreRadius FocalPixels VertexNormalWS',
                     OPACITY_MASK='FibreCoverage FocalPixels UV1 UV2 VertexColor',
                     ANISOTROPY='FibreAnisotropy LashAnisotropy UV2 DryFibre NG03Scattered FlyawayRoughness FocalPixels PixelDepth UV1 FibreFootprint',
                     ROUGHNESS='FocalPixels PixelDepth Custom DryFibre Soak VertexColor LashRoughness TearMarginRoughness UV2 NG03Random NG03Scattered FlyawayRoughness NL01 UV3 UV1 FibreFootprint'),
    'Lace': {**{k:v for k,v in CLOTH.items() if k!='CUSTOM_DATA0'},
             'SUBSURFACE_COLOR':'Cloth_diff Cloth_arm.G Soak'},
    'Wool': DIRECTIONAL, 'Silk': DIRECTIONAL, 'Cotton': CLOTH,
    'NellLeather': dict(BASE_COLOR='Hide_diff DotProduct LeatherGain LeatherBlend UV0 YardExposure',
                        NORMAL='Hide_diff Custom UV0 UV2 UV3 WorldPosition', ROUGHNESS='Custom UV2 UV3 YardExposure',
                        CUSTOM_DATA0='Soak MoistureSteps UV1 UV2 UV3 Custom CoatWeight', CUSTOM_DATA1='CoatWidth',
                        METALLIC='MetalFraction', SPECULAR='DielectricLevel'),
    'NellMouth': dict(BASE_COLOR='NellOralRelief UV2 VertexColor', NORMAL='NellOralRelief UV2',
                      ROUGHNESS='MouthRoughness NellOralResponse UV2', METALLIC='MetalFraction',
                      CUSTOM_DATA0='OralFilm NellOralResponse UV2 VertexColor',
                      CUSTOM_DATA1='NellOralResponse UV2', SPECULAR='DielectricLevel'),
    'NellBrass': dict(BASE_COLOR='Metal_diff UV0 DotProduct PatinaGain PatinaBlend',
                      NORMAL='Metal_diff Custom UV2 UV3 WorldPosition', ROUGHNESS='Custom UV2 UV3',
                      METALLIC='MetalFraction', SPECULAR='DielectricLevel',
                      CUSTOM_DATA0='CoatWeight', CUSTOM_DATA1='CoatWidth'),
    'NellStone': dict(ROUGHNESS='StoneRoughness', METALLIC='MetalFraction', SPECULAR='DielectricLevel',
                      CUSTOM_DATA0='CoatWeight', CUSTOM_DATA1='CoatWidth'),
}
TEXTILE_SHADER = runpy.run_path(str(Path(__file__).with_name('nell_textile_shader.py')))
SKIN_SHADER = runpy.run_path(str(Path(__file__).with_name('nell_skin_shader.py')))
EYE_SHADER = runpy.run_path(str(Path(__file__).with_name('nell_eye_layers.py')))
ORNAMENT_SHADER = runpy.run_path(str(Path(__file__).with_name('nell_ornaments.py')))
HAIR_SHADER = runpy.run_path(str(Path(__file__).with_name('nell_hair_shader.py')))
FACE_HISTORY = ('NellFace', 'Lip', 'NellMouth', 'Tongue', 'Eye')
for material in FACE_HISTORY:
    GRAPHS[material]['WORLD_POSITION_OFFSET'] = 'PreviousFrameSwitch Constant3Vector UV3 NP01History'

NIGHT_OPTICS = {
    'Glove': dict(GloveDye=.42, HideRelief=.56, GloveCoat=.43, GloveCoatWidth=.25),
    'NellLeather': dict(LeatherGain=11., LeatherBlend=.42, MetalFraction=0., DielectricLevel=.5, CoatWeight=.43, CoatWidth=.25),
    'NellMouth': dict(MouthRoughness=.52, OralFilm=.76, MetalFraction=0., DielectricLevel=.5),
    'NellBrass': dict(PatinaGain=3.9, PatinaBlend=.42, MetalFraction=.82, DielectricLevel=.5, CoatWeight=.16, CoatWidth=.11),
    'NellStone': dict(StoneRoughness=.17, MetalFraction=.18, DielectricLevel=.5, CoatWeight=.69, CoatWidth=.11),
    'NellFace': dict(SurfaceOil=.60, CoalSmoke=.72),
    'Eye': dict(IrisGain=1.12, IrisContrast=1., ScleraGain=1., LidOcclusion=.92, GlobeRoughness=.175, WindowReturn=.71, ScleraReturn=.38,
                GlobeSpecular=(.395/2.395)**2*.58/.08*.39,
                TearFilm=(.376/2.376)**2/.04, ScleraFilm=.127, CorneaFilm=.055),
    'YardHair': dict(LightFibreReturn=.48, FibreCoat=.16, FlyawayRoughness=.383, FibreAnisotropy=1., LashAnisotropy=-.65, LashSpecular=.22, LashRoughness=.39, TearMarginRoughness=.19, TearMarginSpecular=.32),
}
PROFILE = ('Tongue', 'NellFace', 'Lip', 'HandSkin')
MODELS = {**dict.fromkeys(PROFILE, 'SUBSURFACE_PROFILE'),
          **dict.fromkeys(('NellBrass', 'NellStone', 'NellLeather', 'Glove'), 'CLEAR_COAT'),
          'YardHair':'CLEAR_COAT', 'Wool':'DEFAULT_LIT','Silk':'DEFAULT_LIT','Cotton':'CLOTH',
          'Lace':'TWO_SIDED_FOLIAGE','Eye':'CLEAR_COAT', 'Nail':'CLEAR_COAT', 'NellMouth':'CLEAR_COAT'}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def check_output(name, output, symbols, required):
    missing = set(required.split()) - symbols
    require(not missing, f'M_{name}.{output} missing connected {sorted(missing)}')
    if name=='NellFace':
        require(not {'NellWindowResponse.A','NightFinish'} & symbols,
                f'M_{name}.{output} applies the recorded wetness on top of the live film')
    if name=='Lip':
        require(not {'CoalSmoke','SurfaceOil'} & symbols, 'Cheek film applied to the vermilion')
    if name=='NellStone':
        require('TextureSample' not in symbols, f'M_{name} carries a foreign scan')
    if name in ('NellLeather','Glove'):
        require(not {'Hide_arm','Hide_nor_dx'} & symbols,'Generic hide overrides Blender hide')
    if name=='NellBrass':
        require(not {'Metal_arm','Metal_nor_dx'} & symbols, 'Generic metal overrides the brass finish')
    if name in ('Wool', 'Silk', 'Cotton') and output == 'BASE_COLOR':
        require(not {'Metal_diff', 'Desaturation'} & symbols, f'M_{name} legacy red fabric scan path')


def history_switch(inputs, components, name='YardHair'):
    prefix = 'NG03' if name == 'YardHair' else 'NP01'
    require(inputs == ['Constant3Vector', prefix+' previous local displacement'],
            'strand history must feed only the previous frame')
    require(components == (0., 0., 0.), 'strand history moves the current geometry')


def check_graph(u, name):
    mel = u.MaterialEditingLibrary
    mat = u.EditorAssetLibrary.load_asset('/Game/Orra/M_'+name)
    require(mat, f'M_{name} missing')
    model = getattr(u.MaterialShadingModel, 'MSM_'+MODELS.get(name, 'DEFAULT_LIT'))
    require(mat.get_editor_property('shading_model') == model, f'M_{name} wrong shading model (expected {model})')
    if name == 'YardHair':
        require(mat.get_editor_property('blend_mode') == u.BlendMode.BLEND_MASKED,
                'M_YardHair ignores projected coverage')
    if name in PROFILE:
        profile = mat.get_editor_property('subsurface_profile')
        portrait = name in ('NellFace', 'Lip')
        expected = 'SSP_NellWindow' if portrait else 'SSP_Nell'
        require(profile and profile.get_path_name() == f'/Game/Orra/{expected}.{expected}',
                f'M_{name} missing shared {expected}')
        if portrait:
            settings = profile.get_editor_property('settings')
            skin=json.loads((GAME.parent/'Art/Surfaces/NellOptics.json').read_text())['skin']
            radius=settings.get_editor_property('mean_free_path_color')
            require(all(abs(getattr(radius,c)-v)<1.e-5 for c,v in zip('rgb',skin['radius'],strict=True)),
                    f'{expected} RGB scattering radii differ from Blender')
            for key, value in dict(roughness0=.54, roughness1=1., lobe_mix=.76,
                                   mean_free_path_distance=skin['distance_cm'], world_unit_scale=.1).items():
                require(abs(settings.get_editor_property(key)-value)<1.e-5, f'{expected} wrong {key}')
    cache = {}
    textures = set()

    def upstream(node):
        key = node.get_path_name()
        if key in cache:
            return cache[key]
        kind = node.get_class().get_name().removeprefix('MaterialExpression')
        tags = {kind}
        identity = kind
        if kind == 'TextureCoordinate':
            tags.add('UV'+str(node.get_editor_property('coordinate_index')))
        if kind == 'Custom' and node.get_editor_property('description') in (
                'NP01 previous local displacement', 'NG03 previous local displacement'):
            code = HAIR_SHADER['verify'](node)
            require('int2(round(DeltaYZ)) & 4095' in code
                    and 'TransformLocalVectorToPrevWorld(Parameters,4.*signedRoot*abs(signedRoot))' in code,
                    f'M_{name} missing packed previous-frame surface')
            tags.add('NP01History')
        elif kind == 'Custom' and name in ('Glove','Wool','Silk','Cotton','Lace'):
            TEXTILE_SHADER['verify'](node)
        elif kind == 'Custom' and name == 'Eye':
            EYE_SHADER['verify'](node)
        elif kind == 'Custom' and name in ('NellBrass','NellLeather','NellMouth'):
            ORNAMENT_SHADER['verify'](node)
        elif kind == 'Custom' and name in ('NellFace','Lip'):
            SKIN_SHADER['verify'](node)
        if kind == 'Custom' and name == 'YardHair':
            desc = node.get_editor_property('description')
            code = HAIR_SHADER['verify'](node)
            if desc in ('Projected fibre radius','Projected fibre coverage'):
                require('GetPixelDepth(Parameters)' in code and 'widthCM' in code,
                        'missing projected cross-section width')
                if desc == 'Projected fibre radius':
                    require('minimumCM-widthCM' in code, 'missing radius correction')
                    tags.add('FibreRadius')
                else:
                    require('widthCM/minimumCM' in code, 'missing area correction')
                    tags.add('FibreCoverage')
            elif desc == 'NL01 Along the lock':
                tags.add('NL01')
            elif desc == 'Projected fibre footprint':
                tags.add('FibreFootprint')
            elif desc == 'Night dye integral':
                tags.add('DyeIntegral')
            elif desc == 'NG03 Night strand pigment':
                tags.add('NG03Dye')
            elif desc == 'NG03 strand coordinate':
                tags.add('NG03Random')
            elif desc == 'NG03 Scattered fibres':
                tags.add('NG03Scattered')
            elif desc == 'NG03 previous local displacement':
                require('TransformLocalVectorToPrevWorld(Parameters,float3(Chart.y,DeltaYZ))' in code
                        and 'Chart.x < -.5' in code, 'incorrect NG03 previous-frame transform')
                tags.add('NG03History')
        if kind == 'TextureSample':
            texture = node.get_editor_property('texture')
            require(texture, f'M_{name} empty sampler')
            identity = texture.get_name()
            require(texture.get_path_name() == f'/Game/Orra/Scans/{identity}.{identity}',
                    f'M_{name} unexpected texture path {texture.get_path_name()}')
            textures.add(identity)
            bias=texture.get_editor_property('lod_bias')
            limit=texture.get_editor_property('max_texture_size')
            size=(texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
            u.log(f'NELL_MAP {identity} size={size} asset_bias={bias} max={limit} pinned={texture.get_editor_property("never_stream")}')
            require(bias==0 and (limit==0 or limit>=max(size)), f'{identity} texture resolution limited ({bias}, {limit})')
            if identity in ('Hide_diff','Metal_diff'):
                require(texture.get_editor_property('never_stream') and texture.get_editor_property('srgb'),
                        f'{identity} missing non-streamed sRGB scan')
            if identity == 'NellFreckle':
                require(node.get_editor_property('sampler_type') == u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE,
                        'Freckle mask must be sampled in linear light')
                require(size == (2048,2048) and texture.get_editor_property('compression_settings') ==
                        u.TextureCompressionSettings.TC_GRAYSCALE and texture.get_editor_property('mip_gen_settings') ==
                        u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE, 'Freckle map lost its native linear coverage')
            if identity.startswith('Nell'):
                srgb = identity in ('NellPigment', 'NellWindowIris')
                require(texture.get_editor_property('srgb') == srgb, f'{identity} wrong colour space')
                require(texture.get_editor_property('never_stream'), f'{identity} procedural chart can lose mips')
        if kind in ('VectorParameter', 'ScalarParameter'):
            identity = str(node.get_editor_property('parameter_name'))
            if identity in NIGHT_OPTICS.get(name, {}):
                value=node.get_editor_property('default_value')
                expected=NIGHT_OPTICS[name][identity]
                require(abs(value-expected)<1.e-5,
                        f'M_{name} {identity} = {value}, expected Night value {expected}')
            if name in ('NellFace','Lip'):
                import json
                defaults=json.loads((GAME.parent/'Art/Surfaces/NellWindow.json').read_text())
                if identity in defaults:
                    value=node.get_editor_property('default_value')
                    expected=defaults[identity]
                    if isinstance(expected,list):
                        error=max(abs(a-b) for a,b in zip((value.r,value.g,value.b),expected))
                    else:
                        error=abs(value-expected)
                    require(error<1e-5, f'{identity} differs from saved Night response')
            if name=='HandSkin':
                require(identity!='HingeReliefMM','Duplicated hand normal relief')
            # Signed lash anisotropy is checked against its exact authored
            # value in NIGHT_OPTICS above. A negative value rotates the lobe.
            if kind == 'ScalarParameter' and identity != 'Soak' and (name,identity) not in (
                    ('YardHair','LashAnisotropy'), ('NellMouth','MetalFraction'), ('NellLeather','MetalFraction')):
                require(node.get_editor_property('default_value') > 0, f'M_{name} {identity} disabled')
        tags.add(identity)
        inputs = mel.get_inputs_for_material_expression(mat, node)
        pins = mel.get_input_node_output_names_for_material_expression(node)
        require(len(inputs) == len(pins), f'M_{name} incomplete pin introspection')
        if kind == 'PreviousFrameSwitch' and (name == 'YardHair' or name in FACE_HISTORY):
            require(len(inputs) == 2 and all(inputs), 'missing strand history input')
            current, previous = inputs
            require(current.get_class().get_name() == 'MaterialExpressionConstant3Vector'
                    and previous.get_class().get_name() == 'MaterialExpressionCustom',
                    'swapped strand history inputs')
            c = current.get_editor_property('constant')
            history_switch(['Constant3Vector', previous.get_editor_property('description')], (c.r, c.g, c.b), name)
        for source, pin in zip(inputs, pins):
            if source:
                label, parents = upstream(source)
                tags.update(parents)
                tags.add(label+'.'+str(pin))
        if name in ('Wool','Silk','Cotton','Lace') and identity in ('Cloth_arm','Cloth_diff'):
            require({'UV0','UV2'} <= tags, f'M_{name} {identity} loses Rest chart precision')
            require(texture.get_editor_property('never_stream'), f'{identity} can lose fine mips')
            require(texture.get_editor_property('srgb')==(identity=='Cloth_diff'), f'{identity} wrong colour space')
            require(all(texture.get_editor_property('address_'+axis)==u.TextureAddress.TA_WRAP
                        for axis in ('x','y')), f'{identity} clamps the repeated pattern')
        cache[key] = identity, tags
        return cache[key]

    requirements = dict(BASE_COLOR='', SPECULAR='', ROUGHNESS='', METALLIC='')
    requirements.update(GRAPHS[name])
    requirements['BASE_COLOR'] += ' VertexColor Tint'
    for prop, required in requirements.items():
        node = mel.get_material_property_input_node(mat, getattr(u.MaterialProperty, 'MP_'+prop))
        require(node, f'M_{name}.{prop} disconnected')
        check_output(name, prop, upstream(node)[1], required)
    if name == 'NellMouth':
        require(textures == {'NellOralResponse', 'NellOralRelief'},
                f'Unexpected oral texture set {textures}')
    if name in PROFILE or name in ('Eye','Glove','Nail','YardHair','NellMouth'):
        require(not mel.get_material_property_input_node(mat, u.MaterialProperty.MP_EMISSIVE_COLOR),
                f'M_{name} unexpected emissive path')
    u.log(f'NELL_GRAPH M_{name} connected={len(cache)} maps={sorted(textures)}')


def graphs(u):
    errors = []
    for name in GRAPHS:
        try:
            check_graph(u, name)
        except Exception as exc:
            errors.append(f'{name}: {exc}')
    require(not errors, '\n'.join(errors))
    u.log(f'NELL_GRAPH_PASS checked {len(GRAPHS)} saved materials')


def key_for(part, material):
    return 41 if (part, material) == ('armR', 'HandSkin') else PAINT[material]


def widths(label, text):
    """Check UV1 after mesh updates at every reported density, including preroll."""
    # Original control rings plus mandatory midpoints, before adaptive
    # subdivision, for wide, detail and portrait LOD respectively.
    fixed = {19599: 988202, 25779: 1341704, 94570: 5259104}
    locks = 0
    densities = []
    span = r'(\d+\.\d+)\.\.(\d+\.\d+) cm, (\d+) mismatches'
    for line in text.splitlines():
        _, sep, row = line.partition('ORRA GROOM ')
        if not sep or not row.startswith(('NL01 UV1', 'UV1')):
            continue
        if row.startswith('NL01'):
            result = re.fullmatch(r'NL01 UV1 (\d+) rows, (\d+) moving copies, (\d+) facial, '+span, row.strip())
            require(result, f'malformed NL01 width readback {row}')
            count, copies, facial, low, high, errors = result.groups()
            require((int(count), int(copies), int(facial)) == (434508, 89496, 34234),
                    f'NL01 missing or misclassified filaments in {row}')
            require(abs(float(low)-.0006732) < .000001 and abs(float(high)-.0633023) < .000001,
                    f'NL01 unexpected fitted diameter range in {row}')
            locks += 1
        else:
            result = re.fullmatch(r'UV1 (\d+) rings, (\d+) adaptive, (\d+) tapered tips, '+span, row.strip())
            require(result, f'malformed NG03 width readback {row}')
            rings, adaptive, tips, low, high, errors = result.groups()
            rings, adaptive, tips = int(rings), int(adaptive), int(tips)
            require(tips in fixed and rings-adaptive == fixed[tips],
                    f'NG03 incomplete curves or missing original rings in {row}')
            # Bind-time refinements add roughly 3–5% over the three LODs.
            require(.01*fixed[tips] <= adaptive <= .10*fixed[tips],
                    f'NG03 implausible adaptive subdivision in {row}')
            require(float(low) == 0 and abs(float(high)-.0163769) < .000001,
                    f'NG03 unexpected authored diameter range in {row}')
            densities.append(tips)
        require(int(errors) == 0, f'UV1 width mismatches in {row}')
    require(locks == 1, f'expected one NL01 UV1 readback, found {locks}')
    require(densities, 'missing NG03 UV1 readback')
    if "YARD_MOTION live-course-v2" in text:
        require(set(densities) == {94570}, f'{label} discarded curves, got {densities}')
    elif label in ('Listening', 'Strands'):
        require(94570 in densities, f'{label} missing full-density NG03 widths, got {densities}')
    return f'NL01 and NG03 widths verified at {"/".join(map(str, densities))} curves'


def visible(rows, frame, portrait=False, *, stowed=False):
    seen = set()
    counts = defaultdict(Counter)
    curves = 0
    originals = 0
    for part, slot, asset, points, indices, key in rows:
        require(part in PARTS, f"unverified Nell part {part}")
        name = asset.removeprefix('M_')
        label = f'frame {frame}, {part}[{slot}] {asset}'
        require((part, slot) not in seen, f'{label} duplicate slot')
        seen.add((part, slot))
        require(asset.startswith('M_') and name in PAINT, f'{label} unexpected material')
        require(key == key_for(part, name), f'{label} overridden or wrong dynamic instance {key}')
        require(slot >= 0 and points > 0 and indices > 0 and indices % 3 == 0,
                f'{label} invalid geometry')
        expected = CHART_POINTS.get(part, {}).get(name)
        if expected:
            require(points == expected, f'{label} expected {expected} chart points, got {points}')
        if name == 'YardHair' and part == 'head':
            # Exclude the two cast cages and the extracted original buffer.
            # In FOrraFibres::FBatch each knot ring has 3 vertices, each
            # connecting segment uses 18 indices, and a curve has one more
            # ring than segment. Count what was drawn, even if split by LOD.
            if points == 89496:
                originals += 1
            elif points not in (180487, 416322):
                require(points%3 == indices%18 == 0 and 6*points > indices,
                        f'{label} malformed fibre batch')
                curves += points//3 - indices//18
        else:
            counts[part][name] += indices//3
    for part, required in PARTS.items():
        if part == 'sword' and stowed:
            require(not counts[part], f'frame {frame}, stowed prop is still drawn')
            continue
        require(counts[part] == required,
                f'frame {frame}, {part} expected {required}, got {dict(counts[part])}')
    require(originals == 1 and curves in ((94570,) if portrait else (19599, 25779)),
            f'frame {frame} {originals} original hair sections and {curves} curves, portrait={portrait}')
    return len(seen)


def streams(text, expected):
    """Check the actual render updates separately from importer and component counts."""
    groups, totals, history = defaultdict(dict), {}, {}
    # OrraFibres builds pinned, coverage, detail, then static/moving per
    # inner layer, omitting empty batches. On this groom the first inner
    # layer has no static batch. Pose submits both moving layers.
    sizes = (1741605, 1313430, 1116894, 6926166, 3829887, 1548189)
    dynamic = {1, 2, 3, 5}
    for line in text.splitlines():
        if 'YARD_GROUP ' in line:
            f, slot, size, updates, draws = map(int, line.split('YARD_GROUP ', 1)[1].split())
            require(0 <= slot < len(sizes) and sizes[slot] == size and slot not in groups[f],
                    f'invalid strand section {slot} at frame {f}')
            groups[f][slot] = updates, draws
        if 'YARD_STREAM ' in line:
            f, updates, draws = map(int, line.split('YARD_STREAM ', 1)[1].split())
            require(f not in totals, f'duplicate strand sample {f}')
            totals[f] = updates, draws
        if 'YARD_HAIR_HISTORY ' in line:
            f, count = map(int, line.split('YARD_HAIR_HISTORY ', 1)[1].split())
            require(f not in history, f'duplicate hair history sample {f}')
            history[f] = count
    previous = None
    for f in sorted(expected):
        require(f in totals and len(groups[f]) == len(sizes), f'incomplete strand readback {f}')
        # A few commands can still be in flight at a game-thread readback.
        elapsed = f-previous if previous is not None else 0
        for slot, (uploads, draws) in groups[f].items():
            a, b = groups[previous][slot] if previous is not None else (0, 0)
            require(draws > b, f'strand section {slot} stopped drawing at {f}')
            if slot in dynamic:
                require(uploads-a >= max(1, elapsed-3), f'stale strand positions in section {slot} at {f}')
            else:
                require(uploads == 0, f'unexpected moving batch in pinned section {slot} at {f}')
        a, b = totals[previous] if previous is not None else (0, 0)
        require(totals[f][0]-a >= max(1, elapsed-3)*sum(sizes[i] for i in dynamic)
                and totals[f][1]-b >= sum(sizes), f'incomplete strand buffers at {f}')
        require(f in history and history[f]-history.get(previous, 0) >= max(1, elapsed-4)*sum(sizes[i] for i in dynamic),
                f'missing or stale strand deformation history at {f}')
        previous = f
    return f'{len(expected)} strand readbacks with all six groups'


def capture_header(text, count):
    require(re.findall(r'YARD_STRAND_RENDER ([^\r\n]+)', text) == ['1'],
            'missing or duplicate production strand evidence')
    require(re.findall(r'YARD_MOTION ([^\r\n]+)', text) == [f'live-course-v2 60 {count}'],
            'wrong motion version, frame rate or length')


def samples(label, text, *, frame_count=None):
    capture_header(text, LENGTH[label] if frame_count is None else frame_count)
    return section_readbacks(label, text, frame_count)


def spring_header(text, route=5):
    # A review station has a distinct header. Keep production checks
    # strict, and require all actual GPU readbacks on the station too.
    station = {5:9, 10:5, 11:9}[route]
    require(re.findall(r'YARD_REVIEW_STATION ([^\r\n]+)', text) == [f'{station} 480'] and
            re.findall(r'YARD_MOTION ([^\r\n]+)', text) == ['live-course-v2 60 480'] and
            'YARD_STRAND_RENDER ' not in text, 'expected an isolated 480-frame jump review')
    # Sprint and dash share the same starting mark. The route must match
    # every recorded input, even if the log was copied or renamed.
    require(re.findall(r'YARD_COURSE (\d+) (\d+) ', text) == [(str(i), str(route)) for i in range(480)],
            f'expected 480 samples of route {route} on station {station}')


def section_readbacks(label, text, frame_count):
    rows = defaultdict(list)
    stowed = set()
    portrait = {}
    fine = False
    for line in text.splitlines():
        if label == 'Course' and 'YARD_COURSE ' in line:
            index, _, mode, _, _, dodge, *_ = line.split('YARD_COURSE ', 1)[1].split()
            # OrraArt hides the handheld prop while hanging/climbing or rolling.
            # Free travel and the vault still require its complete material set.
            if int(mode) not in (0, 5) or int(dodge) == 2:
                stowed.add(int(index))
        if 'ORRA PORTRAIT HAIR ' in line:
            fine = 'ORRA PORTRAIT HAIR enabled' in line
        if 'YARD_MATERIAL ' in line:
            frame, part, slot, asset, points, indices, key = line.split('YARD_MATERIAL ', 1)[1].split()
            rows[int(frame)].append((part, int(slot), asset, int(points), int(indices), int(key)))
            portrait[int(frame)] = fine
        if any(message in line for message in (
            'Failed to compile Material', 'Default Material will be used', 'LogShaderCompilers: Error:',
            'LogOpenColorIOShaderCompiler: Warning:', 'LogOpenColorIOShaderCompiler: Error:',
            'Using procedural face', 'Retaining cast hair', 'Retaining fitted cast hair',
            'Retaining cast hands', 'LogMaterial: Error:')):
            raise ValueError('material or performance fallback: '+line.strip())
    require(rows, 'no YARD_MATERIAL section readbacks')
    require('ORRA GROOM NG03 81415 ramp 32311 coordinates 11227 flyaways' in text,
            'missing or reduced Night strand variation')
    require('ORRA GROOM NL01 562575 lock rows, 34234 facial rows' in text,
            'missing lock coordinates or crossed facial boundary')
    require('ORRA LIDS 4 x 41 moving stations, 23647 ocular samples' in text,
            'Missing live wet lid margins or incomplete globe binding')
    require('ORRA GROOM 225210 flyaway spline midpoints' in text,
            'missing flyaway curve refinement')
    # The multi-shot route has no single mandatory last portrait pose.
    # Each one-second readback still has to include every visible part.
    if frame_count is None:
        expected = set(range(0, LENGTH[label], 60)) | {LENGTH[label]-1}
    else:
        expected = set(range(0, frame_count, 60))
    require(not expected - rows.keys(), f'missing material frames {sorted(expected - rows.keys())}')
    streams(text, {f for f in expected if f % 60 == 0})
    require(all(portrait.values()) and 'ORRA PORTRAIT HAIR hidden' not in text,
            f'{label} has at least one reduced groom sample')
    checked = sum(visible(row, frame, portrait[frame], stowed=frame in stowed)
                  for frame, row in sorted(rows.items()))
    for setting in ('r.SSS.Scale', 'r.AnisotropicMaterials'):
        values = re.findall(re.escape(setting)+r'[:=\s]+([-+.0-9]+)', text)
        if values:
            require(float(values[-1]) > 0, f'{setting} disabled')
    for signal in ('ORRA HANDS: two HC01 Rest charts', 'ORRA GROOM fitted six sections',
                   'ORRA HANDS GR01 armL 411960 corners b12ece12 7da5e6de',
                   'ORRA HANDS GR01 armR 411960 corners cf285f13 7f0e3b51',
                   'ORRA HAND WEATHER NW01 hand 0', 'ORRA HAND WEATHER NW01 hand 1',
                   'ORRA NIGHT fitted', 'ORRA STRAIN 95735 vertices', 'ORRA STRAIN 68793 vertices'):
        require(signal in text, f'missing input data for shader: {signal}')
    if label in ('Listening', 'Performance', 'Strands'):
        require('ORRA PORTRAIT HAIR enabled 68791 inner curves' in text and any(portrait.values()),
                'no full-density portrait sample')
    return f'{len(rows)} samples, {checked} visible section assignments'


def self_test():
    def rejects(f, *args):
        try:
            f(*args)
        except ValueError:
            return
        raise ValueError(f'{f.__name__} missed broken binding')
    header = 'YARD_MOTION live-course-v2 60 720\nYARD_STRAND_RENDER 1\n'
    capture_header(header, 720)
    def review(mark, route):
        return f'YARD_MOTION live-course-v2 60 480\nYARD_REVIEW_STATION {mark} 480\n' + ''.join(
            f'YARD_COURSE {i} {route} 0\n' for i in range(480))
    station = review(9,5)
    spring_header(station)
    starts = review(5,10)
    spring_header(starts, 10)
    rejects(spring_header, starts)
    rejects(spring_header, review(5,3), 10)
    dash = review(9,11)
    spring_header(dash, 11)
    rejects(spring_header, dash)
    rejects(spring_header, station, 11)
    rejects(spring_header, dash.replace('COURSE 56 11 ', 'COURSE 56 5 '), 11)
    rejects(spring_header, review(5,11), 11)
    rejects(spring_header, station.replace('9 480', '4 480'))
    rejects(spring_header, station.replace('60 480', '60 479'))
    rejects(spring_header, station+station)
    rejects(spring_header, header)
    rejects(capture_header, station, 480)
    rejects(capture_header, header.splitlines()[0], 720)
    rejects(capture_header, header, 300)
    rejects(capture_header, header.replace(' 60 ', ' 30 '), 720)
    class ShaderNode(dict):
        get_editor_property = dict.__getitem__
        set_editor_property = dict.__setitem__
    for lib, labels in ((TEXTILE_SHADER, TEXTILE_SHADER['ENTRY']),
                        (SKIN_SHADER, [*SKIN_SHADER['FILMS'],SKIN_SHADER['NORMAL']]),
                        (EYE_SHADER, EYE_SHADER['CALL'])):
        for label in labels:
            shader = ShaderNode(description=label)
            if lib is EYE_SHADER:
                shader.update(include_file_paths=[lib['INCLUDE']], code='return '+labels[label]+';')
            elif lib is SKIN_SHADER:
                lib['wire'](shader)
            else:
                lib['wire'](shader, labels[label][0])
            lib['verify'](shader)
            bad = ShaderNode(shader, include_file_paths=[])
            rejects(lib['verify'], bad)
            rejects(lib['verify'], ShaderNode(shader, code='return 0.;'))
    for label, (_, entry, _) in HAIR_SHADER['ENTRY'].items():
        shader = ShaderNode(description=label)
        HAIR_SHADER['wire'](shader, entry)
        HAIR_SHADER['verify'](shader)
        saved = shader.pop('include_file_paths')
        shader['include_file_paths'] = []
        rejects(HAIR_SHADER['verify'], shader)
        shader['include_file_paths'] = saved
        shader['code'] = 'return 0.;'
        rejects(HAIR_SHADER['verify'], shader)
    package = b'MaterialExpressionPreviousFrameSwitch'
    for label in HAIR_SHADER['ENTRY']:
        paths, call, _ = HAIR_SHADER['binding'](label)
        package += (paths[0]+call).encode('ascii')
    HAIR_SHADER['check_asset'](package)
    for removed in (b'NellMotion.ush',b'NellFibre.ush',b'NellStrandHistory',b'NellFibreCoverage'):
        rejects(HAIR_SHADER['check_asset'],package.replace(removed,b''))
    inputs = ['Constant3Vector', 'NG03 previous local displacement']
    history_switch(inputs, (0., 0., 0.))
    rejects(history_switch, inputs[::-1], (0., 0., 0.))
    rejects(history_switch, inputs, (0., 1., 0.))
    locks = 'ORRA GROOM NL01 UV1 434508 rows, 89496 moving copies, 34234 facial, 0.0006732..0.0633023 cm, 0 mismatches\n'
    wide = 'ORRA GROOM UV1 1018345 rings, 30143 adaptive, 19599 tapered tips, 0.0000000..0.0163769 cm, 0 mismatches\n'
    detail = 'ORRA GROOM UV1 1390643 rings, 48939 adaptive, 25779 tapered tips, 0.0000000..0.0163769 cm, 0 mismatches\n'
    full = 'ORRA GROOM UV1 5492057 rings, 232953 adaptive, 94570 tapered tips, 0.0000000..0.0163769 cm, 0 mismatches\n'
    for label in ('Listening', 'Strands'):
        widths(label, locks+wide+full)
        rejects(widths, label, locks+wide+detail)
    for label in ('Hands', 'Walk', 'Performance'):
        widths(label, locks+wide)
        widths(label, locks+detail)
    rejects(widths, 'Listening', full)
    rejects(widths, 'Walk', locks)
    for old, new in [('434508', '434507'), ('89496', '89495'), ('34234', '34235'),
                     ('0.0006732', '0.0000000'), ('0.0633023', '0.6330230'),
                     ('0 mismatches', '1 mismatches')]:
        rejects(widths, 'Strands', locks.replace(old, new)+full)
    for old, new in [('94570', '94569'), ('5492057', '5492056'), ('0.0163769', '0.0081885'),
                     ('0.0000000', '0.0000100'), ('0 mismatches', '2 mismatches'),
                     ('5492057 rings, 232953', '5259104 rings, 0'),
                     ('5492057 rings, 232953', '6259104 rings, 1000000')]:
        rejects(widths, 'Listening', locks+wide+full.replace(old, new))
    rejects(widths, 'Listening', locks+wide.replace('0 mismatches','2 mismatches')+full)
    require(set(PAINT) == set(GRAPHS), 'graph and runtime inventories disagree')
    version = 'YARD_MOTION live-course-v2 60 3360\n'
    widths('Course', version+locks+full)
    for reduced in [wide, detail, full+wide, detail+full]:
        rejects(widths, 'Course', version+locks+reduced)
    rows = [(part, i, 'M_'+name, CHART_POINTS.get(part, {}).get(name, n), 3*n, key_for(part, name))
            for part, parts in PARTS.items() for i, (name, n) in enumerate(parts.items())]
    rows.append(('head', 8, 'M_YardHair', 89496, 6*89496, 16))
    rows += [('head', i, 'M_YardHair', n*30, n*9*18, 16) for i,n in enumerate((11866, 7733, 6180), 9)]
    visible(rows, 0)
    visible(rows+[('head',12,'M_YardHair',68791*30,68791*9*18,16)], 0, True)
    rejects(visible, rows, 0, True)
    for source, replacement in [('M_YardHair', 'M_Tress'), ('M_HandSkin','M_Skin'),
                                ('M_NellLeather','M_Hide'), ('M_NellMouth','M_Skin'),
                                ('M_NellBrass','M_Metal'), ('M_NellStone','M_Cabochon'),
                                ('M_Wool','M_Silk'), ('M_Lip','M_NellFace')]:
        bad = [(p, i, replacement if a == source else a, v, n, k) for p,i,a,v,n,k in rows]
        rejects(visible, bad, 719)
    rejects(visible, [(p,i,a,v,n,19 if k == 41 else k) for p,i,a,v,n,k in rows], 1)
    rejects(visible, [(p,i,a,v-1 if k == 14 else v,n,k) for p,i,a,v,n,k in rows], 1)
    rejects(visible, rows[:-2], 2)
    for part in PARTS:
        rejects(visible, [row for row in rows if row[0]!=part], 4)
    for name, prop, drop in [('Lip','ROUGHNESS','NellWindowFilm.A'), ('Eye','BASE_COLOR','NellWindowIris'),
                             ('NellLeather','CUSTOM_DATA0','MoistureSteps'), ('NellMouth','CUSTOM_DATA0','OralFilm'),
                             ('NellMouth','NORMAL','NellOralRelief'), ('NellMouth','CUSTOM_DATA1','NellOralResponse'),
                             ('NellMouth','ROUGHNESS','UV2'),
                             ('Wool','TANGENT','UV2'), ('NellFace','BASE_COLOR','NellOrbit.R'),
                             ('NellFace','OPACITY','UV2'), ('NellFace','OPACITY','NellOrbit.R'),
                             ('NellFace','ROUGHNESS','NellWindowResponse.G'),
                             ('NellBrass','NORMAL','UV3'), ('NellStone','CUSTOM_DATA0','CoatWeight'),
                             ('NellFace','ROUGHNESS','NellOrbit.B'), ('NellFace','SPECULAR','NellWindowTone.A'), ('Lip','SPECULAR','Soak'),
                             ('NellFace','NORMAL','Custom'), ('NellFace','ROUGHNESS','SurfaceOil'),
                             ('NellFace','NORMAL','WorldPosition'), ('NellFace','SPECULAR','UV0'),
                             ('NellFace','SPECULAR','Film'),
                             ('Silk','NORMAL','UV2'), ('Cotton','BASE_COLOR','UV2'),
                             ('Silk','TANGENT','WorldPosition'), ('Wool','ANISOTROPY','Cloth_arm.G'),
                             ('NellFace','BASE_COLOR','NellOrbit.R'),
                             ('Wool','ROUGHNESS','UV2'), ('Lace','NORMAL','WorldPosition'),
                             ('Eye','BASE_COLOR','LidOcclusion'), ('Eye','BASE_COLOR','UV1'),
                             ('YardHair','NORMAL','UV2'), ('YardHair','ROUGHNESS','LashRoughness'),
                             ('YardHair','SPECULAR','LashSpecular'), ('Eye','CUSTOM_DATA1','CorneaFilm'),
                             ('Eye','BASE_COLOR','EyeKeyDirection'), ('Eye','CUSTOM_DATA1','UV2'),
                             ('YardHair','ROUGHNESS','NG03Scattered'), ('YardHair','BASE_COLOR','NG03Random'),
                             ('YardHair','NORMAL','UV1'), ('YardHair','ANISOTROPY','FibreFootprint'),
                             ('YardHair','BASE_COLOR','DyeIntegral'), ('YardHair','ROUGHNESS','UV1'),
                             ('YardHair','NORMAL','NL01'), ('YardHair','SPECULAR','UV3'),
                             ('YardHair','CUSTOM_DATA0','FibreCoat'), ('YardHair','BASE_COLOR','FibreIncident'),
                             ('NellFace','BASE_COLOR','UV2'), ('NellFace','NORMAL','UV2'),
                             ('YardHair','WORLD_POSITION_OFFSET','NG03History'),
                             ('YardHair','WORLD_POSITION_OFFSET','NP01History'),
                             ('YardHair','WORLD_POSITION_OFFSET','FibreRadius'),
                             ('YardHair','OPACITY_MASK','FibreCoverage'),
                             *((n,'WORLD_POSITION_OFFSET','NP01History') for n in FACE_HISTORY),
                             ('YardHair','WORLD_POSITION_OFFSET','PreviousFrameSwitch'),
                             ('HandSkin','AMBIENT_OCCLUSION','UV1'), ('Wool','BASE_COLOR','DotProduct')]:
        required = GRAPHS[name][prop]
        rejects(check_output, name, prop, set(required.split())-{drop}, required)
    rejects(check_output, 'Lip','SPECULAR',set(LIP_FILM.split())|{'SurfaceOil'},LIP_FILM)
    for extra in ('NellWindowResponse.A','NightFinish'):
        rejects(check_output, 'NellFace','SPECULAR',set(FACIAL_FILM.split())|{extra},FACIAL_FILM)
    probe = ''.join(f'YARD_STREAM {f} {10904679*(1+f)} {16476171*(1+f)}\n' +
                    f'YARD_HAIR_HISTORY {f} {10904679*(1+f)}\n' +
                    ''.join(f'YARD_GROUP {f} {i} {size} {0 if i in (0,4) else 1+f} {1+f}\n'
                            for i, size in enumerate((1741605, 1313430, 1116894, 6926166, 3829887, 1548189)))
                    for f in (0, 60))
    streams(probe, {0, 60})
    for size in (1313430,1116894,6926166,1548189):
        rejects(streams, probe.replace(f'{size} 61 61', f'{size} 1 61'), {0,60})
    for damaged in (probe.replace('3829887 0 61', '3829887 61 61'),
                    probe.replace('1548189 61 61', '1548189 61 1'),
                    probe.replace('YARD_STREAM 60', 'LOST 60'),
                    probe.replace('YARD_HAIR_HISTORY 60', 'LOST 60'),
                    probe.replace(f'YARD_HAIR_HISTORY 60 {10904679*61}', 'YARD_HAIR_HISTORY 60 10904679'),
                    probe.replace('YARD_GROUP 60 2', 'LOST 60 2')):
        rejects(streams, damaged, {0, 60})
    print('Negative material tests passed')


def main():
    parser = argparse.ArgumentParser(description='Check live material readbacks in the latest Yard captures')
    parser.add_argument('--labels', nargs='+', type=str.capitalize, choices=tuple(LENGTH), default=DEFAULT)
    parser.add_argument('--widths', action='store_true', help='also verify NG03 and NL01 UV1 diameter readbacks')
    parser.add_argument('--self-test', action='store_true')
    take = parser.add_mutually_exclusive_group()
    take.add_argument('--spring', action='store_const', dest='route', const=5, help='verify the isolated station 9 movie')
    take.add_argument('--starts', action='store_const', dest='route', const=10, help='verify the open-floor jump movie')
    take.add_argument('--dash', action='store_const', dest='route', const=11, help='verify the forward dash jump movie')
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if args.route is not None:
        name = {5:'NellSpringReview.log', 10:'NellJumpStarts.log', 11:'NellDashJump.log'}[args.route]
        text = (GAME/'Saved'/name).read_text()
        spring_header(text, args.route)
        print(widths('Course', text))
        print(section_readbacks('Course', text, 480))
        return 0
    failed = False
    for label in args.labels:
        path = GAME/'Saved'/f'NellYard{label}.log'
        try:
            text = path.read_text(errors='replace')
            result = samples(label, text)
            if args.widths:
                result += ', '+widths(label, text)
            print(f'{label} OK: {result}')
        except (OSError, ValueError) as exc:
            print(f'{label} FAIL: {exc}', file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == '__main__':
    try:
        import unreal
    except ImportError:
        sys.exit(main())
    else:
        graphs(unreal)
