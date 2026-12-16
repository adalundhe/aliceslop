"""Cross sections built entirely out of the chart's native Maya operations.
The three returned scalar plugs drive pigment, tooth and surface finish.
"""
from math import cos, sin


def quarries(g, bed, matrix):
    k, s, p = g.kind, g.grit, g.pitch
    # Fresh cuts through granular, shelly and compact sediment.
    if k in ('freestone','oolite','micrite','bioclast','powder'):
        grains = g.grain('CalcareousGrain',s,1.1,1,.88)
        drag = {'freestone':.12,'oolite':.36,'micrite':.47,'bioclast':.14,'powder':.08}[k]
        tracks = g.join('Boaster',g.cycles(p if k=='micrite' else s*4),.106,(bed,.25))
        inclusions = g.grain('ShellLens',p*.31,2.6,1,.78 if k=='bioclast' else .32)
        grit = g.mix('BrokenShell',(grains,.46),(inclusions,.54))
        if k == 'powder':
            grit = g.choose('ChalkDust',.52,grit,matrix)
        cut = g.mix('SawCut',(matrix,.52-drag*.54),(tracks,drag),(grit,.48-drag*.46))
        return (g.mix('LimeBody',(bed,.52),(matrix,.22),(grit,.18),(cut,.08)),cut,grains)
    if k in ('snail','crinoid','vesicle'):
        cells = g.grain('Shells',p,1.34 if k=='snail' else 1.,1,.46 if k=='crinoid' else .96)
        shell = g.curve('ShellWall',cells,(0.,.04),(.082,.14),(.135,.9),(.192,.71),
                        (.237,.07),(.45,.04),(.52,.72),(.62,.09),(.95,.16))
        void = g.invert('Negative',cells)
        crystal = g.grain('Cement',s,1.21,1,.81)
        if k=='vesicle':
            void = g.curve('Hollow',cells,(0.,.92),(.13,.72),(.21,.07),(.9,.02))
            return (g.mix('Honeycomb',(void,.53),(bed,.27),(shell,.2)),
                    g.mix('Torn',(void,.73),(shell,.11),(matrix,.16)), crystal)
        fine = g.mix('SmallShells',(shell,.54),(crystal,.22),(matrix,.24))
        return (g.mix('FossilBed',(fine,.72),(bed,.28)) if k=='snail' else
                g.mix('Stem',(shell,.58),(bed,.24),(crystal,.18)),
                g.mix('Buffed',(matrix,.49),(void,.24),(fine,.27)), shell)
    if k in ('vein','mesh','cloud','knap'):
        fissure = g.grain('Fault',p,.74 if k=='mesh' else 2.1,4,0.,True)
        line = g.curve('SparLine',fissure,(0.,.94),(.027,.8),(.078,.06),(.43,.01))
        if k=='knap':
            ring = g.band('Conchoid',4,(1,1),[(0.,.24),(.18,.46),(.27,.33),(.52,.35),
                                            (.59,.91),(.64,.37),(.89,.69),(1.,.71)],(bed,.29))
            return (g.mix('Cortex',(line,.23),(ring,.32),(fissure,.29),(matrix,.16)),
                    g.mix('Shock',(ring,.58),(bed,.28),(line,.14)),matrix)
        if k=='cloud':
            band = g.band('Gypsum',0,(1,g.cycles(p)),[(0.,.36),(.41,.73),(.72,.68),
                            (.78,.22),(.85,.83),(1.,.36)],(fissure,.83))
            line = g.mix('Honey',(band,.66),(line,.34))
        elif k=='vein':
            line = g.invert('Graphite',line)
        else:
            lens = g.grain('Suture',p*.37,.27,3,0.,True)
            small = g.curve('Stringers',lens,(0.,.86),(.046,.47),(.092,.0))
            line = g.choose('Interlock',.93,line,small)
        return (g.mix('Mineral',(bed,.47),(line,.39),(matrix,.14)),
                g.mix('HighPolish',(bed,.37),(matrix,.51),(line,.12)),line)
    if k in ('spar','rounded','break','spall'):
        aggregate = g.grain('Aggregate',s if k=='spar' else p,1.,2,.91 if k=='rounded' else 0.,k=='break')
        if k=='rounded':
            face = g.curve('Cobble',aggregate,(0.,.08),(.13,.51),(.32,.83),(.91,.97))
        else:
            face = g.curve('Facet',aggregate,(0.,.02),(.29,.21),(.36,.67),(.62,.7),(.72,.95))
        speck = g.grain('Mica',s*.62,1.67,1,.54 if k=='spar' else .81)
        mica = g.curve('DarkFleck',speck,(0.,.8),(.32,.75),(.39,.16),(.9,.04))
        return (g.mix('Minerals',(bed,.24),(matrix,.19),(face,.34),(mica,.23)),
                g.mix('Crush',(face,.62),(matrix,.28),(speck,.10)),mica)
    if k in ('margin','rustic','axe','grind'):
        cuts = g.join('Chisel',g.cycles(s if k in ('margin','rustic') else p),.13,(bed,.33 if k=='axe' else .08))
        punch = g.grain('Point',s,1.15,2,.88)
        if k in ('margin','rustic'):
            edge = g.edge('Draft',width=.083 if k=='margin' else .06)
            dressed = g.choose('Offset',punch if k=='margin' else matrix,cuts,edge)
            cuts = g.mix('Channel',(dressed,.46 if k=='margin' else .21),
                         (edge,.54 if k=='margin' else .79))
        return (g.mix('RedBed',(bed,.45),(matrix,.29),(cuts,.18),(punch,.08)),
                g.mix('Dressing',(cuts,.63),(matrix,.21),(bed,.16)),punch)
    if k in ('flag','bed','cobble'):
        parting = g.grain('Silicate',p*.45,4.7 if k=='flag' else 2.92,4)
        ledge = g.curve('Bedding',parting,(.08,.21),(.39,.36),(.42,.73),(.81,.92))
        clast = g.grain('Clast',s,2.98 if k=='flag' else 1.,1,.85 if k=='cobble' else .44)
        thickness = .36 if k=='cobble' else .16
        return (g.mix('RustBed',(bed,.35),(ledge,.31),(matrix,.23),(clast,.11)),
                g.mix('SplitFace',(ledge,.7-thickness),(clast,thickness),(matrix,.3)),clast)
    raise ValueError(k)


