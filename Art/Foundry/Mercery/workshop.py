"""Workshop goods. Native Maya instructions for punches, coating, plait and tooling."""
from courses import c, utility, connect
from loom import ramp

def extreme(g,key,a,b,less=False):
    f=utility('condition',g.name(key))
    for source,inlet in ((a,'firstTerm'),(b,'secondTerm'),(a,'colorIfTrueR'),(b,'colorIfFalseR')):
        connect(source,f+'.'+inlet)
    c.setAttr(f+'.operation',4 if less else 2)
    return f+'.outColorR'

def intersection(g,key,a,b):
    f=utility('multiplyDivide',g.name(key))
    connect(a,f+'.input1X')
    connect(b,f+'.input2X')
    return f+'.outputX'

def ink(g,k,src,lo,hi):
    # A narrow ledge. Keep both ends inside the ramp at Maya's UV wrap.
    return g.shape(k,src,(0,.025),(lo,.035),(hi,.95),(.995,.975))

def angular(g,key,a,b,n,profile,shift=(0,0)):
    pts=[((i+u)/n,v) for i in range(n) for u,v in profile]
    pts.append((1,profile[0][1]))
    return g.mark(key,3,a,b,pts,shift)

def arch(g,key,x,y,lo,hi,shift=(0,0)):
    return g.mark(key,4,x,y,[(0,.93),(lo,.88),(hi,.062),(1,.055)],shift)

def cord(g,k,u,v,half,turn=0,shift=(0,0)):
    return g.mark(k,1 if u else 0,u or 1,v or 1,
            [(0,.036),(.5-half,.056),(.5-.86*half,.61),(.5-.60*half,.87),
             (.5,.72),(.5+.55*half,.92),(.5+.9*half,.61),(.5+half,.055),(1,.036)],
            shift,0,turn)

def splints(g,key,u,v):
    # Tie a pair of independent directional strips at every pick.
    check=g.draft(key+'Lift','11',u,v)
    first=g.line(key+'End',u,0,shape='rod',wobble=0.)
    second=g.line(key+'Pick',0,v,shape='rod',wobble=0.)
    return g.pick(key+'Interlace',first,second,check)

def rows(g,key,pattern):
    width=len(pattern[0])
    n=g.name(key)
    fields={}
    bands=[]
    for i,row in enumerate(pattern):
        if len(row)!=width:
            raise ValueError('Irregular punch matrix')
        if row not in fields:
            fields[row]=ramp(n+'Band'+str(i),1,(1,1),
                             [(j/width,.97 if char=='x' else .02)
                              for j,char in enumerate(row)],True)
        bands.append((i/len(pattern),fields[row]))
    return ramp(n,0,(1,1),bands,True)+'R'

def punched(g,k,u,v):
    # Hole centres, the drawn bore and the crushed edge share a single die.
    if k=='lift':
        selector=rows(g,'LiftStrip',[
              '...xx......xx...','..x..x....x..x..','.x.xx.x..x.xx.x.',
              'x..xx..xx..xx..x','..x...xxxx...x..','...x..x..x..x...',
              '....xx....xx....','.....x.xx.x.....'])
        die=arch(g,'Punch',u,v,.456,.622)
        opening=intersection(g,'LiftPattern',die,selector)
    elif k=='tape':
        selector=rows(g,'HandPerforator',['x.x..xx..x..','............','x..x.x.x.x..'])
        signals=intersection(g,'DataHoles',arch(g,'Code',u,v,.371,.514),selector)
        feed=intersection(g,'FeedHoles',arch(g,'Feed',u,v,.237,.347),
                          rows(g,'Drive',['............','xxxxxxxxxxxx','............']))
        opening=extreme(g,'Slip',signals,feed)
    elif k=='pierced':
        opening=arch(g,'Piercing',u,v,.398,.536)
    elif k=='stencil':
        # The stepping needle advances along each stroke. Maya's vWave bends
        # a V ramp without deforming the punches themselves.
        scroll=g.mark('PenStroke',0,3,2,
                 [(0,.02),(.21,.03),(.27,.96),(.31,.03),(.57,.03),(.62,.95),(.67,.05),(1,.02)])
        c.setAttr(g.n+'PenStroke.vWave',.243)
        die=arch(g,'Pin',u,v,.392,.607)
        opening=intersection(g,'Transfer',die,ink(g,'Path',scroll,.16,.3))
    else:
        raise ValueError(k)
    g.cover=g.shape('Through',opening,(0,.976),(.62,.91),(.71,.038),(.998,.016))
    burr=g.shape('DrawnRim',opening,(0,.52),(.12,.47),(.24,.72),(.32,.87),(.64,.24),(.82,.07))
    rim=g.shape('Compress',opening,(0,.29),(.22,.72),(.34,.93),(.56,.59),(.8,.19))
    cut=g.shape('CutPulp',opening,(0,.61),(.12,.64),(.34,.87),(.63,.21),(.91,.11))
    return cut,g.mix('Press',(burr,.83),(g.fine,.17)),rim

