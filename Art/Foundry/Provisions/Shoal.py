"""Specialised editable Maya graphs for skins, scales and trade surfaces.

U crosses the flank. V increases towards the tail. A footprint begins and ends
on the actual piece. Registration is unaffected by scene placement and lighting.
"""
from Landing import displaced, scar, landmarks


def overlap(g,u,v):
    # Ground the overlap of scales in neighbouring rows. Local ridges peak near
    # the free edge, fall into a narrow pocket and comb out where a scale is lost.
    count=g.r['runs']
    pitch=g.r['midMm']
    rows=max(4,min(74,round(g.w/(pitch*1.25))))
    centre=[(0.,0.)]
    for i in range(rows):
        loc=i+g.random.uniform(.46,.54)
        centre.extend([((loc-.451)/rows,.083),((loc-.217)/rows,.736),
                       (loc/rows,.995),((loc+.224)/rows,.719),((loc+.451)/rows,.081)])
    centre.append((1.,.0))
    throat=g.shape('ArcOfScale',u,*centre)
    # A slowly varying half-step, separate from the meniscus of the trailing edge.
    half=[]
    for i in range(rows):
        raised=.98 if i%2 else .03
        half.extend([((i+.093)/rows,raised),((i+.897)/rows,raised)])
    halfstep=g.shape('OffsetRows',u,(0.,half[0][1]),*half,(1.,half[-1][1]))
    advance=g.affine('CaudalEdge',.041,(v,.918),(throat,-.305/count),(halfstep,.47/count))
    line=g.lanes('Trailing',advance,count,g.r['veinSpan'],.051)
    cut=g.affine('BuriedEdge',.081/count,(advance,1.))
    ridge=g.lanes('GrowthRing',cut,count,.057,.047)
    return throat,line,ridge


def dorsal(g,u,v,dark,graze,scale):
    """Place transverse pigment bars on the upper side of a bounded chart.

    The local colour break changes at each bar. The shared lean preserves
    the dorsal direction. These marks do not change the scale impression.
    """
    rnd=g.random
    count=max(3,round(g.h/scale))
    lengths=[rnd.uniform(.69,1.32) for j in range(count)]
    pace=sum(lengths)
    at=0.
    strokes=[]
    # MarLIN, Atlantic mackerel, species/detail/44. Oblique to near-vertical
    # with little undulation. Colour and scale are authored for the stall.
    sweep=rnd.uniform(.076,.143)*g.w/g.h
    bend=g.shape('Flex',u,(0.,.3),(.18,.61),(.45,.69),(.74,.23),(1.,.56))
    across=g.affine('AlongSkin',-.5*sweep-.009,(v,1.),(u,sweep),(dark,.013),(graze,.005))
    for j,distance in enumerate(lengths):
        key='Bar'+str(j)
        centre=(at+distance*rnd.uniform(.44,.56))/pace
        at+=distance
        step=distance/pace
        eccentricity=step*rnd.uniform(-.53,.71)
        slant=step*rnd.uniform(-.32,.32)
        phase=g.affine(key+'Line',-.5*(eccentricity+slant),(across,1.),(bend,eccentricity),(u,slant))
        width=step*rnd.uniform(.107,.242)
        high=rnd.uniform(.69,.985)
        points=[(0.,0.),(centre-1.24*width,0.),(centre-.57*width,high*.82),
                (centre+.08*width,high),(centre+.72*width,high*.65),(centre+width,0.),(1.,0.)]
        ridge=g.shape(key+'Ink',phase,*points)
        end=min(.917,g.r['offset']*rnd.uniform(.67,1.132)+.056)
        # Distinct tapered terminations above the unmarked lower flank.
        stem=g.shape(key+'Reach',u,(0.,rnd.uniform(.59,1.)),(.23*end,.96),
                     (.73*end,rnd.uniform(.74,1.)),(.92*end,.68),(end,.12),
                     (end+.07,0.),(1.,0.))
        strokes.append((g.mul(key+'Pigment',ridge,stem),1.))
    return g.bounded('Dorsal',g.affine('DarkStripes',0.,*strokes))