def plaster(g, paste, grit):
    k, p, s = g.kind, g.pitch, g.grit
    if k in ('lumps','set','cast','dash','flint'):
        grains = g.grain('Coarse',p*.7,1.21,1,.91 if k=='dash' else .59)
        knot = g.curve('Aggregate',grains,(0.,.01),(.14,.12),(.27,.84),(.7,.91))
        if k in ('flint','cast'):
            knot = g.invert('CutVoid',knot)
        drag = g.grain('Bristle',s*.51,11.2,2,0.,True)
        tooth = .39 if k=='set' else .11
        loose = .63 if k=='dash' else .4
        return (g.mix('StoneMix',(paste,.57),(knot,.31),(grit,.12)),
                g.mix('Spatters',(knot,loose),(drag,tooth),(grit,1.-tooth-loose)),drag)
    if k in ('skim','paste','fast','float','bed'):
        angles = {'skim':11.,'paste':5.2,'fast':2.9,'float':1.48,'bed':15.}
        track = g.grain('Trowel',p*.28,angles[k],3)
        drag = g.curve('Tail',track,(.06,.27),(.42,.4),(.49,.72),(.55,.59),(.88,.67))
        if k=='float':
            arc = g.band('Arc',4,(g.cycles(p,False),g.cycles(p)),[(0.,.31),(.27,.34),
                         (.35,.85),(.45,.34),(.78,.56),(1.,.36)],(paste,.24))
            drag = g.choose('Lap',arc,drag,track)
        if k=='paste':
            air = g.grain('AirBells',s*1.8,1.,1,.24)
            drag = g.mix('Bubbles',(drag,.72),(g.invert('Vacancy',air),.28))
        rough = .12 if k in ('skim','bed') else .28
        return (g.mix('Trowelled',(paste,.52),(drag,.39),(grit,.09)),
                g.mix('Return',(drag,.71-rough),(paste,.29),(grit,rough)),track)
    if k in ('hair','key','hard','ruled','penny','tuck','grog'):
        if k=='grog':
            cut = g.band('PressedReed',0,(1,g.cycles(p)),[(0.,.14),(.1,.63),(.16,.34),
                         (.26,.47),(.53,.95),(.8,.49),(.87,.17),(1.,.14)])
        elif k in ('penny','tuck'):
            cut = g.band('Ribbon',0,(1,1),[(0.,.69),(.41,.69),(.46,.13),(.54,.13),(.59,.69),(1.,.69)])
            if k=='tuck':
                cut = g.invert('Fillet',cut)
        elif k=='ruled':
            cut = g.edge('Course',width=.031)
        else:
            cut = g.join('Key',g.cycles(p),.083 if k!='key' else .18,(paste,.07 if k=='hard' else .31))
            if k in ('hair','key'):
                fibres = g.grain('Tufts',s*.37,13.2,2,.61)
                hair = g.grain('Stubble',s*.2,.115,2,.48)
                cut = g.mix('BedKey',(cut,.69),(fibres,.16),(hair,.15))
        tint = .74 if k=='tuck' else .19
        return (g.mix('Putty',(paste,.91-tint),(cut,tint),(grit,.09)),
                g.mix('Groove',(cut,.74),(paste,.15),(grit,.11)),grit)
    if k in ('string','breccia','strata'):
        vein = g.grain('PigmentedBed',p,3.86 if k=='strata' else 1.7,4,0.,True)
        tide = g.curve('Tear',vein,(0.,.93),(.058,.73),(.094,.07),(.19,.06),
                       (.27,.55 if k=='breccia' else .14),(.89,.72))
        if k=='strata':
            tier = g.band('Ledge',0,(1,g.cycles(p)),[(0.,.18),(.12,.86),(.62,.73),
                          (.8,.43),(.83,.21),(1.,.18)],(paste,.76))
            tide = g.mix('Impressed',(tier,.68),(tide,.32))
        return (g.mix('Scagliola',(tide,.57),(paste,.32),(grit,.11)),
                g.mix('Fold',(tide,.67 if k=='strata' else .23),(grit,.15),
                      (paste,.18 if k=='strata' else .62)),tide)
    raise ValueError(k)


