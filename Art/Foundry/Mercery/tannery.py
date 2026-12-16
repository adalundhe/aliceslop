"""Leather, skin, fibre and feather. The programme chooses the process."""
def hide(g,k,x,y,a):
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
    if k in ('sole','harness','bridle','belt'):
        draw=g.noise('DrawLines',x*1.24,y*.09,5,a,True)
        ground=g.mix('Curried',(flex,.24),(pores,.42),(draw,.34))
        if k=='sole':
            press=g.shape('Hammer',ground,(.14,.13),(.29,.45),(.45,.65),(.72,.73))
            return g.mix('CutEdge',(draw,.3),(press,.7)),press,flex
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
    if k in ('blind','gilt'):
        rosette=g.ring('Tool',x,y,(.12,.02),0.,0,False,'spiral' if k=='gilt' else 'eye')
        stamp=g.line('Rules',2,0,0,wobble=0.,shape='double')
        track=g.mix('Wheel',(rosette,.73),(stamp,.27))
        size=g.shape('Glaire',track,(.15,.06),(.52,.17),(.6,.85),(.77,.96))
        dent=g.shape('Deboss',track,(.05,.75),(.46,.56),(.59,.21),(.8,.09))
        return (size if k=='gilt' else dent),g.mix('Impressed',(dent,.81),(pores,.19)),size
    if k in ('tree','sprinkle'):
        if k=='tree':
            run=g.noise('Branch',1.61,6.7,7,a,True)
            vein=g.noise('Twig',x*1.7,y*2.1,5,a+27,True)
            stain=g.mix('Spreading',(run,.61),(vein,.22),(valleys,.17))
        else:
            cast=g.ring('Flick',x,y,(.4,.29),.83/x,a,True,'pit')
            stain=g.pick('Drops',cast,secondary,g.grain)
        dye=g.shape('Iron',stain,(.04,.04),(.21,.15),(.31,.66),(.57,.75))
        return dye,g.mix('ClosedGrain',(pores,.72),(g.fine,.28)),flex
    if k=='calf':
        grain=g.mix('Smooth',(secondary,.45),(flex,.16),(follicle,.39))
        return grain,g.pick('Slick',pores,grain,g.formation),secondary
    if k=='kip':
        arc=g.noise('Wrinkles',x*.33,y*1.4,4,a+32,True)
        return flex,g.mix('Loose',(arc,.27),(pores,.5),(flex,.23)),arc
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
        r=g.line('RightBarbs',0,y,22,wobble=.012,shape='wick')
        l=g.line('LeftBarbs',0,y,-22,wobble=.013,shape='wick')
        if k=='plume':
            axis=g.mark('Quill',1,1,1,[(0,.021),(.478,.03),(.494,.88),(.505,.99),(.527,.02),(1,.021)])
            side=g.mark('Side',1,1,1,[(0,.03),(.48,.06),(.52,.96),(1,.97)])
            vane=g.pick('Vane',r,l,side)
            g.cover=g.mix('VaneEnds',(axis,.43),(vane,.41),(g.fine,.16))
            return g.pick('Rachis',axis,vane,axis),g.cover,vane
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
