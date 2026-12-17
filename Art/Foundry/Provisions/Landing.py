"""Apex-to-lip charts for the shell and fish trade. The mesh owns curvature.
The two faces, broken edges and discarded fragments have separate assignments.
"""


def displaced(g,name,axis,*modes):
    # A drift should vanish at the boundary so the next part still meets it.
    envelope=g.shape(name+'Envelope',axis,(0.,0.),(.19,.8),(.51,1.),(.87,.84),(1.,0.))
    change=g.affine(name+'Delta',-.5*sum(w for x,w in modes),*modes)
    offset=g.mul(name+'Wander',envelope,change)
    return g.affine(name,0.,(axis,1.),(offset,1.))


def scar(g,name,u,v,x,y,w,h):
    a=g.affine(name+'Across',-x/w,(u,1./w))
    b=g.affine(name+'Along',-y/h,(v,1./h))
    # The footprint of the attachment is local. It does not repeat at other
    # positions on the inner surface, even at oblique projection.
    q=g.affine(name+'Radius',0.,(g.mul(name+'X2',a,a),.32),(g.mul(name+'Y2',b,b),.32))
    stain=g.shape(name+'Bed',q,(0.,.88),(.19,.92),(.37,.13),(.55,0.),(1.,0.))
    line=g.shape(name+'Rim',q,(0.,0.),(.19,.11),(.28,.93),(.35,.64),(.41,.02),(1.,0.))
    return stain,line


def landmarks(g,name,u,v,edgeNoise,life,openFront=False,pigment=False):
    # Each field lives in its own frame. The bend changes the centreline in
    # local units and has no effect beyond the support of the feature.
    shapes=[]
    edges=[]
    for i,(x,y,w,h,lean,curve,dye) in enumerate(g.r['footprints']):
        tag=name+str(i)
        a=g.affine(tag+'LocalV',-y/h,(v,1./h))
        aa=g.mul(tag+'ShellV',a,a)
        b=g.affine(tag+'LocalU',-x/w,(u,1./w),(a,-lean),(aa,curve))
        bb=g.mul(tag+'ShellU',b,b)
        size=g.affine(tag+'Squared',0.,(bb,.32),(aa,.32))
        amount=.23 if pigment else .135
        tooth=g.affine(tag+'Edge',1.-amount,(life,amount*.52),(edgeNoise,amount*1.48))
        d=g.mul(tag+'Radius',size,tooth)
        if openFront:
            area=g.shape(tag+'Bed',d,(0.,0.),(.145,.0),(.19,.245),(.237,.957),(.304,.886),(.39,.05),(.43,0.),(1.,0.))
            rim=g.shape(tag+'Rim',d,(0.,0.),(.15,.011),(.188,.89),(.222,.02),(.318,.045),(.366,.804),(.404,0.),(1.,0.))
            opening=g.shape(tag+'Terminals',g.affine(tag+'Station',.5,(a,.326)),(0.,.0),(.244,.0),(.284,.03),(.337,.89),(.39,1.),(1.,1.))
            area=g.mul(tag+'Arc',area,opening)
            rim=g.mul(tag+'ArcLip',rim,opening)
        elif pigment:
            area=g.shape(tag+'Bed',d,(0.,.94),(.045,.84),(.102,1.),(.195,.857),(.254,.708),(.312,.37),(.369,.083),(.45,0.),(1.,0.))
            rim=g.shape(tag+'Rim',d,(0.,0.),(.116,0.),(.224,.13),(.301,.64),(.421,.23),(.51,0.),(1.,0.))
        else:
            area=g.shape(tag+'Bed',d,(0.,.818),(.127,.83),(.211,.894),(.261,.856),(.335,.229),(.436,.0),(1.,0.))
            rim=g.shape(tag+'Rim',d,(0.,0.),(.212,.039),(.259,.397),(.306,.908),(.348,.28),(.407,0.),(1.,0.))
        shapes.append((area,dye))
        edges.append((rim,dye))
    if not shapes:raise ValueError('Missing '+name)
    return g.bounded(name+'Filled',g.affine(name+'Sum',0.,*shapes)),g.bounded(name+'Margins',g.affine(name+'Lip',0.,*edges))