def coating(g,k,u,v):
    if k=='enamel':
        seat=g.mark('Platen',5,1,1,[(0,.61),(.82,.6),(.86,.46),(.88,.21),(.901,.76),
                    (.914,.66),(.936,.59),(.965,.84),(.989,.35),(1,.12)])
        ground=g.noise('PigmentCloud',u*.47,v*.57,5,-18)
        clump=g.shape('Voids',ground,(.15,.17),(.33,.68),(.65,.73),(.87,.84))
        return g.mix('Ivory',(seat,.41),(clump,.59)),seat,g.mix('Glaze',(seat,.58),(clump,.42))
    if k=='baryta':
        crystals=g.noise('Whiting',u*8,v*3,6,13,True)
        fog=g.noise('CoatingBath',1.3,3,5,-3)
        base=g.shape('Suspension',fog,(.13,.48),(.35,.57),(.58,.65),(.88,.72))
        cloud=g.mix('Deposit',(base,.76),(crystals,.24))
        level=g.shape('Gelatin',cloud,(.1,.15),(.33,.44),(.62,.54),(.87,.58))
        return cloud,level,g.mix('Surface',(crystals,.37),(base,.63))
    if k=='brush':
        lap=g.line('Overlap',u,0,4,wobble=.018,shape='tooth')
        bristles=g.noise('Dressing',u*18,2.7,5,3,True)
        furrow=g.shape('Crests',lap,(.14,.36),(.31,.46),(.71,.64),(.86,.79),(.96,.53))
        clay=g.pick('Clay',furrow,bristles,g.formation)
        return g.mix('BrushDraw',(clay,.68),(lap,.32)),clay,furrow
    if k=='trace':
        rest=splints(g,'Linen',u,v)
        filler=g.shape('Filling',rest,(0,.27),(.09,.43),(.42,.52),(.86,.66))
        size=g.noise('Starch',u*.05,v*.16,4,-6)
        return rest,g.mix('Calender',(filler,.73),(size,.27)),g.pick('Dressed',size,filler,rest)
    if k=='rouge':
        clumps=g.noise('Rouge',u*.62,v*.87,6,24)
        fur=g.noise('SkinNap',u*4,v*1.3,5,12,True)
        oxide=ink(g,'Charge',g.mix('AgainstNap',(clumps,.69),(fur,.31)),.27,.47)
        burnish=g.line('Pass',u*.13,0,11,wobble=.057,shape='rod')
        return oxide,g.pick('LaidPile',oxide,fur,burnish),g.mix('Swept',(burnish,.69),(g.grain,.31))
    # Two differently tilted cuts produce a grain with broken planar faces.
    # Its exposed height changes with the deposit on the backing.
    first=g.mark('Facet',5,u,v,[(0,.91),(.34,.74),(.77,.28),(.94,.12),(1,.03)],
                 (.07,.24),.74/u,18,True)
    second=g.mark('Cleavage',5,u*1.43,v*1.67,[(0,.71),(.58,.83),(.74,.43),(.91,.14),(1,.03)],
                  (.28,.6),.57/u,-24,True)
    edge=extreme(g,'Fracture',first,second,True)
    grit=g.pick('Grit',first,edge,g.formation)
    if k=='glassgrit':
        chip=ink(g,'Splinters',grit,.34,.47)
        glue=g.noise('Size',2.,6.,4,17)
        body=g.pick('Embedded',grit,second,glue)
        return g.mix('Glass',(body,.69),(chip,.31)),body,chip
    if k=='emery':
        plain=splints(g,'Backing',u,v)
        attach=g.mix('Adhesive',(plain,.64),(g.formation,.36))
        points=extreme(g,'Abrasive',grit,second)
        raised=g.mix('Tooth',(attach,.34),(points,.66))
        return g.pick('Emery',points,edge,attach),raised,ink(g,'Splits',grit,.52,.65)
    raise ValueError(k)

