"""Natural stock and prepared goods. Repeats describe local surface charts."""

def kernels(g,k,x,y,a):
    seed=g.ring('SeedHull',x,y,(.17,.29),.046/x,a,True,'seed')
    other=g.ring('TurnedBatch',x*.92,y*1.13,(.34,.08),.046/x,-a,True,'seed')
    batch=g.shape('Direction',g.formation,(.24,.01),(.45,.08),(.52,.91),(.73,.98))
    hull=g.pick('Packing',seed,other,batch)
    if k=='tea':
        shred=g.noise('Torn',x*1.45,y*.83,5,a-71,True)
        curl=g.ring('Roll',x*.87,y*.83,(.2,.24),.34/x,a+33,True,'hollow')
        return g.pick('Teatips',curl,hull,shred),g.mix('Twisted',(curl,.26),(hull,.5),(shred,.24)),curl
    ribs=[(0,.04),(.29,.08),(.45,.15),(.48,.83),(.516,.95),(.55,.18),(.74,.08),(1,.04)]
    if k=='barley':
        ribs=[(0,.04),(.23,.22),(.36,.84),(.48,.23),(.6,.92),(.73,.21),(1,.04)]
    # Match both locating coordinates, stagger and warping of the hull
    # exactly. The central cut belongs to that kernel in both directions.
    rib=g.mark('HullLine',1,x,y,ribs,(.17,.29),.046/x,a,True)
    pair=g.mark('ReverseLine',1,x*.92,y*1.13,ribs,(.34,.08),.046/x,-a,True)
    ridge=g.pick('Veins',rib,pair,batch)
    inside=g.pick('Hulls',ridge,hull,hull)
    if k=='oat':
        return g.mix('Husk',(hull,.77),(inside,.23)),g.mix('Awn',(hull,.74),(inside,.26)),ridge
    if k=='barley':
        return g.mix('Husk',(hull,.59),(ridge,.41)),g.pick('Ribs',hull,inside,g.grain),inside
    score=g.shape('Furrow',inside,(.08,.73),(.35,.69),(.47,.4),(.66,.06),(.85,.06))
    if k=='wheat':
        body=g.mix('Endosperm',(hull,.74),(score,.26))
        return body,g.pick('Groove',body,hull,hull),hull
    oil=g.shape('Cut',inside,(.07,.31),(.32,.44),(.48,.79),(.72,.95))
    return g.mix('Roast',(hull,.57),(oil,.43)),g.mix('Bean',(hull,.69),(score,.31)),score

def botanical(g,k,x,y,a):
    if k in ('apple','sound','pear','lemon','potato'):
        skin=g.ring('Pits',x,y,(.17,.34),.6/x,a,True,'pit')
        lenticel=g.ring('Speckle',1.15*x,1.63*y,(.31,.25),.78/x,a+31,True,'pit')
        bloom=g.pick('Bloom',skin,lenticel,g.formation)
        if k=='lemon':
            oil=g.shape('OilGland',bloom,(.06,.08),(.33,.52),(.51,.58),(.71,.94),(.83,.88))
            return g.mix('Zest',(g.grain,.41),(bloom,.59)),oil,skin
        if k=='potato':
            cork=g.noise('Periderm',x*5,y*5.7,5,a,True)
            eye=g.shape('Eyes',skin,(.04,.06),(.18,.16),(.39,.72),(.66,.8))
            return g.mix('Russet',(cork,.46),(eye,.54)),g.pick('Socket',cork,eye,skin),eye
        stripes=g.noise('Striped',x*.76,y*.136,5,a)
        colour=g.mix('Ripeness',(stripes,.53),(bloom,.29),(g.formation,.18))
        if k=='pear':
            rough=g.shape('Russet',g.grain,(.12,.11),(.27,.23),(.34,.71),(.49,.86))
            return g.pick('Speckled',rough,colour,bloom),rough,skin
        if k=='sound':
            return colour,bloom,stripes
        # The only imposed bruise in the book. The intact specimen has
        # its own undamaged relief and no weather or scenario state.
        strike=g.ring('Pressure',1,1,(.17,.22),.049,13,False,'round')
        sink=g.shape('Dent',strike,(.05,.78),(.32,.52),(.61,.26),(.86,.07))
        dark=g.mix('Browning',(sink,.43),(g.grain,.57))
        return g.pick('Bruise',dark,colour,strike),g.mix('Crush',(sink,.8),(bloom,.2)),sink
    if k=='pods':
        swell=g.ring('Seed',x,y,stagger=False,pattern='seed')
        string=g.line('String',x,0,wobble=.009,shift=(.46,.0))
        return g.pick('Stitch',string,swell,g.formation),g.mix('Hull',(swell,.76),(string,.24)),swell
    stem=g.line('Midrib',1,0,a*.17,wobble=.007,shape='fine')
    half=g.mark('LeafHalf',1,1,1,[(0,.02),(.45,.04),(.51,.91),(1,.98)],wobble=.009,turn=a*.17)
    left=g.line('LeftVein',0,y,a,wobble=.008)
    right=g.line('RightVein',0,y,-a,wobble=.009)
    vein=g.pick('Fan',right,left,half)
    smaller=g.noise('Reticulum',x*3.14,y*2.71,5,a+17,True)
    net=g.mix('Network',(stem,.35),(vein,.36),(smaller,.16),(g.formation,.13))
    if k=='cabbage':
        blister=g.ring('Blister',x,y,(.17,.14),.03,a,True,'seed')
        white=g.shape('WhiteRib',net,(.01,.07),(.24,.29),(.37,.72),(.52,.95))
        return white,g.mix('Crisp',(net,.61),(blister,.39)),blister
    if k=='pressed':
        trace=g.mix('Drying',(vein,.17),(g.formation,.5),(smaller,.33))
        return trace,g.pick('PaperThin',net,smaller,half),vein
    crimp=g.noise('Cure',x*1.47,y*.36,6,-a,True)
    return g.mix('Curing',(net,.36),(crimp,.37),(half,.27)),g.pick('Shrink',net,crimp,smaller),stem

