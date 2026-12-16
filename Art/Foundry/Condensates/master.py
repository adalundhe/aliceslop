"""Editable Maya/Arnold swatches for condensed matter and fluid optics.

All authoring and readback use stock Maya nodes. Bulk liquid state, droplets
and the instantaneous free surface are separate simulation quantities.
"""
from pathlib import Path
import math,sys,json,zlib
home=Path(__file__).resolve().parent
sys.path.insert(0,str(home.parent/'Courses'))
sys.path.insert(0,str(home))
from mixture import books
from courses import c,api,utility,connect,pigment,colour,blend,read,sampling,linear,np
from maya import standalone

def grey(name,inp,stops):
    return pigment(name,inp,[(p,(v,v,v))for p,v in stops])+'R'
def average(name,*items):
    total=sum(w for _,w in items)
    if total<=0:raise ValueError(name)
    return blend(name,[(a,b/total)for a,b in items])
def order(node,attr,value):
    raw=c.attributeQuery(attr,node=node,listEnum=True)[0]
    items=raw.split(':')
    j=0
    for item in items:
        key,*pos=item.split('=')
        if pos:j=int(pos[0])
        if key.lower()==value.lower():
            c.setAttr(node+'.'+attr,j)
            return
        j+=1
    raise ValueError((attr,value,raw))