def straw(g,k,u,v):
    if k=='bonnet':
        # The direction reverses on the join between sewn lengths.
        right=g.line('RightRibbon',u,0,37,wobble=.003,shape='rod')
        left=g.line('LeftRibbon',u,0,-37,wobble=.003,shape='rod')
        side=g.mark('Join',0,1,v,[(0,.03),(.43,.06),(.47,.93),(.965,.96),(1,.03)])
        plait=g.pick('Straw',right,left,side)
        stitch=g.mark('Lock',4,u*2,v,[(0,.89),(.26,.88),(.48,.21),(.59,.03),(1,.03)],
                      (0,.5),.002)
        line=cord(g,'JoinThread',0,v,.103,shift=(0,.5))
        lay=g.mix('Seam',(stitch,.37),(line,.63))
        turn=g.pick('Face',plait,lay,lay)
        hair=g.noise('SilicaRibs',u*5,5,4,37,True)
        light=g.pick('Split',hair,g.fine,side)
        return turn,g.mix('Rolled',(turn,.65),(plait,.35)),light
    if k=='sunburst':
        angle=angular(g,'Veneer',1,1,u//2,
                      [(0,.08),(.03,.39),(.46,.52),(.49,.15),(.53,.86),(.95,.73)])
        heart=g.mark('Hub',4,1,1,[(0,.26),(.11,.67),(.138,.81),(.15,.09),(.165,.83),
                    (.178,.25),(.21,.77),(.235,.11),(.79,.09),(.815,.82),(.845,.25),
                    (.879,.78),(.91,.11),(.949,.39),(.97,.82),(1,.865)])
        cuts=angular(g,'Spokes',1,1,u,[(0,.05),(.056,.63),(.71,.59),(.964,.73)])
        fibres=angular(g,'RadialSplit',1,1,u*5,[(0,.14),(.19,.57),(.76,.83)])
        box=g.mark('Band',5,1,1,[(0,.12),(.88,.13),(.91,.79),(.937,.34),(.972,.69),(1,.09)])
        rays=g.mix('Figures',(angle,.71),(fibres,.29))
        pattern=g.pick('Inlaid',heart,rays,heart)
        return extreme(g,'Border',box,pattern),g.mix('Pressed',(cuts,.53),(heart,.34),(box,.13)),rays
    if k=='skep':
        coil=g.line('Coil',0,v,wobble=.008,shape='rod')
        layers=g.noise('Splits',u*.73,v*9,4,4,True)
        lip=g.line('BentEnds',0,v*9,3,wobble=.017,shape='double')
        binder=cord(g,'Bramble',u,0,.108,turn=11)
        split=g.line('Bark',u*4,0,11,wobble=.002,shape='double')
        band=g.mix('Tie',(binder,.74),(split,.26))
        straw=g.mix('Bundle',(coil,.47),(lip,.18),(layers,.35))
        high=g.mix('Wrap',(coil,.6),(band,.4))
        return g.pick('Binding',band,straw,binder),g.pick('Hold',high,straw,binder),layers
    if k=='jacket':
        rush=g.line('Rush',u,0,-2,wobble=.009,shape='rod')
        node=g.mark('Nodes',0,u/2,v*1.7,
            [(0,.14),(.34,.18),(.42,.66),(.448,.23),(.47,.78),(.512,.18),(1,.14)],
            (.28,.09),.036,-3)
        stems=g.mix('Stems',(rush,.8),(node,.2))
        tie1=cord(g,'Lashing',0,v,.036,shift=(0,.047))
        tie2=cord(g,'Turn',0,v,.036,shift=(0,-.045))
        pair=extreme(g,'Bind',tie1,tie2)
        twist=g.line('Twist',u*2,0,34,wobble=.002,shape='tooth')
        lace=g.mix('Twine',(twist,.34),(pair,.66))
        sink=g.line('Pinch',0,v,wobble=.001,shape='rod')
        compressed=g.shape('Nip',sink,(0,.87),(.73,.73),(.89,.34),(.96,.27))
        hold=intersection(g,'Compression',compressed,stems)
        return g.pick('Knot',lace,stems,pair),extreme(g,'Rope',hold,lace),rush
    if k=='cane':
        # Six-way seat. A slanting strand advances one period in V per U.
        end=extreme(g,'PairVertical',cord(g,'Lead',u,0,.068,shift=(.084,0)),
                    cord(g,'Trail',u,0,.068,shift=(-.084,0)))
        pick=extreme(g,'PairLateral',cord(g,'Top',0,v,.068,shift=(0,.084)),
                     cord(g,'Bottom',0,v,.068,shift=(0,-.084)))
        # One cell of transverse advance per cell of vertical rise.
        # A diagonal through each open square's midpoint would bisect it.
        # Register to opposite corners instead, independent of frame pivot.
        cursor=g.mark('Course',0,1,1,[(0,0),(.5,.5),(1,1)])
        c.setAttr(g.n+'Course.interpolation',1)
        ascending=cord(g,'Riser',u,0,.094)
        descending=cord(g,'Faller',u,0,.094)
        connect(g.mix('Advance',(cursor,v)),g.n+'RiserSpacing.offsetU')
        connect(g.mix('Retreat',(cursor,-v)),g.n+'FallerSpacing.offsetU')
        brace=extreme(g,'Diamond',ascending,descending)
        ground=extreme(g,'Splints',end,pick)
        g.cover=extreme(g,'SixWays',ground,brace)
        crosses=g.draft('Stagger','11',u,v)
        ridge=g.pick('High',end,pick,crosses)
        over=g.mix('Over',(ground,.73),(ridge,.27))
        level=g.mix('Level',(brace,.67),(ground,.33))
        strips=g.pick('Rind',brace,over,brace)
        return strips,extreme(g,'Rises',over,level),g.mix('Shine',(strips,.62),(g.fine,.38))
    if k=='flute':
        folds=g.mark('Rollers',1,u,1,[(0,.037),(.112,.096),(.26,.52),(.4,.889),
                                    (.47,.915),(.59,.88),(.76,.49),(.94,.06),(1,.037)])
        crease=g.shape('Pressure',folds,(0,.85),(.14,.44),(.5,.22),(.79,.36),(.86,.87))
        shoulder=g.mix('Crest',(folds,.51),(crease,.17),(g.fine,.32))
        return shoulder,folds,crease
    raise ValueError(k)

