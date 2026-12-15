"""Editable vein courses in the Maya hypershade, referenced to the actual blade.

Each segment is an independent axial and transverse profile. Its falloff
is a grayscale ramp, which lets an artist edit the fade from the foot of a
vein to the tip. All lengths in the graph are centimetres.
"""
from collections import Counter
from math import radians,sin,cos,hypot
from maya import cmds as c
from maya.api import OpenMaya as om
from rig import mesh

def native(name,kind):
    return c.shadingNode(kind,asUtility=True,name=name)

def wire(x,y):
    c.connectAttr(x,y,force=True)

def coords(name):
    path=c.listRelatives(name+'Near',shapes=True,noIntermediate=True,fullPath=True)
    fn=mesh(path[0])
    v=fn.getPoints(om.MSpace.kObject)
    # The primary veins meet at the vertex of highest valence.
    common=Counter(fn.getVertices()[1]).most_common(2)
    if common[0][1]<18:raise ValueError(name+' has no midrib junction')
    origin=v[common[0][0]]
    dims=[]
    for k in range(2):
        lo=min(p[k] for p in v)
        hi=max(p[k] for p in v)
        span=(hi-lo)/.988
        dims.append((span,lo-.006*span-origin[k]))
    return dims

def ramp(name,channel):
    node=c.shadingNode('ramp',asTexture=True,name=name)
    place=c.shadingNode('place2dTexture',asUtility=True,name=name+'Coord')
    wire(place+'.outUV',node+'.uvCoord')
    wire(place+'.outUvFilterSize',node+'.uvFilterSize')
    c.setAttr(node+'.type',channel)
    c.setAttr(node+'.interpolation',1)
    for k in c.getAttr(node+'.colorEntryList',multiIndices=True) or []:
        if k>1:c.removeMultiInstance(node+'.colorEntryList[%d]'%k,b=True)
    for k in [0,1]:
        key=node+'.colorEntryList[%d]'%k
        c.setAttr(key+'.position',float(k))
        c.setAttr(key+'.color',k,k,k,type='double3')
    return node+'.outColorR'

def pattern(name,dims,uv,ax,ay,x,y,spec):
    op=native(name+'Axis','vectorProduct')
    wire(uv[0],op+'.input1X')
    wire(uv[1],op+'.input1Y')
    c.setAttr(op+'.input1Z',1.)
    c.setAttr(op+'.operation',1)
    c.setAttr(op+'.normalizeOutput',False)
    (du,ox),(dv,oy)=dims
    c.setAttr(op+'.input2',ax*du,ay*dv,ax*(ox-x)+ay*(oy-y),type='double3')
    a,b=spec[0][0],spec[-1][0]
    # The profile is read per texture sample in both engines. A ramp
    # receives the clamped signal rather than an animation remap node.
    region=native(name+'Course','setRange')
    c.setAttr(region+'.oldMin',a,a,a,type='double3')
    c.setAttr(region+'.oldMax',b,b,b,type='double3')
    c.setAttr(region+'.min',.00001,.00001,.00001,type='double3')
    c.setAttr(region+'.max',.99999,.99999,.99999,type='double3')
    wire(op+'.output',region+'.value')
    falloff=c.shadingNode('ramp',asTexture=True,name=name+'Profile')
    c.setAttr(falloff+'.type',1)
    c.setAttr(falloff+'.interpolation',2)
    wire(region+'.outValueX',falloff+'.uCoord')
    c.setAttr(falloff+'.vCoord',.5)
    for i,(station,value) in enumerate(spec):
        slot=falloff+'.colorEntryList[%d]'%i
        c.setAttr(slot+'.position',(station-a)/(b-a))
        c.setAttr(slot+'.color',value,value,value,type='double3')
    return falloff+'.outColorR'

def field(name,whole):
    dims=coords(name)
    uv=ramp(name+'Length',1),ramp(name+'Across',0)
    # MtoA only translates eight plusMinusAverage operands per node.
    # Keep that true at each level, even with an additional set of veins.
    stripes=[]
    count=0
    def cord(root,angle,length,width,power):
        nonlocal count
        prefix=name+'Arc%02d'%count
        x,y=root
        u,v=cos(radians(angle)),sin(radians(angle))
        a=pattern(prefix+'Base',dims,uv,u,v,x,y,
                  [(-width,0.),(.06*length,power),(.34*length,.83*power),(.83*length,.45*power),(length,0.)])
        b=pattern(prefix+'Width',dims,uv,-v,u,x,y,
                  [(-width,0.),(-width*.39,.42),(0.,1.),(width*.39,.42),(width,0.)])
        ridge=native(prefix+'Chisel','multiplyDivide')
        wire(a,ridge+'.input1X')
        wire(b,ridge+'.input2X')
        stripes.append(ridge+'.outputX')
        count+=1
    if whole:
        major=[(-94,9.90),(-53,15.53),(0,17.61),(54,14.35),(85,10.36)]
        secondary=[(-53,.26,-95,5.82),(-53,.54,-91,4.50),(-53,.73,-87,2.37),
                    (-53,.42,-19,3.49),(-53,.68,-20,2.24),
                    (0,.28,-42,5.21),(0,.48,-45,4.11),(0,.66,-49,3.14),(0,.79,-51,1.78),
                    (0,.32,43,5.36),(0,.52,47,4.12),(0,.69,46,2.54),(0,.82,55,1.39),
                    (54,.39,15,3.41),(54,.59,22,2.84),
                    (54,.27,99,4.27),(54,.46,96,4.39),(54,.68,91,2.76)]
    else:
        major=[(-56,4.82),(0,11.38),(56,3.87)]
        secondary=[(0,.23,-47,3.84),(0,.43,-45,2.47),(0,.60,-38,1.83),
                   (0,.18,51,3.43),(0,.37,41,2.93),(0,.55,55,1.93)]
    for angle,length in major:
        cord((0.,0.),angle,length,.14 if angle==0 else .105,1.0)
    for trunk,along,heading,length in secondary:
        d=along*dict(major)[trunk]
        cord((d*cos(radians(trunk)),d*sin(radians(trunk))),heading,length,.075,.69)
    level=0
    while len(stripes)>1:
        merged=[]
        for i in range(0,len(stripes),6):
            block=stripes[i:i+6]
            if len(block)==1:
                merged.extend(block)
                continue
            lattice=native(name+'Bast%u_%u'%(level,i//6),'plusMinusAverage')
            c.setAttr(lattice+'.operation',1)
            for j,line in enumerate(block):
                wire(line,lattice+'.input1D[%d]'%j)
            merged.append(lattice+'.output1D')
        stripes=merged
        level+=1
    cap=native(name+'VeinField','clamp')
    wire(stripes[0],cap+'.inputR')
    c.setAttr(cap+'.maxR',1.)
    return cap+'.outputR'



