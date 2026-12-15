"""Water and light response in a Maya standardSurface network.

All texture evaluation happens in Maya. The atlas writer samples connected
plugs, including placement, so an edit to the graph reaches the game.
"""
from maya import cmds as c
from rig import PARTS,label

def wire(a,b):
    c.connectAttr(a,b,force=True)

def colour(plug,rgb):
    c.setAttr(plug,*rgb,type='double3')

def uv(name,u,v,angle,offset):
    place=c.shadingNode('place2dTexture',asUtility=True,name=name+'Grain')
    c.setAttr(place+'.repeatUV',u,v,type='double2')
    c.setAttr(place+'.rotateUV',angle)
    c.setAttr(place+'.offset',offset,.71*offset,type='double2')
    return place

def paint(place,name,kind):
    node=c.shadingNode(kind,asTexture=True,name=name)
    wire(place+'.outUV',node+'.uvCoord')
    wire(place+'.outUvFilterSize',node+'.uvFilterSize')
    return node

def mix(name,control,left,right):
    node=c.shadingNode('blendColors',asUtility=True,name=name)
    for end,value in [(2,left),(1,right)]:
        key=node+'.color'+str(end)
        if isinstance(value,str):
            wire(value,key)
        else:
            colour(key,value)
    if isinstance(control,str):
        wire(control,node+'.blender')
    else:
        c.setAttr(node+'.blender',control)
    return node+'.output'

def mul(name,a,b):
    node=c.shadingNode('multiplyDivide',asUtility=True,name=name)
    wire(a,node+'.input1')
    if isinstance(b,str):
        wire(b,node+'.input2')
    else:
        colour(node+'.input2',b)
    return node+'.output'

def stratum(stem,u,v,angle,grain,mixdown,steps,offset):
    layout=uv(stem,u,v,angle,offset)
    mask=paint(layout,stem,'fractal')
    c.setAttr(mask+'.amplitude',grain)
    c.setAttr(mask+'.ratio',mixdown)
    c.setAttr(mask+'.levelMax',steps)
    c.setAttr(mask+'.alphaIsLuminance',True)
    return mask

def surface(index,name):
    load=name+'.waterLoad'
    # Two differently oriented systems of plant tissue. The plane has
    # intersecting crinkles around radial ribs. The flag is longitudinal.
    flag=index==3
    veins=stratum(name+'Secondary',2.12 if flag else 5.8,42. if flag else 10.4,
                  -3.1 if flag else 33.,.87,.52,6,index*.174)
    tears=stratum(name+'Abrasion',3.1 if flag else 4.1,26. if flag else 12.3,
                  1.9 if flag else -38.,1.2,.46,5,index*.68)
    brass=stratum(name+'Maculation',2.62,1.33 if flag else 3.47,-7.,.69,.48,6,index*.31)
    body=mix(name+'Palisade',.32 if flag else .45,veins+'.outColor',tears+'.outColor')
    fleck=c.shadingNode('setRange',asUtility=True,name=name+'WeatheredEdge')
    wire(brass+'.outColor',fleck+'.value')
    for part,value in [('min',0.),('max',1.),('oldMin',.62),('oldMax',.8)]:
        colour(fleck+'.'+part,(value,)*3)
    dry=mix(name+'DryFibre',body+'R',(.69,.69,.65),(1.17,1.13,1.18))
    aged=mix(name+'Browning',fleck+'.outValueX',dry,(.43,.28,.215))
    wet=mix(name+'WetFibre',body+'R',(.32,.42,.31),(.78,.72,.7))
    stain=mix(name+'SaturatedEdge',fleck+'.outValueX',wet,(.134,.09,.068))
    pigment=mix(name+'Pigment',load,aged,stain)
    # Partial colour change spreading from the cut petiole. The X axis
    # runs up the central rib. Preserve different fall colours and species.
    autumn=paint(uv(name+'Season',1.,1.,0.,0.),name+'Lamina','ramp')
    c.setAttr(autumn+'.type',1)
    c.setAttr(autumn+'.interpolation',3)
    tones=[
        [(0.,(.75,.53,.47)),(.46,(.63,.66,.51)),(.78,(.38,.55,.71)),(1.,(.21,.4,.42))],
        [(0.,(.73,.61,.5)),(.43,(1.26,1.1,.89)),(.77,(1.,.9,.67)),(1.,(.62,.42,.26))],
        [(0.,(.66,.93,.65)),(.24,(.85,1.1,.78)),(.68,(1.18,1.,.81)),(1.,(.78,.55,.38))]
    ][index-1]
    for k,(position,cmy) in enumerate(tones):
        item=autumn+'.colorEntryList[%d]'%k
        c.setAttr(item+'.position',position)
        colour(item+'.color',cmy)
    lamina=mul(name+'Senescent',pigment,autumn+'.outColor')
    roughDry=mix(name+'Matt',body+'G',(.83,)*3,(1.13,)*3)
    roughWet=mix(name+'Gloss',body+'G',(.22,)*3,(.53,)*3)
    rough=mix(name+'Roughness',load,roughDry,roughWet)
    height=mix(name+'Pores',.21,body,brass+'.outColor')
    if not flag:
        import vascular
        lignin=vascular.field(name,index==1)
        # Pale ridges are moisture-sensitive too. Mix their contribution
        # with the underlying lamina in linear space before the slot tint.
        veinTone=mix(name+'SapChannels',load,(1.11,.99,1.57),(.67,.64,1.12))
        lamina=mix(name+'Venation',lignin,lamina,veinTone)
        height=mix(name+'Crests',lignin,height,(.985,.985,.985))
    relief=c.shadingNode('bump2d',asUtility=True,name=name+'Relief')
    wire(height+'R',relief+'.bumpValue')
    c.setAttr(relief+'.bumpDepth',.072 if flag else .056)
    for section in PARTS:
        shader='Flotsam_Blade'+str(index)+section
        if not c.objExists(shader):continue
        key=name+section
        origin=c.getAttr(shader+'.baseColor')[0]
        sheen=c.getAttr(shader+'.specularRoughness')
        if index==1:
            # Mix the entire edge stock toward the lamina so the top
            # face cannot acquire a triangle-shaped hole in its pigment.
            if section=='Rim':origin=(.138,.111,.032)
            if section=='Vein':origin=(.209,.201,.044)
            if section=='Blade':origin=(.174,.176,.034)
            if section=='Flank':origin=(.174,.17,.031)
        if index==2 and section=='Flank':
            origin=(.168,.092,.03)
        base=mul(key+'Tint',lamina if not flag or section in ('Blade','Flank','Back') else pigment,origin)
        roughness=mul(key+'Cuticle',rough,(sheen,)*3)
        wire(base,shader+'.baseColor')
        wire(roughness+'X',shader+'.specularRoughness')
        wire(relief+'.outNormal',shader+'.normalCamera')
        c.setAttr(shader+'.specularIOR',1.47)
        c.setAttr(shader+'.emission',0.)
        c.setAttr(shader+'.metalness',0.)

