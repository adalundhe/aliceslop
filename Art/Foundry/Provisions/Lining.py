"""Native rest-space materials. A vessel in an intact covering follows the living
tissue frame. No circulation or organ pressure is inferred from a surface field.
"""
from Finish import fixed,between,sq,maximum,crest,opposite,wavering,seed
import random

def bough(g,cloud,small,lines):
    # A single topology shared by the wall and its optional outer coating.
    # Anchor the main line in cross section, then attach every side branch.
    p=g.p
    rnd=random.Random(seed(g,'Reticulum'))
    x,y=g.u,g.v
    if p['vertical']: x,y=y,x
    w=p['warp']
    curve=wavering(g,'SpineCurve',x,2)
    meander=g.affine('Meander',-.5*w,(curve,.66*w),(cloud,.34*w))
    trunk=g.affine('Midline',.314,(x,.287),(meander,1.))
    j=g.affine('FromMain',.5,(y,1.),(trunk,-1.))
    width=p['axisWidth']
    hull=crest(g,'Central',j,.5,width)
    flecks=[]
    for i in range(lines):
        tag='Offshoot'+str(i)
        k=1 if i%2 else -1
        origin=.09+i*.68/max(1,lines-1)+rnd.uniform(-.026,.026)
        rate=k*rnd.uniform(.56,1.6)
        start=g.affine(tag+'At',-origin,(x,1.))
        r=sq(g,tag+'Fan',start)
        delta=g.affine(tag+'Delta',0.,(start,rate),(r,-.61*rate))
        stretch=g.affine(tag+'Tangent',.5,(start,1.))
        arc=g.affine(tag+'Across',-.004,(j,1.),(delta,-1.),(small,.008))
        axis=crest(g,tag+'Tip',arc,.5,width*rnd.uniform(.34,.682))
        fade=g.shape(tag+'End',stretch,(0.,0.),(.488,0.),(.5,.94),(.59,.816),
                    (rnd.uniform(.661,.732),.31),(.875,0.),(1.,0.))
        flecks.append(g.mul(tag+'Reach',axis,fade))
    branch=maximum(g,'Fork',flecks)
    return hull,branch,maximum(g,'Tree',[hull,branch])

def sheath(g,method,detail):
    cloud,wall,dot,silk=detail
    a,b,c=g.scales
    p=g.p
    main,buds,tree=bough(g,cloud,wall,p['count'])
    # Fat and collagen occupy broad areas. Do not perturb the small vessels twice.
    fibres=fixed(g,'Membrane',b*.71,p['ratio'],'Billow',.926,2,angle=p['angle'])
    grain=g.mix('Threads',(fibres,.7),(silk,.3))
    beta=g.shape('Adherent',wall,(0.,0.),(.21,.095),(.58,.47),(.677,.793),(.82,.939),(1.,1.))
    fat=g.mul('Islands',beta,cloud)
    if method=='lobes':
        pores=g.shape('AirPockets',dot,(0.,.152),(.17,.281),(.26,.364),(.55,.65),(.68,.294),(1.,.096))
        texture=g.mix('Open',(pores,.43),(grain,.34),(wall,.23))
        section=g.affine('Bags',.147,(texture,.724),(main,.229),(cloud,.184))
        tint=g.affine('Shadows',.11,(cloud,.314),(texture,.555),(tree,-.487),(fat,.197))
    else:
        # The lower tissue has its own palette. Here only a thin overlying veil.
        tint=g.affine('Veil',.24,(cloud,.313),(tree,-p['strength']),(wall,.139),(grain,.202),(fat,p['fat']))
        section=g.affine('Above',.07,(cloud,.28),(grain,.273),(main,.343),(buds,.166),(fat,p['fat']*.86),(wall,.128))
    coat=g.affine('Wetness',.076,(cloud,.381),(dot,.24),(grain,.292),(tree,.153),(beta,-.067))
    return tint,section,coat

def lumen(g,method,detail):
    p=g.p
    cloud,wall,dot,silk=detail
    a,b,c=g.scales
    w=p['warp']
    x,y=(g.v,g.u) if p['vertical'] else (g.u,g.v)
    turn=wavering(g,'Angle',x,2)
    bend=wavering(g,'Bowed',y,3)
    u=g.affine('Curve',.087-.47*w,(x,.741),(turn,.218*w),(bend,.44*w),(cloud,.29*w),(wall,.052*w))
    fold=g.lanes('Folds',u,p['count'],p['shoulder'],.179)
    skew=g.affine('SideWall',.27,(y,.416),(x,-.17),(cloud,.193),(wall,.039))
    wrinkle=g.lanes('SoftRidge',skew,p['cross'],.121,.134)
    valley=g.mul('Interrupted',wrinkle,fold)
    bank=g.shape('Lip',fold,(0.,0.),(.125,.114),(.367,.72),(.6,.944),(1.,1.))
    if method=='crypt':
        pore=fixed(g,'Aperture',b*.46,1.41,'Billow',.826,2)
        minor=g.shape('Bite',pore,(0.,.816),(.295,.743),(.543,.649),(.711,.092),(.8,.01),(1.,.03))
    elif method=='villus':
        tips=fixed(g,'FineFringe',c*2.782,2.65,'Billow',.834,2,angle=p['angle'])
        minor=g.mix('Villi',(tips,.64),(dot,.234),(silk,.126))
    elif method=='ridges':
        minor=g.grain('Cords',b*.431,p['ratio'],'Billow',.887,2,angle=p['angle'])
    else:
        raise ValueError(method)
    shade=g.affine('Substance',.136,(cloud,.22),(wall,.089),(minor,.296),(bank,.244),(silk,.16),(valley,-.188))
    section=g.affine('Thick',.044,(bank,p['prominence']),(cloud,.201),(minor,.224),(valley,-.26),(wrinkle,.091))
    coat=g.affine('FoldsGloss',.07,(fold,.338),(minor,.329),(wall,.316),(dot,.144))
    return shade,section,coat

def draw(g,method):
    a,b,c=g.scales
    p=g.p
    cloud=fixed(g,'LobularShape',a,p['aspect'],levels=3,angle=p['angle'])
    wall=fixed(g,'Flank',b,1.25,'Billow',.882,2,angle=-p['angle'])
    dot=fixed(g,'Islets',c,1.2,'Billow',.891,3)
    silk=fixed(g,'Surface',c*2.4,4.81,levels=2,angle=p['angle'])
    layers=cloud,wall,dot,silk
    if method in ('veil','lobes','vascular'):return sheath(g,method,layers)
    if method in ('crypt','ridges','villus'):return lumen(g,method,layers)
    raise ValueError('Unknown section '+method)
