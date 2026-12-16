"""Leather, skin, fibre and feather. The programme chooses the process."""
def pressed(g,k,x,y):
    # Across a cut patch the relief follows displaced fibres and compressed
    # hollows, rather than hard boundaries between pockets of colour.
    bed=g.continuous('FleshBundles',x*.74,y*.91,3)
    grain=g.continuous('GrainFold',x*1.92,y*1.61,3,sharp=True)
    trace=g.shape('Fold',grain,(.013,.39),(.089,.49),(.23,.56),(.54,.63),(.9,.67))
    if k=='sole':
        pressure=g.continuous('Hammer',g.w*1.91,g.h*2.5,3)
        fibres=g.mix('HammeredGrain',(bed,.29),(g.fine,.51),(trace,.2))
        # Pores survive on the raised butt, partly close beneath compression.
        compressed=g.mix('Face',(g.grain,.32),(trace,.26),(g.fine,.42))
        cast=g.pick('Press',compressed,fibres,pressure)
        colour=g.mix('Bark',(bed,.24),(pressure,.15),(trace,.13),(g.fine,.48))
        gloss=g.mix('Burnished',(pressure,.46),(g.fine,.38),(g.grain,.16))
        return colour,cast,gloss
    if k=='calf':
        glass=g.continuous('Slicker',g.w*6.,g.h*1.84,4)
        shade=g.mix('Young',(g.fine,.35),(bed,.32),(glass,.33))
        smooth=g.mix('Glassed',(g.fine,.34),(glass,.16),(trace,.50))
        return shade,smooth,g.pick('Polish',glass,g.fine,g.formation)
    if k=='kip':
        wrinkles=g.continuous('Flexure',g.w*3.6,g.h*18.7,3,sharp=True)
        arc=g.shape('Turn',wrinkles,(.02,.29),(.064,.45),(.23,.56),(.81,.63))
        shoulder=g.pick('Wrinkle',arc,bed,g.formation)
        colour=g.mix('Hide',(shoulder,.34),(trace,.25),(g.fine,.41))
        strain=g.mix('Flex',(shoulder,.38),(g.fine,.42),(g.grain,.2))
        return colour,strain,g.pick('Curried',shoulder,trace,bed)
    raise ValueError(k)

