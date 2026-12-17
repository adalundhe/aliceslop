"""Local wood damage and finite colonisation. Neither placement nor visual variation supplies moisture."""
from Finish import *

def wood(g,method,detail):
    field,felt,pits=detail
    a,b,c=g.scales
    p=g.p
    grain=g.grain('WoodRuns',b*.38,15.3,levels=4,angle=p['angle'])
    fibre=g.grain('Skips',c*2.6,21.3,'Billow',.68,3,angle=p['angle'])
    turn=g.grain('KnotRotation',a*.81,2.21,levels=3)
    length=g.affine('VerticalWander',-.52*p['warp'],(g.u,1.),(turn,p['warp']*.92),(fibre,p['warp']*.12))
    side=g.affine('CrossBreak',-.34*p['warp'],(g.v,1.),(field,p['warp']*.59),(grain,p['warp']*.09))
    early=g.lanes('Earlywood',length,p['count']*2,.175,.17)
    seat=oval(g,'SoftPatch',g.u,g.v,g.seat['position'],p['angle'])
    front=g.affine('Boundary',-.21,(seat,.49),(field,.34),(felt,.079))
    loss=g.shape('Disintegrated',front,(0.,1.),(.26,.92),(.4,.74),(.66,.07),(.8,0.),(1.,0.))
    fresh=g.mix('Carpentry',(grain,.4),(early,.19),(fibre,.24),(field,.17))
    if method in ('checks','split'):
        long=g.lanes('LongFracture',length,p['count'],p['cut'],.21)
        cross=g.lanes('ShortFracture',side,p['ends'],p['cut']*.89,.19)
        local=g.shape('Arrested',field,(0.,.03),(.23,.15),(.46,.8),(.69,.98),(1.,1.))
        cleat=g.mul('Brittle',cross,local)
        crack=maximum(g,'BrittleLines',[long,cleat])
        bevel=g.shape('Lips',crack,(0.,.22),(.167,.83),(.32,.76),(.57,.1),(.95,.03),(1.,0.))
        way=g.affine('Core',.17,(fresh,.54),(crack,-.5),(bevel,.117),(pits,.084))
        revealed=g.affine('Unseated',.52,(bevel,.18),(crack,-.59),(grain,.14),(pits,.061))
        gloss=g.mix('Poles',(bevel,.41),(pits,.16),(turn,.43))
    elif method=='strands':
        lifted=g.grain('LongBundles',b*.41,10.7,'Billow',.54,2,angle=p['angle'])
        deep=g.shape('Pith',lifted,(0.,.03),(.08,.3),(.18,.58),(.38,.94),(.73,.77),(1.,.99))
        way=g.affine('Pale',.25,(field,.18),(deep,.43),(fibre,.23),(early,.12))
        revealed=g.mix('Raised',(deep,.58),(fibre,.24),(early,.13),(felt,.05))
        gloss=g.mix('Matting',(grain,.42),(felt,.27),(pits,.31))
    elif method=='zone':
        # Pigment follows incomplete frontiers. A line does not turn into an open cut.
        broken=g.grain('Tide',a*.54,1.73,levels=4)
        shade=g.affine('Isolines',-.15,(field,.39),(broken,.8),(turn,.11))
        width=p['cut']
        line=maximum(g,'Boundaries',[crest(g,'BloomA',shade,.36,width),
             crest(g,'BloomB',shade,.53,width*.72),crest(g,'BloomC',shade,.65,width*.63)])
        patch=g.shape('Pallor',shade,(0.,.27),(.34,.16),(.384,.62),(.513,.71),(.56,.32),(.65,.44),(.69,.89),(1.,.86))
        way=g.affine('Mark',.121,(patch,.69),(fibre,.12),(grain,.17),(line,-.64))
        revealed=g.affine('Proud',.11,(fresh,.68),(felt,.11),(pits,.14),(line,-.03))
        gloss=g.mix('ZoneSheen',(grain,.48),(pits,.26),(patch,.26))
    else:raise ValueError(method)
    face=g.affine('OldBoard',.23,(fresh,.77))
    skin=g.affine('Fibres',.44,(fresh,.36),(pits,.13))
    return (between(g,'Stain',face,way,loss),between(g,'FibrousDamage',skin,revealed,loss),
            between(g,'LossOfFinish',fresh,gloss,loss))