def kiln(g, body, flux):
    k, p, s = g.kind, g.pitch, g.grit
    if k in ('rubber','gault','stable','press','firebrick','quarry','field'):
        edge = g.edge('Arris',width={'rubber':.014,'field':.077,'quarry':.043}.get(k,.031))
        sand = g.grain('Sanding',s,1.5,2,.59 if k=='rubber' else .84)
        if k=='stable':
            courses = g.cycles(p)
            grip = g.edge('Grip',(g.cycles(p,False),courses),.146)
            edge = g.product('Tread',grip,edge)
        elif k=='rubber':
            scratch = g.grain('Rub',s*1.44,12.,2,0.,True)
            edge = g.mix('Rubbing',(edge,.64),(scratch,.36))
        elif k=='gault':
            fold = g.grain('StockFold',p,4.3,3,0.,True)
            edge = g.mix('MouldStrike',(edge,.61),(fold,.39))
        elif k=='press':
            skin = g.grain('MouldSkin',p,.48,3)
            edge = g.mix('Wrapper',(edge,.82),(skin,.18))
        relief = .69 if k in ('stable','field','quarry') else .46
        grain = .28 if k=='firebrick' else .12
        return (g.mix('Firing',(body,.61-grain*.5),(sand,grain),(edge,.39-grain*.5)),
                g.mix('ClayFace',(edge,relief),(sand,grain),(body,1.-relief-grain)),flux)
    if k in ('pipe','ridge','pan','peg','pot','coping'):
        length = g.grain('Draw',s*2.2,9.7,3)
        track = g.band('Roll',0,(1,g.cycles(p)),[(0.,.43),(.31,.66),(.56,.74),
                         (.7,.43),(.86,.39),(1.,.43)],(body,.19))
        if k in ('ridge','pot','coping'):
            profile = [(0.,.16),(.045,.47),(.069,.9),(.103,.81),(.14,.26),
                       (.16,.51),(.18,.6),(.23,.51),(.86,.46),(.94,.83),(1.,.16)]
            track = g.band('Collar',int(k=='ridge'),(1,1),profile)
        elif k in ('pan','peg'):
            lead = g.band('Nose',1,(1,1),[(0.,.06),(.08,.6),(.24,.52),(.88,.63),(.966,.79),(1.,.06)])
            track = g.mix('Lap',(lead,.54 if k=='pan' else .76),(track,.46 if k=='pan' else .24))
        mask = g.mix('Surface',(length,.34),(flux,.66))
        return (g.mix('KilnSkin',(body,.61),(track,.19),(mask,.2)),
                g.mix('Contour',(track,.64),(length,.17),(flux,.19)),mask)
    if k in ('faience','dado','cable','parian','invert','bone','cream','ironstone'):
        bead = [(0.,.08),(.066,.5),(.15,.87),(.2,.29),(.24,.11),(.3,.38),
                (.55,.94),(.72,.81),(.87,.16),(.93,.43),(1.,.08)]
        simple = [(0.,.12),(.1,.22),(.31,.78),(.52,.93),(.8,.55),(1.,.12)]
        lines = [(0.,.78),(.12,.77),(.16,.03),(.19,.03),(.21,.73),(.26,.74),
                 (.29,.08),(.36,.08),(.39,.76),(1.,.78)]
        a = k=='faience'
        steps = g.cycles(p,not a) if k not in ('ironstone','cream','dado') else 1
        shape = lines if k=='ironstone' else simple if k in ('parian','invert','faience') else bead
        latch = g.band('Moulding',int(a),(steps,1) if a else (1,steps),shape)
        if k in ('bone','cream'):
            rim = g.band('Rim',0,(1,1),[(0.,.89),(.08,.75),(.16,.0),(.91,.0),(1.,.89)])
            latch = g.choose('Lining',latch,.48,rim)
        gleam = g.mix('Pool',(latch,.64),(flux,.36))
        weight = .68 if k=='ironstone' else .39 if k in ('faience','dado') else .17
        rise = .09 if k=='ironstone' else .76
        return (g.mix('ColouredSlip',(body,.9-weight),(latch,weight),(flux,.10)),
                g.mix('Glost',(latch,rise),(body,.84-rise),(flux,.16)),gleam)
    if k in ('craze','slip','lead','porcelain','majolica'):
        relief = .28
        if k=='craze':
            crack = g.grain('Network',p,1.11,3,0.,True)
            tone = g.curve('Craquelure',crack,(0.,.01),(.024,.17),(.052,.81),(.86,.9))
            tint = .42
        elif k=='majolica':
            # Four diagonal ramps follow a single repeated lozenge.
            tiles = (g.cycles(p,False),g.cycles(p))
            base = g.band('Shield',5,tiles,[(0.,.06),(.07,.62),(.19,.42),(.77,.84),(1.,.98)])
            rib = g.band('Scale',4,tiles,[(0.,.17),(.47,.24),(.59,.97),(.69,.67),(1.,.96)])
            tone = g.mix('Lozenge',(base,.46),(rib,.54))
            tint, relief = .48,.72
        elif k=='slip':
            trail = g.grain('Trail',p*1.4,2.36,2)
            tone = g.band('Combed',0,(1,g.cycles(p)),[(0.,.14),(.27,.15),(.36,.9),
                          (.47,.88),(.51,.16),(.69,.12),(.72,.94),(.79,.18),(1.,.14)],(trail,.77))
            tint, relief = .58,.64
        else:
            tone = g.band('Throw',0,(1,g.cycles(p)),[(0.,.29),(.49,.78),(.73,.61),
                          (.88,.28),(1.,.29)],(body,.09))
            tint = .14 if k=='porcelain' else .31
        return (g.mix('Enamel',(tone,tint),(body,.9-tint),(flux,.1)),
                g.mix('Bead',(body,.8-relief),(tone,relief),(flux,.2)),flux)
    raise ValueError(k)