def fish(g,form):
    r=g.r
    L,M,T=r['largeMm'],r['midMm'],r['fineMm']
    dark=g.grain('Lateral',L,1.83,levels=4)
    graze=g.grain('Brushing',M*1.75,2.45,levels=3)
    films=g.grain('SurfaceMucus',M*.628,3.3,levels=3)
    fine=g.grain('Radial',T,1.85,levels=2,sharp=True)
    u=displaced(g,'Shoulder',g.u,(dark,r['warpFraction']),(graze,.008))
    v=displaced(g,'Trail',g.v,(dark,.238*r['warpFraction']),(films,.0047))
    if form in ('ray','membrane','ragged'):
        axis=g.affine('Spread',.022,(u,.905),(g.mul('Delta',v,dark),.079))
        ribs=g.lanes('Radials',axis,r['runs'],r['veinSpan'],.081)
        near=g.lanes('Segments',v,min(72,round(g.h/M)),.073,.145)
        rim=g.shape('Leading',u,(0.,.95),(.028,.71),(.18,.13),(.61,.01),(1.,.13))
        splits=g.mul('Splits',ribs,near)
        base=g.mix('FilmBed',(films,.36),(fine,.14),(dark,.34),(near,.16))
        opening=g.shape('RaggedTip',v,(0.,0.),(.69,.08),(.907,.575),(1.,.947))
        notch=g.mul('Tears',opening,graze)
        if form=='membrane':
            return (g.mix('Membrane',(base,.51),(ribs,.16),(rim,.22),(v,.11)),
                    g.affine('ThinWeb',.18,(ribs,.28),(near,.048),(splits,-.09),(base,.22),(notch,-.127)),
                    g.mix('Veil',(fine,.27),(graze,.17),(films,.39),(near,.17)))
        if form=='ragged':
            end=g.shape('WearLevel',notch,(0.,0.),(.273,.07),(.489,.95),(1.,1.))
            ribs=g.layer('LostEnds',films,ribs,end)
        return (g.mix('BodyBands',(ribs,.42),(rim,.24),(base,.24),(fine,.10)),
                g.affine('RayHeight',.04,(ribs,.61),(base,.29),(near,.092),(splits,-.277)),
                g.mix('Serum',(fine,.21),(films,.38),(ribs,.19),(dark,.22)))
    if form=='lid':
        # The free edge curves away below the jaw. A smooth plate over a
        # dark cleft, with no bony striae through the field.
        split=g.affine('Offset',-.5,(u,1.))
        gate=g.affine('UnderEdge',.002,(v,.923),(g.mul('Arch',split,split),.68),(graze,.02))
        edge=g.shape('GillMargin',gate,(0.,0.),(.599,.001),(.739,.079),(.773,.939),(.792,.478),(.82,.017),(.84,.0),(1.,0.))
        front=g.shape('Valve',gate,(0.,.21),(.21,.89),(.51,.987),(.746,.839),(.791,.18),(.811,.0),(.858,.04),(1.,.193))
        fade=g.shape('Dorsal',u,(0.,.044),(.169,.289),(.52,.863),(.796,.943),(1.,.863))
        broad=g.mul('ScaleFree',front,fade)
        return (g.affine('Plate',.069,(broad,.524),(dark,.136),(films,.125),(edge,.266),(fine,.052)),
                g.affine('CrownLip',.107,(front,.414),(broad,.263),(edge,.105),(fine,.067),(graze,.072)),
                g.affine('Silver',.042,(front,.292),(broad,.125),(edge,.152),(films,.329),(fine,.117)))
    if form in ('pocket','loose'):
        lid,line=scar(g,'Attached',u,v,.49,r['offset'],.43,.399)
        phase=g.affine('Radius',.025,(v,.79),(g.mul('Arc',u,u),.21),(u,-.21))
        annuli=g.lanes('GrowthChecks',phase,r['runs'],r['veinSpan'],.143)
        wisps=g.lanes('Fan',u,min(72,r['runs']*2),.073,.143)
        broad=g.mix('Beds',(graze,.35),(annuli,.32),(fine,.18),(wisps,.15))
        height=g.affine('Hillock',.288,(line,.232),(lid,-.157 if form=='pocket' else .213),
                        (annuli,.116),(wisps,.051),(broad,.22))
        return (g.mix('Collar',(lid,.35),(line,.153),(broad,.27),(dark,.227)),height,
                g.mix('Texture',(broad,.488),(line,.197),(films,.315)))
    crown,line,ridge=overlap(g,u,v)
    bald=g.shape('Lifted',graze,(0.,.01),(.428,.032),(.655,.102),(.74,.802),(.94,.995),(1.,1.))
    missing=g.layer('LossAtLip',fine,line,bald)
    h=g.affine('Ruffled',.191,(crown,.176),(ridge,.126),(missing,.277),(fine,.073),(dark,.145),
               (bald,-.119),(graze,.057))
    dull=g.affine('Satin',.021,(missing,.233),(bald,.195),(graze,.147),(films,.32),(fine,.139))
    backing=g.mix('GroundColour',(dark,.367),(crown,.117),(ridge,.086),(fine,.101),(missing,.131),(films,.198))
    if form in ('barred','taper'):
        stripe=dorsal(g,u,v,dark,graze,L)
        # Pigment bands, never carved into the skin.
        return g.affine('Marine',.327,(backing,.535),(u,.079),(stripe,-.647)),h,dull
    if form in ('right','orbit'):
        # Eye-side pigment follows the skin under the same scales. It cannot
        # add height or wet highlights. Each spot has its own boundary.
        core,edge=landmarks(g,'Chromatophore',u,v,films,graze,pigment=True)
        islands=g.grain('Mottles',L,.72,levels=3)
        pigment=g.affine('Carotene',.695,(dark,-.129),(films,.106),(fine,.066),(crown,.138),(graze,.099))
        sand=g.affine('Sand',.013,(backing,.427),(fine,.079),(islands,.244),(dark,-.091),(edge,-.105))
        spot=g.mul('PigmentMass',core,g.affine('Diffusion',.69,(islands,.38),(films,.24),(missing,-.21)))
        return g.layer('Blotches',pigment,sand,g.bounded('Orange',spot)),h,dull
    if form in ('belly','blind'):
        return g.affine('Pale',.163,(backing,.67),(films,.147),(u,.056)),h,dull
    if form in ('blue','lateral','silver'):
        j=r['offset']
        trace=g.shape('Countershade',u,(0.,.0),(j*.62,.137),(j,.52),(j+.108,.835),(1.,.967))
        return g.affine('Wash',-.074,(backing,.641),(trace,.419),(fine,.092)),h,dull
    raise ValueError(form)