def hide(g,k,x,y,a):
    if g.bovine:
        return pressed(g,k,x,y)
    # The follicle halos follow the rubbed surface. Separate pore spacing,
    # grouped pores and compression let a pressed face keep its original grain.
    follicle=g.ring('Follicle',x,y,(.18,.11),.58/x,a,True,'pit')
    secondary=g.ring('FineHair',x*1.78,y*1.36,(.33,.28),.43/x,a+7,True,'pit')
    valleys=g.noise('HideValleys',x*.24,y*.36,5,a-12,True)
    flex=g.shape('Ridges',valleys,(.025,.08),(.11,.39),(.28,.76),(.59,.91))
    pores=g.pick('Patches',follicle,secondary,g.formation)
    if k in ('goat','roan','sheep','kid','tawed','morocco'):
        arc=g.ring('Crescents',x*.49,y*.31,(.08,.23),.71/x,a,True,'scallop')
        curved=g.mix('HairTracts',(arc,.36),(pores,.64))
        if k=='morocco':
            grain=g.shape('Boarded',valleys,(.04,.08),(.13,.38),(.24,.77),(.54,.94))
            crossed=g.noise('SecondBoard',x*.5,y*.82,5,a+86,True)
            tool=g.mix('GoatBoard',(grain,.39),(crossed,.33),(curved,.28))
            return grain,tool,curved
        if k=='roan':
            die=g.ring('Embossing',x,y,(.1,.19),.075/x,a,True,'seed')
            return curved,g.mix('Grainer',(curved,.41),(die,.59)),die
        if k=='sheep':
            channel=g.noise('OpenWrinkles',x*.09,y*.46,4,a-25,True)
            return g.pick('Clouds',channel,curved,flex),g.mix('OpenGrain',(channel,.42),(curved,.58)),flex
        if k=='tawed':
            salt=g.shape('WhiteShoulders',flex,(.18,.13),(.44,.35),(.57,.81),(.8,.88))
            return g.mix('Staked',(salt,.33),(pores,.67)),curved,salt
        if k=='kid':
            tight=g.mix('FineCrease',(secondary,.61),(curved,.25),(g.grain,.14))
            return tight,g.pick('LightPress',tight,g.fine,flex),secondary
        return curved,g.mix('FullFace',(flex,.39),(curved,.61)),pores
    if k in ('harness','bridle','belt'):
        draw=g.noise('DrawLines',x*.86,y*.21,5,a,True)
        ground=g.mix('Curried',(flex,.28),(pores,.49),(draw,.23))
        if k=='harness':
            roll=g.line('BruiseLine',0,5,a+13,wobble=.063,shape='wick')
            return ground,g.pick('Stretch',ground,roll,draw),draw
        pair=g.mark('Fillets',1,1,1,[(0,.3),(.066,.67),(.079,.06),(.099,.8),(.116,.42),
                    (.87,.42),(.9,.85),(.922,.07),(.94,.67),(1,.3)])
        if k=='bridle':
            wax=g.mix('Tallow',(ground,.41),(pair,.59))
            return wax,g.mix('Rule',(pores,.33),(pair,.67)),g.pick('Wax',pair,flex,draw)
        lap=g.line('Scarf',0,1,9,wobble=.001,shape='tooth')
        holes=g.ring('Lacing',x,1,(0,.01),0,9,False,'pit')
        edge=g.mix('Lap',(pair,.12),(holes,.4),(lap,.48))
        return g.pick('Strip',edge,ground,flex),edge,holes
    if k=='russia':
        plus=g.line('FirstDie',x,0,44,wobble=.001,shape='tooth')
        minus=g.line('CrossDie',x,0,-44,wobble=.001,shape='tooth')
        diced=g.mix('Dicing',(plus,.5),(minus,.5))
        return diced,g.mix('Square',(diced,.72),(pores,.28)),flex
    if k=='shagreen':
        seed=g.ring('SeedCast',x,y,(.08,.13),.47/x,a,True,'seed')
        crown=g.shape('Shave',seed,(.08,.09),(.43,.24),(.56,.78),(.75,.84))
        return crown,g.mix('Reswell',(seed,.58),(crown,.42)),crown
    if k=='gilt':
        # Spine with two full length fillets, repeated pallet divisions and
        # a hand tool. The central flower's radial teeth carry a lobed edge.
        from courses import utility, connect, c
        def deeper(label,left,right):
            cond=utility('condition',g.name(label))
            c.setAttr(cond+'.operation',2)
            for source,attr in [(left,'firstTerm'),(right,'secondTerm'),(left,'colorIfTrueR'),(right,'colorIfFalseR')]:
                connect(source,cond+'.'+attr)
            return cond+'.outColorR'
        rules=g.mark('Fillet',1,1,1,[(0,.04),(.038,.06),(.046,.91),(.059,.95),(.065,.04),
                  (.084,.066),(.091,.96),(.097,.05),(.902,.05),(.909,.96),(.917,.06),
                  (.935,.05),(.943,.96),(.953,.9),(.965,.06),(1,.04)])
        cross=g.mark('Pallet',0,1,y,[(0,.92),(.016,.91),(.033,.03),(.056,.05),
                      (.068,.83),(.079,.03),(.921,.03),(.932,.83),(.944,.05),(.968,.03),
                      (.986,.91),(1,.92)])
        petals=g.mark('Petals',3,x,y,
                   [((i+t)/8,f) for i in range(8) for t,f in [(0,.09),(.3,.78),(.51,.96),(.8,.56)]]+[(1,.09)])
        band=g.mark('Rosette',4,x,y,[(0,.94),(.09,.9),(.143,.11),(.19,.1),
                  (.23,.95),(.276,.74),(.319,.32),(.486,.5),(.683,.76),(.73,.11),(.835,.02),(1,.03)])
        gate=g.mark('Die',4,x,y,[(0,.03),(.235,.04),(.28,.91),(.538,.91),(.66,.44),(.726,.02),(1,.02)])
        ring=g.pick('Leaves',petals,band,gate)
        tool=deeper('Blocking',ring,deeper('Line',cross,rules))
        glaze=g.shape('Glaire',tool,(.06,.04),(.37,.13),(.553,.53),(.637,.89),(.868,.98))
        bite=g.shape('Indent',tool,(.033,.72),(.382,.63),(.52,.45),(.76,.22),(.95,.13))
        return glaze,g.mix('Stamp',(bite,.86),(pores,.14)),g.mix('Polish',(glaze,.87),(g.fine,.13))
    if k=='blind':
        rosette=g.ring('Tool',x,y,(.12,.02),0.,0,False,'spiral' if k=='gilt' else 'eye')
        stamp=g.mark('Rules',1,1,1,[(0,.05),(.034,.16),(.046,.93),(.063,.22),(.081,.98),(.094,.11),
                                    (.908,.12),(.923,.94),(.934,.17),(.955,.96),(.966,.08),(1,.05)])
        bead=g.ring('Bead',x*3,y*3,(.36,.06),0.,0,False,'round')
        background=g.mix('Scroll',(bead,.3),(rosette,.7))
        track=g.pick('Wheel',stamp,background,stamp)
        size=g.shape('Glaire',track,(.15,.06),(.52,.17),(.6,.85),(.77,.96))
        dent=g.shape('Deboss',track,(.05,.75),(.46,.56),(.59,.21),(.8,.09))
        return dent,g.mix('Impressed',(dent,.81),(pores,.19)),size
    if k in ('tree','sprinkle'):
        if k=='tree':
            run=g.noise('Branch',.74,1.1,7,a,True)
            vein=g.noise('Twig',x*.33,y*.28,5,a+27,True)
            stain=g.mix('Spreading',(run,.64),(vein,.29),(valleys,.07))
        else:
            cast=g.ring('Flick',x,y,(.4,.29),.83/x,a,True,'pit')
            stain=g.pick('Drops',cast,secondary,g.grain)
        dye=g.shape('Iron',stain,(.04,.04),(.21,.15),(.31,.66),(.57,.75))
        return dye,g.mix('ClosedGrain',(pores,.72),(g.fine,.28)),flex
    raise ValueError(k)