def rods(g,k,x,y,a):
    if k in ('willow','pottle','rush','hurdle'):
        rod=g.line('Stake',x,0,shape='double' if k=='pottle' else 'rod')
        lath=g.line('Randing',0,y,shape='double' if k=='hurdle' else 'rod')
        warp=g.draft('StakeDraft','22' if k=='rush' else '11',x,y)
        face=g.pick('Face',rod,lath,warp)
        flat=g.shape('Burnish',face,(.04,.06),(.16,.34),(.3,.75),(.72,.87),(.9,.93))
        if k=='pottle':
            wale=g.line('Wale',0,y/4,shape='double')
            bead=g.ring('Links',x,y/2,pattern='eye')
            return g.pick('PaleRods',flat,bead,wale),g.pick('HeavyWale',wale,face,bead),rod
        if k=='rush':
            return g.pick('Strands',flat,rod,warp),flat,face
        if k=='hurdle':
            bark=g.noise('Cleft',5,48,4,0,True)
            rods=g.mix('Cleaving',(bark,.39),(lath,.61))
            return g.pick('WoodFace',rod,rods,warp),g.mix('SplitRods',(face,.78),(bark,.22)),bark
        return g.mix('Bark',(face,.62),(warp,.38)),g.mix('RoundRods',(face,.72),(flat,.28)),lath
    lay=g.line('Lay',x,0,a,wobble=.12/x,shape='rod')
    bundle=g.noise('Sheaf',x*.47,y*.33,5,a)
    split=g.noise('Splinter',x*1.89,y*.65,5,a+7,True)
    if k=='coir':
        curled=g.line('Curving',x,0,a-41,wobble=.053,shape='wick')
        return split,g.pick('Rough',curled,lay,bundle),curled
    if k=='palm':
        return g.mix('Split',(lay,.41),(split,.59)),g.pick('Blade',lay,split,g.formation),lay
    if k=='bunch':
        node=g.line('Swelling',0,y,a,wobble=.09,shape='double')
        return bundle,g.mix('Florist',(lay,.69),(node,.31)),node
    if k=='reed':
        openings=g.ring('CutTubes',x,x,(.25,.28),.018,a,True,'hollow')
        plane=g.mark('ButtLine',0,1,1,[(0,.95),(.17,.88),(.26,.08),(.98,.03)],wobble=.047)
        return g.pick('Ends',openings,bundle,plane),g.pick('Butts',openings,lay,plane),lay
    cord=g.line('Tie',0,1,5,wobble=.006,shape='fine')
    if k=='flax':
        return g.pick('Tow',split,bundle,cord),g.mix('Bast',(split,.55),(lay,.29),(cord,.16)),split
    return g.mix('Straw',(lay,.29),(split,.4),(bundle,.31)),g.pick('Binding',cord,lay,cord),split