class Graph:
    def __init__(self,r):
        self.n='Material'+r['key']
        self.r=r
        self.w,self.h=r['widthCm']*10,r['heightCm']*10
        self.seen=set()
    def name(self,tag):
        if tag in self.seen:raise ValueError('Duplicate '+self.n+tag)
        self.seen.add(tag)
        return self.n+tag
    def grain(self,tag,mm,aspect=1.,kind='Perlin Noise',density=.82,levels=3,sharp=False,angle=0.):
        """Maya noise in integer chart periods. End-grain and coatings
        can use elongated features. Two seeds differ by phase only.
        """
        n=self.name(tag)
        seed=zlib.crc32(n.encode())
        f=c.shadingNode('noise',asTexture=True,name=n)
        t=utility('place2dTexture',n+'Matrix')
        # Integer frequency ratios keep octaves registered with the chart.
        a=max(1,round(self.w/mm))
        b=max(1,round(self.h/(mm*aspect)))
        block=max(1,math.gcd(a,b))
        c.setAttr(t+'.repeatUV',float(a//block),float(b//block),type='double2')
        c.setAttr(t+'.offset',float(seed&65535)/65536.,float(seed>>16)/65536.,type='double2')
        if angle:c.setAttr(t+'.rotateUV',angle)
        connect(t+'.outUV',f+'.uvCoord');connect(t+'.outUvFilterSize',f+'.uvFilterSize')
        order(f,'noiseType',kind)
        for att,value in [('amplitude',1.),('frequency',block),('frequencyRatio',2.),
                          ('depthMax',levels),('inflection',sharp),('ratio',.46)]:
            c.setAttr(f+'.'+att,value)
        if kind=='Billow':
            c.setAttr(f+'.density',density)
            c.setAttr(f+'.sizeRand',.61);c.setAttr(f+'.randomness',.99);c.setAttr(f+'.spottyness',.26)
        return f+'.outColorR'
    def shape(self,tag,source,*stops):
        return grey(self.name(tag),source,stops)
    def mix(self,tag,*pairs):
        return average(self.name(tag),*pairs)
    def layer(self,tag,a,b,t):
        z=utility('blendColors',self.name(tag))
        connect(a,z+'.color1R');connect(b,z+'.color2R');connect(t,z+'.blender')
        return z+'.outputR'
    def detail(self):
        r=self.r;f=r['process']
        span,mid,tooth=(r[x]for x in ('largeMm','midMm','fineMm'))
        long=f in ('cleat','tracheid','fibre','smear','skin','shave','tuft','fern','oil','wash','draw','front')
        quartz=f in ('facet','scale','salt','bloom','snow','tessera')
        bulk=self.grain('Gather',span,2.61 if long else 1.03,levels=4)
        film=self.grain('Boundary',span*.67,.29 if long else .98,levels=3,sharp=quartz)
        grains=self.grain('Inclusions',mid,1.28 if quartz else .95,'Billow',.43 if r['liquid'] else .78,2)
        toothscale=self.grain('Fines',tooth*2.07,1.1,'Billow',.57,2)
        fine=self.grain('Matrix',tooth*1.37,4.5 if f in('tracheid','fibre','wash','smear') else 1.27,levels=2)
        pits=self.shape('Pores',grains,(.06,.94),(.24,.85),(.35,.2),(.57,.03))
        small=self.mix('Skin',(fine,.55),(toothscale,.45))
        if f in ('cleat','tessera','scale','facet','shell'):
            a=self.grain('Joint',span*.52,.23 if f=='cleat' else .79,levels=2,sharp=True)
            b=self.grain('Branch',mid*2.23,4.7 if f=='cleat' else 1.7,levels=3,sharp=True)
            cut=self.shape('Cleavage',a,(.016,.04),(.045,.19),(.086,.81),(.38,.52),(.59,.74))
            step=self.shape('Fracture',b,(.035,.09),(.08,.44),(.17,.37),(.21,.76),(.35,.64),(.42,.93))
            if f=='facet':section=self.mix('Faces',(step,.62),(cut,.23),(small,.15))
            elif f=='cleat':section=self.mix('Band',(cut,.46),(step,.25),(film,.18),(small,.11))
            elif f=='shell':section=self.layer('Shell',cut,step,bulk)
            elif f=='scale':section=self.layer('Flakes',step,pits,cut)
            else:section=self.mix('Join',(cut,.75),(step,.16),(grains,.09))
            mineral=self.mix('Veins',(section,.34),(pits,.12),(small,.17),(film,.37))
            coat=self.mix('LocalFinish',(cut,.43),(step,.29),(small,.28))
        elif f in ('vesicle','mote','salt','grain','metal','icepan','snow'):
            d=self.grain('Pockets',span*.73,1.11,'Billow',.93,2)
            wall=self.shape('Rim',d,(0.,.74),(.12,.59),(.22,.96),(.33,.18),(.46,.08),(.75,.02))
            dark=self.layer('Deep',wall,pits,film)
            if f=='vesicle':section=self.mix('Aerated',(dark,.64),(wall,.13),(small,.23))
            elif f in ('grain','metal','salt'):section=self.mix('Flecks',(grains,.55),(small,.16),(bulk,.29))
            elif f=='icepan':section=self.mix('Lumps',(d,.63),(grains,.27),(small,.1))
            elif f=='snow':section=self.mix('Drift',(bulk,.48),(d,.24),(toothscale,.28))
            else:section=self.mix('Settled',(d,.26),(grains,.26),(small,.48))
            mineral=self.mix('Granules',(section,.53),(film,.22),(small,.25))
            coat=self.mix('Edges',(section,.38),(small,.32),(wall,.3))
        elif f in ('shave','tuft','fern','fibre','tracheid','wash'):
            curl=self.grain('Bundle',mid*.48,11.5,'Billow',.75,2,angle=0. if f=='tracheid' else 17.)
            secondary=self.grain('CrossGrain',tooth*3.1,9.6,'Billow',.53,2,angle=-8. if f=='tracheid' else -37.)
            longGrain=self.grain('Stalk',mid*.66,5.7,levels=3,sharp=True)
            fan=self.layer('Fibre',secondary,curl,bulk)
            edge=self.shape('Bevel',longGrain,(.013,.17),(.07,.92),(.16,.55),(.36,.77),(.51,.29))
            if f=='tracheid':section=self.mix('Tubes',(edge,.58),(curl,.34),(small,.08))
            elif f=='fern':section=self.layer('Leaflet',fan,secondary,edge)
            elif f=='shave':section=self.layer('Curl',edge,bulk,curl)
            elif f=='wash':section=self.mix('Threads',(fan,.29),(film,.56),(small,.15))
            elif f=='tuft':section=self.mix('Ends',(fan,.58),(secondary,.24),(small,.18))
            else:section=self.mix('Straws',(curl,.39),(bulk,.18),(secondary,.22),(small,.21))
            mineral=self.mix('Flow',(section,.44),(film,.32),(fan,.19),(fine,.05))
            coat=self.mix('EndsFinish',(grains,.16),(edge,.46),(fine,.19),(section,.19))
        elif f in ('draw','emulsion','curd','cast','bloom','skin','smear','oil','clear'):
            track=self.grain('Pour',span*.23,6.4 if f in ('skin','smear','draw') else 1.39,levels=3,sharp=True)
            crust=self.shape('Lip',track,(.035,.19),(.13,.61),(.24,.89),(.34,.4),(.61,.64))
            swirl=self.layer('Flow',bulk,film,crust)
            if f=='cast':section=self.mix('Cloud',(swirl,.66),(pits,.21),(small,.13))
            elif f=='bloom':section=self.mix('Buds',(film,.19),(grains,.41),(small,.26),(swirl,.14))
            elif f in ('oil','clear'):section=self.mix('Calm',(bulk,.76),(film,.22),(grains,.02))
            elif f=='curd':section=self.mix('Mass',(grains,.4),(swirl,.42),(small,.18))
            elif f=='emulsion':section=self.mix('Cream',(grains,.21),(swirl,.68),(small,.11))
            else:section=self.mix('Draw',(track,.34),(swirl,.41),(crust,.14),(small,.11))
            mineral=self.mix('Flux',(section,.43),(swirl,.28),(small,.11),(pits,.18))
            coat=self.mix('Temper',(track,.44),(section,.38),(fine,.18))
        elif f in ('bead','suds','head','floc','slick','front','lees'):
            cell=self.grain('Cells',mid*1.84,1.02,'Billow',.98 if f=='suds' else .62,1)
            rim=self.shape('Walls',cell,(.0,.07),(.08,.16),(.21,.91),(.32,.33),(.66,.19))
            breakUp=self.shape('Broken',bulk,(.13,.08),(.42,.15),(.48,.62),(.53,.96))
            if f=='bead':section=self.mix('Drops',(cell,.79),(rim,.13),(grains,.08))
            elif f in ('suds','head'):section=self.mix('Head',(rim,.62),(pits,.19),(toothscale,.19))
            elif f=='floc':section=self.layer('Flocks',grains,toothscale,breakUp)
            elif f=='lees':section=self.mix('Fall',(breakUp,.18),(fine,.53),(grains,.29))
            elif f=='slick':section=self.layer('Blisters',grains,breakUp,rim)
            else:section=self.layer('Front',bulk,film,breakUp)
            mineral=self.mix('Raft',(section,.36),(breakUp,.36),(grains,.12),(small,.16))
            coat=self.mix('Intersections',(rim,.33),(film,.31),(small,.36))
        else:raise ValueError(f)
        return (self.mix('Field',(mineral,.82),(small,.18)),
                self.mix('Profile',(section,.84),(small,.16)),coat)
def material(i,r,graph_type=Graph):
    g=graph_type(r);n=g.n
    fig,section,sheen=g.detail()
    solid=not r['liquid']
    palette=list(map(linear,r['tones']))
    if solid:
        tint=pigment(n+'Body',fig,list(zip((.14,.335,.57,.84),palette)))
    else:
        mix=r['settings']['contrast']
        # The optical probe measures extinction between the light and the
        # observer. No displacement, moving wave or timed highlight.
        dyes=[]
        for j,t in enumerate((.09,.36,.57,.86)):
            shift=[.95,.62,.27,.02][j]*mix
            dyes.append((t,tuple(a*(1-shift)+b*shift for a,b in zip(palette[3],palette[j]))))
        tint=pigment(n+'Body',fig,dyes)
    rough=pigment(n+'Finish',sheen,[(.095,(r['high'],)*3),(.32,((r['low']+r['high'])*.5,)*3),(.76,(r['low'],)*3)])
    height=pigment(n+'FieldSection',section,[(.0,(.018,)*3),(.42,(.447,)*3),(.9,(.94,)*3)])
    mat=c.shadingNode('aiStandardSurface',asShader=True,name=n)
    if mat!=n:raise ValueError('duplicate shader '+n)
    c.setAttr(mat+'.specularIOR',r['ior'])
    connect(tint,mat+'.baseColor');connect(rough+'R',mat+'.specularRoughness')
    info=r['settings']
    if solid:
        relief=utility('bump2d',n+'Impression')
        connect(height+'R',relief+'.bumpValue')
        c.setAttr(relief+'.bumpDepth',r['depthCm'])
        connect(relief+'.outNormal',mat+'.normalCamera')
        c.setAttr(mat+'.subsurface',info['subsurface'])
        c.setAttr(mat+'.subsurfaceScale',.1*info['subsurfaceMm'])
        connect(tint,mat+'.subsurfaceColor')
        c.setAttr(mat+'.specularAnisotropy',info['anisotropy'])
        c.setAttr(mat+'.coat',info['coat'])
    else:
        c.setAttr(mat+'.transmission',info['transmission'])
        c.setAttr(mat+'.transmissionDepth',info['referenceDepthCm'])
        connect(tint,mat+'.transmissionColor')
        s=pigment(n+'Cloudiness',height+'R',[(.05,(.2*info['scatter'],)*3),
                     (.42,(.5*info['scatter'],)*3),(.92,tuple(x*info['scatter']for x in palette[2]))])
        connect(s,mat+'.transmissionScatter')
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'Casting')
    connect(mat+'.outColor',sg+'.surfaceShader')
    h=r['depthCm'] if not solid else max(r['depthCm']*2.,min(r['widthCm'],r['heightCm'])*.22)
    body=c.polyCube(name=n+'Coupon',w=r['widthCm'],d=r['heightCm'],h=h,cuv=4,ch=True)[0]
    if not solid:c.setAttr(n+'CouponShape.aiOpaque',False)
    c.polyBevel3(body+'.e[0:11]',fraction=.063 if solid else .034,segments=3,ch=True)
    c.move(95.*(i%6),-.5*h,58.*(i//6),body,absolute=True)
    c.sets(body,forceElement=sg)
    parameters=utility('multiplyDivide',n+'Read')
    connect(height+'R',parameters+'.input1X');connect(rough+'R',parameters+'.input1Y')
    c.setAttr(parameters+'.input1Z',1.)
    c.setAttr(parameters+'.input2',1.,1.,1.,type='double3')
    for key in ('widthCm','heightCm','depthCm','largeMm','midMm','fineMm'):
        c.addAttr(mat,longName=key,attributeType='double',defaultValue=r[key],min=0.,keyable=True)
    c.addAttr(mat,longName='compositionChart',dataType='string')
    c.setAttr(mat+'.compositionChart',json.dumps(r,sort_keys=True),type='string')

def verify(r):
    n='Material'+r['key']
    paths=[('Body.outColor','.baseColor'),('Finish.outColorR','.specularRoughness'),
           ('Finish.outColorR','Read.input1Y'),('FieldSection.outColorR','Read.input1X'),('.outColor','Casting.surfaceShader')]
    if r['liquid']:
        paths.extend([('Body.outColor','.transmissionColor'),('FieldSection.outColorR','Cloudiness.vCoord'),('Cloudiness.outColor','.transmissionScatter')])
        if c.listConnections(n+'.normalCamera',s=True,d=False):raise ValueError('Unpaid relief on liquid '+n)
        if c.getAttr(n+'CouponShape.aiOpaque'):raise ValueError('Opaque liquid '+n)
    else:
        paths.extend([('FieldSection.outColorR','Impression.bumpValue'),('Impression.outNormal','.normalCamera'),('Body.outColor','.subsurfaceColor')])
    for a,b in paths:
        if not c.isConnected(n+a,n+b):raise ValueError('Lost graph '+n+a+' to '+n+b)
    if r!=json.loads(c.getAttr(n+'.compositionChart')):raise ValueError('Identity '+n)
    s=api.MSelectionList();s.add(n+'CouponShape')
    mesh=api.MFnMesh(s.getDagPath(0));groups,faces=mesh.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=n+'Casting' or any(i!=0 for i in faces):raise ValueError('Unbound finish '+n)
    if mesh.numVertices<35 or not mesh.numUVs():raise ValueError('Unfinished coupon '+n)
    attrs={k:float(c.getAttr(n+'.'+k))for k in ('widthCm','heightCm','depthCm','specularIOR','transmission','transmissionDepth',
                                                'subsurface','subsurfaceScale','specularAnisotropy','coat')}
    for k in ('widthCm','heightCm','depthCm'):
        if abs(attrs[k]-r[k])>1.e-5:raise ValueError('Scale '+n)
    if abs(attrs['specularIOR']-r['ior'])>1.e-5:raise ValueError('Optical mismatch '+n)
    if not r['liquid'] and abs(c.getAttr(n+'Impression.bumpDepth')-r['depthCm'])>1.e-5:raise ValueError('Relief '+n)
    return n,dict(attrs,surface=n,pigment=n+'Body.outColor',parameters=n+'Read.output')
def book(work,src,action):
    rows=books(src)
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    path=work/(src.stem+'.ma')
    if action=='model':
        for i,r in enumerate(rows):material(i,r)
        c.file(rename=str(path));c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    results=[];grid=sampling(128)
    for r in rows:
        n,entry=verify(r)
        rgb=read(entry['pigment'],grid,128)
        maps=read(entry['parameters'],grid,128)
        np.savez(work/(r['key']+'.npz'),colour=rgb,parameters=maps,depth=entry['depthCm'],size=(entry['widthCm'],entry['heightCm']))
        results.append(dict(r,maya=entry))
        print(src.stem,r['key'],np.round([np.ptp(rgb),np.ptp(maps[:,:,0]),np.ptp(maps[:,:,1])],6),flush=True)
    (work/(src.stem+'.json')).write_text(json.dumps(results,indent=1,ensure_ascii=False)+'\n')
    n='Material'+rows[0]['key']
    c.disconnectAttr(n+'Finish.outColorR',n+'.specularRoughness')
    try:verify(rows[0])
    except ValueError as e:
        if 'Lost graph '+n+'Finish.outColorR' not in str(e):raise
    else:raise AssertionError('Unbound roughness accepted')
    verify(rows[-1])
    print(src.stem,len(rows),'reopened, unbound roughness rejected',flush=True)
    c.file(new=True,force=True)
if __name__=='__main__':
    try:
        c.loadPlugin('xgenToolkit',quiet=True);c.loadPlugin('mtoa',quiet=True)
        work=Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
        if sys.argv[2] not in ('model','open'):raise ValueError('model or open')
        print('Maya',c.about(version=True),'MtoA',c.pluginInfo('mtoa',q=True,version=True),flush=True)
        for file in sys.argv[3:]:book(work,Path(file),sys.argv[2])
    finally:standalone.uninitialize()
