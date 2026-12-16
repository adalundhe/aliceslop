"""Maya 2027 weaving bench. Native Maya ramps carry the loom draft; Arnold
uses the same per-yarn colour, opacity, height and finishing networks as the
engine export. No flattened image inputs. Distances in centimetres.
"""
from pathlib import Path
import math,sys,re,uuid,json,zlib,unicodedata
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"Courses"))
import courses
from maya import standalone as engineSession
from courses import c,api,utility,connect,pigment,colour,blend,read,sampling,linear,np

def code(label):
    return ''.join(re.findall(r'[a-zA-Z0-9]+',unicodedata.normalize('NFKD',label).encode('ascii','ignore').decode().title()))
def load(path):
    rows=[]
    for entry in path.read_text().splitlines():
        if not entry or entry.startswith('#'):continue
        name,warp,weft,draft,sett,count,pile,face,pick,finish,mark=entry.split('|')
        x,y=map(float,sett.split())
        w,h=map(float,count.split())
        rows.append(dict(key=code(name),name=name,warp=warp,weft=weft,draft=draft,
                         ends=x,picks=y,warpTex=w,weftTex=h,napMm=float(pile),
                         warpDye=face,weftDye=pick,finish=finish,mark=mark))
    return rows

def ramp(name,direction,repeat,points,step=False,noise=0.):
    place=utility('place2dTexture',name+'Spacing')
    c.setAttr(place+'.repeatUV',*repeat,type='double2')
    if noise:c.setAttr(place+'.noiseUV',noise,noise*.73,type='double2')
    f=c.shadingNode("ramp",asTexture=True,name=name)
    connect(place+'.outUV',f+'.uvCoord');connect(place+'.outUvFilterSize',f+'.uvFilterSize')
    c.setAttr(f+'.type',direction);c.setAttr(f+'.interpolation',0 if step else 2)
    c.setAttr(f+'.defaultColor',.5,.5,.5,type='double3')
    for i,(p,value)in enumerate(points):
        target=f+'.colorEntryList[%d]'%i
        c.setAttr(target+'.position',p)
        if isinstance(value,str):connect(value,target+'.color')
        else:c.setAttr(target+'.color',value,value,value,type='double3')
    for i in range(len(points),3):
        c.removeMultiInstance(f+'.colorEntryList[%d]'%i,b=True)
    return f+'.outColor'

