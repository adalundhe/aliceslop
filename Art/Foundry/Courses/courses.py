"""Hand-set stones, construction stocks and their weathered layers in Maya.

Each stock owns a Maya texture network, a machined section and one Arnold
material. The game exports the evaluated colour, roughness and signed relief
after reopening the file. Units are centimetres and linear rendering RGB.
"""
import os,sys,json,math,zlib,uuid,struct,hashlib
from pathlib import Path
import maya.standalone
maya.standalone.initialize(name='python')
from maya import cmds as c, OpenMaya as om, OpenMayaRender as render
from maya.api import OpenMaya as api
import numpy as np

# Name, colour at pit/heart, groundmass and exposed grain, size of bedding,
# aggregate scale, lamination, slope profile, depth and rough range. These
# selections are art direction, not photometric measurements.
stocks=[
 ('BlueWhin','121820 333b45 667487 b9b9b0',2.9,19,1.4,.63,.086,.48,.83),
 ('Cornish','332522 70514c 997166 dac5ab',2.1,23,1.2,.88,.112,.43,.77),
 ('GreySett','13151c 4e5152 858379 d6c6ae',1.4,31,1.1,.56,.128,.43,.81),
 ('Pennant','211e1b 59534d 8c8071 e0cfb3',2.8,18,4.2,.44,.078,.46,.87),
 ('YorkFlag','3d3432 756554 a78e72 d4c5aa',1.7,20,6.4,.32,.103,.51,.85),
 ('SplitFlag','2c2925 4e4945 9a9284 c0b9a9',2.6,17,3.1,.45,.170,.43,.86),
 ('RedKiln','361a16 722f1f a54e33 e79d73',3.8,24,1.5,.61,.110,.59,.89),
 ('StockBrick','36241c 815d3e aa805a f4d4a1',3.1,22,1.4,.61,.142,.58,.94),
 ('PitchPine','1f130f 5f3920 90542e f4c28b',1.5,11,13.2,.23,.075,.36,.73),
 ('Oak','17130f 493727 775334 bfa681',1.1,19,11.5,.30,.090,.33,.70),
 ('RiverSlate','090e1a 283544 444958 a6adaf',2.4,13,3.9,.41,.050,.25,.65),
 ('KentRag','252821 575448 938d74 d4ccb4',1.8,22,1.3,.70,.159,.52,.91),
 ('CoalDust','090807 211912 392f25 766651',3.4,19,1.2,.62,.042,.68,.96),
 ('LimeWash','40372c 74654f b7aa8d e8dabe',1.6,29,1.8,.58,.056,.74,.98),
 ('WheelClay','1a1210 44301e 704f30 ab8963',1.9,21,3.2,.43,.119,.56,.95),
 ('Wort','191912 37351c 5e572b 9e9845',2.8,18,1.7,.77,.126,.42,.84),
 ('LimePoint','494135 928674 b0a58d e4dfc3',2.4,29,1.1,.77,.131,.72,.91),
 ('JointSand','221e1a 43372c 776651 c4b28c',1.6,34,1.1,.88,.119,.63,.97),
 ('Grit','141316 363536 6e6356 efe6cc',4.2,16,1.2,.96,.235,.46,.94),
 ('DockSilt','100e0c 2f251b 514538 907b55',3.5,31,2.3,.32,.133,.53,.89),
 ('Mastic','100e0c 262322 443b35 786e64',3.5,34,1.8,.84,.061,.39,.73),
 ('WoodPavior','241913 533420 835b3b c39568',2.1,26,1.4,.56,.147,.49,.82),
 ('TarBlock','080706 211b15 4e3f34 907965',2.8,35,1.1,.31,.093,.28,.67),
 ('Macadam','19161a 4a4645 857e75 e0cd9e',4.4,11,1.2,.94,.39,.51,.93),
 ('CastIron','161615 3b3936 726b64 bdb6a8',2.8,29,1.5,.52,.026,.21,.63),
 ('RustScale','1b110c 52291a 8c4825 d78b49',1.8,17,1.2,.65,.125,.67,.93),
 ('Flint','10151c 26313c 4e545c d2c7aa',3.3,16,1.1,.31,.071,.19,.58),
 ('Engineering','1a171c 38343a 635753 9f8d83',1.4,36,1.3,.69,.092,.38,.74),
 ('BrickDust','331e16 723c29 9d6946 ca9a74',2.7,24,1.4,.91,.069,.69,.91),
 ('Ash','201c1d 514e4c 817d73 d4cfbf',1.8,28,1.1,.86,.106,.74,.94),
 ('WheelGrease','0f0a08 1b150f 362816 674a20',3.2,22,4.2,.19,.018,.15,.37),
 ('StableSweep','211d0c 423618 655429 9b8442',2.1,12,2.6,.72,.226,.65,.93),
]