def rack(g,form):
    r=g.r
    L,M,T=r['largeMm'],r['midMm'],r['fineMm']
    stain=g.grain('Bleeding',L,1.37,levels=4)
    salt=g.grain('Flakes',M,1.13,kind='Billow',density=.626,levels=2)
    grain=g.grain('Wick',M*.45,8.21,levels=3)
    grit=g.grain('Particles',T,1.369,levels=2,sharp=True)
    u=displaced(g,'Run',g.u,(stain,r['warpFraction']),(grain,.0057))
    v=displaced(g,'Warping',g.v,(stain,.053),(grit,.006))
    if form in ('slat','score','worn','soaked'):
        boards=g.lanes('Growth',u,r['runs'],r['veinSpan'],.153)
        knot,ring=scar(g,'Knot',u,v,.673,r['offset'],.048,.102)
        fibres=g.affine('Swerve',0.,(u,1.),(ring,.013),(knot,.016))
        late=g.lanes('Late',fibres,min(73,r['runs']*2),.067,.183)
        working=g.affine('Saw',.101,(g.v,.749),(u,.17),(stain,.016))
        dents=g.lanes('Oblique',working,max(4,r['runs']//2),.039,.133)
        med,edge=scar(g,'Table',u,v,.457,.532,.4,.269)
        scars=g.mul('Scored',dents,med)
        base=g.mix('Wood',(grain,.31),(boards,.153),(late,.13),(stain,.326),(grit,.081))
        tint=g.affine('Heart',.013,(base,.805),(scars,-.256),(ring,.14),(knot,-.111),(grit,.163))
        h=g.affine('Furrows',.328,(base,.431),(late,.068),(knot,-.165),(grain,.147),(edge,.041),
                   (scars,-.423 if form=='score' else -.162),(med,-.175 if form=='worn' else -.043))
        sheen=g.mix('RaisedFibre',(grain,.287),(late,.161),(grit,.171),(stain,.229),(scars,.152))
        if form=='soaked':
            tint=g.affine('Waterline',.0,(tint,.853),(med,-.202),(edge,.106))
            sheen=g.affine('MatteEdge',.031,(sheen,.921),(med,-.354),(edge,.117))
        return tint,h,sheen
    if form in ('brine','cure','flakes','slip'):
        current=g.affine('Flow',.064,(v,.84),(u,.069),(stain,.04))
        tide=g.lanes('Tide',current,r['runs'],r['veinSpan'],.174)
        zone=g.mix('DryFront',(stain,.316),(salt,.319),(grain,.16),(tide,.205))
        shore=g.shape('Edge',zone,(0.,.0),(.369,.035),(.482,.13),(.609,.861),(.762,.96),(1.,1.))
        crest=g.shape('Terrace',zone,(0.,.05),(.367,.0),(.502,.91),(.696,.27),(1.,.065))
        drift=g.mul('Clinging',crest,grit)
        pig=g.mix('Speck',(tide,.133),(shore,.32),(drift,.243),(salt,.149),(grain,.155))
        if form=='slip':
            return pig,g.mix('Residue',(tide,.084),(shore,.66),(stain,.256)),g.mix('Slime',(crest,.29),(grain,.228),(stain,.482))
        h=g.affine('Lift',.067,(crest,.24),(shore,.257),(drift,.16),(salt,.155),(grit,.172))
        return pig,h,g.mix('RoughCrystal',(grain,.122),(crest,.242),(salt,.319),(grit,.317))
    raise ValueError(form)


def cut(g,process,form):
    return fish(g,form) if process=='shoal' else rack(g,form)
