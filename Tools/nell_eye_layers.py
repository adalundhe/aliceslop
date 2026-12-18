"""Build the optical section from the standalone Blender cornea and iris profile."""
import json


from pathlib import Path
import sys

ART = Path(__file__).resolve().parents[1]/'Art'
SHADER = ART.parent/'AliceSlop/Shaders/Private/NellEye.ush'
INCLUDE = '/Project/Private/NellEye.ush'
CALL = {
    'Rest scleral capillary bed': 'NellEyeSclera(RestPx.x)',
    'Nell • refracted stromal surface and moving pupil': 'NellRefractedIris(RestPx, Socket.x, PosedCm, ViewDir, Parameters.TangentToWorld[2])',
    'Rest iris fibre contrast at distance': 'NellLitIris(Pigment.rgb, RestPx, PosedCm, KeyDir.rgb, Response, Parameters.TangentToWorld[2])',
    'Moving upper and lower lid margins': 'NellEyeShelter(GapsMM)',
    'Lower waterline diffuse return': 'NellEyeBounce(GapsMM)',
    'Nell • lower meniscus in millimetres': 'NellEyeWetEdge(Gap)',
    'Nell • optical film coverage': 'NellEyeFilm(Iris, Tear, WindowGain, WhiteReturn, Seated, Lid, Wet)',
    'Nell • optical film width': 'NellEyeWidth(Iris, WhiteWidth, ClearWidth, Wet)',
    'Nell • aperture shadow': 'NellEyeShade(Horizon, LidGain)',
    'Nell • diffuse response': 'NellEyeDiffuse(Iris, Shadow, Seated, Bounce)',
}


def verify(expression):
    label = expression.get_editor_property('description')
    if list(expression.get_editor_property('include_file_paths')) != [INCLUDE] or (
            expression.get_editor_property('code').strip() != 'return '+CALL[label]+';'):
        raise ValueError('Incorrect eye shader call on '+label)
    return SHADER.read_text()


