"""Hand, cylinder and press work. Pigment and substrate take different paths."""

def paper(g,k,x,y,a):
    felt=g.noise('FeltSideBand',x*.48,y*.75,5,a-29,True)
    web=g.noise('Stuff',x*1.1,y*.46,5,a+46)
    flock=g.pick('StockFibre',felt,web,g.formation)
    if k=='laid':
        chain=g.line('ChainWire',x,0,wobble=.0016,shape='double')
        laid=g.line('LaidWire',0,y,wobble=.0013,shape='fine')
        impression=g.mix('Drainage',(laid,.44),(chain,.31),(flock,.25))
        pulp=g.shape('ThinOverWire',impression,(.03,.9),(.32,.66),(.59,.3),(.85,.12))
        return g.mix('Sheet',(pulp,.62),(web,.38)),pulp,laid
    if k=='wove':
        wire=g.line('Wire',x,0,wobble=.0018,shape='rod')
        mesh=g.line('Cloth',0,y,wobble=.002,shape='rod')
        grade=g.pick('WireCloth',wire,mesh,g.draft('Mould','11',x+1,y))
        return flock,g.mix('WovenMark',(grade,.44),(flock,.56)),grade
    if k in ('wrapper','news','straw'):
        chips=g.noise('WoodySplints',x*1.54,y*.68,5,a+11,True)
        shives=g.shape('Shives',chips,(.07,.68),(.31,.63),(.42,.26),(.57,.06))
        draw=g.noise('Drawing',x*.95,y*.11,5,a)
        if k=='wrapper':
            return g.mix('Kraft',(draw,.39),(flock,.61)),g.pick('WireSide',draw,web,g.formation),shives
        if k=='news':
            lint=g.mix('PulpSpecks',(shives,.57),(flock,.43))
            return lint,g.mix('Press',(draw,.36),(web,.47),(felt,.17)),lint
        stalk=g.ring('CutStraw',x,y,(.12,.26),.37/y,a+15,True,'seed')
        return g.pick('StrawColour',shives,web,stalk),g.mix('Board',(stalk,.52),(shives,.48)),web
    if k=='tissue':
        thin=g.noise('WebDensity',3.4,4.7,6,a)
        webbed=g.pick('OpenSheet',web,thin,flock)
        return thin,webbed,web
    if k in ('sized','oiled','india','albumen','salt','blue'):
        brush=g.line('Wash',x,0,a,wobble=.09/x,shape='tooth')
        liquid=g.noise('Viscosity',x*.32,y*.14,5,a)
        flat=g.mix('SizingBed',(liquid,.39),(flock,.37),(brush,.24))
        if k=='blue':
            edge=g.mark('Border',1,1,1,[(0,.94),(.06,.89),(.088,.32),(.098,.09),(.15,.37),(1,.47)],wobble=.009)
            return g.pick('CoatingEdge',edge,liquid,flat),flock,liquid
        if k=='salt':
            black=g.noise('PaperSilver',x*4.9,y*3.6,4,0,True)
            return g.mix('ImageTone',(black,.36),(felt,.21),(web,.43)),flock,black
        if k=='albumen':
            pool=g.shape('Flow',liquid,(.16,.11),(.32,.34),(.53,.54),(.76,.71))
            return g.mix('Albumen',(flock,.46),(pool,.54)),g.pick('FloatLayer',pool,web,liquid),pool
        if k=='oiled':
            return g.pick('Transparency',liquid,web,brush),flat,brush
        if k=='india':
            filler=g.noise('FineFill',3.4*x,3.2*y,4,a+27,True)
            return web,g.mix('Filler',(filler,.68),(flock,.32)),flat
        return web,g.mix('Closing',(web,.49),(flat,.51)),liquid
    if k in ('watercolour','blotter','ragcard'):
        tooth=g.shape('FeltPits',felt,(.04,.12),(.18,.29),(.31,.72),(.51,.94))
        fibres=g.noise('RaisedRag',1.8*x,y*.73,5,a+35)
        if k=='ragcard':
            return g.mix('Cotton',(flock,.49),(fibres,.51)),g.pick('Platen',fibres,web,tooth),flock
        if k=='watercolour':
            return flock,g.mix('ColdPress',(tooth,.57),(fibres,.23),(web,.2)),tooth
        hole=g.shape('Absorption',flock,(.12,.07),(.31,.24),(.38,.78),(.63,.87))
        return g.mix('ColourWeb',(web,.61),(fibres,.39)),g.pick('Voids',tooth,hole,web),fibres
    if k=='mill':
        knot=g.ring('RopeKnots',x,y,(.31,.4),.03,a,True,'seed')
        return g.pick('CutRope',knot,flock,felt),g.mix('Roll',(flock,.67),(knot,.33)),felt
    if k=='pasteboard':
        lap=g.line('PaperEdge',0,2,a,wobble=.007,shape='tooth')
        bead=g.noise('PasteBody',2.6,6.2,5,a)
        return flock,g.mix('Overlap',(lap,.43),(bead,.21),(web,.36)),bead
    if k in ('japan','mould'):
        spatula=g.line('MouldEdge',0,y*.56,a,wobble=.019,shape='rod')
        pulp=g.mix('PulpLumps',(flock,.34),(spatula,.31),(g.grain,.35))
        if k=='japan':
            leaf=g.shape('ShellDust',web,(.08,.16),(.49,.18),(.641,.31),(.689,.88),(.95,.98))
            return leaf,g.mix('FlatFinish',(pulp,.29),(g.formation,.71)),leaf
        return g.pick('Pulled',flock,web,spatula),pulp,spatula
    raise ValueError(k)