def build(g,k):
    x,y,a=g.p['formation']
    if k in ('seal','rabbit','beaver','horse','bristle','suede','chamois'):
        # A root, lifted tip, finer undercoat and a counter-turned clump.
        lie=g.line('Bundles',x,0,a,wobble=.36/x,shape='wick')
        tip=g.noise('GuardTips',3*x,y*.53,5,a+2)
        nap=g.noise('Underwool',1.2*x,2.1*y,4,a-19,True)
        clump=g.noise('Sweep',x*.17,y*.49,5,a+17)
        flow=g.pick('LongFibre',tip,lie,clump)
        if k=='bristle':
            forks=g.line('Flagging',2*x,0,a+7,wobble=.07/x,shape='double')
            return flow,g.pick('Split',forks,lie,g.formation),forks
        if k=='horse':
            wire=g.line('LongHair',3*x,0,a-1,wobble=.02/x,shape='rod')
            return g.pick('LongTones',wire,flow,clump),g.mix('Hank',(wire,.56),(flow,.44)),wire
        if k=='beaver':
            bar=g.shape('GlossTips',tip,(.15,.08),(.47,.23),(.6,.79),(.83,.92))
            return g.pick('OuterPelt',bar,nap,clump),flow,bar
        if k=='rabbit':
            tips=g.shape('Frost',flow,(.24,.08),(.42,.54),(.66,.89))
            return g.mix('Banded',(tips,.41),(nap,.31),(clump,.28)),g.pick('Tuft',nap,flow,clump),tips
        if k=='seal':
            slick=g.mix('Underlay',(flow,.47),(tip,.53))
            return slick,g.pick('Direction',slick,g.fine,clump),flow
        if k=='chamois':
            island=g.shape('Buff',nap,(.11,.12),(.24,.34),(.29,.75),(.55,.91))
            return clump,g.pick('OilDress',island,g.fine,g.formation),island
        pile=g.pick('NapReversal',nap,flow,clump)
        return g.mix('SplitTone',(pile,.36),(clump,.64)),pile,flow
    if k in ('lamb','shear'):
        lock=g.ring('Curls',x,y,(.14,.26),.36/x,a,True,'spiral')
        ends=g.ring('Ends',1.6*x,1.3*y,(.54,.18),.22/x,a+59,True,'eye')
        wool=g.pick('Kinks',lock,ends,g.grain)
        if k=='shear':
            crop=g.shape('Clipping',wool,(.08,.1),(.31,.5),(.5,.7),(.91,.74))
            return wool,crop,ends
        return g.mix('Locks',(lock,.47),(g.formation,.53)),wool,lock
    if k in ('down','plume'):
        r=g.line('RightBarbs',0,y,31,wobble=.0028,shape='wick')
        l=g.line('LeftBarbs',0,y,-31,wobble=.0026,shape='wick')
        if k=='plume':
            axis=g.mark('Quill',1,1,1,[(0,.021),(.478,.03),(.494,.88),(.505,.99),(.527,.02),(1,.021)])
            side=g.mark('Side',1,1,1,[(0,.03),(.48,.06),(.52,.96),(1,.97)])
            vane=g.pick('Vane',r,l,side)
            g.cover=g.mix('VaneEnds',(axis,.43),(vane,.41),(g.fine,.16))
            barb=g.mix('BarbPigment',(axis,.2),(vane,.51),(g.formation,.29))
            return g.pick('Rachis',axis,barb,axis),g.cover,vane
        floret=g.ring('Cottony',x,y,(.25,.49),.12,a,True,'round')
        tangle=g.pick('Loft',r,l,g.formation)
        g.cover=g.mix('Air',(floret,.42),(tangle,.45),(g.grain,.13))
        return floret,g.cover,tangle
    if k in ('parchment','vellum','raw'):
        veins=g.noise('Branching',x*.34,y*.27,6,a-29,True)
        blade=g.line('Scrape',0,y,a,wobble=.19/y,shape='tooth')
        skin=g.mix('Corium',(veins,.33),(blade,.24),(g.grain,.43))
        if k=='parchment':
            return skin,g.mix('Knife',(blade,.53),(g.fine,.47)),blade
        if k=='raw':
            stretch=g.noise('Tension',x*2.3,1.8,5,a+8)
            return veins,g.pick('Stretched',stretch,skin,g.formation),stretch
        pits=g.ring('FinePores',x,y,(.29,.34),.55/x,a,True,'pit')
        return g.pick('HairSide',pits,skin,veins),pits,skin
    if k in ('patent','shell'):
        roll=g.noise('Levelling',x*.19,y*.77,4,a)
        if k=='shell':
            streak=g.line('Glasser',0,y,a,wobble=.23/y,shape='rod')
            return roll,g.mix('Stuffing',(roll,.62),(streak,.38)),streak
        under=g.ring('ClosedPores',x,y,(.21,.37),.48/x,a,True,'pit')
        return g.pick('Lacquer',roll,g.formation,under),g.mix('Film',(under,.18),(roll,.82)),roll
    return hide(g,k,x,y,a)