def bench(stations):
    # A white balance reference for offline Arnold examination only.
    import mtoa.core
    mtoa.core.createOptions()
    c.setAttr('defaultRenderGlobals.currentRenderer','arnold',type='string')
    c.setAttr('defaultResolution.width',724)
    c.setAttr('defaultResolution.height',940)
    c.setAttr('defaultResolution.deviceAspectRatio',724/940)
    c.setAttr('defaultArnoldRenderOptions.AASamples',3)
    c.setAttr('defaultArnoldDriver.aiTranslator','png',type='string')
    stage=c.group(empty=True,name='Study')
    camera,shape=c.camera(name='BotanyBench',orthographic=True,orthographicWidth=34.4,
                          nearClipPlane=.2,farClipPlane=250.)
    c.setAttr(camera+'.rotate',0,0,0,type='double3')
    c.setAttr(camera+'.translate',0,-8.7,58,type='double3')
    c.setAttr(shape+'.renderable',True)
    c.parent(camera,stage)
    c.setAttr('perspShape.renderable',False)
    card=c.polyPlane(name='GreyCard',width=78,height=78,axis=(0.,0.,1.),subdivisionsX=1,
                     subdivisionsY=1,constructionHistory=False)[0]
    c.setAttr(card+'.translate',0,-10,-4.72,type='double3')
    backing=c.shadingNode('standardSurface',asShader=True,name='ColourReference')
    colour(backing+'.baseColor',(.092,.112,.124))
    c.setAttr(backing+'.specularRoughness',.85)
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name='CardSG')
    wire(backing+'.outColor',sg+'.surfaceShader')
    c.sets(card,e=True,forceElement=sg)
    c.parent(card,stage)
    for key,xyz,turn,size,power,rgb in [
        ('NorthKey',(-14.,-19.,34.),(15.,-18.,0.),16.,14.26,(.96,.99,1.)),
        ('Rake',(16.,3.,12.),(-31.,36.,12.),9.,12.61,(1.,.88,.69))]:
        # A bare locator can be in the scene while disconnected
        # from the light links. Use Maya's native light factory.
        group=c.shadingNode('aiAreaLight',asLight=True,name=key)
        light=c.listRelatives(group,shapes=True)[0]
        c.setAttr(group+'.translate',*xyz,type='double3')
        c.setAttr(group+'.rotate',*turn,type='double3')
        c.setAttr(group+'.scale',size,size*.68,1.,type='double3')
        c.setAttr(light+'.aiExposure',power)
        colour(light+'.color',rgb)
        c.parent(group,stage)
        if not c.sets(group,isMember='defaultLightSet'):
            c.sets(group,edit=True,addElement='defaultLightSet')
        links=c.lightlink(query=True,light=light) or []
        print('Arnold source',group,c.nodeType(light),'links',len(links),c.getAttr(light+'.aiExposure'),flush=True)
        if not links:raise ValueError('No lights assigned to reference plate')
    c.select(clear=True)

def build(stations):
    for i,station in enumerate(stations,1): surface(i,station)
    bench(stations)