def build(u, mel, assets, base, blend, bounded_value, link, modulate, node, op,
          output, scalar, scale_value, scans, strength, tint, vec3, vert, zone_coord):
    sys.path.insert(0, str(ART))
    try:
        from nell_eye_optics import graphs, out, source
        if not SHADER.is_file() or out.read_text()!=source(graphs()):
            raise RuntimeError('Missing or stale Nell optics. Run Art/nell_eye_optics.py.')
    finally:
        sys.path.pop(0)
    def custom(name,kind,inputs,x,y):
        n=node('Custom',x,y)
        n.set_editor_property('description',name)
        n.set_editor_property('output_type',getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(kind)))
        for key,value,*channel in inputs:
            mel.add_custom_input(n,key)
            link(value,n,key,*channel)
        n.set_editor_property('include_file_paths',[INCLUDE])
        n.set_editor_property('code','return '+CALL[name]+';')
        verify(n)
        return n
    cornea=json.loads((scans/'NellOptics.json').read_text())['cornea']
    # Native Clear Coat represents the two lobes in nell_reflection:
    # a broad underlying response plus the moving dielectric film.
    # Nothing in the pigment atlas or emissive channel paints a glint.
    base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
    uv=node('TextureCoordinate',-4050,-1030)
    def pair(r,g,x,y):
        n=node('Constant2Vector',x,y)
        n.set_editor_property('r',r)
        n.set_editor_property('g',g)
        return n
    # Exact 1:1 window in the original Rest UVs. Preserve both
    # measured pupil positions and avoid sampling neighbouring skin.
    pixel=scale_value(uv,1254.,-3690,-930)
    pupil_data=node('TextureCoordinate',-4700,-1640)
    pupil_data.set_editor_property('coordinate_index',1)
    position=node('WorldPosition',-4700,-1310)
    view=node('CameraVectorWS',-4700,-1450)
    refracted=custom('Nell • refracted stromal surface and moving pupil',2,
        [('RestPx',pixel),('Socket',pupil_data),('PosedCm',position),('ViewDir',view)], -3800,-1180)
    local=op('Subtract',refracted,pair(115.,245.,-3740,-603),-3440,-877)
    coords=op('Multiply',local,pair(1./1024,1./256,-3400,-587),-3170,-846)
    plate=node('TextureSample',-2850,-850)
    plate.set_editor_property('texture',assets['NellWindowIris'])
    plate.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    link(coords,plate,'UVs')
    # Pupil centres from the two distinct Rest islands in Blender.
    # At standing distance a pupil spans only about three render
    # samples. Recover the pigment lost to minification either side
    # of the pupil edge while leaving resolved close-ups unchanged.
    key_dir=node('VectorParameter',-3040,-1470)
    key_dir.set_editor_property('parameter_name','EyeKeyDirection')
    key_dir.set_editor_property('default_value',u.LinearColor(.82,.46,.38,1.))
    iris=custom('Rest iris fibre contrast at distance',3,
        [('Pigment',plate),('RestPx',refracted),('PosedCm',position),('KeyDir',key_dir),
         ('Response',strength('IrisContrast',1.,-2830,-1170))],-2480,-798)
    iris=op('Multiply',iris,strength('IrisGain',1.12,-2180,-1100),-1890,-860)
    sclera=custom('Rest scleral capillary bed',3,[('RestPx',pixel)],-2060,-210)
    sclera=op('Multiply',sclera,strength('ScleraGain',1.,-2080,-435),-1740,-320)
    color=blend(sclera,iris,vert,-1140,-630,'A')
    # UV1.g holds the occluded fraction of the live lid aperture.
    # Spread the lid horizon across the visible opening. Preserve
    # bounce at the wet edge and dim exposed corners independently.
    amount=custom('Nell • aperture shadow',1,[('Horizon',zone_coord(-2790,-1680)),
                  ('LidGain',strength('LidOcclusion',.92,-2390,-1420))],-1890,-1460)
    # The lid edges are moving physical curves. Their separation
    # from each globe is independent of the iris UVs and gaze.
    gaps=node('TextureCoordinate',-2340,1960)
    gaps.set_editor_property('coordinate_index',2)
    shelter=custom('Moving upper and lower lid margins',1,[('GapsMM',gaps)],-1790,1880)
    bounce=custom('Lower waterline diffuse return',1,[('GapsMM',gaps)],-1760,2300)
    returned=custom('Nell • diffuse response',1,[('Iris',vert,'A'),('Shadow',amount),
                    ('Seated',shelter),('Bounce',bounce)],-1180,-1550)
    shaded=op('Multiply',color,returned,-830,-869)
    output(op('Multiply',shaded,tint,-553,-553),'BASE_COLOR')
    output(strength('GlobeRoughness',cornea['Roughness'],-490,22),'ROUGHNESS')
    # Night's final Cornea node has IOR 1.395, specular level .29.
    # Unreal's base Specular parameter is F0 / .08.
    def fresnel(ior):
        return ((ior-1.)/(ior+1.))**2
    # Compensate for the Yard window's amplification of both lobes.
    # Keep both reflections attached to the actual source and globe.
    gain=strength('WindowReturn',.71,-790,373)
    base_f0=2.*cornea['Specular IOR Level']*fresnel(cornea['IOR'])
    output(op('Multiply',shelter,strength('GlobeSpecular',base_f0/.08*.39,-950,-193),-450,-180),'SPECULAR')
    output(scalar(0.,-452,260),'METALLIC')
    # Blender and Unreal both use a 4% reference coat and match the actual
    # film's normal-incidence return by its weight. UV2 follows both lids.
    meniscus=custom('Nell • lower meniscus in millimetres',1,[('Gap',gaps)],-1400,2480)
    weight=strength('TearFilm',cornea['Coat Weight']*fresnel(cornea['Coat IOR'])/.04,-1410,910)
    film=custom('Nell • optical film coverage',1,
        [('Iris',vert,'A'),('Tear',weight),('WindowGain',gain),
         ('WhiteReturn',strength('ScleraReturn',.38,-1410,1380)),('Seated',shelter),
         ('Lid',amount),('Wet',meniscus)],-435,635)
    width=custom('Nell • optical film width',1,
        [('Iris',vert,'A'),('WhiteWidth',strength('ScleraFilm',cornea['ScleraFilm'],-1680,1100)),
         ('ClearWidth',strength('CorneaFilm',cornea['CorneaFilm'],-1680,1290)),
         ('Wet',meniscus)],-435,1000)
    output(film,'CUSTOM_DATA0')
    output(width,'CUSTOM_DATA1')