def linear(s):
    def transfer(x):return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
    return tuple(transfer(int(s[i:i+2],16)/255.)for i in (0,2,4))

def connect(a,b):
    c.connectAttr(a,b,force=True)

def utility(t,name): return c.shadingNode(t,asUtility=True,name=name)
def pigment(n,field,data):
    # A vertical ramp maps a scalar material reading to its fitted
    # response. It is not sampled as an unrelated full-screen decal.
    out=c.shadingNode("ramp",asTexture=True,name=n)
    c.setAttr(out+".type",0)
    c.setAttr(out+".interpolation",2)
    for i,(p,col)in enumerate(data):
        e=out+'.colorEntryList[%d]'%i
        c.setAttr(e+'.position',p)
        c.setAttr(e+'.color',*col,type='double3')
    connect(field,out+'.vCoord')
    return out+'.outColor'

def colour(n,scale,ratio,offset,depth,vein=False):
    field=c.shadingNode("fractal",asTexture=True,name=n)
    place=utility("place2dTexture",n+"Chart")
    c.setAttr(place+'.repeatUV',scale,scale*ratio,type='double2')
    c.setAttr(place+'.offset',offset*.611,offset*.412,type='double2')
    connect(place+'.outUV',field+'.uvCoord')
    connect(place+'.outUvFilterSize',field+'.uvFilterSize')
    c.setAttr(field+'.amplitude',1.)
    c.setAttr(field+'.ratio',.58 if not vein else .39)
    c.setAttr(field+'.inflection',vein)
    c.setAttr(field+'.levelMax',depth)
    c.setAttr(field+'.frequencyRatio',2.279)
    c.setAttr(field+'.filter',.52)
    return field+'.outColorR'

def blend(n,signals):
    add=utility('plusMinusAverage',n)
    for i,(field,amount)in enumerate(signals):
        mul=utility('multDL',n+str(i))
        connect(field,mul+'.input1')
        c.setAttr(mul+'.input2',amount)
        connect(mul+'.output',add+'.input1D[%d]'%i)
    return add+'.output1D'