def build(g,k):
    x,y,a=g.p['formation']
    if k in ('oat','barley','wheat','coffee','tea'):
        return kernels(g,k,x,y,a)
    if k in ('pear','apple','sound','lemon','potato','cabbage','pressed','pods','tobacco'):
        return botanical(g,k,x,y,a)
    if k in ('bale','bunch','palm','coir','flax','reed','willow','rush','hurdle','pottle'):
        return rods(g,k,x,y,a)
    if k in ('grinds','flour','flock','batts'):
        lumps=g.noise('Lumps',x*.46,y*.58,6,a,True)
        tuft=g.ring('Clods',x,y,(.3,.17),.59/x,a,True,'spiral' if k=='flock' else 'round')
        coarse=g.pick('Packing',lumps,tuft,g.formation)
        if k=='batts':
            laps=g.noise('CrossLap',x*.28,y*3,5,-a)
            return laps,g.mix('Pillows',(coarse,.37),(laps,.41),(tuft,.22)),lumps
        if k=='flock':
            return g.mix('DyedWaste',(coarse,.46),(g.grain,.54)),g.pick('Clumps',tuft,g.fine,lumps),tuft
        if k=='grinds':
            crush=g.shape('Fracture',g.grain,(.07,.1),(.24,.28),(.31,.76),(.57,.96))
            return crush,g.pick('Broken',crush,g.fine,coarse),crush
        sift=g.shape('Settling',coarse,(.12,.15),(.27,.37),(.39,.61),(.77,.82))
        return lumps,sift,g.fine
    if k in ('crust','crumb'):
        cell=g.ring('Bubble',x,y,(.14,.31),.47/x,a,True,'scallop')
        fine=g.ring('SmallCell',x*2.21,y*1.76,(.2,.16),.29/x,a+29,True,'hollow')
        pores=g.pick('CrumbWall',cell,fine,g.formation)
        if k=='crust':
            opening=g.line('BakerCut',0,3,-24,wobble=.031,shape='double')
            blush=g.shape('Toast',g.grain,(.12,.86),(.23,.68),(.49,.22),(.74,.17))
            return g.pick('Crack',opening,blush,cell),g.mix('Oven',(pores,.53),(opening,.47)),blush
        wall=g.shape('OpenCells',pores,(.09,.12),(.25,.18),(.38,.71),(.67,.79))
        return g.mix('Wheat',(wall,.64),(g.formation,.36)),wall,g.fine
    if k in ('fish','herring'):
        scales=g.ring('Overlap',x,y,(0.,.17),.107/x,a,True,'scallop')
        rings=g.ring('Circuli',x,y,(0.,.17),.104/x,a,True,'spiral')
        flash=g.mix('Scales',(scales,.7),(rings,.3))
        if k=='fish':
            return g.mix('Silver',(flash,.55),(g.formation,.45)),flash,rings
        salt=g.noise('Crystals',x*1.83,y*1.22,4,a+9,True)
        white=g.shape('SaltFlake',salt,(.03,.14),(.25,.18),(.33,.88),(.56,.97))
        return g.pick('Salting',white,flash,salt),g.mix('Dried',(white,.44),(flash,.56)),scales
    if k in ('oyster','scar'):
        ledges=[(0.,.21)]
        for i in range(y):
            ledges.extend([((i+.75)/y,.78),((i+.88)/y,.89),((i+1)/y,.21)])
        lips=g.mark('Accretion',4,1,1,ledges,(.21,.31),.016)
        flutes=g.line('Radial',x,0,a,wobble=.021,shape='double')
        mineral=g.mix('Valve',(lips,.64),(flutes,.23),(g.grain,.13))
        if k=='scar':
            adductor=g.ring('Adductor',1,1,(.11,.05),.014,a,False,'pit')
            return adductor,g.pick('Basin',lips,adductor,g.formation),mineral
        return g.pick('Bands',mineral,g.grain,lips),mineral,flutes
    if k in ('offcut','chest'):
        pieces=g.mark('Corners',5,x,y,[(0,.72),(.26,.8),(.43,.32),(.5,.09),(.99,.08)],wobble=.031,turn=a,stagger=True)
        lip=g.line('Seams',0,y,-a,wobble=.019,shape='tooth')
        if k=='offcut':
            back=g.noise('Flesh',x*7,y*4,5,a+32,True)
            return g.pick('Skive',pieces,back,lip),g.mix('Trim',(pieces,.68),(lip,.32)),back
        crease=g.line('Crimp',x,0,23,wobble=.018,shape='wick')
        return pieces,g.mix('Foil',(lip,.39),(crease,.43),(pieces,.18)),crease
    raise ValueError(k)