def sheet(g,method,detail):
    field,felt,pits=detail
    a,b,c=g.scales
    p=g.p
    x,y,rx,ry=g.seat['position']
    swing=g.affine('Fold',-.48*p['warp'],(g.u,1.),(field,.79*p['warp']),(felt,.17*p['warp']))
    margin=oval(g,'IrregularPatch',swing,g.v,(x,y,rx,ry),p['angle'])
    footprint=g.affine('Feather',1.12,(margin,-.63),(felt,-.25),(field,.13),(pits,.05))
    small=g.grain('Fuzz',c*1.4,3.6,'Billow',.68,2,angle=p['angle'])
    if method in ('cords','fan'):
        # Longitudinal runs wander together, then diverge from one or more seats.
        u=g.affine('Stem',-x,(swing,1.))
        fan=g.mul('LongFork',u,g.v)
        ribs=g.affine('CordAxis',.488,(u,1.61),(fan,-1.08),(grain:=g.grain('Wander',b,2.41,levels=2),.019))
        stem=g.lanes('ThickCords',ribs,p['count'],.101,.158)
        fork=g.affine('SideForks',-.062,(ribs,.89),(g.v,.21),(field,.021))
        silk=g.lanes('FineCords',fork,2*p['count'],.073,.181)
        faint=g.mul('Threadlets',silk,field)
        if method=='fan':
            w=g.affine('Downy',.026,(faint,.8),(stem,.69),(small,.21),(grain,.5),(felt,.22))
        else:
            w=g.affine('Fibrous',.016,(faint,.99),(stem,.95),(small,.09),(grain,.14),(pits,.09))
        patch=g.mul('Limited',w,footprint)
        cutout(g,patch,.221 if method=='cords' else .379,.048)
        colour=g.affine('PaleThreads',.16,(field,.29),(small,.17),(stem,.46),(faint,.24))
        height=g.affine('Lifting',.06,(field,.15),(stem,.645),(faint,.41),(small,.19))
        return colour,height,g.mix('FibreWidth',(pits,.58),(stem,.42))
    if method=='plate':
        d=g.affine('FleshEdge',.29,(margin,.66),(felt,-.21),(field,-.25))
        meat=g.shape('Folded',d,(0.,.53),(.23,.32),(.58,.44),(.68,.77),(.79,.981),(.93,.5),(1.,.07))
        ribs=g.lanes('Channels',swing,p['count'],.194,.14)
        cutout(g,inset(g,'FruitCrust',d,.791,.845),.5,.42)
        white=g.shape('PaleSpill',d,(0.,.02),(.5,.03),(.587,.18),(.72,.98),(1.,1.))
        return (g.affine('RustPlate',.09,(white,.53),(field,.29),(ribs,.18),(pits,.12)),
            g.mix('ThickPlate',(meat,.59),(ribs,.26),(small,.15)),g.mix('OrangeDust',(field,.59),(felt,.41)))
    spores=g.grain('Colony',b,p['aspect'],'Billow',.65,3,angle=p['angle'])
    # Fine details and larger islands co-vary with the receiver grain. The
    # dot-like islands of foxing are visually distinct from a coat sitting proud.
    track=g.grain('SupportTooth',b*.42,p['fibre'],levels=3,angle=p['angle'])
    substrate=g.mix('Caught',(field,.48),(track,.32),(pits,.2))
    spread=g.affine('Island',-.079,(spores,.71),(felt,.14),(substrate,.59))
    if method=='wax':
        dust=g.grain('Scales',b*.59,.64,levels=4,sharp=True,angle=p['angle'])
        body=g.affine('Crystal',.2,(dust,.68),(spores,.38),(track,.14))
        skin=g.mix('Lipids',(body,.63),(small,.37))
        width=g.mix('DryCoat',(track,.42),(dust,.58))
        way=g.affine('Haze',.21,(body,.42),(field,.21),(pits,.24))
    elif method=='fox':
        body=g.affine('Rust',.015,(spores,.73),(felt,.42),(substrate,.19))
        skin=g.mix('Paper',(track,.91),(small,.09))
        width=g.mix('Size',(track,.67),(felt,.33))
        way=g.affine('Halos',.91,(spores,-.78),(felt,-.49),(field,-.05))
    elif method in ('powder','fleck','tuft'):
        fluffy=g.grain('Filament',c*2.2,p['fibre']*.53,'Billow',.72,3,angle=p['angle']+21.)
        body=g.affine('Tuft',.016,(spread,.89),(small,.175),(fluffy,.14))
        skin=g.mix('Bunches',(spread,.45),(fluffy,.38),(pits,.17))
        width=g.mix('Spots',(pits,.29),(track,.21),(fluffy,.5))
        way=g.affine('Variegation',.136,(spores,.35),(field,.46),(fluffy,.29),(track,.19))
    else:raise ValueError(method)
    limits=g.mul('Adhering',footprint,body)
    cutout(g,limits,p['threshold'],p['fray'])
    return way,skin,width

def layer(g,method,detail):
    if method in ('checks','split','strands','zone'):
        return wood(g,method,detail)
    return sheet(g,method,detail)