def pick(draft,i,j):
    if draft in ('11','felt','plush','terry','pucker','eyelet','plain','pile'):return (i+j)%2==0
    if draft=='22':return (i-j)%4<2
    if draft=='31':return (i-j)%4<3
    if draft=='21':return (i-j)%3<2
    if draft=='steep':return (i*2-j)%5<3
    if draft in ('satin','sateen'):return ((2*i+j)%5==0)==(draft=='sateen')
    if draft=='satin8':return (i*3-j)%8!=0
    if draft=='basket':return (i//2+j//2)%2==0
    if draft=='rep':return (i+j//2)%2==0
    if draft=='weftrep':return (i//2+j)%2==1
    if draft in ('chevron','diamond','cell'):
        run=i if i<4 else 7-i
        tread=j if draft=='chevron' or j<4 else 7-j
        return ((run-tread)%4<2 if draft!='cell' else run>tread or (run==tread and i%2==0))
    if draft in ('wale','cord'):return (i%4!=0 and j%4!=0) or ((i+j)%2==0)
    if draft=='double':return ((i//2-j//2)%4<2)^((i+j)%2==0)
    if draft=='spot':return j%8 in(2,3) and i%8 in (1,2,3,4) or (i+j)%2==0
    if draft=='velveteen':return (i-2*j)%5<2
    if draft=='leno':return (i//2+j+(i%2)*(j//2))%2==0
    if draft in ('damask','brocade','tapestry'):
        front=((i*3-j)%8==0)
        return front ^ (abs(i-4)+abs(j-4)<3 or (i in(0,1,7) and j in(0,1,7)))
    if draft=='braid':return ((i+j)%4<2)^(j//4%2==1)
    if draft=='strand':return j!=0 or i%2==1
    if draft in ('lay3','lay2'):return ((i+j)%(3 if draft=='lay3' else 2))!=0
    if draft in ('knit','ribknit','crochet','loop'):return ((i%4<2)^(j%4<2))^(draft=='ribknit' and i>=4)
    if draft in ('net','mesh'):return ((i-j)%4<2)^(i%4==0)
    if draft=='fringe':return j>1 or (i+j)%2==0
    if draft in ('curtain','rosette','lace'):return abs(i-4)+abs(j-4)<3 or (i+j)%2==1
    raise ValueError(draft)
def repeat(d):
    return 3 if d in ('21','lay3') else 5 if d in ('steep','satin','sateen','velveteen') else 2 if d=='11' else 4 if d in ('22','31','basket','rep','weftrep','wale','cord') else 8
def tie(n,draft,count):
    p=repeat(draft)
    known={}
    rows=[]
    for j in range(p):
        row=tuple(int(pick(draft,i,j)) for i in range(p))
        if row not in known:
            known[row]=ramp(n+'Lift'+str(j),1,(count/p,1),[(i/p,float(bit))for i,bit in enumerate(row)],True)
        rows.append((j/p,known[row]))
    return ramp(n+'Shuttle',0,(1,count/p),rows,True)+'R'
def choose(name,warp,weft,mask):
    f=utility('blendColors',name)
    def drive(data,attr):
        if isinstance(data,str):
            if data.endswith(('R','X','Y','Z',']','Value','.output')):
                for k in 'RGB':connect(data,attr+k)
            else:connect(data,attr)
        else:c.setAttr(attr,*data,type='double3')
    drive(warp,f+'.color1');drive(weft,f+'.color2')
    connect(mask,f+'.blender')
    return f+'.output'
def yarn(name,direction,count,fill,twist):
    t=min(.49,.5*fill)
    points=[(0.,.016),(.5-t,.042),(.5-.87*t,.41),(.5-.48*t,.86),(.51,.974),
            (.5+.48*t,.79),(.5+.87*t,.38),(.5+t,.04),(1.,.016)]
    return ramp(name,direction,(count,1.) if direction else (1.,count),points,False,twist)+'R'
def swatch(n,i,size,w,h):
    # Open mesh with a bound outer return. The paper tag sits outside
    # the reading area. Preserve a live cloth construction in history.
    a=c.polyPlane(name=n+'Bench',w=w,h=h,sx=12,sy=12,ch=True)[0]
    c.polyMoveVertex(a+'.vtx[0:12]',translateY=-.038*h,ch=True)
    c.polyMoveVertex(a+'.vtx[13:25]',translateY=-.009*h,ch=True)
    c.move((i%6)*size,0.,(i//6)*size,a,absolute=True)
    return a

def author(i,r):
    short=r['key']
    n='Yarn'+short
    d=r['draft'];end=r['ends'];picks=r['picks'];nap=r['napMm']
    seed=(zlib.crc32(short.encode())&1023)/79.
    k=repeat(d)
    nthread=k*max(1,round(16/k))
    sizeX=nthread/end;sizeY=nthread/picks
    face=linear(r['warpDye']);back=linear(r['weftDye'])
    tieup=tie(n,d,nthread)
    void=r['mark'] in ('open','eye') or d=='leno'
    packed=.93 if not void else .68
    warp=yarn(n+'End',1,nthread,packed,.0018 if d!='leno' else .013)
    weft=yarn(n+'Pick',0,nthread,packed*.969,.0024)
    strand=choose(n+'Over',warp,weft,tieup)+'R'
    lower=choose(n+'Under',weft,warp,tieup)+'R'
    fine=colour(n+'Fibre',23.,1.6,seed+.9,5,True)
    slub=colour(n+'Spindle',2.51,5.3 if r['mark']=='slub' else 1.98,seed+.45,5)
    hairs=colour(n+'Nap',12.,1.51 if r['mark']!='curl' else 2.4,seed+1.1,4)
    # Indication of which cut yarn, binder or float is on top.
    under=blend(n+'Crossing',[(strand,.81),(lower,.19)])
    field=under
    if d in ('cord','wale','rep','weftrep','pucker','terry'):
        across=d not in ('rep','weftrep')
        ridged=yarn(n+'Cord',int(across),nthread/4,.964,.012 if d=='pucker' else .003)
        field=blend(n+'Ribs',[(field,.55),(ridged,.45)])
    elif d in ('damask','brocade','double','spot','diamond','cell'):
        field=blend(n+'Floats',[(field,.70),(tieup,.3)])
    if d in ('lay3','lay2','braid','strand','fringe','mesh','net','lace','curtain'):
        rise = nthread//(3 if d in ('lay3','mesh','net') else 2)
        ropes=[]
        for j,deg in enumerate(([32,-32]if d in ('net','mesh','braid','lace','curtain') else[0 if d in ('strand','fringe') else 32])):
            t=n+'CordLay'+str(j)
            plug=yarn(t,1,rise,.76 if void else .94,.004)
            c.setAttr(t+'Spacing.rotateUV',deg)
            ropes.append(plug)
        top=choose(n+'Ply',ropes[0],ropes[-1],tieup)+'R'
        field=blend(n+'Twist',[(top,.69),(field,.31)])
    if d in ('ribknit','knit','loop','terry','crochet','rosette','lace','curtain'):
        radius=.88 if d=='knit' else .62
        hoop=ramp(n+'Hoop',4,(4,4 if d in ('knit','ribknit','loop')else 3),[(0.,.08),(.14,.11),(.2,.7),(.29,.95),(.38,.16),(.47,.15),(.6,.8),(.79,.35),(1.,.09)],False,.004)
        twist=ramp(n+'TwistRow',4,(4,4),[(0.,.06),(.23,.1),(.31,.9),(.4,.15),(.5,.13),(.67,.72),(.75,.11),(1.,.3)],False,.004)
        c.setAttr(n+'TwistRowSpacing.offset',.5,.5,type='double2')
        piles=choose(n+'Pile',hoop,twist,tieup)+'R'
        field=blend(n+'Loops',[(field,1-radius),(piles,radius)])
    coat=r['finish'] in ('shellac','glaze','wax','rubber','tar','oil')
    tease=min(.87,nap*.58) if d!='felt' else .985
    napField=blend(n+'Raise',[(hairs,.49),(fine,.29),(slub,.22)])
    profile=blend(n+'Draft',[(field,.83*(1-tease)),(napField,.83*tease),(fine,.10),(slub,.07)])
    if d=='felt':
        warpMask=pigment(n+'Flock',hairs,[(.11,(.16,)*3),(.51,(.6,)*3),(.81,(.95,)*3)])+'R'
    else:warpMask=tieup
    if r['mark'] in ('stripe','chalk','check','border','sprig','medallion','fleck','water'):
        motif=r['mark']
        if motif in ('sprig','fleck','water'):
            mark=colour(n+'Leaf',1.45 if motif=='sprig' else 5.72,2.64 if motif=='water' else 1.08,seed+7.3,6,True)
            design=pigment(n+'Roller',mark,[(.13,(.91,)*3),(.43,(.87,)*3),(.5,(.06,)*3)])+'R'
        elif motif=='medallion':
            design=ramp(n+'Rosette',4,(2.,2.),[(0.,.1),(.25,.9),(.32,.1),(.41,.85),(1.,.16)])+'R'
        else:
            stripe=.855 if motif=='chalk' else .61
            lines=[(0.,.935),(.06,.23),(.17,.96),(stripe,.07)]
            design=ramp(n+'Band',1,(1.,1.),lines,True)+'R'
            if motif=='check':
                cross=ramp(n+'Bay',0,(1.,1.),lines,True)+'R'
                design=blend(n+'Overcheck',[(design,.5),(cross,.5)])
        warpMask=blend(n+'Figure',[(warpMask,.24),(design,.76)])
    yarnTint=choose(n+'Dyed',face,back,warpMask)
    tone=pigment(n+'Heart',profile,[(.04,(.23,)*3),(.36,(.76,)*3),(.72,(1.26,)*3),(.95,(1.46,)*3)])
    dye=utility('multiplyDivide',n+'Pigment')
    connect(yarnTint,dye+'.input1');connect(tone,dye+'.input2')
    filament=r['warp'] in ('silk','spunSilk','tussar','mohair') or r['weft']=='silk'
    scatter=.25 if coat else .33 if filament else .65
    high=min(.975,scatter+.19+.15*tease)
    gloss=pigment(n+'Scatter',profile,[(.06,(high,)*3),(.4,(scatter+.12,)*3),(.88,(scatter-.06,)*3)])
    bump=utility('bump2d',n+'Strike')
    connect(profile,bump+'.bumpValue')
    depth=min(sizeX,sizeY)/nthread*.459+.021*nap
    c.setAttr(bump+'.bumpDepth',depth)
    mat=c.shadingNode('aiStandardSurface',asShader=True,name=n)
    c.setAttr(mat+'.base',1.)
    c.setAttr(mat+'.sheen',.055 if coat else min(.92,.21+.34*tease+(.16 if filament else 0)))
    c.setAttr(mat+'.sheenRoughness',.37 if filament else .75)
    c.setAttr(mat+'.specularAnisotropy',.61 if filament else .26)
    c.setAttr(mat+'.coat',.46 if coat else 0.)
    c.setAttr(mat+'.thinWalled',True)
    connect(dye+'.output',mat+'.baseColor')
    connect(gloss+'R',mat+'.specularRoughness')
    connect(bump+'.outNormal',mat+'.normalCamera')
    if void:
        gap=blend(n+'Gap',[(warp,.5),(weft,.5)])
        if d in ('mesh','net','lace','curtain'):
            gap=blend(n+'Opened',[(p,.32 if d=='mesh' else .24) for p in ropes])
            if d in ('lace','curtain'):
                gap=blend(n+'Garnish',[(gap,.73),(piles,.18 if d=='curtain' else .095)])
        if d in ('crochet','rosette'):
            gap=blend(n+'Stitched',[(piles,.34),(gap,.05)])
        if d=='eyelet':
            ring=ramp(n+'Buttonhole',4,(2.,2.),[(0.,0.),(.12,.004),(.16,.23),(.19,.87),(.29,.62),(.66,.51),(1.,.52)])+'R'
            gap=blend(n+'Cutout',[(ring,.49),(gap,.04)])
        opening=pigment(n+'Aperture',gap,[(.02,(0.,)*3),(.102,(.53,)*3),(.175,(1.,)*3)])
        connect(opening,mat+'.opacity')
    group=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'SG')
    connect(mat+'.outColor',group+'.surfaceShader')
    piece=swatch(n,i,10.,sizeX,sizeY)
    c.sets(piece,forceElement=group)
    take=utility('multiplyDivide',n+'Reading')
    connect(profile,take+'.input1X');connect(gloss+'R',take+'.input1Y')
    if void:connect(opening+'R',take+'.input1Z')
    else:c.setAttr(take+'.input1Z',1.)
    c.setAttr(take+'.input2',1.,1.,1.,type='double3')
    for key,value in [('widthCm',sizeX),('heightCm',sizeY),('endsCm',end),('picksCm',picks),('warpTex',r['warpTex']),('weftTex',r['weftTex']),('napMm',nap)]:
        c.addAttr(mat,longName=key,attributeType='double',defaultValue=value,min=0.,keyable=True)
    c.addAttr(mat,longName='maker',dataType='string')
    c.setAttr(mat+'.maker',json.dumps(r,sort_keys=True),type='string')

def verify(r):
    n='Yarn'+r['key']
    for a,b in [('Pigment.output','.baseColor'),('Scatter.outColorR','.specularRoughness'),('Strike.outNormal','.normalCamera'),('.outColor','SG.surfaceShader'),('Scatter.outColorR','Reading.input1Y')]:
        if not c.isConnected(n+a,n+b):raise ValueError('missing link '+n+a)
    if c.listConnections(n+'Strike.bumpValue',s=True,d=False,plugs=True)!=c.listConnections(n+'Reading.input1X',s=True,d=False,plugs=True):raise ValueError('unregistered height')
    if r!=json.loads(c.getAttr(n+'.maker')):raise ValueError('outdated authority')
    s=api.MSelectionList();s.add(n+'BenchShape');mesh=api.MFnMesh(s.getDagPath(0))
    groups,faces=mesh.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=n+'SG' or any(i!=0 for i in faces):raise ValueError('wrong assignment')
    if mesh.numVertices!=169 or not mesh.numUVs():raise ValueError('missing chart')
    return n
def run(work,src,action,width):
    rows=load(src)
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    path=work/(src.stem+'.ma')
    if action=='model':
        for i,r in enumerate(rows):author(i,r)
        c.file(rename=str(path));c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    table=[]
    grid=sampling(width)
    for r in rows:
        n=verify(r)
        rgb=read(n+'Pigment.output',grid,width)
        signals=read(n+'Reading.output',grid,width)
        attrs={a:float(c.getAttr(n+'.'+a))for a in ('widthCm','heightCm','endsCm','picksCm','warpTex','weftTex','napMm','sheen','specularAnisotropy','coat')}
        for k in ('warpTex','weftTex','napMm'):
            if abs(attrs[k]-r[k])>.00001:raise ValueError('specification mismatch')
        np.savez(work/(r['key']+'.npz'),colour=rgb,parameters=signals,depth=c.getAttr(n+'Strike.bumpDepth'),size=[attrs['widthCm'],attrs['heightCm']])
        table.append(dict(r,maya=attrs))
        print('Loom',r['name'],[round(float(np.std(z)),6) for z in (rgb,signals[:,:,0],signals[:,:,1],signals[:,:,2])],flush=True)
    (work/(src.stem+'.json')).write_text(json.dumps(table,indent=1,ensure_ascii=False)+'\n')
    print(src.stem,len(table),'patterns reopened',flush=True)
if __name__=='__main__':
    try:
        c.loadPlugin('xgenToolkit',quiet=True);c.loadPlugin('mtoa',quiet=True)
        print('Maya',c.about(version=True),'MtoA',c.pluginInfo('mtoa',q=True,version=True),flush=True)
        for sheet in sys.argv[4:]:run(Path(sys.argv[1]).resolve(),Path(sheet),sys.argv[2],int(sys.argv[3]))
    finally:engineSession.uninitialize()