def growth(g, annual, run, axis=0, circular=False):
    # Cut through successive seasons. A wide growth band can follow two narrow
    # ones. Preserve both first derivative and value at the book joint.
    count = g.cycles(annual,not axis)
    phase = int(g.seed[:4],16)/65536.*6.283185
    widths = [1.+.19*cos(i*.84+phase)+.13*sin(i*2.7+.29) for i in range(count)]
    size = sum(widths)
    points = []
    start = 0.
    for i,width in enumerate(widths):
        recess = .23+.061*sin(phase+i*.87)
        bright = .73+.081*cos(phase+i*1.9)
        for fraction,height in [(0.,recess),(.14,.42),(.27,bright),(.55,bright-.06),(.86,.43)]:
            points.append(((start+fraction*width)/size,height))
        start += width
    points.append((1.,points[0][1]))
    bow = .011 if g.kind in ('quarter','ash','spruce','cooper','pay','bead','ebony') else .042
    return g.band('EndRings' if circular else 'CrossGrain' if axis else 'Annual',
                  4 if circular else axis,(1,1),points,None if axis else (run,bow))


def joinery(g, run, late, fibre):
    k, p, s = g.kind, g.pitch, g.grit
    if k in ('elm','bore','ash','chestnut','teak'):
        pores = g.grain('PoreChain',s,5.91,2,.8)
        zone = g.curve('Earlywood',late,(.04,.16),(.31,.27),(.61,.92),(.84,.86))
        pits = g.product('OpenVessel',zone,pores)
        grain = g.mix('Spring',(late,.56),(fibre,.28),(run,.16))
        if k=='elm':
            branch = g.grain('WavyBands',s*3.2,6.4,3,0.,True)
            grain = g.mix('Interlock',(grain,.68),(branch,.32))
        elif k in ('ash','bore'):
            knife = g.join('Auger',g.cycles(p if k=='bore' else p*.41,False),.091,axis=1)
            grain = g.mix('Lathe',(grain,.74),(knife,.26))
        elif k=='teak':
            stain = g.grain('DarkStreaks',s*2,14.,3)
            grain = g.mix('Oil',(grain,.72),(stain,.28))
        bottom = g.invert('Pits',pits)
        return (g.mix('LongVessels',(grain,.7),(run,.19),(bottom,.11)),
                g.mix('Riven',(bottom,.43),(grain,.39),(fibre,.18)),pores)
    if k in ('beech','box','pear','ebony','fiddle','ribbon','rose','lignum'):
        pores = g.grain('Vessel',s,4.2,1,.57)
        if k in ('fiddle','ribbon','rose','lignum'):
            transverse = k=='fiddle'
            repeat = g.cycles(p,not transverse)
            stripe = g.band('Figure',int(transverse),(repeat,1) if transverse else (1,repeat),
                            [(0.,.42),(.26,.79),(.55,.64),(.71,.22),(.87,.26),(1.,.42)],
                            None if transverse else (run,.51))
            if k in ('lignum','rose'):
                ink = g.grain('Streak',s*1.73,14.,2,0.,True)
                stripe = g.mix('OilBands',(stripe,.56),(ink,.44))
        else:
            stripe = g.grain('Fleck',s,.18 if k=='beech' else 2.31,2,.54)
        amount = .16 if k in ('box','pear','ebony') else .32
        optical = g.mix('FigureCut',(stripe,amount),(late,.55-amount),(run,.31),(fibre,.14))
        return (optical,g.mix('Scrape',(optical,.38),(fibre,.44),(pores,.18)),stripe)
    if k in ('deal','spruce','yew','larch','cedar','sleeper'):
        resin = g.grain('PitchPockets',s*1.34,6.1,1,.34)
        face = g.mix('Softwood',(late,.54),(run,.28),(fibre,.18))
        if k in ('deal','yew'):
            knot = g.band('Branch',4,(1,1),[(0.,.01),(.67,.01),(.76,.0),(.79,.68),(.81,.21),
                         (.85,.76),(.9,.23),(.94,.71),(.99,.96),(1.,.97)],(run,.031),(.186,.0))
            face = g.choose('Whorl',.12,face,knot)
        if k in ('sleeper','deal','larch'):
            marks = g.grain('SawSet',s*.93,.076,2,0.,True)
            face = g.mix('Kerf',(face,.74),(marks,.26))
        if k=='cedar':
            tear = g.grain('Rives',s*1.21,13.,2,0.,True)
            face = g.mix('Tear',(face,.69),(tear,.31))
        return (face,g.mix('Resin',(face,.55),(resin,.14),(fibre,.31)),resin)
    if k in ('burl','maple','book'):
        bud = g.grain('Buds',p,1.,1,.91 if k=='burl' else .27)
        ring = g.curve('Knotted',bud,(0.,.47),(.09,.42),(.16,.84),(.22,.35),
                       (.28,.65),(.37,.32),(.54,.67),(.79,.08))
        if k=='book':
            mirrored = g.band('Mirror',0,(1,1),[(0.,.86),(.06,.23),(.18,.74),(.21,.22),
                              (.41,.71),(.5,.13),(.59,.71),(.79,.22),(.82,.74),(.94,.23),(1.,.86)])
            ring = g.mix('Sequence',(mirrored,.71),(ring,.29))
        return (g.mix('Figured',(run,.27),(ring,.48),(late,.25)),
                g.mix('Swirl',(ring,.48),(fibre,.35),(bud,.17)),bud)
    if k in ('cork','corkcut'):
        hole = g.grain('Lenticels',s*1.19,5.72 if k=='cork' else 1.29,1,.66)
        tile = g.grain('OuterBark',p,1.34,3,0.,k=='corkcut')
        sponge = g.invert('Open',hole)
        return (g.mix('Bark',(tile,.51),(sponge,.33),(run,.16)),
                g.mix('Spongy',(sponge,.5),(tile,.34),(fibre,.16)),hole)
    if k in ('cane','bamboo','willow','wattle','basket','cooper','lap','bead'):
        joint = g.join('Joint',g.cycles(p),.019 if k=='cooper' else .078)
        if k=='bamboo':
            joint = g.band('Node',1,(g.cycles(p,False),1),[(0.,.54),(.37,.51),(.41,.34),
                           (.43,.91),(.46,.69),(.48,.96),(.53,.38),(.59,.51),(1.,.54)])
        elif k in ('lap','bead'):
            arc = [(0.,.11),(.04,.83),(.08,.88),(.95,.32),(1.,.11)] if k=='lap' else [
                  (0.,.09),(.04,.77),(.08,.91),(.12,.21),(.15,.58),(.96,.58),(1.,.09)]
            joint = g.band('Profile',0,(1,g.cycles(p)),arc)
        grain = g.mix('Rod',(late,.38),(fibre,.23),(run,.39))
        if k in ('basket','wattle'):
            block = k=='basket'
            cross = growth(g,s,run,1) if block else g.grain('Stake',s,.13,2)
            a = g.cycles(p*8 if block else p*2,False)
            b = g.cycles(p*8 if block else p*2)
            steps = [(0.,.0),(.498,.0),(.502,1.),(.998,1.),(1.,.0)]
            u = g.band('Column',1,(a,1),steps)
            v = g.band('Row',0,(1,b),steps)
            check = g.choose('Order',u,g.invert('Opposed',u),v)
            perpendicular = g.join('CrossJoint',g.cycles(p if block else p*4,False),.059 if block else .18,axis=1)
            if not block:
                check = g.product('Around',check,g.invert('Bend',perpendicular))
            grain = g.choose('Cross',cross,grain,check)
            joint = g.choose('Overlay',perpendicular if block else .93,joint,check)
        top = .49 if k in ('lap','bead','cooper','basket') else .36
        return (g.mix('Stock',(grain,.73),(joint,.27)),
                g.mix('Work',(joint,top+.22),(grain,.78-top)),fibre)
    if k in ('end','peg'):
        ends = growth(g,p if k=='end' else s,run,circular=True)
        cuts = g.grain('EndVessels',s if k=='end' else s*.21,1.,1,.75)
        score = g.band('Rays',3,(1,1),[(0.,.19),(.063,.21),(.081,.96),(.092,.21),
                           (.424,.21),(.44,.89),(.446,.21),(.753,.21),(.762,.94),(.78,.21),(1.,.19)])
        end = g.mix('Transverse',(ends,.68),(cuts,.13),(score,.19))
        if k=='peg':
            plug = g.band('Dowel',4,(1,1),[(0.,.0),(.77,.0),(.8,.96),(1.,.98)])
            end = g.choose('Shank',end,late,plug)
        return (end,g.mix('Block',(end,.61),(cuts,.27),(fibre,.12)),cuts)
    if k=='char':
        cross = g.grain('Check',p,.46,3,0.,True)
        valley = g.curve('Carbon',cross,(0.,.02),(.066,.15),(.124,.68),(.56,.83))
        return (g.mix('Soot',(valley,.32),(late,.19),(run,.49)),
                g.mix('Escarpment',(valley,.58),(late,.22),(fibre,.2)),cross)
    raise ValueError(k)


