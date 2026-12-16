"""Author a Maya 2027 trade book, save, reopen, verify and sample the live graph."""
from pathlib import Path
import json,sys,math
from schedules import load, mark, SHAPE, CIRCULAR, GRAIN, FILM

home=Path(__file__).resolve().parent
helpers=home.parent/'Courses'
if not (helpers/'courses.py').is_file():
    helpers=Path.cwd()/'Art/Foundry/Courses'
if not (helpers/'courses.py').is_file():
    raise FileNotFoundError('Run from project root or Art/Foundry/Trades')
sys.path.insert(0,str(helpers))
from courses import c,api,np,utility,connect,pigment,colour,blend,read,sampling,linear
from maya import standalone

def grey(name,field,points):
    return pigment(name,field,[(u,(w,)*3) for u,w in points])+'R'

def tool(name,token):
    kind,x,y,angle,wave=mark(token)
    if kind in GRAIN:
        raised=kind in ('cord','vein','scale','crazing','slag','fleck')
        plug=colour(name,x,y/x,0.,5 if min(x,y)<55 else 3,raised)
        place=name+'Chart'
        if angle:c.setAttr(place+'.rotateUV',angle)
        if wave:c.setAttr(place+'.noiseUV',wave,wave*.71,type='double2')
        # Thresholds in field space distinguish actual inclusions from
        # the sheet's broad cord and the nearly continuous ground.
        cuts={
         'swell':[(0,.11),(.34,.3),(.54,.6),(.83,.86),(1,.89)],
         'rind':[(0,.06),(.32,.14),(.45,.43),(.56,.72),(.7,.83),(1,.9)],
         'cord':[(0,.17),(.1,.52),(.32,.71),(.65,.29),(1,.18)],
         'frost':[(0,.15),(.25,.23),(.45,.65),(.52,.3),(.71,.84),(1,.9)],
         'vein':[(0,.82),(.06,.83),(.14,.22),(.21,.61),(.4,.47),(1,.37)],
         'pore':[(0,.035),(.22,.052),(.32,.79),(.39,.58),(.81,.62),(1,.64)],
         'scale':[(0,.08),(.06,.14),(.19,.54),(.21,.73),(.4,.87),(1,.28)],
         'crazing':[(0,.045),(.034,.12),(.077,.73),(.12,.47),(.5,.55),(1,.58)],
         'slag':[(0,.13),(.16,.15),(.25,.66),(.36,.81),(.45,.19),(.7,.23),(1,.41)],
         'dust':[(0,.15),(.37,.23),(.52,.71),(.65,.84),(1,.91)],
         'fleck':[(0,.1),(.19,.16),(.27,.87),(.33,.73),(.52,.56),(.58,.16),(1,.44)],
         'blow':[(0,.55),(.49,.52),(.63,.56),(.68,.92),(.73,.18),(.81,.03),(1,.05)]
        }
        return grey(name+'Gauge',plug,cuts[kind])
    field=c.shadingNode('ramp',asTexture=True,name=name)
    place=utility('place2dTexture',name+'Layout')
    c.setAttr(place+'.repeatUV',x,y,type='double2')
    if angle:c.setAttr(place+'.rotateUV',angle)
    if wave:c.setAttr(place+'.noiseUV',wave,wave*.73,type='double2')
    connect(place+'.outUV',field+'.uvCoord')
    connect(place+'.outUvFilterSize',field+'.uvFilterSize')
    c.setAttr(field+'.type',4 if kind in CIRCULAR else 1)
    c.setAttr(field+'.interpolation',1 if kind in ('tooth','step','hatch','file') else 2)
    for i,(u,l) in enumerate(SHAPE[kind]):
        at=field+'.colorEntryList[%d]'%i
        c.setAttr(at+'.position',u)
        c.setAttr(at+'.color',l,l,l,type='double3')
    return field+'.outColorR'

def layer(name,a,b,coverage):
    # Only red is used. A scalar coverage gates the buried second stock.
    node=utility('blendColors',name)
    connect(a,node+'.color1R')
    connect(b,node+'.color2R')
    connect(coverage,node+'.blender')
    return node+'.outputR'