def bevel(n,i):
    size=(23.,11.5,13.) if i<4 else (58.,39.,7.) if i<6 else (22.,10.5,6.5) if i<8 else (67.,15.,3.) if i<10 else (27.,18.,3.)
    sample=c.polyCube(name=n+"Bench",width=size[0],depth=size[1],height=size[2],createUVs=4)[0]
    c.polyBevel3(sample+'.e[*]',offset=.94 if i<6 else .38,segments=3,fraction=.11,
                 offsetAsFraction=False,autoFit=True,roundness=.81,worldSpace=True,ch=True,name=n+'Edge')
    c.polySoftEdge(sample,a=38,ch=True)
    c.move(82.*(i%4),size[2]*.5,53.*(i//4),sample,absolute=True)
    return sample

def seam(name,count,weight,factor,offset,variation=0.):
    # Repeating bands read in the placement frame. The center of a
    # growth ring is off the end of most boards.
    f=c.shadingNode('ramp',asTexture=True,name=name)
    uv=utility('place2dTexture',name+'Layout')
    c.setAttr(f+'.type',4 if factor==0 else 1)
    c.setAttr(f+'.interpolation',2)
    c.setAttr(uv+'.offset',offset[0],offset[1],type='double2')
    c.setAttr(uv+'.noiseUV',variation,variation*.7,type='double2')
    c.setAttr(uv+'.repeatUV',1.,max(1.,factor),type='double2')
    connect(uv+'.outUV',f+'.uvCoord')
    connect(uv+'.outUvFilterSize',f+'.uvFilterSize')
    for j in range(count*3+1):
        k=j//3
        phase=(k+(0.,weight,.88)[j%3])/count
        value=(.18,.76,.64)[j%3]
        e=f+'.colorEntryList[%d]'%j
        c.setAttr(e+'.position',phase)
        c.setAttr(e+'.color',value,value,value,type='double3')
    return f+'.outColorR'
def morphology(name,body,split,sand,quartz,contrast):
    strike=split
    pale=quartz
    if name in ('PitchPine','Oak','TarBlock','WoodPavior'):
        endgrain=name in ('WoodPavior','TarBlock')
        core=seam(name+'Latewood',21 if endgrain else 17,.14,0 if endgrain else 1,(.11,.034),.046 if endgrain else .083)
        ray=seam(name+'Ray',13,.27,0 if endgrain else 1,(.117,.024),.064)
        strike=blend(name+'Summer',[(core,.55),(ray,.26),(split,.19)])
        body=blend(name+'Rings',[(body,.33),(core,.67)])
    elif name in ('Grit','Macadam','CoalDust','BrickDust','JointSand','Ash','LimePoint','StableSweep'):
        stone=utility('condition',name+'GrainSize')
        connect(quartz,stone+'.firstTerm')
        c.setAttr(stone+'.secondTerm',.455 if name not in ('Grit','Macadam') else .32)
        c.setAttr(stone+'.operation',2)
        connect(sand,stone+'.colorIfTrueR')
        c.setAttr(stone+'.colorIfFalseR',.16)
        pale=stone+'.outColorR'
        strike=blend(name+'Composite',[(pale,.53),(split,.47)])
    elif name in ('SplitFlag','YorkFlag','Pennant','RiverSlate'):
        layer=seam(name+'Cleave',7,.39,1,(.29,.08),.14)
        strike=blend(name+'Bed',[(layer,.36),(split,.64)])
    elif name in ('BlueWhin','GreySett','Cornish','Flint','KentRag'):
        vein=utility('remapValue',name+'Quartz')
        connect(quartz,vein+'.inputValue')
        c.setAttr(vein+'.inputMin',.42)
        c.setAttr(vein+'.inputMax',.65)
        pale=blend(name+'Inlay',[(vein+'.outValue',.73),(quartz,.27)])
    body=blend(name+"Minerals",[(body,.67-contrast*.38),(strike,.26),(sand,contrast*.32),(pale,.07+contrast*.06)])
    tooth=blend(name+"Tooth",[(strike,.27),(sand,.21),(pale,.35),(body,.17)])
    return body,tooth
def author(i,record):
    name,palette,span,grain,ratio,contrast,depth,low,high=record
    body=colour(name+"Bedding",span,ratio,i+.17,6,False)
    split=colour(name+"Cleavage",span*1.6,ratio*1.57,i+.43,5,True)
    sand=colour(name+"Fines",grain,math.sqrt(ratio),i+.79,4,False)
    quartz=colour(name+"Feldspar",grain*1.57,1.01,i+.27,3,True)
    mass,tooth=morphology(name,body,split,sand,quartz,contrast)
    tint=pigment(name+"Pigment",mass,list(zip((.23,.355,.492,.615),map(linear,palette.split()))))

    rough=pigment(name+"Scatter",tooth,[(.14,(high,)*3),(.28,(.7*high+.3*low,)*3),(.51,(low,)*3)])
    cut=pigment(name+"Section",tooth,[(.10,(0.,)*3),(.27,(.25,)*3),(.37,(.64,)*3),(.57,(1.,)*3)])
    bump=utility('bump2d',name+"Strike")
    connect(cut+'R',bump+'.bumpValue')
    c.setAttr(bump+'.bumpDepth',depth)
    shading=c.shadingNode('aiStandardSurface',asShader=True,name=name)
    c.setAttr(shading+'.base',1.)
    c.setAttr(shading+'.specularIOR',1.53 if i not in (8,9) else 1.48)
    if name=='CastIron':
        c.setAttr(shading+'.metalness',1.)
    if name in ('WheelGrease','TarBlock','Flint'):
        c.setAttr(shading+'.coat',.68)
        c.setAttr(shading+'.coatRoughness',.23)
    connect(tint,shading+'.baseColor')
    connect(rough+'R',shading+'.specularRoughness')
    connect(bump+'.outNormal',shading+'.normalCamera')
    group=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=name+'SG')
    connect(shading+".outColor",group+".surfaceShader")
    block=bevel(name,i)
    c.sets(block,forceElement=group)
    # Read the contact channels from the very same graph once, as RGB.
    plate=utility("multiplyDivide",name+"Reading")
    connect(cut+'R',plate+'.input1X')
    connect(rough+'R',plate+'.input1Y')
    connect(mass,plate+'.input1Z')
    c.setAttr(plate+'.input2',1.,1.,1.,type='double3')
    c.addAttr(shading,longName='plateCm',attributeType='double',min=.001,defaultValue=32. if i!=9 else 42.,keyable=True)

def check(name):
    for a,b in [(name+'Pigment.outColor',name+'.baseColor'),(name+'Scatter.outColorR',name+'.specularRoughness'),
                (name+'Section.outColorR',name+'Strike.bumpValue'),(name+'Strike.outNormal',name+'.normalCamera'),
                (name+'Section.outColorR',name+'Reading.input1X'),(name+'Scatter.outColorR',name+'Reading.input1Y')]:
        if not c.isConnected(a,b):raise ValueError('unbound graph '+b)
    sl=api.MSelectionList();sl.add(name+'BenchShape')
    obj=api.MFnMesh(sl.getDagPath(0))
    groups,faces=obj.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=name+'SG' or any(i!=0 for i in faces):raise ValueError('assignment')
    if obj.numVertices<24 or not obj.numUVs():raise ValueError('machined section')
    return obj.numVertices
def sampling(n):
    u,v,w=(om.MFloatArray()for _ in range(3))
    for j in range(n):
        for i in range(n):
            u.append((i+.5)/n);v.append((j+.5)/n);w.append(1./n)
    return (u,v,w)
def read(plug,coords,n):
    u,v,width=coords
    rgb,alpha=om.MFloatVectorArray(),om.MFloatVectorArray()
    # Preserve linear working values. Maya evaluates every connected
    # node in the actual material network with a finite texture footprint.
    render.MRenderUtil.sampleShadingNetwork(plug,n*n,False,False,om.MFloatMatrix(),None,u,v,None,None,None,None,width,rgb,alpha)
    assert rgb.length()==n*n
    out=np.asarray([[rgb[i][k]for k in range(3)]for i in range(n*n)],np.float32).reshape(n,n,3)
    if not np.isfinite(out).all() or np.ptp(out[:,:,0])<.001: raise ValueError('constant or invalid '+plug+str(out[0,0]))
    return out
def run(root,mode,side):
    c.file(new=True,force=True)
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    c.currentUnit(linear='cm')
    print('Maya',c.about(version=True),'Arnold',c.pluginInfo('mtoa',q=True,version=True),flush=True)
    path=root/'Courses.ma'
    if mode=='model':
        for i,entry in enumerate(stocks):author(i,entry)
        c.file(rename=str(path));c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    print('Read',sum(check(r[0])for r in stocks),'vertices',flush=True)
    grid=sampling(side)
    for row in stocks:
        n=row[0]
        look=read(n+'Pigment.outColor',grid,side)
        parameters=read(n+'Reading.output',grid,side)
        values=[*look.mean(axis=(0,1)),*parameters.mean(axis=(0,1)),np.percentile(parameters[:,:,0],10),np.percentile(parameters[:,:,0],90)]
        print('Plate',n,' '.join('%.4f'%f for f in values),flush=True)
        np.savez(root/(n+'.npz'),colour=look,parameters=parameters,
                 depth=c.getAttr(n+'Strike.bumpDepth'),size=c.getAttr(n+'.plateCm'))
    print('Maya courses read back.',flush=True)
if __name__=='__main__':
    try:run(Path(sys.argv[1]).resolve(),sys.argv[2],int(sys.argv[3]))
    finally:maya.standalone.uninitialize()

