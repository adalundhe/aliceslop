"""Rebuild the editable material graphs and import the CC0 surface scans."""
from pathlib import Path
import unreal as u
import os
import json
import runpy
fabric_only=os.environ.get("ORRA_FABRIC_ONLY")=="1"
groom_only=bool(os.environ.get("ORRA_GROOM_ONLY"))
eyes_only=bool(os.environ.get("ORRA_EYES_ONLY"))
hands_only=not (groom_only or eyes_only) and os.environ.get("ORRA_HANDS_ONLY")=="1"
portrait_only=groom_only or eyes_only or bool(os.environ.get("ORRA_PORTRAIT_ONLY"))
weather_only=not portrait_only and bool(os.environ.get("ORRA_WEATHER_ONLY"))
nell_only=fabric_only or hands_only or portrait_only or weather_only or bool(os.environ.get("ORRA_NELL_ONLY"))

lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
root='/Game/Orra/'
dest='/Game/Orra/Scans'
scans=Path(__file__).resolve().parents[1]/'Art'/'Surfaces'
# diffuse gain / texture amount / normal strength / roughness scale and floor / metal
surface={
    'Street': (8.,.94,.92,.39,.042,.13),
    'Wood': (7.5,.85,.71,.56,.092,.06),
    'Slate': (9.,.9,.86,.46,.072,.07),
    'Brick': (4.4,.93,.93,.79,.11,.01),
    'Castle': (5.1,.91,.87,.71,.12,.03),
    'Cloth': (11.2,.71,.56,.54,.22,.04),
    'Hide': (14.,.54,.55,.51,.153,.06),
    'Metal': (3.15,.52,.49,.42,.126,.68),
}
assets={}
# Weather rebuilds need the hand/boot scan, weave and existing wear grain.
scan_families=('Cloth','Metal','Hide') if fabric_only else ('Hide',) if hands_only else () if portrait_only else ('Hide','Cloth','Metal') if weather_only else tuple(surface)
tasks=[]
for mat in scan_families:
    for key in ['diff','nor_dx','arm']:
        nm=mat+'_'+key
        if not lib.does_asset_exist(dest+'/'+nm):
            a=u.AssetImportTask()
            a.filename=str(scans/(nm+'.jpg'))
            a.destination_path=dest
            a.automated=True
            a.save=True
            a.replace_existing=False
            tasks.append(a)
if tasks:tools.import_asset_tasks(tasks)
for mat in scan_families:
    for key in ['diff','nor_dx','arm']:
        nm=mat+'_'+key
        t=lib.load_asset(dest+'/'+nm)
        assert t,nm
        if key!='diff':
            t.set_editor_property('srgb',False)
            t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if key=='nor_dx' else u.TextureCompressionSettings.TC_MASKS)
            if not nell_only:lib.save_loaded_asset(t,False)
        if (mat=='Cloth' and key in ('diff','arm')) or (mat in ('Metal','Hide') and key=='diff'):
            # Procedural sections supply no static streaming UV bounds.
            # The Night cut repeats this pair across signed Rest tiles.
            t.set_editor_property('never_stream',True)
            t.set_editor_property('address_x',u.TextureAddress.TA_WRAP)
            t.set_editor_property('address_y',u.TextureAddress.TA_WRAP)
            assert lib.save_loaded_asset(t,False),nm
        assets[nm]=t

# Shared cast surfaces. Nell's face and mouth bypass these tileable scans.
texture_family={'Skin':'Hide','Hair':'Cloth'}
surface.update(Skin=(6.,.082,.082,.43,.235,.0),Hair=(9.8,.4,.16,.38,.126,.0))
nell={
    'Wool':(14.1,.96,.88,.58,.25,.0),
    'Silk':(10.4,.77,.47,.44,.241,.0),
    'Cotton':(9.8,.4,.55,.58,.248,.0),
    'Tress':(9.,.45,.331,.38,.26,.0),
    'Cabochon':(1.,0.,.04,.12,.127,.22),
}
portrait=('Eye',) if eyes_only else ('NellFace','Lip','Eye','Tongue')
texture_family.update(Wool='Cloth',Silk='Cloth',Cotton='Cloth',Tress='Hide',Cabochon='Metal')
surface.update(nell)

def portrait_sampling(texture, mode, sharpen=False):
    # Procedural head sections have no baked texture-streaming bounds. Pin
    # just the portrait maps. Retain hardware anisotropy and derivative-based
    # filtering for faces viewed in profile and at third-person distances.
    texture.set_editor_property('never_stream',True)
    texture.set_editor_property('srgb',mode=='COLOR')
    texture.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP
                                if mode=='NORMAL' else u.TextureCompressionSettings.TC_BC7)
    if sharpen:
        texture.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_SHARPEN2)

def import_skin_layers():
    # Generate the Window maps with Art/nell_window_maps.py. Preserve
    # the original pigment and freckle charts. Keep independent RGB channels
    # in BC7 instead of sharing a single BC1 ramp for unrelated skin masks.
    layers={} if weather_only or hands_only else {'NellWindowIris':'COLOR'}
    if not (eyes_only or hands_only):
        layers['NellOrbit']='LINEAR_COLOR'
    if not eyes_only:
        if not hands_only:
            layers['NellFreckle']='LINEAR_GRAYSCALE'
        layers.update(NellPigment='COLOR',NellDetail='LINEAR_COLOR',
                      NellWindowTone='LINEAR_COLOR',NellWindowRelief='NORMAL',
                      NellWindowResponse='LINEAR_COLOR',NellWindowFilm='LINEAR_COLOR')
    if not (hands_only or portrait_only or weather_only or fabric_only):
        layers.update(NellOralResponse='LINEAR_COLOR',NellOralRelief='LINEAR_COLOR')
    pending=[]
    for name in layers:
        src=scans/(name+'.png')
        if not src.is_file(): raise FileNotFoundError(src)
        cooked=scans.parents[1]/'AliceSlop'/'Content'/'Orra'/'Scans'/(name+'.uasset')
        if lib.does_asset_exist(dest+'/'+name) and cooked.exists() and cooked.stat().st_mtime_ns>=src.stat().st_mtime_ns:
            continue
        task=u.AssetImportTask()
        task.filename=str(src)
        task.destination_path=dest
        task.automated=True
        task.replace_existing=True
        task.save=False
        pending.append(task)
    if pending:
        tools.import_asset_tasks(pending)
        for task in pending:
            assert task.imported_object_paths,task.filename
    for name,mode in layers.items():
        tex=lib.load_asset(dest+'/'+name)
        assert tex,name
        if hands_only and not any(task.filename==str(scans/(name+'.png')) for task in pending):
            assets[name]=tex
            continue
        portrait_sampling(tex,mode,name in ('NellPigment','NellDetail','NellWindowIris'))
        tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
        tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
        if mode=='LINEAR_GRAYSCALE':
            tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        if mode=='NORMAL':
            # OrraSurface's portrait tangent runs along -Y and the bitangent
            # points down the image. The Window export uses this convention.
            tex.set_editor_property('flip_green_channel',False)
        assert lib.save_loaded_asset(tex,False),name
        assets[name]=tex
        u.log('ORRA_SKIN_LAYER '+name+' '+mode)
    return layers

skin_layers={} if groom_only or fabric_only else import_skin_layers()

if not (hands_only or portrait_only or weather_only or fabric_only):
    # Dressing hardware has its own clear coat. Keep generic Metal and
    # Cabochon unchanged on props and background characters.
    runpy.run_path(str(Path(__file__).with_name('nell_ornaments.py')))['rebuild'](u,assets['Metal_diff'],assets['Hide_diff'])

def build_skin_profile(name='SSP_Nell',lobes=(.62,1.08,.65)):
    # UE's profile factory initializes Burley diffusion, MFP and a profile ID.
    # Face and lips must use the same ID to keep the mouth boundary continuous.
    path=root+name
    if not hasattr(u.MaterialShadingModel,'MSM_SUBSURFACE_PROFILE'):
        return None
    try:
        if lib.does_asset_exist(path):
            profile=lib.load_asset(path)
            if hands_only:return profile
        else:
            profile=tools.create_asset(name,root.rstrip('/'),u.SubsurfaceProfile,u.SubsurfaceProfileFactory())
        if not profile:
            return None
        settings=profile.get_editor_property('settings')
        # Night uses Cycles Random Walk Skin. Start with its centimetres
        # and RGB radii, using Burley's native .1 world scale. At 1.0 the
        # screen-space diffusion washed out the eyelids and nose shadows.
        portrait = name == 'SSP_NellWindow'
        skin = json.loads((scans/'NellOptics.json').read_text())['skin'] if portrait else None
        radius = skin['radius'] if portrait else (1.,.51,.35)
        for key,value in (
            ('surface_albedo',u.LinearColor(.54,.263,.186,1.)),
            ('mean_free_path_color',u.LinearColor(*radius,1.)),
            ('mean_free_path_distance',skin['distance_cm'] if portrait else .084),
            ('world_unit_scale',.1 if portrait else 1.),
            ('tint',u.LinearColor(.89,.79,.71,1.)),
            ('roughness0',lobes[0]),('roughness1',lobes[1]),('lobe_mix',lobes[2]),
        ):
            settings.set_editor_property(key,value)
        if portrait:
            settings.set_editor_property('boundary_color_bleed',u.LinearColor(1.,.69,.55,1.))
            settings.set_editor_property('transmission_tint_color',u.LinearColor(1.,.48,.31,1.))
        profile.set_editor_property('settings',settings)
        if lib.save_loaded_asset(profile,False):
            u.log('ORRA_CREATED '+path)
            return profile
    except Exception as exc:
        # Some editor builds do not expose UFactory or the profile settings
        # to Python. Keep the existing warm subsurface shading in that case.
        u.log_warning('Nell profile unavailable, using subsurface shading: '+str(exc))
    return None