def tooled(g,k,u,v):
    if k=='ledger':
        # One pen bar rules the baselines, the other the double gutter and sums.
        rule=g.mark('Baselines',0,1,v,[(0,.02),(.455,.03),(.488,.96),(.512,.92),(.55,.03),(1,.02)])
        stops=[(0,.03)]
        for x in (.114,.128,.686,.795,.899,.96):
            stops.extend([(x-.003,.03),(x-.001,.95),(x+.001,.95),(x+.003,.03)])
        columns=g.mark('RulingPens',1,1,1,stops+[(1,.03)])
        block=g.mark('Chase',5,1,1,[(0,.99),(.933,.985),(.937,.02),(1,.02)])
        sheet=g.shape('Ivory',g.formation,(.12,.55),(.41,.79),(.82,.86))
        blue=g.shape('Blue',rule,(0,.81),(.38,.43),(.69,.13),(.83,.027))
        red=g.shape('Red',columns,(0,.76),(.29,.53),(.53,.31),(.9,.256))
        draw=g.pick('DoubleEntry',red,blue,columns)
        tip=intersection(g,'Nib',block,extreme(g,'Ruling',columns,rule))
        return g.pick('WritingTable',draw,sheet,block),g.mix('Film',(tip,.28),(g.fine,.72)),tip
    if k=='valentine':
        scallop=g.mark('Petals',4,u,v,[(0,.02),(.29,.065),(.352,.65),(.395,.87),(.43,.12),
                         (.58,.11),(.627,.73),(.695,.87),(.74,.73),(.795,.036),(1,.04)])
        lobe=angular(g,'Engraving',u,v,10,[(0,.02),(.25,.49),(.5,.95),(.82,.42)])
        shadow=arch(g,'VeinStop',u,v,.676,.85)
        ribs=intersection(g,'Veins',lobe,shadow)
        band=cord(g,'Tape',0,v,.128)
        ribbon=cord(g,'Border',0,v,.117,shift=(0,.5))
        cordage=extreme(g,'Banding',band,ribbon)
        stitch=g.mark('Eyelets',4,u*4,v,[(0,.938),(.144,.92),(.202,.03),(.951,.02)],(0,.5))
        bridges=extreme(g,'Links',cordage,cord(g,'Tie',u,0,.057))
        face=extreme(g,'Scallops',ribs,scallop)
        die=extreme(g,'Cut',bridges,face)
        g.cover=g.shape('PunchOut',die,
                        (.055,.05),(.24,.07),(.34,.79),(.88,.98))
        # Remove the eye centre even when the border would otherwise cross it.
        g.cover=intersection(g,'CutOut',g.cover,g.shape('Hole',stitch,(0,.99),(.34,.92),(.59,.04),(.94,.02)))
        return g.mix('PetalFace',(die,.64),(g.fine,.36)),die,ribs
    if k in ('brocade','relief'):
        # Run the cutting wheel up a curved stem. The two sides diverge
        # from the same vertical band into a fork with a tapered tip.
        axis=cord(g,'Midrib',u,0,.035)
        stem=g.mark('Line',1,u,1,[(0,.074),(.433,.09),(.45,.92),(.461,.16),
                    (.485,.07),(.52,.063),(.537,.18),(.55,.91),(.56,.09),(1,.074)])
        growth=g.mark('Rise',0,1,3*v,[(0,.029),(.18,.062),(.37,.153),(.46,.251),
                       (.638,.343),(.857,.369),(.954,.358),(1,.029)])
        reach=g.mark('Taper',0,1,3*v,[(0,.12),(.093,.79),(.24,.94),(.56,.98),
                       (.728,.81),(.819,.43),(.875,.038),(1,.022)])
        leaves=[]
        for label,sign in [('Dawn',1.),('Dusk',-1.)]:
            blade=cord(g,label,u,0,.093)
            connect(g.mix(label+'Arc',(growth,sign)),g.n+label+'Spacing.offsetU')
            leaves.append(blade)
        plume=extreme(g,'Plume',*leaves)
        gate=intersection(g,'Fork',plume,reach)
        foliage=extreme(g,'Leaves',gate,extreme(g,'Stalk',axis,stem))
        bead=cord(g,'Division',0,v,.022,shift=(0,.5))
        if k=='brocade':
            sprig=g.mark('Cluster',4,u*2,v*2,[(0,.93),(.12,.91),(.14,.24),(.185,.98),(.27,.02),(1,.02)])
            medallion=extreme(g,'Dots',sprig,foliage)
            stamp=extreme(g,'Heel',medallion,bead)
            foiled=ink(g,'Gold',stamp,.24,.54)
            print_depth=g.shape('Dent',stamp,(0,.76),(.28,.55),(.51,.19),(.8,.105))
            return foiled,print_depth,g.mix('LeafPolish',(stamp,.78),(g.fine,.22))
        cloth=splints(g,'SailCloth',u*44,v*46)
        punch=g.mark('Pearling',4,u*8,v*9,[(0,.12),(.18,.34),(.33,.81),(.42,.63),(.68,.25),(1,.21)],
                     stagger=True)
        ground=g.mix('Chased',(cloth,.32),(punch,.68))
        raised=extreme(g,'Moulding',foliage,bead)
        pressed=g.mix('PressedFace',(raised,.77),(ground,.23))
        tip=ink(g,'Gild',raised,.63,.85)
        return g.mix('Gilt',(tip,.43),(pressed,.57)),pressed,g.pick('Varnish',tip,ground,foliage)
    if k=='feather':
        # Two opposed combs shift wet paste in alternating bands.
        waves=[]
        # Maya constrains vWave to non-negative values. Half a U cycle
        # reverses the sine wave without changing the vertical colour ramp.
        for label,phase in [('Out',0.),('Back',.5)]:
            waves.append(g.mark('Tooth'+label,0,u,v,
                   [(0,.94),(.164,.7),(.272,.24),(.61,.07),(.762,.18),(.848,.66),(.915,.31),(1,.94)],
                   shift=(phase,0.)))
            c.setAttr(g.n+'Tooth'+label+'.vWave',.394)
        change=g.mark('Return',1,u,1,[(0,.15),(.06,.97),(.45,.96),(.496,.6),(.552,.035),(.942,.03),(1,.15)])
        rake=g.pick('Trail',waves[0],waves[1],change)
        pool=g.noise('Size',2.7,3.6,5,-7)
        lip=g.shape('CarriedPaste',rake,(.06,.17),(.32,.61),(.76,.96),(.91,.66))
        return g.mix('Charge',(rake,.78),(pool,.22)),lip,g.pick('Drying',pool,lip,change)
    if k=='mount':
        fence=g.mark('BlindRules',5,1,1,[(0,.64),(.788,.63),(.809,.73),(.822,.131),(.834,.61),
                       (.855,.4),(.876,.76),(.889,.13),(.903,.57),(.927,.42),(.948,.52),
                       (.975,.76),(.999,.04)])
        bevel=g.shape('Bevel',fence,(.04,.09),(.14,.38),(.49,.51),(.66,.31),(.719,.84))
        cut=g.mark('CutEdge',5,1,1,[(0,.06),(.957,.071),(.974,.85),(1,.21)])
        return extreme(g,'Laminate',bevel,cut),fence,g.mix('Pressure',(bevel,.67),(g.formation,.33))
    if k=='fan':
        crease=g.mark('Pleats',1,u,1,[(0,.07),(.025,.133),(.477,.9),(.5,.95),(.523,.914),(.974,.13),(1,.07)])
        c.setAttr(g.n+'Pleats.interpolation',1)
        bands=g.mark('Guards',0,1,1,[(0,.82),(.04,.24),(.084,.26),(.093,.96),(.113,.38),
                     (.155,.33),(.174,.8),(.193,.09),(.801,.17),(.83,.81),(.867,.27),
                     (.911,.82),(.947,.66),(.985,.87),(1,.12)])
        flank=arch(g,'Roundels',u//2,v,.53,.71)
        moon=arch(g,'CutBack',u//2,v,.48,.59,(.097,.07))
        void=g.shape('Spare',moon,(.035,.97),(.3,.87),(.6,.02),(.98,.02))
        crescent=intersection(g,'Moons',flank,void)
        paint=extreme(g,'Hand',crescent,bands)
        return paint,crease,g.mix('Rubbed',(crease,.6),(paint,.4))
    raise ValueError(k)

def build(g,k):
    if k in ('lift','tape','pierced','stencil'):
        return punched(g,k,g.u,g.v)
    if k in ('enamel','baryta','brush','trace','glassgrit','emery','rouge'):
        return coating(g,k,g.u,g.v)
    if k in ('bonnet','sunburst','skep','jacket','cane','flute'):
        return straw(g,k,g.u,g.v)
    return tooled(g,k,g.u,g.v)