def deposits(g, bed, crumb):
    k, p, s = g.kind, g.pitch, g.grit
    if k in ('gravel','strand','sharp','loam','compost','dung','tow','drift','dust'):
        ratio = {'strand':2.2,'tow':1.12,'dust':9.,'drift':5.1,'gravel':1.4}.get(k,1.)
        coarse = g.grain('Cobble',p,ratio,1,.91 if k not in ('tow','compost','dust') else 0.)
        if k in ('gravel','strand','dung'):
            rounded = g.curve('Waterworn',coarse,(0.,.03),(.11,.33),(.26,.73),(.59,.91),(.94,.97))
            if k=='dung':
                straw = g.grain('Chaff',s*.39,4.2,2,.61)
                crumb = g.mix('Fodder',(straw,.57),(crumb,.43))
            coarse = rounded
        elif k in ('tow','compost'):
            coarse = g.curve('Fragments',coarse,(0.,.03),(.32,.11),(.41,.7),(.91,.76))
        elif k in ('sharp','loam'):
            coarse = g.mix('Crumbs',(coarse,.51),(crumb,.49))
        drift = .21 if k in ('dust','drift','sharp') else .56
        return (g.mix('Sorted',(coarse,.43),(bed,.45),(crumb,.12)),
                g.mix('Packing',(coarse,drift),(bed,.73-drift),(crumb,.27)),crumb)
    if k in ('clay','wash','pressed','rill','pug'):
        seam = g.grain('Seam',s*1.13,8.9,2,0.,True)
        ridge = [(0.,.26),(.32,.67),(.61,.89),(.72,.51),(.89,.28),(1.,.26)]
        if k in ('pressed','pug'):
            ridge = [(0.,.23),(.36,.24),(.5,.72),(.57,.56),(.95,.51),(1.,.23)]
        path = g.band('Ridge',0,(1,g.cycles(p)),ridge,(bed,.42 if k=='wash' else 1.21))
        sand = g.product('Partings',seam,path)
        scale = .66 if k in ('rill','wash') else .39
        return (g.mix('Wash',(bed,.49),(path,.28),(sand,.23)),
                g.mix('LowPlaces',(path,scale),(crumb,.16),(seam,.84-scale)),path)
    if k in ('peat','chaff','dustwood','straw','tangle','roots','reed','wrack','mouldsoil'):
        broad = g.grain('Shaft',s, min(36.,p/s),2,.72)
        broken = g.grain('Husks',s*.69,.26 if k in ('reed','chaff','straw') else 2.,2,.61)
        if k in ('roots','tangle','wrack'):
            twig = g.grain('Branch',p,.54 if k=='tangle' else 1.92,4,0.,True)
            broken = g.curve('Cord',twig,(0.,.97),(.027,.74),(.06,.01),(.8,.02))
        if k in ('peat','mouldsoil','dustwood'):
            broad = g.product('HalfBuried',broad,bed)
        else:
            broad = g.curve('Rib',broad,(0.,.02),(.07,.17),(.26,.93),(.67,.64),(.92,.34))
        overlap = g.choose('Flakes',.88,broad,broken)
        return (g.mix('Litter',(bed,.38),(overlap,.42),(crumb,.2)),
                g.mix('Crossing',(bed,.24),(overlap,.57),(broken,.19)),broad)
    if k in ('scum','algae','oil','fat','ooze','sediment'):
        ratio = {'scum':5.4,'algae':2.3,'oil':6.7,'fat':3.84,'ooze':1.34,'sediment':1.09}[k]
        tongue = g.grain('Filaments',p*.36,ratio,4)
        deck = g.curve('Front',tongue,(.1,.08),(.34,.13),(.4,.78),(.47,.5),(.74,.62))
        if k in ('scum','ooze','fat'):
            fleck = g.curve('Bubble',crumb,(0.,.08),(.1,.13),(.21,.87),(.46,.46),(.74,.31))
        else:
            fleck = g.grain('Skim',s*.81,ratio*2,2,0.,True)
        skin = g.choose('Pool',deck,fleck,bed)
        return (g.mix('Shear',(tongue,.32),(bed,.35),(skin,.33)),
                g.mix('Foam',(skin,.56),(crumb,.17),(bed,.27)),deck)
    if k in ('tuft','lichen','rot','rhytidome','curl','flow'):
        ratio = {'tuft':1.12,'lichen':1.,'rot':3.71,'rhytidome':5.1,'curl':1.68,'flow':.12}[k]
        unit = g.grain('Patch',p*.69,ratio,3,.9 if k=='tuft' else 0.,k in ('rot','rhytidome'))
        roots = g.grain('Shoots',s,ratio*.58,2,.71)
        plateau = g.curve('Island',unit,(0.,.07),(.27,.19),(.33,.79),(.77,.92))
        if k in ('curl','flow','lichen'):
            ridge = g.curve('RaisedLip',unit,(0.,.0),(.33,.02),(.37,.94),(.42,.47),(.65,.36))
            plateau = g.mix('Lip',(plateau,.61),(ridge,.39))
        elif k=='rot':
            separation = g.grain('CrossCheck',p,.32,2,0.,True)
            plateau = g.product('Cubes',plateau,separation)
        return (g.mix('Top',(plateau,.51),(bed,.32),(roots,.17)),
                g.mix('Heave',(plateau,.6),(roots,.24),(crumb,.16)),roots)
    if k in ('leaf','paper','petal'):
        flap = g.grain('Blade',p,1.92 if k=='leaf' else 1.21,1,.87 if k!='paper' else 0.)
        fold = g.curve('Curl',flap,(0.,.03),(.15,.1),(.24,.84),(.57,.56),(.82,.93))
        rib = g.grain('Midrib',s*.38,6.4,2,0.,True)
        vein = g.product('Fold',rib,fold)
        return (g.mix('Scraps',(fold,.59),(vein,.17),(bed,.24)),
                g.mix('Buckle',(fold,.52),(bed,.31),(vein,.17)),rib)
    raise ValueError(k)
