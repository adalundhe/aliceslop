"""Fruiting bodies, distinct face tissues and fissures. Shapes in component rest space."""
from Finish import fixed,oval,inset,crest,opposite,cutout,wavering,between,maximum

def picture(g,tag,grade,teeth):
    material,height,mirror=grade
    dust,fibre,specks=teeth
    return (g.mix(tag+'Tone',(material,.83),(dust,.11),(specks,.06)),
            g.mix(tag+'Relief',(height,.81),(fibre,.075),(specks,.115)),
            g.mix(tag+'Oil',(mirror,.72),(fibre,.18),(dust,.1)))

def arc(g):
    # Projected cut across a shelf, shell or cup. Both sides share every nick.
    a,b,c=g.scales
    p=g.p
    x,y,rx,ry=g.seat['position']
    wave=wavering(g,'SlopedRim',g.u,p['lobes'])
    skew=wavering(g,'HeadRim',g.v,max(2,p['lobes']-2))
    burl=fixed(g,'OutlineNoise',a,1.23,levels=4)
    tooth=fixed(g,'Burrs',b,1.28,levels=2)
    drift=p['warp']
    u=g.affine('SideSwing',-.33*drift,(g.u,1.),(skew,drift*.66))
    v=g.affine('UpSwing',-.46*drift,(g.v,1.),(wave,drift*.92))
    shape=oval(g,'BodyShape',u,v,(x,y,rx,ry),p['angle'])
    border=g.affine('CutRadius',-.58*drift,(shape,1.),(burl,.94*drift),(tooth,.22*drift))
    line=inset(g,'Perimeter',border,.992,1.008)
    if p['shape']=='shelf':
        depth=g.affine('RootBevel',.14*drift,(v,1.),(tooth,-.28*drift))
        heel=g.shape('StemLimit',depth,(0.,0.),(p['heel']-.004,0.),(p['heel']+.004,1.),(1.,1.))
        line=g.mul('Attached',line,heel)
    cutout(g,line,.5,.44)
    radial=g.affine('Distance',0.,(border,.92))
    margin=g.shape('GrowingEdge',radial,(0.,0.),(.69,0.),(.78,.18),(.88,.91),(.93,1.),(1.,.74))
    return radial,margin,u,v

def shelf(g,method,detail):
    a,b,c=g.scales
    distance,edge,u,v=arc(g)
    field,felt,pits=detail
    wall=g.shape('RoundBorder',distance,(0.,.8),(.37,.69),(.71,.53),(.83,.37),(.93,.03),(1.,.01))
    if method=='band':
        bands=g.lanes('Eccentric',distance,g.p['count'],.211,.162)
        cloud=g.grain('FibrousPile',b*.71,5.6,'Billow',.69,3,angle=g.p['angle'])
        tip=g.affine('BleachedEdge',.015,(edge,.48),(bands,.35),(felt,.17),(field,.49),(cloud,.18))
        growth=g.mix('FineBand',(wall,.66),(bands,.19),(cloud,.15))
        fibres=g.mix('GlassyRidge',(bands,.34),(edge,.13),(pits,.34),(field,.19))
        return picture(g,'Shelf',(tip,growth,fibres),detail)
    holes=g.grain('OpenPores',c*2.15,1.02,'Billow',.96,2)
    pipe=g.shape('TubeLip',holes,(0.,.77),(.085,.94),(.2,.71),(.38,.21),(.6,.06),(1.,0.))
    band=g.shape('Unopened',distance,(0.,.07),(.65,.05),(.80,.17),(.905,.98),(1.,1.))
    tube=between(g,'ClosedLip',pipe,felt,band)
    base=g.mix('PoreWall',(tube,.62),(wall,.28),(field,.1))
    pore=g.mix('PorePigment',(tube,.65),(edge,.17),(field,.18))
    return picture(g,'Tubes',(pore,base,g.mix('MatteWall',(pipe,.3),(pits,.7))),detail)