def form(n,r):
    body,work,flaw,fine,edge=[tool(n+p,k) for p,k in zip(('Body','Process','Inclusion','Grain','Edge'),r['tools'])]
    def cut(key,x,*points):return grey(n+key,x,points)
    def stack(key,*pairs):return blend(n+key,pairs)
    def cover(key,a,b,v):return layer(n+key,a,b,v)
    mode=r['method']
    # Material structure changes what survives on the face. The finish
    # follows a separate contact path from the relief and the pigment.
    if mode=='spin':
        line=cover('Cords',body,work,flaw)
        tooth=stack('Sweep',(line,.46),(body,.39),(flaw,.15))
        colourant=stack('Gather',(flaw,.52),(work,.27),(body,.21))
    elif mode=='pull':
        stretch=stack('Draw',(work,.69),(body,.31))
        tooth=cover('Roller',stretch,flaw,body)
        colourant=stack('Ribbon',(body,.44),(stretch,.38),(flaw,.18))
    elif mode=='stamp':
        crest=cut('Press',body,(0,.05),(.34,.18),(.72,.85),(1,.92))
        tooth=stack('Impression',(body,.73),(work,.19),(flaw,.08))
        colourant=cover('Vent',work,flaw,crest)
    elif mode=='cut':
        toolface=cut('Polisher',work,(0,.12),(.21,.17),(.4,.51),(.88,.85),(1,.89))
        tooth=stack('Facet',(body,.66),(toolface,.28),(flaw,.06))
        colourant=cover('Gleam',toolface,flaw,body)
    elif mode=='layer':
        hide=cut('Cover',work,(0,.075),(.28,.13),(.41,.81),(.77,.94),(1,.98))
        tooth=stack('RaisedCoat',(body,.34),(work,.22),(flaw,.32),(hide,.12))
        colourant=cover('Ground',flaw,body,hide)
    elif mode=='etch':
        bite=cut('Bite',body,(0,.03),(.37,.15),(.53,.89),(1,.96))
        tooth=cover('Resist',work,flaw,bite)
        colourant=stack('Bath',(bite,.56),(tooth,.26),(body,.18))
    elif mode=='pour':
        chill=stack('Chill',(body,.63),(flaw,.37))
        tooth=cover('Gas',chill,work,flaw)
        colourant=stack('Melt',(body,.46),(work,.26),(flaw,.28))
    elif mode=='fire':
        covercoat=cut('Frit',flaw,(0,.04),(.25,.31),(.34,.79),(1,.96))
        tooth=stack('Pool',(body,.25),(work,.51),(covercoat,.24))
        colourant=cover('Vitrify',body,work,covercoat)
    elif mode=='powder':
        fines=cover('Grains',fine,flaw,body)
        tooth=stack('Compaction',(fines,.42),(work,.34),(body,.24))
        colourant=stack('Binder',(work,.42),(body,.38),(fines,.2))
    elif mode=='wash':
        stroke=cover('Carry',body,flaw,work)
        tooth=stack('Bristles',(work,.54),(stroke,.26),(flaw,.2))
        colourant=stack('Glaze',(stroke,.75),(body,.25))
    elif mode=='lamina':
        band=cut('Contour',body,(0,.12),(.37,.63),(.52,.13),(.73,.86),(1,.93))
        tooth=cover('Plies',band,flaw,work)
        colourant=stack('Stack',(work,.36),(band,.5),(flaw,.14))
    elif mode=='grain':
        tooth=stack('Pores',(body,.35),(work,.27),(flaw,.38))
        colourant=cover('Ray',body,work,flaw)
    elif mode=='inlay':
        key=cut('Keyway',body,(0,.12),(.41,.13),(.49,.93),(1,.95))
        tooth=stack('Dam',(body,.43),(work,.32),(flaw,.25))
        colourant=cover('Set',work,flaw,key)
    elif mode=='flake':
        powder=cut('Platelet',flaw,(0,.15),(.36,.29),(.44,.88),(.79,.93),(1,.54))
        tooth=cover('Flakes',powder,body,work)
        colourant=stack('Specimen',(powder,.55),(body,.2),(work,.25))
    else:raise ValueError(mode)
    micro=cover('Contact',fine,edge,work)
    bearing=stack('Bearing',(tooth,.42),(micro,.28),(edge,.17),(flaw,.13))
    profile=stack('Profile',(tooth,.76),(micro,.16),(fine,.08))
    hue=stack('BodyColour',(colourant,.67),(work,.15),(micro,.12),(edge,.06))
    dye=pigment(n+'Pigment',hue,list(zip((.09,.48,.88),map(linear,r['palette']))))
    lo,hi=r['roughMin'],r['roughMax']
    gloss=grey(n+'Scatter',bearing,[(0,hi),(.24,.88*hi+.12*lo),(.67,.19*hi+.81*lo),(1,lo)])
    return dye,profile,gloss