def valve(g,form):
    r=g.r
    L,M,T=r['largeMm'],r['midMm'],r['fineMm']
    age=g.grain('Season',L,1.39,levels=4)
    breaks=g.grain('Scallop',M*1.31,1.18,levels=3)
    crystals=g.grain('Prisms',T,1.86,levels=2)
    grain=g.grain('Exfoliation',M*.37,1.07,levels=3,sharp=True)
    valley=g.grain('Dissolution',M*.53,.81,kind='Billow',density=.69,levels=2)
    # U fans out from the beak of a valve. On an enrolled gastropod U follows
    # one circuit of the whorl. A separate surface covers the returned lip.
    warp=r['warpFraction']
    v=displaced(g,'FromBeak',g.v,(age,warp),(breaks,warp*.215),(grain,warp*.025))
    u=displaced(g,'Bearing',g.u,(breaks,warp*.11),(age,warp*.36))
    if form in ('volute','winkle'):
        advance=g.affine('AxisOfCoiling',-.5/r['runs'],(g.u,1./r['runs']),(v,1.))
        v=displaced(g,'Track',advance,(breaks,.009))
    years=max(7,min(63,round(g.h/M)))
    ring=g.lanes('Arrest',v,years,.123,.18)
    small=g.lanes('Increments',v,min(74,years*3),.075,.17,.81)
    lip=g.shape('OuterLip',v,(0.,.01),(.68,.038),(.891,.13),(.956,.68),(.976,.86),(1.,.33))
    worn=g.shape('ExposedBeak',v,(0.,.94),(.129,.71),(.37,.12),(.63,.01),(1.,.0))
    coat=g.mix('Enamel',(age,.21),(crystals,.38),(breaks,.22),(valley,.19))
    patina=g.mix('DyedBands',(breaks,.18),(age,.49),(ring,.15),(v,.18))
    etch=g.affine('Bored',-.09,(valley,.62),(grain,.24),(breaks,.23),(worn,.27))
    pits=g.shape('GritHoles',etch,(0.,.0),(.493,.0),(.652,.21),(.712,.71),(.924,.98),(1.,.98))
    if form in ('cup','lid','scale'):
        feather=g.lanes('RadiatingRibs',u,r['runs'],.157,.13)
        face=g.mix('Leaves',(ring,.39),(grain,.19),(breaks,.17),(small,.13),(feather,.12))
        crack=g.shape('FreeMargin',face,(0.,.0),(.134,.01),(.321,.29),(.433,.87),(.57,.93),(1.,.86))
        raised=g.mul('FreeLamella',crack,g.mix('BedOfLeaf',(age,.28),(breaks,.56),(small,.16)))
        pigment=g.affine('LayerTone',.026,(patina,.64),(raised,.37),(small,.14),(crystals,.17),(pits,-.36))
        section=g.affine('Stacks',.106,(raised,.62),(ring,.16),(small,.09),(grain,.15),
                         (feather,.085),(worn,-.11),(pits,-.29))
        finish=g.affine('Shear',.11,(coat,.59),(lip,.19),(raised,.18),(crystals,.21),(pits,-.22))
        if form=='lid':
            section=g.mix('ShallowValve',(section,.69),(grain,.12),(ring,.09),(age,.1))
        if form=='scale':
            pigment=g.layer('Friable',grain,pigment,worn)
            finish=g.mix('DryRidges',(finish,.57),(grain,.22),(age,.21))
        return pigment,section,finish
    if form in ('cockle','limpet','worn'):
        rib=g.lanes('Fan',u,r['runs'],r['veinSpan'],.078)
        foot=g.shape('Plait',rib,(0.,.065),(.114,.19),(.38,.58),(.64,.81),(.81,.9),(1.,.78))
        ageGate=g.shape('RidgeStart',v,(0.,.24),(.096,.54),(.31,.92),(.74,.973),(1.,.84))
        fold=g.mul('Diverging',foot,ageGate)
        tooth=g.mul('Intersect',fold,ring)
        onset=g.mix('Calcite',(fold,.52),(ring,.174),(small,.08),(grain,.13),(crystals,.096))
        high=g.affine('GrowthFace',.058,(onset,.74),(tooth,.25),(age,.091),(pits,-.203))
        tint=g.affine('Flame',.031,(patina,.47),(age,.18),(fold,.299),(crystals,.128),(pits,-.253),(tooth,.125))
        if form!='cockle':
            char=g.lanes('RaysUnderRibs',u,max(3,r['runs']//3),.18,.129)
            tint=g.affine('Radial',.04,(tint,.77),(char,.26),(grain,.083))
            if form=='worn':
                high=g.layer('ApexWear',coat,high,worn)
                tint=g.layer('ExposedChalk',g.mix('Dust',(crystals,.37),(v,.13),(worn,.5)),tint,worn)
        return tint,high,g.affine('RibFinish',.07,(coat,.69),(fold,.23),(tooth,.13),(pits,-.23))
    if form in ('muscle','edge','trumpet','scar','pearl','arc'):
        interior=g.grain('InnerPlates',M,.513,levels=4)
        volume=g.mix('Lining',(age,.335),(interior,.283),(breaks,.244),(crystals,.138))
        if form=='trumpet':
            # On the rolled aperture the mantle has deposited a continuous callus.
            high=g.affine('Callus',.112,(lip,.48),(interior,.31),(small,.12),(crystals,.09))
            tint=g.affine('Return',.065,(volume,.75),(lip,.22),(breaks,.135),(small,.077))
            smooth=g.mix('Glazed',(coat,.59),(interior,.24),(small,.17))
            return tint,high,smooth
        if form=='edge':
            axis=g.affine('Turn',.121,(u,.78),(v,-.079),(breaks,.027))
            teeth=g.lanes('HingeTeeth',axis,r['runs'],.194,.052)
            zone=g.shape('Socket',v,(0.,.04),(.2,.87),(.42,.71),(.67,.083),(1.,.0))
            wear=g.mul('Interlock',teeth,zone)
            raking=g.affine('Rake',.013,(v,.834),(g.mul('TurnIn',u,u),.166),(u,-.166))
            lateral=g.shape('PosteriorLateral',raking,(0.,.01),(.41,.04),(.483,.91),(.587,.07),(.746,0.),(1.,0.))
            guide=g.shape('FoldBack',u,(0.,.93),(.141,.86),(.318,.0),(.705,.0),(.811,.81),(1.,.69))
            shoulder=g.mul('Shoulder',lateral,guide)
            return (g.affine('SocketColour',.113,(volume,.53),(wear,.351),(shoulder,.255),(small,.105)),
                    g.affine('SocketRelief',.061,(interior,.26),(wear,.574),(shoulder,.319),(pits,-.072),(ring,.079)),
                    g.mix('HingeSheen',(coat,.379),(shoulder,.16),(wear,.244),(crystals,.217)))
        mark,boundary=landmarks(g,'Attachment',u,v,breaks,crystals,form=='arc')
        nacre=g.affine('Nacre',.183,(ring,.071),(small,.048),(crystals,.084),(interior,.19),
                       (boundary,.093),(lip,.16),(mark,-.059))
        smooth=g.affine('Polish',.246,(coat,.42),(small,.074),(interior,.223),(lip,.119),(mark,.103),(pits,-.156))
        if form=='scar':
            # Curved mantle impression between scars. Strongest grooves run
            # only on the peripheral side of the line.
            centre=g.affine('Midpoint',-.47,(u,1.))
            t=g.affine('MantleLevel',-.337,(v,1.),(g.mul('Drape',centre,centre),2.07))
            band=g.shape('Pallial',t,(0.,.0),(.246,.0),(.263,.79),(.279,.10),(.302,0.),(1.,0.))
            reach=g.shape('Outer',t,(0.,0.),(.271,.0),(.329,.452),(.55,.91),(1.,1.))
            ribs=g.mul('Margin',g.lanes('Notches',u,r['runs'],r['veinSpan'],.081),reach)
            return (g.affine('Ivory',.174,(volume,.683),(boundary,.115),(mark,-.125),(ring,.063),(band,-.086),(ribs,-.112)),
                    g.affine('Crenel',.111,(nacre,.78),(ribs,-.138),(band,-.078),(mark,.053)),smooth)
        if form=='pearl':
            edge=g.shape('BluePerimeter',u,(0.,.84),(.102,.26),(.191,.015),(.843,.052),(.949,.46),(1.,.87))
            return (g.affine('EnamelBody',.373,(volume,.532),(mark,-.114),(boundary,.074),(edge,-.44),(lip,-.24),(age,.082)),
                    g.affine('Joint',.092,(nacre,.736),(edge,.074),(volume,.093)),smooth)
        if form=='arc':
            return (g.affine('PearlyArc',.222,(volume,.63),(lip,.174),(boundary,.156),(mark,-.192),(pits,-.071)),
                    g.affine('Foot',.045,(nacre,.859),(boundary,.11),(mark,-.055)),smooth)
        # The flat oyster's attachment is nearly white. Most of its separation
        # from the valve comes from the change in polish and shallow relief.
        return (g.affine('PaleAttachment',.273,(volume,.552),(lip,-.146),(mark,.218),(boundary,-.055),(crystals,.141),(pits,-.042)),
                nacre,smooth)
    if form in ('volute','winkle','suture'):
        cords=g.lanes('Turn',v,r['runs'],r['veinSpan'],.083)
        axial=g.lanes('CrossWall',u,max(4,round(g.w/L)),.194,.119)
        swell=g.mul('Knees',cords,axial)
        high=g.affine('Coiling',.068,(cords,.41),(ring,.21),(swell,.28),(axial,.122),(grain,.14),(pits,-.177))
        hue=g.affine('Spiral',.013,(patina,.477),(age,.19),(cords,.292),(ring,.167),
                     (crystals,.135),(swell,.063),(pits,-.23))
        finish=g.affine('Intact',.118,(coat,.661),(swell,.14),(cords,.128),(crystals,.112),(pits,-.251))
        if form=='suture':
            high=g.affine('WhorlValley',.1,(high,.71),(axial,.24),(cords,-.28),(breaks,.12))
        return hue,high,finish
    if form in ('silk','abraded'):
        # The blue mussel bears concentric growth lines only.
        stripped=g.shape('ExposedGround',etch,(0.,.0),(.39,.057),(.54,.92),(.79,.98),(1.,.973))
        bed=g.mix('Cuticle',(age,.39),(v,.123),(breaks,.17),(ring,.21),(small,.107))
        if form=='abraded':
            stripped=g.affine('Exposed',.04,(stripped,.53),(worn,.36),(age,.07))
        separate=g.layer('Depleted',g.mix('Bare',(worn,.69),(crystals,.31)),bed,stripped)
        high=g.affine('Flakes',.103,(small,.15),(ring,.231),(bed,.29),(breaks,.16),(crystals,.15),(pits,-.168))
        tint=g.affine('Pigmented',.018,(separate,.723),(patina,.179),(lip,.118),(crystals,.13))
        return tint,high,g.affine('Varnish',.146,(coat,.71),(lip,.115),(ring,.14),(stripped,-.24))
    raise ValueError(form)


def cut(g,f):
    process,separator,form=f.partition('_')
    if process in ('shoal','rack') and separator:
        from Shoal import cut as section
        return section(g,process,form)
    if process=='valve' and separator:
        return valve(g,form)
    raise ValueError(f)