skin_profile=None if eyes_only or groom_only or fabric_only else build_skin_profile()
wardrobe=('Wool','Silk','Cotton','Hide','Cloth')
hands=('HandSkin','Nail','Glove')
weather_surfaces=(*wardrobe,'Skin','NellFace','Lip',*hands)
fabrics=('Wool','Silk','Cotton')
selection=(fabrics if fabric_only else hands if hands_only else ('YardHair',) if groom_only else portrait if portrait_only else weather_surfaces if weather_only else (*nell,*portrait,'YardHair',*hands) if nell_only else ('Orra','Cast','Water','Veil','Mist',*surface,*portrait,'YardHair',*hands))
# Give the narrow lobe 24% of the profile. Refit the combined width
# against the source F0 and peak below, including on the dry face.
skin_shader=runpy.run_path(str(Path(__file__).with_name('nell_skin_shader.py')))
window_lobes=skin_shader['LOBES']
if 'NellFace' in selection or 'Lip' in selection:
    window_profile=build_skin_profile('SSP_NellWindow',window_lobes)
    if not window_profile:
        raise RuntimeError('Missing Nell Window dual-lobe skin profile')
for name_key in (*selection,'Lace') if 'Cotton' in selection else selection:
    lace=name_key=='Lace'
    short='Cotton' if lace else name_key
    name='M_'+name_key
    path=root+name
    base=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,'/Game/Orra',u.Material,u.MaterialFactoryNew())
    mel.delete_all_material_expressions(base)
    base.set_editor_property('two_sided', True)
    def node(cls,x,y):
        return mel.create_material_expression(base,getattr(u,'MaterialExpression'+cls),x,y)
    def scalar(value,x,y):
        n=node('Constant',x,y)
        n.set_editor_property('r',value)
        return n
    def link(a,b,inp='',out=''):
        assert mel.connect_material_expressions(a,out,b,inp), (a,b,inp,out)
    def output(n,prop,out=''):
        assert mel.connect_material_property(n,out,getattr(u.MaterialProperty,'MP_'+prop)),prop
    def op(kind,a,b,x,y,chan=''):
        n=node(kind,x,y)
        link(a,n,'A',chan)
        link(b,n,'B')
        return n
    # YardExposure = recent shower, exertion history, accumulated grit, active.
    # Material defaults keep the standalone portrait and other actors unchanged.
    def weather_vector(label,x,y):
        v=node('VectorParameter',x,y)
        v.set_editor_property('parameter_name',label)
        v.set_editor_property('default_value',u.LinearColor(0.,0.,0.,0.))
        return v
    def zone_coord(x,y,index=1):
        uv=node('TextureCoordinate',x-220,y)
        uv.set_editor_property('coordinate_index',index)
        zone=node('ComponentMask',x,y)
        for ch in 'rgba':
            zone.set_editor_property(ch,ch=='g')
        link(uv,zone)
        return zone
    def bounded_value(value,x,y):
        n=node('Saturate',x,y)
        link(value,n)
        return n
    def scaled(value,amount,x,y,channel=''):
        return op('Multiply',value,scalar(amount,x-155,y+115),x,y,channel)
    def modulate(value,mask,amount,x,y):
        # Multiply by (1 + amount * mask). Zero exposure is exactly neutral.
        gain=op('Add',scaled(mask,amount,x-385,y+85),scalar(1.,x-365,y+280),x-190,y+130)
        return op('Multiply',value,gain,x,y)
    def sample(key,y):
        n=node('TextureSample',-1950,y)
        n.set_editor_property('texture',assets[texture_family.get(short,short)+'_'+key])
        mode={'diff':'COLOR','nor_dx':'NORMAL','arm':'MASKS'}[key]
        n.set_editor_property('sampler_type',getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
        return n
    painted=short in ('NellFace','Lip','HandSkin')
    vert=node('VertexColor',-2510 if painted else -1650,0)
    if short=='Mist':
        base.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
        base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        output(op('Multiply',vert,scalar(1.4,-1150,100),-918,90),'EMISSIVE_COLOR')
        output(vert,'OPACITY','A')
        assert lib.save_loaded_asset(base,False)
        u.log('ORRA_CREATED '+path)
        continue
    tint=node('VectorParameter',-2510 if painted else -1660,217)
    tint.set_editor_property('parameter_name','Tint')
    tint.set_editor_property('default_value',u.LinearColor(1.,1.,1.,1.))
    albedo=op('Multiply',vert,tint,-2200 if painted else -1340,0)
    if short in portrait or short in hands or short=='YardHair':
        def vec3(r,g,b,x,y):
            n=node('Constant3Vector',x,y)
            n.set_editor_property('constant',u.LinearColor(r,g,b,1.))
            return n
        def scale_value(n,factor,x,y,channel=''):
            return op('Multiply',n,scalar(factor,x-165,y+110),x,y,channel)
        def blend(a,b,alpha,x,y,channel='',b_channel=''):
            n=node('LinearInterpolate',x,y)
            link(a,n,'A')
            link(b,n,'B',b_channel)
            link(alpha,n,'Alpha',channel)
            return n
        def skin_sample(name,x,y):
            n=node('TextureSample',x,y)
            n.set_editor_property('texture',assets[name])
            n.set_editor_property('sampler_type',getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+skin_layers[name]))
            return n
        def strength(name,value,x,y):
            n=node('ScalarParameter',x,y)
            n.set_editor_property('parameter_name',name)
            n.set_editor_property('default_value',value)
            return n
        def pigment(name,rgb,x,y,*,is_linear=False):
            # Artist colours are sRGB. Unreal vector parameters are linear.
            def linear(v):
                c=v/255.
                return c/12.92 if c<=.04045 else ((c+.055)/1.055)**2.4
            n=node('VectorParameter',x,y)
            n.set_editor_property('parameter_name',name)
            n.set_editor_property('default_value',u.LinearColor(*(rgb if is_linear else map(linear,rgb)),1.))
            return n
        def profile_shading(weight):
            profile=window_profile if short in ('NellFace','Lip') else skin_profile
            if profile:
                try:
                    base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
                    base.set_editor_property('subsurface_profile',profile)
                    output(weight,'OPACITY')
                    return
                except Exception as exc:
                    if short in ('NellFace','Lip'):
                        raise
                    u.log_warning('Nell profile binding unavailable: '+str(exc))
            base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_SUBSURFACE)
            output(op('Multiply',col,vec3(.5,.168,.084,-645,1660),-397,1550),'SUBSURFACE_COLOR')
            # The fallback model reduces scatter as opacity increases.
            output(op('Subtract',scalar(1.,-789,1880),weight,-220,1850),'OPACITY')
        if short=='Tongue':
            col=op('Multiply',albedo,vec3(.26,.054,.048,-1220,290),-890,155)
            output(col,'BASE_COLOR')
            output(scalar(.35,-570,410),'ROUGHNESS')
            output(scalar(.32,-570,510),'SPECULAR')
            output(scalar(0.,-570,610),'METALLIC')
            profile_shading(scalar(.19,-570,790))
        elif short in hands:
            # NH hands carry linear Pigment on each vertex. The blend in A
            # belongs to the finger chart and must never drive emissive.
            base.set_editor_property('tangent_space_normal',True)
            uv=node('TextureCoordinate',-5120,-950)
            neutral=vec3(0.,0.,1.,-1680,600)
            exposure=weather_vector('YardExposure',-4940,2480)
            # UV1.x is signed area loss measured after the hand deformation.
            strain_uv=node('TextureCoordinate',-5180,2160)
            strain_uv.set_editor_property('coordinate_index',1)
            strain=node('ComponentMask',-4910,2160)
            for ch in 'rgba':strain.set_editor_property(ch,ch=='r')
            link(strain_uv,strain)
            up=node('VertexInterpolator',-4460,1740)
            link(op('DotProduct',node('VertexNormalWS',-4980,1680),
                    vec3(0.,0.,1.,-4980,1830),-4720,1710),up)
            catch=op('Add',scaled(up,.33,-4190,1780),scalar(.62,-4170,2010),-3920,1810)
            rain=op('Max',strength('Soak',0.,-4530,1490),
                    scaled(exposure,.86,-4480,2520,'R'),-4200,1500)
            water=op('Multiply',rain,catch,-3550,1620)
            if short=='HandSkin':
                water=op('Add',water,scaled(exposure,.084,-4060,2400,'G'),-3250,1710)
            water=bounded_value(water,-2990,1650)
            grime=modulate(scaled(exposure,.18,-4010,2740,'B'),water,-.74,-2550,2320)
            if short=='HandSkin':
                # Same 180 mm chart as nell_hand_skin.chart. Finger islands
                # avoid the facial marks and fade to pure Pigment at the pad.
                tone=skin_sample('NellPigment',-4920,-1920)
                detail=skin_sample('NellDetail',-4930,-1360)
                blood=op('Multiply',detail,strength('BlushStrength',.19,-4880,-1540),-4540,-1540,'G')
                tone=blend(tone,pigment('BlushTint',(196,118,104),-4600,-1910),blood,-4200,-1690)
                marks=op('Multiply',detail,strength('FreckleStrength',.17,-4690,-1020),-4290,-1210,'R')
                absorb=op('Multiply',marks,vec3(-.52,-.69,-.74,-3970,-1120),-3730,-1260)
                tone=op('Multiply',tone,op('Add',absorb,scalar(1.,-3510,-980),-3230,-1290),-2860,-1630)
                col=op('Multiply',blend(vert,tone,vert,-2370,-1390,'A'),tint,-2090,-1340)
                # The mesh supplies the resolved moving valley and a separate
                # vascular field. There is no static HC01 groove in this graph.
                def axis(v,ch,x,y):
                    m=node('ComponentMask',x,y)
                    for k in 'rgba':m.set_editor_property(k,k==ch)
                    link(v,m)
                    return m
                def fields(index,y):
                    field=node('TextureCoordinate',-5240,y)
                    field.set_editor_property('coordinate_index',index)
                    return axis(field,'r',-5020,y),axis(field,'g',-5020,y+155)
                oil,flush_field=fields(2,-670)
                retention,tag=fields(3,-195)
                # Seams where two folds meet can exceed .18 mm.
                relief_depth=axis(strain_uv,'g',-4460,-340)
                folds=bounded_value(relief_depth,-4170,-220)
                marked=scaled(tag,-1.,-4830,320)
                drift=bounded_value(op('Subtract',marked,scalar(1.,-4570,750),-4370,610),-4190,630)
                # Preserve local wetting and oil even when the wrist turns.
                # The pore map breaks up the thin film in material space.
                spray=op('Multiply',rain,retention,-4220,3540)
                pores=skin_sample('NellWindowRelief',-4970,3910)
                link(uv,pores,'UVs')
                patch=bounded_value(op('Add',scaled(pores,.71,-4550,3920,'R'),scalar(.645,-4580,4070),-4270,3920),-4090,3910)
                moisture=op('Multiply',spray,patch,-3950,3650)
                oil_gain=op('Add',strength('HandOil',.60,-4730,4380),
                            scaled(exposure,.35,-4720,4590,'G'),-4450,4420)
                sebum=op('Multiply',oil,oil_gain,-4200,4250)
                film=op('Add',scaled(sebum,.54,-3880,4200),scaled(moisture,.72,-3880,3970),-3530,4070)
                deposits=op('Multiply',drift,exposure,-4140,4740)
                soot=modulate(axis(deposits,'b',-3880,4730),spray,-.88,-3450,4670)
                grime=soot
                darkening=moisture
                water=bounded_value(film,-3310,4110)
                def knuckle_response(skin,flush_field,strain,folds):
                    flush=modulate(flush_field,strain,.029/.083,-2860,424)
                    # OrraKnuckle publishes inward motion as a fraction of .18 mm.
                    # Convert that displacement to nell_digit_folds.shader's
                    # pattern units. Strain is already included in the depth.
                    fold_gain=.26*.18/(.138*.73)
                    perfusion=op('Add',scaled(flush,.083,-2490,110),scaled(folds,fold_gain,-2460,-170),-2150,-323)
                    tinting=op('Multiply',perfusion,vec3(-.11,-.56,-.51,-2020,-548),-1760,-570)
                    return op('Multiply',skin,op('Add',tinting,scalar(1.,-1480,-480),-1260,-530),-950,-1210)
                col=knuckle_response(col,flush_field,strain,relief_depth)
                response=skin_sample('NellWindowResponse',-2220,1420)
                gloss=scaled(vert,.46,-2070,1850,'A')
                rough=blend(scalar(.52,-1830,1330),response,gloss,-1500,1330,'','R')
                spec=blend(scalar(.29,-1830,1560),response,gloss,-1500,1560,'','B')
                scatter=blend(scalar(.245,-1830,1790),response,gloss,-1500,1790,'','G')
                weight=op('Multiply',vert,strength('SkinRelief',.73,-2100,520),-1810,448,'A')
                # The saved Hand skin uses 45 percent of the facial strain
                # response. Preserve the three independent signed slopes.
                def strain_gain(value,offset,slope,x,y):
                    gain=op('Add',scalar(offset,x-480,y+150),scaled(strain,slope,x-510,y+320),x-238,y+150)
                    return op('Multiply',value,gain,x,y)
                weight=strain_gain(weight,.95,.0945,-1570,515)
                rough=strain_gain(rough,.96,.0297,-1260,1330)
                spec=strain_gain(spec,.97,-.0207,-1260,1560)
                relief=blend(neutral,pores,weight,-1390,620)
                # OrraKnuckle solves the tangent slope from the posed triangles.
                # Adding it again in screen space makes it change as the camera moves.
                absorption=op('Multiply',darkening,vec3(-.19,-.22,-.24,-960,-1740),-700,-1530)
                col=op('Multiply',col,op('Add',absorption,scalar(1.,-690,-1310),-516,-1520),-323,-1350)
                col=modulate(col,grime,-.81,-221,-1100)
                rough=modulate(rough,water,-.217,-510,1350)
                spec=modulate(spec,water,.24,-405,1630)
                # Retain dermal scattering across bending skin. The moving
                # banks supply most of the occlusion and the highlight roll.
                output(op('Subtract',scalar(1.,-955,2310),scaled(folds,.014,-995,2510),-640,2260),'AMBIENT_OCCLUSION')
                rough=modulate(rough,folds,.012,-720,1880)
                profile_shading(scatter)
            elif short=='Nail':
                # The oval shell has a painted free edge, side walls and
                # lunula. A thin dielectric film catches the window without
                # spreading the finger's red subsurface lobe onto keratin.
                base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
                # HC01 already holds the full linear nail pigment from the
                # saved material, including the warmer colour of the plate.
                col=albedo
                rough=modulate(strength('PlateRoughness',.41,-1260,960),water,-.115,-600,935)
                spec=strength('PlateSpecular',.34,-500,1190)
                # Sample a small unmarked patch of the normal atlas only.
                # Compress the grain along U to follow longitudinal growth.
                plate=skin_sample('NellWindowRelief',-2070,360)
                aspect=node('Constant2Vector',-2670,530)
                aspect.set_editor_property('r',1.82)
                aspect.set_editor_property('g',.82)
                link(op('Multiply',uv,aspect,-2370,277),plate,'UVs')
                relief=blend(neutral,plate,strength('KeratinGrain',.159,-1560,710),-1210,526)
                coat=op('Add',strength('PlateFilm',.16,-1130,1810),scaled(water,.43,-1110,2110),-705,1770)
                output(coat,'CUSTOM_DATA0')
                output(modulate(scalar(.23,-1300,2380),water,-.17,-620,2360),'CUSTOM_DATA1')
            else:
                # GR01 retains Blender's split Rest UVs at the original
                # triangle corners. The two residuals restore half-UV precision.
                base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
                root_z=node('TextureCoordinate',-3830,-500)
                root_z.set_editor_property('coordinate_index',3)
                low=node('AppendVector',-3400,-670)
                for source,pin,y in [(strain_uv,'A',-900),(root_z,'B',-540)]:
                    residue=node('ComponentMask',-3620,y)
                    for ch in 'rgba': residue.set_editor_property(ch,ch=='g')
                    link(source,residue)
                    link(residue,low,pin)
                rest=op('Add',uv,scaled(low,1./1024.,-3220,-695),-3000,-610)
                scan=node('TextureSample',-2730,-670)
                scan.set_editor_property('texture',assets['Hide_diff'])
                scan.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_COLOR)
                link(rest,scan,'UVs')
                lum=op('DotProduct',scan,vec3(.2126,.7152,.0722,-2490,-900),-2230,-730)
                dye=blend(scalar(1.,-2300,-1470),scaled(lum,11.,-2220,-1130),
                          strength('GloveDye',.42,-2160,-1000),-1830,-1290)
                # Both finger sheaths and fitted palm use Glove seams.
                # nell_full.surface adds the 186/m Kid leather variation.
                # nell_rain.fitted_gloves and nell_closure add fine hide.
                textile_shader=runpy.run_path(str(Path(__file__).with_name('nell_textile_shader.py')))['wire']
                pebble=node('Custom',-2400,540)
                pebble.set_editor_property('description','Pressed kid leather')
                pebble.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
                for index,key in ((2,'RestXY'),(3,'RestZ')):
                    coord=node('TextureCoordinate',-2950,380+185*(index-2))
                    coord.set_editor_property('coordinate_index',index)
                    mel.add_custom_input(pebble,key)
                    link(coord,pebble,key)
                mel.add_custom_input(pebble,'Luma')
                link(lum,pebble,'Luma')
                mel.add_custom_input(pebble,'PosedCm')
                link(node('WorldPosition',-2950,790),pebble,'PosedCm')
                textile_shader(pebble, 'NellGloveGrain')
                grain=op('Multiply',pebble,vec3(1.,1.,0.,-2090,730),-1820,521)
                mask=node('ComponentMask',-1800,945)
                for ch in 'rgba':mask.set_editor_property(ch,ch=='b')
                link(pebble,mask)
                col=modulate(op('Multiply',albedo,dye,-1130,-1060),grime,-.2,-405,-830)
                tension=modulate(strength('HideRelief',.56,-1630,100),strain,.14,-1090,153)
                relief=op('Add',neutral,op('Multiply',grain,tension,-871,362),-658,187)
                rough=op('Multiply',strength('HideBase',1.,-1610,1190),mask,-1220,815)
                spec=strength('HideSpecular',.50,-507,1510)
                film=node('Custom',-1570,2250)
                film.set_editor_property('description','Water coating on glove seams')
                film.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
                rest_xy=node('TextureCoordinate',-2600,2250)
                rest_xy.set_editor_property('coordinate_index',2)
                for key,source in [('RestXY',rest_xy),('RestZ',root_z),('Wet',water)]:
                    mel.add_custom_input(film,key)
                    link(source,film,key)
                # Rest-space noise uses the same physical scale as the other
                # leather panels. A dry glove has no additional clear coat.
                textile_shader(film, 'NellGloveWetFilm')
                output(op('Multiply',film,strength('GloveCoat',.43,-1370,2540),-920,2280),'CUSTOM_DATA0')
                output(strength('GloveCoatWidth',.25,-910,2460),'CUSTOM_DATA1')
            normal=node('Normalize',-247,381)
            link(relief,normal)
            output(normal,'NORMAL')
            output(col,'BASE_COLOR')
            output(bounded_value(op('Add',rough,scaled(grime,.102,-706,2070),-281,1120),-105,990),'ROUGHNESS')
            output(spec,'SPECULAR')
            output(scalar(0.,-117,1550),'METALLIC')
        elif short=='YardHair':
            optics=json.loads((scans/'NellOptics.json').read_text())
            lo,hi,wide,close=optics['width']
            radial=optics['Radial Roughness']
            fly=optics['flyaway']
            if fly['Coat']!=0 or fly['IOR']!=optics['IOR'] or len(fly['Color'])!=3:
                raise ValueError('Unexpected Scattered fibres coating, IOR or dye')
            if not (0<lo<hi and 0<close<=wide<1 and optics['Coat']==0):
                raise ValueError('Unsupported Night fibre settings')
            # OrraGroom supplies real along-fibre tangents for both the
            # fitted locks and the followers. Leave their split normals
            # undisturbed. Each bundle already has its own pigment.
            base.set_editor_property('tangent_space_normal',True)
            output(vec3(1.,0.,0.,-520,1150),'TANGENT')
            shaft=node('TextureCoordinate',-2360,1990)
            shaft.set_editor_property('coordinate_index',1)
            # The original brow/lash tubes and eyelid rims share this slot
            # with the scalp groom. OrraGroom marks the NP01 rows in UV2.
            atlas=node('TextureCoordinate',-3090,1570)
            atlas.set_editor_property('coordinate_index',2)
            lock_xy=node('TextureCoordinate',-4080,3750)
            lock_xy.set_editor_property('coordinate_index',3)
            wire=runpy.run_path(str(Path(__file__).with_name('nell_hair_shader.py')))['wire']
            def hair_math(label,result,inputs,function,x,y):
                h=node('Custom',x,y)
                h.set_editor_property('description',label)
                h.set_editor_property('output_type',getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(result)))
                for pin,value in inputs:
                    mel.add_custom_input(h,pin)
                    link(value,h,pin)
                wire(h,function)
                return h
            # A negative chart identifies only the deforming NG03 tubes.
            # Their current positions are already in the vertex buffer.
            motion=hair_math('NG03 previous local displacement',3,
                [('Chart',atlas),('DeltaYZ',lock_xy)],'NellStrandHistory',-2800,4220)
            history=node('PreviousFrameSwitch',-1450,4220)
            link(vec3(0.,0.,0.,-2000,4100),history,'Current Frame')
            link(motion,history,'Previous Frame')
            facial=hair_math('NP01 facial tubes',1,[('Chart',atlas)],
                'NellFacialTubes',-2870,1570)
            solid=hair_math('NL01 solid Chestnut',1,[('Chart',atlas)],
                'NellSolidChestnut',-3180,3290)
            explicit=hair_math('Free strands and feathered roots',1,[('Chart',atlas),('Dye',vert)],
                'NellFeatheredRoots',-3020,3610)
            output(scalar(0.,-500,750),'METALLIC')
            soak=node('Saturate',-1820,-635)
            link(strength('Soak',0.,-2170,-640),soak)
            # A camera pixel integrates the near and far sides of a fibre.
            # Remove the along-strand component before averaging marginal
            # normals, retaining the individual strand tangent and curvature.
            cylinder=node('Custom',-1210,1750)
            cylinder.set_editor_property('description','Fibre cross section')
            cylinder.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
            mel.add_custom_input(cylinder,'ViewDir')
            link(node('CameraVectorWS',-1690,1760),cylinder,'ViewDir')
            wire(cylinder,'NellCrossSection')
            # A flat tangent normal preserves the transported geometric
            # normal instead of turning the lash and wet rim toward camera.
            tubenormal=blend(cylinder,vec3(0.,0.,1.,-940,1880),facial,-550,1680)
            # NG03 carries uniform integer bytes on every vertex of each
            # shaft. Reconstruct the Cycles Hair Info random value before
            # evaluating the saved LINEAR ramp, preserving its dark end.
            def fibre_input(description,kind,function,y):
                n=node('Custom',-2510,y)
                n.set_editor_property('description',description)
                n.set_editor_property('output_type',getattr(u.CustomMaterialOutputType,'CMOT_'+kind))
                mel.add_custom_input(n,'PackedDye')
                link(vert,n,'PackedDye')
                wire(n,function)
                return n
            variation=fibre_input('NG03 strand coordinate','FLOAT1','NellStrandCoordinate',1300)
            scattered=fibre_input('NG03 Scattered fibres','FLOAT1',
                'NellScattered',2350)
            dye=fibre_input('NG03 Night strand pigment','FLOAT3','NellNightDye',-980)
            mel.add_custom_input(dye,'Shade')
            link(variation,dye,'Shade')
            mel.add_custom_input(dye,'FlyColor')
            link(vec3(*fly['Color'],-2820,-770),dye,'FlyColor')
            # Keep all of the Cycles dye and the original roughness seed.
            # Unlike the transmitting BSDF, the opaque tube returns all of
            # its upper ramp directly to the viewer. Reduce this excess
            # above the authored .88 knot without darkening the base.
            high=strength('LightFibreReturn',.48,-1960,-1710)
            # Integral of the two linear segments under the same return
            # law. Keep the actual dye on resolved strands. At distance
            # a footprint also contains the pigmented fibres behind it.
            mean=hair_math('Night dye integral',3,[('HighReturn',high)],'NellDyeIntegral',-2760,-1890)
            copper=pigment('CopperTransmission',(2.30,2.10,.48),-1720,-410,is_linear=True)
            # Night's Chestnut shader has no wash of grey dye in rain.
            # Keep the distinct wet response for the facial tubes only.
            wet_lash=op('Multiply',albedo,vec3(.43,.44,.47,-1620,-1350),-1170,-1260)
            # In the source facial tubes only the inferior wet margins
            # carry pink pigment (red 107/255 vs at most 45/255). Preserve
            # their authored colour even when the surrounding lashes soak.
            rim=hair_math('NP01 lower tear margin',1,[('Tube',facial),('Dye',vert)],
                'NellLowerMargin',-1690,-2020)
            brow=scale_value(blend(albedo,wet_lash,soak,-860,-925),.53,-682,-1060)
            brow=blend(brow,albedo,rim,-570,-1340)
            # Blender's projected pixels per mm, measured at delivery size.
            # PixelDepth is in centimetres. No dependence on sample count.
            far=node('Custom',-1660,373)
            far.set_editor_property('description','Night hair projected coverage')
            far.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
            unresolved=node('Custom',-1900,1940)
            unresolved.set_editor_property('description','Projected fibre footprint')
            unresolved.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
            for inlet,src in [('FocalPx',strength('FocalPixels',2820.,-2330,260)),
                              ('DepthCM',node('PixelDepth',-2330,560))]:
                mel.add_custom_input(far,inlet)
                link(src,far,inlet)
                mel.add_custom_input(unresolved,inlet)
                link(src,unresolved,inlet)
            mel.add_custom_input(unresolved,'Shaft')
            link(shaft,unresolved,'Shaft')
            mel.add_custom_input(unresolved,'Chart')
            link(atlas,unresolved,'Chart')
            wire(unresolved,'NellFootprint')
            response=hair_math('Pigmented fibre return',3,
                [('DyeRGB',dye),('HighReturn',high),('Average',mean),('Coverage',unresolved),
                 ('Loose',scattered)],'NellFibreReturn',-1520,-1520)
            chestnut=op('Multiply',op('Multiply',response,tint,-2040,-620),copper,-1110,-202)
            for pin,value in [('Upper',hi),('Span',hi-lo)]:
                mel.add_custom_input(far,pin)
                link(scalar(value,-2330,770 if pin=='Upper' else 940),far,pin)
            wire(far,'NellWideCoverage')
            # nell_fibre_finish: both noise scales travel on the authored
            # rest cylinder. Suppress frequencies above the pixel footprint.
            field=hair_math('NL01 Along the lock',4,
                [('Chart',atlas),('LockXY',lock_xy),('Wide',far),('PosedCm',node('WorldPosition',-4110,3990))],'NellLockGrain',-2570,3890)
            # NL01's visible triangles are individual shafts too. A
            # facet normal on these thin filaments produced narrow bright
            # lines that switched sides as the head turned. Integrate the
            # cross-section before applying the authored grain relief.
            locknormal=hair_math('NL01 Fibre relief',3,
                [('Grain',field),('SectionN',cylinder),('Coverage',unresolved)],'NellLockNormal',-1720,3970)
            output(blend(tubenormal,locknormal,solid,-352,1760),'NORMAL')
            undercoat=op('Multiply',op('Multiply',mean,tint,-2050,-1850),copper,-1690,-1810)
            lockdye=hair_math('Chestnut melanin',3,
                [('Grain',field),('Dye',albedo),('Undercoat',undercoat),('Coverage',unresolved)],'NellMelanin',-1710,3650)
            loose=blend(albedo,undercoat,scale_value(unresolved,.77,-1470,-720),-1090,-625)
            chestnut=blend(chestnut,loose,explicit,-890,-570)
            chestnut=blend(chestnut,lockdye,solid,-678,-485)
            # Forward scattering approximation. Colour stays in the lit
            # path. Real space between shafts transmits through the mask.
            base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
            illuminant=weather_vector('FibreIncident',-1980,-2470)
            illuminant.set_editor_property('default_value',u.LinearColor(.82,.46,.38,1.))
            return_light=hair_math('Chestnut forward scatter',3,
                [('Incident',illuminant),('ToCamera',node('CameraVectorWS',-1990,-2780)),
                 ('Pigment',chestnut),('Bundle',solid),('Coverage',unresolved)],'NellForwardScatter',-1160,-2180)
            output(blend(return_light,brow,facial,-455,-220),'BASE_COLOR')
            # For the underlying lobe combine the two
            # measured angular widths in quadrature. Derive the stable
            # strand variation from the constant shaft dye, never time.
            jitter=optics['Random Roughness']
            spread=blend(scalar(jitter,-1890,2580),scalar(fly['Random Roughness'],-1890,2690),scattered,-1620,2520)
            signed_random=op('Subtract',scale_value(variation,2.,-1450,1230),scalar(1.,-1450,1080),-1220,1170)
            factor=op('Add',scalar(1.,-1070,1340),op('Multiply',spread,signed_random,-1030,1150),-829,1320)
            longitudinal=op('Add',strength('DryFibre',close,-2010,890),scale_value(far,wide-close,-1880,680),-1610,795)
            # Only the main Chestnut layer has the lens-dependent ramp.
            longitudinal=blend(longitudinal,strength('FlyawayRoughness',fly['Roughness'],-1760,2810),scattered,-1420,2790)
            radial2=blend(scalar(radial**2,-1760,3010),scalar(fly['Radial Roughness']**2,-1760,3140),scattered,-1420,3020)
            # An 80 micron shaft covers a fraction of a pixel at distance.
            # Average the roughness jitter of unresolved shafts and include
            # their spread in growth direction in the longitudinal lobe.
            factor=blend(factor,scalar(1.,-1400,2200),scale_value(unresolved,.79,-1600,2340),-1090,1800)
            longitudinal=op('Add',longitudinal,scale_value(unresolved,.059,-1300,2010),-1380,570)
            variance=op('Add',scale_value(op('Multiply',longitudinal,longitudinal,-1460,730),.5,-1190,800),
                        scale_value(radial2,.5,-1420,970),-963,910)
            # Tangent X runs along the shaft. UE's GGX slopes are
            # alpha*(1+A) and alpha*(1-A). Recover the narrower longitudinal
            # lobe and broader radial one from the two Blender roughnesses.
            # A positive hardcoded anisotropy had these axes reversed.
            aspect=op('Divide',radial2,variance,-570,1250)
            axis=op('Subtract',scalar(1.,-755,1440),aspect,-360,1320)
            strand_axis=op('Multiply',axis,strength('FibreAnisotropy',1.,-355,1490),-170,1310)
            lock_axis=blend(scalar(.65,-605,2660),strand_axis,unresolved,-530,2480)
            strand_axis=blend(strand_axis,lock_axis,solid,-360,2540)
            lash_axis=modulate(strength('LashAnisotropy',-.65,-365,1080),rim,-1.,-140,1070)
            output(blend(strand_axis,lash_axis,facial,-45,965),'ANISOTROPY')
            rms=node('SquareRoot',-845,1050)
            link(variance,rms)
            strand_width=op('Multiply',rms,factor,-675,890)
            # Combine the fine interrupted coating with the principal
            # reflection. Its coverage follows actual rain on the actor.
            width=hair_math('Chestnut scattered light',1,
                [('Grain',field),('R',strand_width),('Wet',soak)],'NellCoatWidth',-1650,4270)
            loose_width=op('Add',scale_value(strand_width,.54,-1610,4530),scalar(.246,-1440,4640),-1130,4470)
            strand_width=blend(blend(strand_width,loose_width,explicit,-765,4100),width,solid,-590,3830)
            lash_width=blend(strength('LashRoughness',.39,-1440,1460),
                             scalar(.39*(1.-.59),-1440,1610),soak,-1080,1390)
            lash_width=op('Add',lash_width,scale_value(far,.061,-950,1490),-650,1350)
            lash_width=blend(lash_width,strength('TearMarginRoughness',.19,-940,1640),rim,-480,1450)
            output(blend(strand_width,lash_width,facial,-425,293),'ROUGHNESS')
            # A second, broader dielectric reflection. Average away the
            # bright ridge on subpixel fibres. Preserve the wet lash sill.
            veil=modulate(strength('FibreCoat',.16,-1280,5540),unresolved,-.58,-1020,5490)
            top=op('Add',scaled(longitudinal,.62,-1420,5890),scalar(.198,-1370,6080),-1040,5880)
            output(blend(veil,scaled(rim,.24,-970,5640),facial,-720,5550),'CUSTOM_DATA0')
            output(blend(top,lash_width,facial,-720,5890),'CUSTOM_DATA1')
            # Average the Fresnel term across the visible half cylinder.
            ior=optics['IOR']
            face_f0=((ior-1.)/(ior+1.))**2
            # The rear bank includes many overlapping, nearly parallel
            # tubes. Attenuate the unresolved specular lobe independently
            # of the copper transmission and individually visible shafts.
            strand_reflection=strength('FibreSpecular',face_f0*(2./3.141592654)/.08,-782,460)
            strand_reflection=modulate(strand_reflection,unresolved,-.28,-576,406)
            # The close, overlapping shafts in the backlit part of the
            # groom share a pixel. Avoid returning the whole light per tube.
            strand_reflection=modulate(strand_reflection,op('Subtract',scalar(1.,-1140,3220),far,-920,3120),-.31,-571,3190)
            lock_spec=hair_math('Chestnut soft reflections',1,
                [('Grain',field),('R',strand_reflection),('Coverage',unresolved)],
                'NellReflections',-1350,4920)
            loose_spec=blend(scalar(.24,-1260,5090),strand_reflection,unresolved,-1080,4850)
            strand_reflection=blend(blend(strand_reflection,loose_spec,explicit,-750,4710),
                                    lock_spec,solid,-575,4390)
            # A brow or lash narrower than a sample should not return the
            # full window in every covered pixel.
            lash_return=modulate(strength('LashSpecular',.22,-973,733),unresolved,-.76,-702,733)
            lash_return=blend(lash_return,strength('TearMarginSpecular',.32,-930,889),rim,-515,790)
            output(blend(strand_reflection,lash_return,
                         facial,-408,552),'SPECULAR')
        elif short=='Eye':
            runpy.run_path(str(Path(__file__).with_name('nell_eye_layers.py')))['build'](
                u, mel, assets, base, blend, bounded_value, link, modulate, node, op, output, scalar,
                scale_value, scans, strength, tint, vec3, vert, zone_coord)
        else:
            is_lip=short=='Lip'
            # One transfer function spans skin and vermilion. The mask in B
            # defines the lip edge, so material boundaries cannot reveal it.
            base.set_editor_property('tangent_space_normal',True)
            night=json.loads((scans/'NellWindow.json').read_text())
            pigment_map=skin_sample('NellPigment',-4080,-1490)
            masks=skin_sample('NellDetail',-4080,-855)
            flush=op('Multiply',masks,strength('BlushStrength',night['BlushStrength'],-4030,-1115),-3680,-1180,'G')
            if not is_lip:
                # Lower lid skin follows the Rest chart through creasing.
                # Separate pooled colour under the lid from spots on top.
                orbit=skin_sample('NellOrbit',-5030,-1950)
                link(node('TextureCoordinate',-5240,-1920),orbit,'UVs')
                lower=op('Multiply',orbit,strength('LowerLidBalance',1.,-4730,-1510),-4340,-1440,'R')
                upper=scaled(orbit,1.,-4370,-2160,'G')
                malar=scaled(orbit,1.,-4330,-2440,'B')
            blood=pigment('BlushTint',night['BlushTint'],-3700,-1510,is_linear=True)
            flushed=blend(pigment_map,blood,flush,-3380,-1380)
            lip=op('Multiply',masks,strength('LipStrength',night['LipStrength'],-3930,-450),-3330,-813,'B')
            mouth=pigment('LipTint',night['LipTint'],-3300,-1100,is_linear=True)
            skin=blend(flushed,mouth,lip,-3000,-1280)
            coverage=node('Custom',-3240,-450)
            coverage.set_editor_property('description','Nell • freckle coverage')
            coverage.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
            for key,value,channel in (
                ('RestDensity',masks,'R'),
                ('EdgeDensity',skin_sample('NellFreckle',-4070,-350),'R'),
                ('FreckleStrength',strength('FreckleStrength',night['FreckleStrength'],-3620,-30),'')):
                mel.add_custom_input(coverage,key)
                link(value,coverage,key,channel)
            skin_shader['wire'](coverage)
            absorb=op('Multiply',coverage,vec3(-.52,-.69,-.74,-3050,-354),-2730,-530)
            transmitted=op('Add',absorb,scalar(1.,-2610,-320),-2440,-500)
            speckled=op('Multiply',skin,transmitted,-2110,-1040)
            # A linear half-gain in RGB encodes the undertone and perfusion
            # from the Night rig. Apply after pigment, before the actor tint.
            tone=skin_sample('NellWindowTone',-2950,-1910)
            gain=scale_value(tone,2.,-2500,-1770)
            if not is_lip:
                # Blend only perfusion toward its neighbourhood average.
                # Preserve the pigment, freckles, wetness and normal maps.
                nearby=skin_sample('NellWindowTone',-3150,-2410)
                nearby.set_editor_property('mip_value_mode',u.TextureMipValueMode.TMVM_MIP_BIAS)
                nearby.set_editor_property('const_mip_value',2)
                soften=bounded_value(op('Add',scaled(lower,.46,-3050,-2780),
                                        scaled(malar,.29,-3050,-2960),-2760,-2770),-2520,-2790)
                # Diffuse the blood field across the whole face including
                # the jaw and forehead. Freckles and relief stay full-res.
                soften=modulate(scalar(.32,-2740,-3100),soften,2.125,-2470,-2790)
                gain=blend(gain,scale_value(nearby,2.,-2670,-2400),soften,-2200,-2060)
                # The Night pigment already contains the colour below
                # the eyes. Preserve that hue as the lower lid bunches.
                # The lid already casts a real shadow and the Night skin
                # atlas includes socket colour. Keep the mobile upper fold
                # translucent and carry warm diffuse return up to the sill.
                gain=modulate(gain,upper,-.11,-1540,-2450)
                sill=op('Multiply',lower,vec3(.14,.085,.067,-1980,-2160),-1640,-2170)
                gain=op('Multiply',gain,op('Add',sill,scalar(1.,-1520,-2240),-1300,-2110),-1010,-2340)
            # In Night, perfusion and undertones also affect the transition
            # from the painted Rest texture into vertex pigment.
            basal=blend(vert,speckled,vert,-2100,-1380,'A')
            warmed=op('Multiply',basal,gain,-2090,-1510)
            perfused=blend(basal,warmed,strength('WindowTone',1.,-2100,-1190),-1810,-1230)
            col=op('Multiply',perfused,tint,-1770,-811)

            # Rain on the face responds to the posed surface. Use the existing
            # Window film islands and lip wet margin in rest space so individual
            # highlights do not skate over the lips when she turns her head.
            exposure=weather_vector('YardExposure',-4560,670)
            # Retained rain already encodes shelter in Blender's rest chart.
            rain=blend(strength('Soak',0.,-4330,434),exposure,exposure,-3790,474,'A','R')
            response=skin_sample('NellWindowResponse',-3970,1430)
            # The response atlas contains the oily/dry distribution. After
            # running, evaporation follows Winded while the cloth stays damp.
            surface_fields=skin_sample('NellWindowFilm',-4900,965)
            link(node('TextureCoordinate',-5200,1065),surface_fields,'UVs')
            oil=op('Multiply',surface_fields,strength('SurfaceOil',night['NightOil'],-4380,1050),-4130,980,'R')
            heat=op('Multiply',response,scaled(exposure,.54,-4240,1130,'G'),-3710,1200,'B')
            moisture=op('Multiply',surface_fields,rain,-3680,595,'G')
            wetness=bounded_value(op('Add',moisture,heat,-3440,680),-3200,672)
            mix=op('Add',scaled(oil,.54,-3890,907),scaled(wetness,.72,-3500,977),-3100,975)
            film=bounded_value(mix,-2820,984)

            # Dust follows the outer cheek and temple masks. No dark dots are
            # derived from freckles, and the lip perimeter has zero deposition.
            residue=op('Multiply',exposure,zone_coord(-4130,1940),-3890,1935,'B')
            residue=op('Multiply',vert,residue,-3690,1900,'A')
            broken=op('Add',scaled(response,1.15,-3620,2120,'R'),scalar(.17,-3640,2310),-3360,2090)
            residue=op('Multiply',residue,bounded_value(broken,-3160,2070),-2940,1900)
            carbon=op('Multiply',surface_fields,strength('CoalSmoke',.72,-4060,2460),-3640,2480,'B')
            ash=op('Multiply',vert,carbon,-3120,2450,'A')
            grit=modulate(bounded_value(op('Add',residue,ash,-2870,2150),-2560,2090),wetness,-.88,-2350,1890)

            # Fade *every* property to the unregistered skin at the hairline,
            # neck and tear ducts. Never synthesize relief from freckles.
            relief=skin_sample('NellWindowRelief',-2570,627)
            amount=op('Multiply',vert,strength('ReliefStrength',night['ReliefStrength'],-2470,1043),-2060,925,'A')
            strain_uv=node('TextureCoordinate',-4940,3520)
            strain_uv.set_editor_property('coordinate_index',1)
            strain=node('ComponentMask',-4700,3510)
            for ch in 'rgba':strain.set_editor_property(ch,ch=='r')
            link(strain_uv,strain)
            def adapt(v,rest,slope,x,y):
                return op('Multiply',v,op('Add',scalar(rest,x-420,y+145),
                          scaled(strain,slope,x-460,y+330),x-215,y+160),x,y)
            amount=adapt(amount,.77 if is_lip else .95,.42 if is_lip else .21,-1890,3550)
            # Tissue strain changes the local relief. Pigment comes from
            # the saved Night blood, dermal and discoloration fields above.
            rough=blend(scalar(.47,-1730,1080),response,vert,-1490,1110,'A','R')
            scatter=blend(scalar(.32,-1730,1410),response,vert,-1490,1420,'A','G')
            specular=blend(scalar(.30,-1730,1750),response,vert,-1490,1760,'A','B')

            smooth=rough
            smooth=adapt(smooth,1.01 if is_lip else .96,.115 if is_lip else .066,-1100,3490)
            specular=adapt(specular,.97,-.046,-2504,3490)
            def wet_tint(colour,pressure,key,x,y):
                gain=vec3(*(v-1. for v in night[key]),x-480,y-175)
                delta=op('Multiply',gain,pressure,x-310,y-110)
                return op('Multiply',colour,op('Add',scalar(1.,x-310,y+75),delta,x-155,y),x,y)
            if not is_lip:
                # Keep the brow socket matte while leaving the mobile lid,
                # the ducts and the narrow reflected window on the sill.
                specular=modulate(specular,upper,-.47,-1920,3480)
                smooth=modulate(smooth,upper,.17,-805,3480)
                grit=modulate(grit,lower,-.86,-1510,2030)
                col=wet_tint(col,wetness,'Water',-845,-493)
                col=wet_tint(col,bounded_value(scaled(grit,1.31,-850,-210),-610,-170),'Soot',-307,-381)
                compression=bounded_value(strain,-895,3740)
                # The Rest mask identifies the lower lid. Only concave
                # parts of the posed skin get the full crease response.
                # UV1.y remains reserved for weather on the moving skin.
                valley=zone_coord(-1750,4220,index=2)
                perfusion_uv=node('TextureCoordinate',-2600,-3460)
                perfusion_uv.set_editor_property('coordinate_index',2)
                pulse=node('ComponentMask',-2340,-3500)
                for ch in 'rgba':pulse.set_editor_property(ch,ch=='r')
                link(perfusion_uv,pulse)
                blood_gate=op('Multiply',masks,pulse,-2140,-3490,'G')
                # Pressure and release redistribute colour locally. Derive
                # susceptibility from the existing painted vascular chart.
                change=op('Multiply',blood_gate,vec3(.065,-.152,-.125,-2240,-3820),-1920,-3540)
                col=op('Multiply',col,op('Add',scalar(1.,-1850,-3700),change,-1610,-3510),-1330,-3450)
                depth=modulate(scaled(lower,.10,-1510,4070),valley,4.2,-1230,4080)
                fold=modulate(depth,compression,.16,-900,4080)
                profile=node('Custom',-380,4070)
                profile.set_editor_property('description','Nell • local profile diffusion')
                profile.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
                for key,value in (('Source',scatter),('Sediment',grit),('Freckle',coverage),
                                  ('Compression',compression),('Fold',fold)):
                    mel.add_custom_input(profile,key)
                    link(value,profile,key)
                skin_shader['wire'](profile)
                scatter=profile
            output(col,'BASE_COLOR')

            # A profile exposes one F0, one roughness and a fixed lobe mix.
            # Preserve normal-incidence reflectance and the GGX peak of
            # Night's two layers. Rectangular lights and off-axis lobes
            # still integrate differently from the Cycles coat.
            lobes=node('Custom',-945,1730)
            lobes.set_editor_property('description','Night wet film over vermilion' if is_lip else 'Night sebum and rain over skin')
            lobes.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
            def lobe_input(key,value,channel=''):
                mel.add_custom_input(lobes,key)
                link(value,lobes,key,channel)
            lobe_input('SourceWidth',smooth)
            lobe_input('SourceLevel',specular)
            lobe_input('ChartWeight',vert,'A')
            if is_lip:
                # nell_labial and nell_window_light. The group in
                # nell_complexion only transfers colour and SSS to lips.
                # The two lip surfaces share a screen-space diffusion
                # profile. Limit bleeding at their authored contact band.
                seam=scaled(surface_fields,1.,-1250,2980,'A')
                scatter=modulate(scatter,seam,-.77,-775,2950)
                lobe_input('WetMargin',surface_fields,'A')
                lobe_input('RainLevel',rain)
            else:
                lobe_input('Cheek',malar)
                lobe_input('SkinFilm',film)
                lobe_input('Moisture',wetness)
                lobe_input('Sediment',grit)
                lobe_input('ToneFilm',tone,'A')
                lobe_input('FilmGain',strength('Film',night['Film'],-1490,2160))
            lobe_input('ProfileOpacity',scatter)
            skin_shader['wire'](lobes)
            def lobe_output(channel,y):
                mask=node('ComponentMask',-548,y)
                for ch in 'rgba':mask.set_editor_property(ch,ch==channel)
                link(lobes,mask)
                return mask
            output(lobe_output('r',1640),'ROUGHNESS')
            output(lobe_output('g',1840),'SPECULAR')
            if is_lip:
                perturbed=blend(vec3(0.,0.,1.,-1160,490),relief,amount,-301,649)
                normal=node('Normalize',-136,600)
                link(perturbed,normal)
            else:
                # Rest grain (nell_unlined._pores, seed 93171) reaches
                # both normals. Only the added ridge has different depth.
                # Projecting the ridge onto the combined Window relief at
                # 2–8 texels/pixel gives about .55 of the slope. Keep the
                # common pores and apply strain only to that component.
                normal=node('Custom',-320,610)
                normal.set_editor_property('description','Deformed pore, condensate and soot slopes')
                normal.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
                for key,value,channel in (
                    ('Strain',strain,''),('OrbitalFold',fold,''),
                    ('Chart',node('TextureCoordinate',-1780,5900),''),
                    ('PoreLip',strength('PoreLip',1.,-1730,6080),''),
                    ('RestGrain',relief,''),('PoreGain',amount,''),('ChartWeight',vert,'A'),
                    ('CoatShare',lobe_output('b',1220),''),('Moisture',wetness,''),
                    ('Sediment',grit,''),('PosedCm',node('WorldPosition',-875,340),'')):
                    mel.add_custom_input(normal,key)
                    link(value,normal,key,channel)
                skin_shader['wire'](normal)
            output(normal,'NORMAL')
            output(scalar(0.,-276,475),'METALLIC')
            profile_shading(scatter)
        runpy.run_path(str(Path(__file__).with_name('nell_motion_material.py')))['bind'](u,base,short,node,link,output,mel,history if short=='YardHair' else None)
        if short=='YardHair':
            # Validate the edited object before overwriting the saved graph.
            validate=runpy.run_path(str(Path(__file__).with_name('check-nell-materials.py')))
            validate['check_graph'](u,short)
        assert lib.save_loaded_asset(base,False)
        u.log('ORRA_CREATED '+path)
        continue
    col=albedo
    if short in surface:
        gain,strength,bump,scale,minimum,metal=surface[short]
        tex=sample('diff',-580)
        mask=sample('arm',610)
        output(mask,'AMBIENT_OCCLUSION','R')
        spec=.29 if short=='Skin' else .36 if short in ('Tress','Hair') else .56
        if short in fabrics:
            # Restore the low part of the half-precision vertex UV before
            # computing derivatives. The raised thread and its dye must
            # sample the same continuous pattern across the posed pleats.
            low_uv=node('TextureCoordinate',-3730,-520)
            low_uv.set_editor_property('coordinate_index',2)
            pattern=op('Add',node('TextureCoordinate',-3460,-840),
                       scaled(low_uv,1./1024.,-3440,-500),-3090,-770)
            link(pattern,tex,'UVs')
            link(pattern,mask,'UVs')
            # Art/nell_studio.dye, followed by Art/nell_textiles.FABRICS.
            # Pigment is already on each vertex. Only the luminance of the
            # crimson scan describes the thread, including on the dark puff.
            textiles=json.loads((scans/'NellTextiles.json').read_text())
            label={'Wool':'Jacquard','Silk':'Wine silk','Cotton':'Cotton lawn'}[short]
            bolt=textiles['fabrics'][label]
            reliefs=textiles['bumps'][label]
            gain,strength,motif=(12.,.72,.80) if short=='Wool' else (10.,.42,.42)
            roughness,sheen,fuzz=bolt['roughness'],bolt['sheen'],bolt['tint']
            spec,spacing=bolt['specular'],bolt['thread_scale']
            bump=reliefs['brocade']['strength']
            if reliefs['brocade']['height']!='Cloth_arm.jpg.Green' or reliefs['thread']['height']!='Thread variation.Factor':
                raise ValueError('Unrecognized Blender textile height source '+label)
            depth=100.*reliefs['thread']['distance']*reliefs['thread']['strength']
            ground=100.*reliefs['brocade']['distance']*bump
            brocade=scaled(mask,1.,-2920,-1530,'G')
            def cloth_rgb(rgb,x,y):
                n=node('Constant3Vector',x,y)
                n.set_editor_property('constant',u.LinearColor(*rgb,1.))
                return n
            def affine(src,m,b,x,y,channel=''):
                return op('Add',scaled(src,m,x-220,y,channel),scalar(b,x-180,y+240),x,y)
            lum=op('DotProduct',tex,cloth_rgb((.2126,.7152,.0722),-1780,-270),-1520,-590)
            diffuse=affine(lum,gain*strength,1.-strength,-1030,-590)
            motif01=bounded_value(affine(mask,1./.27,-.62/.27,-1400,480,'G'),-1210,480)
            weave=affine(motif01,.96,.57,-850,480)
            relief=affine(weave,motif,1.-motif,-509,480)
            dye=op('Multiply',diffuse,relief,-390,-480)
            col=op('Multiply',albedo,dye,-164,-340)

            # UV0 is the Night pattern in bind space. Filter the yarn at
            # distance, and derive its slope in posed centimetres, as for
            # the leather. The same height drives ground/float variation.
            textile_shader=runpy.run_path(str(Path(__file__).with_name('nell_textile_shader.py')))['wire']
            yarn=node('Custom',-2300,-1390)
            yarn.set_editor_property('description','Rest weave and raised threads')
            yarn.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
            for key,source in (('RestUV',pattern),('PosedCm',node('WorldPosition',-2820,-1160)),
                               ('WarpRate',scalar(spacing[0],-3040,-1680)),
                               ('WeftRate',scalar(spacing[1],-3040,-1850)),
                               ('DepthCm',scalar(depth,-2820,-980)),('Brocade',brocade),
                               ('GroundCm',scalar(ground,-2820,-825))):
                mel.add_custom_input(yarn,key)
                link(source,yarn,key)
            textile_shader(yarn, 'NellRaisedThreads')
            height=node('ComponentMask',-1960,-1310)
            for ch in 'rgba':height.set_editor_property(ch,ch=='b')
            link(yarn,height)
            grain=op('Add',weave,scaled(height,.46,-1670,-1290),-1340,-1270)
            response=bounded_value(affine(grain,1./.96,-.8/.96,-942,-1270),-731,-1270)
            smooth=affine(response,roughness[1]-roughness[0],roughness[0],-353,-1270)
            nap=affine(response,sheen[1]-sheen[0],sheen[0],-353,-1690)
            if lace:
                # The cutouts are modeled. Only these threads transmit backlight.
                base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
            elif short in ('Wool','Silk'):
                # ClothBxDF ignores the tangent and anisotropy buffer. Use
                # lit anisotropic GGX and a restrained fabric grazing return.
                base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_DEFAULT_LIT)
                warp=node('Custom',-1040,-2300)
                warp.set_editor_property('description','Night Rest weave quarter turn')
                warp.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
                for key,value in [('Chart',pattern),('PosedCm',node('WorldPosition',-1670,-2150))]:
                    mel.add_custom_input(warp,key)
                    link(value,warp,key)
                textile_shader(warp, 'NellWarpTangent')
                output(warp,'TANGENT')
                lo,hi=bolt['anisotropy']
                # Match the GGX axis ratio, whose parameterization differs.
                spread=node('Custom',-864,-2610)
                spread.set_editor_property('description','Thread anisotropy')
                spread.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
                mel.add_custom_input(spread,'Aniso')
                link(affine(response,hi-lo,lo,-1210,-2540),spread,'Aniso')
                textile_shader(spread, 'NellThreadAnisotropy')
                output(spread,'ANISOTROPY')
                # Couple the grazing tint to dye and local thread coverage.
                # It must darken in shadow and never emit light.
                fuzz_return=node('Custom',-429,-2270)
                fuzz_return.set_editor_property('description','Dyed fibre sheen')
                fuzz_return.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
                for key,value in (('Dye',col),('Fuzz',cloth_rgb(fuzz,-1050,-2700)),('Nap',nap),
                                  ('ViewDir',node('CameraVectorWS',-911,-2830)),
                                  ('SheenWidth',scalar(bolt['sheen_roughness'],-832,-3010)),
                                  ('DiffuseWidth',scalar(bolt['diffuse_roughness'],-830,-3210))):
                    mel.add_custom_input(fuzz_return,key)
                    link(value,fuzz_return,key)
                textile_shader(fuzz_return, 'NellDyedSheen')
                col=fuzz_return
            else:
                base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLOTH)
                output(cloth_rgb(fuzz,-134,-1860),'SUBSURFACE_COLOR')
                output(nap,'CUSTOM_DATA0')
        else:
            neutral=node('Desaturation',-1560,-591)
            link(tex,neutral)
            link(scalar(.94 if short in ('Cloth','Hide','Wood','Street') else .66,-1770,-280),neutral,'Fraction')
            raw=op('Multiply',neutral,scalar(gain*strength,-1500,-350),-1300,-591)
            factor=op('Add',raw,scalar(1.-strength,-1210,-321),-1000,-591)
            final=op('Multiply',factor,albedo,-756,-270)
            col=op('Multiply',mask,final,-514,-270,'R')
            rough=op('Multiply',mask,scalar(scale,-1730,972),-1470,755,'G')
            smooth=op('Add',rough,scalar(minimum,-1480,975),-1080,755)
        norm=None if short in fabrics else sample('nor_dx',1150)
        up=node('Constant3Vector',-1580,1300)
        up.set_editor_property('constant',u.LinearColor(0.,0.,1.,0.))
        blended=node('LinearInterpolate',-800,1160)
        link(up,blended,'A')
        if norm is not None:link(norm,blended,'B')
        weight=scalar(bump,-1190,1380)
        if short in ('Street','Slate','Wood'):
            # Secondary UV-scaled field for uneven pools and varnish wear
            uv=node('TextureCoordinate',-2210,1770)
            uv.set_editor_property('u_tiling',.281)
            uv.set_editor_property('v_tiling',.281)
            macro=sample('arm',1740)
            link(uv,macro,'UVs')
            dry=op('Multiply',macro,scalar(4.6,-1650,1760),-1430,1660,'G')
            dry=op('Add',dry,scalar(-2.18 if short!='Wood' else -2.0,-1440,1920),-1160,1680)
            bounded=node('Saturate',-935,1680)
            link(dry,bounded)
            wet=op('Add',op('Multiply',bounded,scalar(.67,-885,1940),-704,1760),scalar(.33,-701,2010),-494,1790)
            weight=op('Multiply',weight,wet,-520,1420)
            smooth=op('Multiply',smooth,wet,-331,825)
        if short in ('Skin','Hair','Cloth','Hide','Metal','Wood','Castle','Wool','Silk','Cotton','Tress'):
            # Persistent water film, broken by surface roughness. Upward
            # facing material collects water, sheltered folds stay dull.
            water=node('ScalarParameter',-2050,2590)
            water.set_editor_property('parameter_name','Soak')
            water.set_editor_property('default_value',0.)
            facing=node('VertexNormalWS',-2160,2150)
            axis=node('Constant3Vector',-2150,2320)
            axis.set_editor_property('constant',u.LinearColor(0.,0.,1.,0.))
            top=op('DotProduct',facing,axis,-1910,2170)
            interp=node('VertexInterpolator',-1790,2170)
            link(top,interp)
            top=op('Multiply',interp,scalar(.43,-1910,2400),-1620,2170)
            deposit=op('Add',top,scalar(.72,-1700,2400),-1450,2180)
            grain=op('Multiply',mask,scalar(-.58,-1690,2690),-1510,2510,'G')
            grain=op('Add',grain,scalar(1.35,-1490,2750),-1320,2530)
            field=op('Multiply',deposit,grain,-1100,2430)
            film=node('Saturate',-720,2530)
            link(op('Multiply',water,field,-915,2580),film)
            dye_film=film
            if short in wardrobe or short=='Skin':
                exposure=weather_vector('YardExposure',-2990,3210)
                if short in wardrobe:
                    # UV1.y moves with the weave. Integrate the four moisture
                    # differences from upper body through waist, middle, hem
                    # and boot. A flooded apron can leave the shoulders dry.
                    zone=zone_coord(-3340,2780)
                    steps=weather_vector('MoistureSteps',-3150,3590)
                    local=water
                    for i,band in enumerate('RGBA'):
                        y=2780+272*i
                        t=op('Subtract',zone,scalar(float(i),-2900,y+94),-2690,y)
                        part=op('Multiply',steps,bounded_value(t,-2500,y),-2320,y,band)
                        local=op('Add',local,part,-2080+185*i,y)
                    # More contact on the lower dress and footwear. Break
                    # up the tide mark in the same chart as the woven thread.
                    soil=bounded_value(op('Add',scaled(zone,.26,-2870,4090),
                                         scalar(.16,-2880,4280),-2620,4090),-2400,4090)
                else:
                    # Bare fingertips shed the free water before the garment.
                    spray=scaled(exposure,.81,-2670,3530,'R')
                    sweat=scaled(exposure,.11,-2670,3810,'G')
                    local=op('Max',water,op('Add',spray,sweat,-2360,3520),-2020,3290)
                    soil=scalar(.36,-2450,4110)
                film=bounded_value(op('Multiply',local,field,-1350,3190),-1130,3190)
                # FOrraFlex already corrects skirt dye against the shared
                # upper-body film in vertex colour. Avoid darkening it twice.
                if short in ('Skin','Hide'):
                    dye_film=film
                rough_patch=op('Add',scaled(mask,1.58,-2410,4390,'G'),
                               scalar(-.54,-2390,4590),-2160,4380)
                soil=op('Multiply',soil,bounded_value(rough_patch,-1980,4370),-1740,4070)
                residue=op('Multiply',exposure,soil,-1520,4080,'B')
                grit=modulate(residue,film,-.72,-950,4020)
                # A trace of cool mineral dust lightens dark fibres, while
                # on bare skin the same residue absorbs the returning light.
                dust=node('Constant3Vector',-884,3760)
                dust.set_editor_property('constant',u.LinearColor(.075,.064,.056,1.))
                stained=node('LinearInterpolate',-407,3550)
                link(col,stained,'A')
                link(dust,stained,'B')
                link(scaled(grit,.10 if short=='Skin' else .13,-669,4020),stained,'Alpha')
                col=stained
                smooth=bounded_value(op('Add',smooth,scaled(grit,.116,-674,3330),-476,3170),-260,3170)
                if short in ('Skin','Hide','Cloth'):
                    # Bound the specular response on knuckles and leather.
                    # Keep the legacy film parameterization for other actors.
                    soften=.56 if short=='Skin' else .43
                    film=modulate(film,scaled(exposure,1.,-1070,2850,'A'),-soften,-469,2760)
            def attenuate(val,k,y,coverage):
                attenuation=op('Multiply',coverage,scalar(-k,-530,y+200),-337,y+136)
                return op('Multiply',val,op('Add',attenuation,scalar(1.,-316,y+310),-146,y+136),53,y)
            if short in fabrics:
                # nell_rain.textile. Keep the upper film for colour because
                # OrraFlex already corrects the skirt's local water uptake.
                soaked=op('Multiply',col,cloth_rgb((.62,.60,.58),-680,-913),-484,-798)
                wet_dye=node('LinearInterpolate',-225,-846)
                link(col,wet_dye,'A')
                link(soaked,wet_dye,'B')
                link(dye_film,wet_dye,'Alpha')
                col=wet_dye
                smooth=attenuate(smooth,.32,892,film)
            else:
                col=attenuate(col,.09 if short=='Skin' else .32 if short=='Cloth' else .2,-436,dye_film)
                smooth=attenuate(smooth,.28 if short=='Tress' else .52 if short=='Skin' else .68,892,film)
            weight=attenuate(weight,.23,1498,film)
        if short in fabrics:
            slope=op('Multiply',yarn,cloth_rgb((1.,1.,0.),-986,1815),-751,1645)
            # Average the water coat with the cloth lobe. The native cloth
            # model has one specular lobe and reserves CustomData0 for nap.
            coat=scaled(film,.21,-960,1400)
            wet_width=node('LinearInterpolate',-405,905)
            link(smooth,wet_width,'A')
            link(scalar(.231,-827,856),wet_width,'B')
            link(coat,wet_width,'Alpha')
            smooth=wet_width
            slope=op('Multiply',slope,affine(coat,-1.,1.,-860,2034),-580,1780)
            blended=op('Add',up,slope,-510,1250)
        else:
            link(weight,blended,'Alpha')
        normal=node('Normalize',-259,1134)
        link(blended,normal)
        output(normal,'NORMAL')
        output(smooth,'ROUGHNESS')
        output(scalar(metal,-250,460),'METALLIC')
        if lace:
            output(scaled(col,textiles['lace']['transmission'],-202,1760),'SUBSURFACE_COLOR')
        output(scalar(spec,-250,597),'SPECULAR')
        if short=='Skin':
            base.set_editor_property('shading_model',u.MaterialShadingModel.MSM_SUBSURFACE)
            warm=node('Constant3Vector',-545,2180)
            warm.set_editor_property('constant',u.LinearColor(.52,.16,.073,0.))
            scatter=op('Multiply',albedo,warm,-257,2180)
            output(scatter,'SUBSURFACE_COLOR')
            output(scalar(.87,-250,2310),'OPACITY')
    else:
        output(scalar(.48,-260,501),'ROUGHNESS')
    if short in ('Water','Veil'):
        base.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        output(scalar(.49 if short=='Water' else .41,-260,700),'OPACITY')
    output(col,'BASE_COLOR')
    lamp=op('Multiply',vert,scalar(8.2,-1180,370),-905,252,'A')
    if short in ('Water','Veil'):
        lamp=op('Add',lamp,scalar(.68 if short=='Veil' else .29,-716,486),-517,234)
    if short not in nell:output(op('Multiply',albedo,lamp,-271,206),'EMISSIVE_COLOR')
    assert lib.save_loaded_asset(base,False)
    u.log('ORRA_CREATED '+path)
if not fabric_only and not portrait_only and not weather_only and not lib.does_asset_exist(root+'SaintOrra'):
    sub=u.get_editor_subsystem(u.LevelEditorSubsystem)
    if sub.new_level(root+'SaintOrra'):sub.save_current_level()