def author(index,r):
    n='Trade'+r['key']
    dye,profile,gloss=form(n,r)
    m=c.shadingNode('aiStandardSurface',asShader=True,name=n)
    for key in ('specularAnisotropy','metalness','coat','specularIOR','subsurface','transmission'):
        c.setAttr(m+'.'+key,r[key])
    c.setAttr(m+'.thinWalled',False)
    c.setAttr(m+'.base',1.)
    c.setAttr(m+'.opacity',1.,1.,1.,type='double3')
    c.setAttr(m+'.coatRoughness',.5*r['roughMin']+.14*r['roughMax'])
    c.setAttr(m+'.transmissionDepth',r['thicknessCm'])
    for key in FILM:
        if key in r:c.setAttr(m+'.'+key,r[key])
    if r['transmission']:connect(dye,m+'.transmissionColor')
    if r['subsurface']:
        connect(dye,m+'.subsurfaceColor')
        c.setAttr(m+'.subsurfaceScale',min(.12,r['thicknessCm']*.22))
    connect(dye,m+'.baseColor')
    connect(gloss,m+'.specularRoughness')
    bump=utility('bump2d',n+'Strike')
    c.setAttr(bump+'.bumpDepth',r['reliefCm'])
    connect(profile,bump+'.bumpValue')
    connect(bump+'.outNormal',m+'.normalCamera')
    group=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'SG')
    connect(m+'.outColor',group+'.surfaceShader')
    # Solid coupon, including the exit face for the transmission ray.
    # The metal backed mirrors are opaque from their viewing side.
    block=c.polyCube(name=n+'Bench',width=r['widthCm'],depth=r['heightCm'],height=r['thicknessCm'],
                     subdivisionsX=8,subdivisionsY=1,subdivisionsZ=8,createUVs=4,ch=True)[0]
    c.move((index%6)*48.,r['thicknessCm']*.5,(index//6)*48.,block,absolute=True)
    c.sets(block,forceElement=group)
    reader=utility('multiplyDivide',n+'Reading')
    connect(profile,reader+'.input1X')
    connect(gloss,reader+'.input1Y')
    c.setAttr(reader+'.input1Z',1.)
    c.setAttr(reader+'.input2',1.,1.,1.,type='double3')
    for k in ('widthCm','heightCm','thicknessCm'):
        c.addAttr(m,longName=k,attributeType='double',defaultValue=r[k],min=.000001,keyable=True)
    c.addAttr(m,longName='maker',dataType='string')
    c.setAttr(m+'.maker',json.dumps(r,sort_keys=True),type='string')

def verify(r):
    n='Trade'+r['key']
    links=[('Pigment.outColor','.baseColor'),('Scatter.outColorR','.specularRoughness'),
           ('Strike.outNormal','.normalCamera'),('.outColor','SG.surfaceShader'),
           ('Scatter.outColorR','Reading.input1Y'),('Profile.output1D','Reading.input1X'),
           ('Profile.output1D','Strike.bumpValue')]
    for attr in ('transmission','subsurface'):
        if r[attr]:links.append(('Pigment.outColor','.'+attr+'Color'))
    for a,b in links:
        if not c.isConnected(n+a,n+b):raise ValueError('Unbound '+n+b)
    if json.loads(c.getAttr(n+'.maker'))!=r:raise ValueError('Wrong schedule '+n)
    if c.nodeType(n)!='aiStandardSurface' or c.getAttr(n+'.thinWalled'):
        raise ValueError('Missing solid surface '+n)
    sl=api.MSelectionList()
    sl.add(n+'BenchShape')
    obj=api.MFnMesh(sl.getDagPath(0))
    groups,faces=obj.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=n+'SG' or any(f!=0 for f in faces):
        raise ValueError('Wrong assignment '+n)
    if obj.numVertices!=162 or not obj.numUVs():raise ValueError('Coupon lost '+n)
    dim=c.exactWorldBoundingBox(n+'Bench')
    for i,k in enumerate(('widthCm','thicknessCm','heightCm')):
        if abs(dim[i+3]-dim[i]-c.getAttr(n+'.'+k))>.00005:raise ValueError('Gauge '+n)
    if tuple(c.getAttr(n+'.opacity')[0])!=(1.,1.,1.) or c.getAttr(n+'Reading.input1Z')!=1:
        raise ValueError('Transmission and cutout coverage confused '+n)
    attrs={k:float(c.getAttr(n+'.'+k)) for k in ('widthCm','heightCm','thicknessCm','coat','subsurface',
           'specularIOR','specularAnisotropy','transmission','metalness','coatRoughness','transmissionDepth')}
    for key in FILM:
        if key in r:attrs[key]=float(c.getAttr(n+'.'+key))
    for k,v in attrs.items():
        if k in r and abs(v-r[k])>1.e-5:raise ValueError('Property '+n+k)
    attrs.update(material=n,shape=n+'BenchShape',colour=n+'Pigment.outColor',parameters=n+'Reading.output',
                 height=n+'Strike.bumpDepth',opacity=1.,renderer='Arnold',mayaVersion=c.about(version=True),
                 mtoaVersion=c.pluginInfo('mtoa',q=True,version=True))
    return n,attrs

def run(work,src,action,side):
    if side!=128 or action not in ('model','open'):raise ValueError('Preview requires model/open 128')
    rows=load(src)
    path=work/(src.stem+'.ma')
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    if action=='model':
        for index,row in enumerate(rows):author(index,row)
        c.file(rename=str(path))
        c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    if c.currentUnit(q=True,linear=True)!='cm':raise ValueError('Scene must use centimetres')
    coords=sampling(side)
    table=[]
    for row in rows:
        n,attrs=verify(row)
        rgb=read(n+'Pigment.outColor',coords,side)
        channels=read(n+'Reading.output',coords,side)
        if np.ptp(channels[:,:,1])<.001 or np.max(abs(channels[:,:,2]-1.))>.00001:
            raise ValueError('Channel loss '+n)
        depth=c.getAttr(n+'Strike.bumpDepth')
        np.savez(work/(row['key']+'.npz'),colour=rgb,parameters=channels,depth=depth,
                 size=[attrs['widthCm'],attrs['heightCm']])
        table.append(dict(row,maya=attrs))
        print('Trade',row['key'],[round(float(np.std(i)),6) for i in (rgb,channels[:,:,0],channels[:,:,1])],flush=True)
    (work/(src.stem+'.json')).write_text(json.dumps(table,indent=1,ensure_ascii=False)+'\n')
    print(src.stem,len(table),'surfaces reopened',flush=True)

if __name__=='__main__':
    try:
        c.loadPlugin('xgenToolkit',quiet=True)
        c.loadPlugin('mtoa',quiet=True)
        print('Maya',c.about(version=True),'Arnold',c.pluginInfo('mtoa',q=True,version=True),flush=True)
        work=Path(sys.argv[1]).resolve()
        work.mkdir(exist_ok=True,parents=True)
        for source in sys.argv[4:]:run(work,Path(source),sys.argv[2],int(sys.argv[3]))
    finally:standalone.uninitialize()