def hood(g,method,detail):
    field,felt,pits=detail
    p=g.p
    a,b,c=g.scales
    x,y,rx,ry=g.seat['position']
    swing=fixed(g,'TornMargin',b,3.1,levels=3)
    curve=wavering(g,'RimDrops',g.u,p['lobes'])
    depth=g.affine('Dripping',-.48*p['warp'],(g.v,1.),(curve,.72*p['warp']),(swing,.24*p['warp']))
    s=g.affine('PleatFromStem',-x,(g.u,1.))
    fan=g.mul('RayFan',s,depth)
    track=g.affine('GrooveAxis',.494,(s,g.p['spread']),(fan,-.78),(swing,.012))
    # Neck near v = 0. The edge diverges and loses material along the same rays on both sides.
    radius=oval(g,'SoftBell',g.u,depth,(x,y,rx,ry))
    bend=g.shape('Shoulder',depth,(0.,1.),(.11,.53),(.25,.24),(.73,-.075),(.84,.015),(1.,.78))
    tears=wavering(g,'RayRips',track,p['count']//2)
    wedge=g.shape('MacrescentEdge',depth,(0.,0.),(.57,0.),(.75,.73),(.96,1.),(1.,1.))
    breaks=g.shape('Split',tears,(0.,.0),(.63,.0),(.73,.37),(.81,1.),(1.,1.))
    cut=g.mul('Rupture',wedge,breaks)
    boundary=g.affine('HoodRadius',-.028,(radius,.97),(bend,.69),(cut,.79),(swing,.056))
    cutout(g,inset(g,'Hem',boundary,.992,1.008),.5,.46)
    shadows=g.lanes('ShadowLines',track,p['count'],.157,.1)
    wall=g.shape('Wrap',radius,(0.,.78),(.37,.58),(.81,.47),(.98,.23),(1.,.04))
    pigment=g.affine('PigmentFront',-.18,(depth,1.),(swing,.22),(field,.14))
    living=g.shape('Intact',pigment,(0.,1.),(p['ink']-.13,.93),(p['ink'],.47),(p['ink']+.11,.015),(1.,.0))
    if method=='hood':
        intact=g.affine('DryCap',.42,(field,.32),(shadows,-.28),(pits,.28))
        height=g.affine('Swell',.14,(wall,.62),(shadows,-.186),(swing,.19))
    else:
        blade=g.lanes('ShortGills',track,p['count']*2,.131,.11)
        minor=g.mul('ShortLamella',blade,wedge)
        height=g.mix('BladeTips',(shadows,.56),(minor,.27),(wall,.17))
        intact=g.affine('Alternate',.12,(shadows,.61),(minor,.34),(field,.27))
    # Intact tissue is replaced along the mobile front. Loose edges retain
    # separated filament tips even after the spore-bearing faces liquefy.
    if method=='hood':
        ridge=g.affine('InkPleat',.27,(shadows,-.245),(swing,.137),(pits,.048))
    else:
        ridge=g.affine('InkBlade',.015,(shadows,.476),(minor,.324),(field,.084))
    fragments=g.shape('LossFront',pigment,(0.,1.),(p['ink'],.97),(p['ink']+.31*(1.-p['ink']),.83),(.978,.48),(1.,.34))
    black=g.mul('GlossyThreads',ridge,fragments)
    plane=between(g,'LateCap',black,intact,living)
    wet=g.affine('Ink',.73,(living,-.61),(shadows,.12),(felt,.13))
    return picture(g,'Cap',(plane,height,wet),detail)

def cup(g,method,detail):
    field,felt,pits=detail
    radius,rim,u,v=arc(g)
    lip=crest(g,'EdgeCurl',radius,.82,.145)
    bowl=g.shape('Hollow',radius,(0.,.12),(.15,.22),(.39,.28),(.66,.54),(.84,.88),(.95,.54),(1.,.29))
    if g.p['shape']=='ear':
        flow=wavering(g,'Flexure',v,2)
        trace=g.affine('Branch',-.035,(u,.71),(v,.108),(flow,.17),(field,.054))
        ridge=g.lanes('AuricleVeins',trace,g.p['count'],.166,.19)
        vfork=g.shape('Crotch',v,(.0,0.),(.26,0.),(.38,.11),(.74,.94),(1.,.99))
        twig=g.affine('Dividing',-.007,(trace,1.),(vfork,.069),(felt,.014))
        small=g.lanes('ShortFolds',twig,g.p['count'],.092,.145)
        network=maximum(g,'VeinJoin',[ridge,g.mul('Taper',vfork,small)])
        moor=crest(g,'Bend',radius,.398,.37)
        fork=g.mul('FoldBasin',network,moor)
        inside=g.mix('Lobe',(bowl,.5),(fork,.32),(lip,.07),(felt,.11))
        tone=g.affine('BrownVeil',-.13,(bowl,.39),(fork,.83),(field,.41),(lip,.125))
    else:
        inside=g.mix('Flask',(bowl,.78),(lip,.19),(pits,.03))
        tone=g.affine('CrimsonSkin',-.153,(bowl,.79),(lip,.172),(field,.32),(felt,.117))
    if method=='fleece':
        suede=g.grain('Velvet',g.scales[-1]*1.53,5.6,'Billow',.86,2,angle=g.p['angle'])
        back=opposite(g,'ReverseShell',inside)
        reverse=g.mix('Nap',(back,.31),(field,.23),(suede,.46))
        return picture(g,'Outside',(reverse,g.mix('Down',(back,.64),(suede,.36)),suede),detail)
    return picture(g,'Inside',(tone,inside,g.mix('Jelly',(field,.69),(lip,.31))),detail)

def draw(g,method):
    a,b,c=g.scales
    field=g.grain('ColourCloud',a,1.12,levels=4)
    felt=g.grain('Velour',b,1.37,'Billow',.84,3)
    pits=g.grain('FinalTooth',c,1.12,'Billow',.78,2)
    detail=field,felt,pits
    if method in ('band','tubes'):return shelf(g,method,detail)
    if method in ('gills','hood'):return hood(g,method,detail)
    if method in ('cup','fleece'):return cup(g,method,detail)
    from Decay import layer
    return layer(g,method,detail)