def build(g,k):
    x,y,a=g.p['formation']
    if k in ('book','blocked','headband'):
        warp=g.line('Ends',x,0,shape='rod')
        weft=g.line('Pick',0,y,shape='rod')
        crossing=g.pick('Top',warp,weft,g.draft('Draft','11',x,y))
        if k=='book':
            return crossing,g.mix('Starch',(crossing,.6),(g.grain,.4)),warp
        if k=='blocked':
            border=g.line('Frieze',x,y,shape='wick')
            gold=g.ring('HotTool',x,y,stagger=False,pattern='eye')
            tool=g.mix('Gold',(gold,.63),(border,.37))
            foil=g.shape('FoilImpression',tool,(.14,.06),(.39,.14),(.46,.87),(.82,.98))
            cut=g.shape('ToolCut',tool,(.05,.76),(.34,.61),(.51,.17),(.72,.06))
            return foil,g.pick('Emboss',cut,crossing,foil),foil
        knot=g.ring('HeadKnot',x*.5,y,(0,.16),stagger=False,pattern='hollow')
        tieoff=g.line('Band',x/2,0,shape='tooth')
        return g.pick('Silks',tieoff,weft,warp),g.mix('Spine',(knot,.43),(crossing,.57)),warp
    if k in ('edge','sprinkled'):
        leaves=g.line('Stack',0,y,0,wobble=.035/y,shape='tooth')
        relief=g.mix('LeafEdges',(leaves,.68),(g.grain,.32))
        if k=='edge':
            overlaps=g.line('LeafJoints',x,0,a,wobble=.002,shape='fine')
            return g.mix('Bole',(relief,.68),(overlaps,.32)),relief,overlaps
        brush=g.noise('Flick',x,x*.86,5,a,True)
        spots=g.shape('Droplets',brush,(.11,.82),(.33,.67),(.41,.11),(.73,.08))
        return spots,relief,brush
    if k=='marble':
        # A first rake carries the bath sideways. The finer comb draws
        # its opposed scalloped trails down the length of the trough.
        from courses import connect
        bed=g.noise('Carrageen',.73,1.1,5,a)
        motion=g.mark('Bath',0,1,y,
           [(0,.16),(.085,.19),(.137,.49),(.208,.91),(.321,.81),(.502,.38),
            (.637,.29),(.692,.88),(.77,.47),(.885,.13),(1,.16)])
        tooth=g.mark('Nonpareil',1,x,1,
           [(0,.913),(.018,.82),(.068,.478),(.169,.278),(.327,.173),(.479,.14),
            (.648,.164),(.817,.23),(.941,.485),(.985,.853),(1,.913)],wobble=.0015)
        draw=g.mix('TrailingComb',(tooth,.54),(bed,.31),(motion,.15))
        table=g.mark('Trough',0,1,y*2,
          [(0,.13),(.057,.31),(.15,.49),(.225,.87),(.271,.82),(.307,.34),
           (.39,.74),(.43,.88),(.445,.2),(.633,.12),(.734,.59),(.798,.63),
           (.875,.26),(.932,.42),(1,.13)])
        connect(draw,g.n+'TroughSpacing.offsetV')
        pigment=g.shape('Gall',table,(.06,.06),(.18,.14),(.34,.28),(.49,.62),
                       (.64,.78),(.795,.91),(.82,.51),(.88,.36))
        stain=g.mix('FloatingColour',(pigment,.79),(motion,.09),(bed,.12))
        return stain,g.mix('Transfer',(g.fine,.61),(g.grain,.28),(table,.11)),bed
    if k in ('drag','stormont'):
        # Repeated fine and coarse combs cut through broad trough colours.
        tank=g.noise('FloatingPools',.83,1.42,6,a,True)
        dye=g.shape('NestedColours',tank,(.07,.09),(.17,.76),(.21,.85),(.31,.18),(.4,.53),(.49,.89),(.64,.47))
        rake=g.line('Comb',x,0,a,wobble=.0026,shape='tooth')
        if k=='stormont':
            foam=g.noise('Dispersant',x*7.3,y*7.8,5,a+27,True)
            bubble=g.shape('ClearSpots',foam,(.08,.08),(.33,.12),(.41,.93),(.62,.98))
            return g.pick('Spatter',bubble,dye,g.formation),g.grain,bubble
        current=g.mark('Current',0,1,1,[(0,.04),(.5,.51),(1,.94)])
        spine=g.line('Pull',x*.5,0,a,wobble=.0021,shape='rod')
        reverse=g.line('ReturnComb',0,y,-a,wobble=.0023,shape='double')
        trail=g.mix('Feather',(current,.52),(spine,.119),(rake,.046),(tank,.29),(reverse,.025))
        bands=[(0.,.14)]
        for j in range(9):
            bands.extend([((j+.22)/9,.37),((j+.42)/9,.43),((j+.5)/9,.94),
                          ((j+.61)/9,.58),((j+.85)/9,.77),((j+1)/9,.14)])
        streak=g.shape('RakeColours',trail,*bands)
        return g.pick('Bistre',spine,streak,rake),trail,reverse
    if k in ('litho','pen','type'):
        web=g.noise('InkWeb',x*2.3,y*1.64,6,a,True)
        if k=='pen':
            stroke=g.line('Nib',x,0,a,wobble=.007,shape='double')
            flow=g.mix('Feathering',(stroke,.72),(web,.28))
        elif k=='type':
            rule=g.mark('Rule',5,x,y,[(0,.98),(.18,.94),(.22,.11),(.45,.09),(.49,.94),
                                       (.56,.89),(.63,.09),(.76,.03),(.81,.94),(.87,.87),(.95,.06)])
            dot=g.ring('Punch',x,y,(.5,.5),0.,0,False,'eye')
            block=g.pick('Device',dot,rule,dot)
            flow=g.mix('Squeeze',(block,.84),(g.grain,.16))
        else:
            chalk=g.noise('Crayon',x*.23,y*1.18,4,a+32,True)
            flow=g.pick('Litho',web,chalk,g.formation)
        black=g.shape('InkDensity',flow,(.05,.91),(.18,.82),(.29,.28),(.46,.15),(.81,.08))
        if k=='type':
            return black,g.mix('TypePress',(black,.65),(web,.35)),flow
        return black,g.mix('Surface',(web,.67),(flow,.33)),flow
    if k=='seal':
        border=g.ring('WaxBead',1,1,stagger=False,pattern='spiral',wobble=.003)
        monogram=g.ring('Cut',4,4,(.1,.04),.001,27,False,'eye')
        tool=g.ring('Stamp',1,1,stagger=False,wobble=.007)
        stamp=g.pick('Imprint',monogram,border,tool)
        return g.mix('SealDye',(border,.56),(tool,.44)),stamp,tool
    if k in ('starch','hideglue','isinglass','gum','gelatin'):
        stroke=g.line('Application',x,0,a,wobble=.02,shape='rod' if k=='starch' else 'wick')
        spread=g.noise('WetEdge',x*.47,y*.21,6,a+13)
        beads=g.ring('Meniscus',x,y,(.36,.19),.31/x,a,True,'scallop')
        body=g.pick('WetFilm',stroke,spread,beads)
        if k=='starch':
            swell=g.noise('Granules',x*9,y*11,5,a,True)
            return swell,g.mix('Paste',(swell,.36),(body,.64)),stroke
        if k=='hideglue':
            rim=g.shape('Contraction',beads,(.09,.16),(.39,.36),(.62,.92),(.84,.94))
            return body,g.pick('Gel',rim,stroke,spread),rim
        if k=='isinglass':
            strands=g.noise('ClearFibre',x*1.6,y*.32,5,a)
            return spread,g.mix('Trace',(strands,.61),(body,.39)),strands
        if k=='gum':
            return g.mix('Wash',(beads,.12),(spread,.64),(stroke,.24)),g.mix('BrushRidges',(stroke,.34),(spread,.55),(beads,.11)),spread
        silver=g.noise('SilverGrains',x*5.2,y*5.2,4,a,True)
        return g.mix('Emulsion',(silver,.32),(spread,.68)),g.pick('FlowCoat',body,g.fine,silver),silver
    return paper(g,k,x,y,a)
