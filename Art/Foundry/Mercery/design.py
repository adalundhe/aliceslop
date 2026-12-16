"""Editable Maya texture tools. Native graphs at every stage.
All dimensions apply to an unwrapped face. No pixels are supplied here.
"""
from courses import c, utility, connect, colour, pigment, blend, linear
from loom import ramp, tie, repeat
import math, zlib

# Local density and shape of the final detail. Frequency is per centimetre,
# subject to a limit for resolvability in a single 2K reading. The second band
# models the surrounding material, so a pore or fibre has a host.
details = {
    'tufts':(31,8), 'paper':(23,51), 'cork':(17,22), 'woven':(27,35),
    'foil':(32,46), 'braid':(45,24), 'hide':(55,49), 'vellum':(39,31),
    'nap':(76,14), 'hair':(115,12), 'barb':(50,86), 'pulp':(34,59),
    'card':(26,41), 'wax':(26,31), 'resin':(17,32), 'ink':(91,60),
    'husk':(57,18), 'cell':(40,33), 'flour':(100,113), 'stem':(27,6),
    'scale':(22,26), 'nacre':(17,53), 'leaf':(26,39), 'seed':(53,29),
}

class Work:
    def __init__(self,name,p):
        self.n=name
        self.p=p
        self.u,self.v,self.angle=p['formation']
        self.w,self.h,_=p['chartCm']
        self.repeat=p['repeat']=='paired placements'
        self.seed=(zlib.crc32(name.encode())%997)/97.
        self.cover=None
        self.register=set()
        self.d=p['detail']
        self.bovine={'sole':1.,'calf':1.21,'kip':1.08}.get(p['technique']) if self.d=='hide' else None
        if self.bovine:
            self.formation=self.continuous('Formation',self.w*.97,self.h*1.05,4)
            self.grain=self.continuous('Striation',self.u*2.64,self.v*2.91,3)
            self.fine=self.bovine_face()
        else:
            self.formation=self.noise('Formation',2.1,2.67,4)
            self.grain=self.noise('Striation',self.u*1.36,self.v*1.58,5,self.angle,True)
            self.fine=self.micro()

    def continuous(self,k,x,y,levels=2,density=0.,sharp=False):
        """Wrap a natural grain across this rectangular stock without mirroring.
        Four offset fields overlap in smooth windows near the far boundaries.
        Each far field subtracts the exact chart extent from its UV, including
        any fractional pitch. Manufactured edges stay in their own graph.
        """
        if not hasattr(self,'windows'):
            stops=[(0.,0.),(.58,0.),(.73,.16),(.85,.71),(.96,1.),(1.,1.)]
            self.windows=[self.mark('Overlap'+axis,index,1,1,stops)
                          for axis,index in [('U',1),('V',0)]]
        u,v=self.windows
        h=zlib.crc32((self.n+k).encode())
        a,b=(h&65535)/65536.,(h>>16)/65536.
        frequency=min(96.,x,y)
        rx,ry=x/frequency,y/frequency
        def sample(tag,i,j):
            name=self.name(k+tag)
            node=c.shadingNode('noise',asTexture=True,name=name)
            place=utility('place2dTexture',name+'Chart')
            c.setAttr(place+'.repeatUV',rx,ry,type='double2')
            c.setAttr(place+'.offset',a-i*rx,b-j*ry,type='double2')
            connect(place+'.outUV',node+'.uvCoord')
            connect(place+'.outUvFilterSize',node+'.uvFilterSize')
            for attr,value in [('noiseType',1 if density else 0),('frequency',frequency),
                               ('frequencyRatio',2.),('ratio',.411),('depthMax',levels),
                               ('inflection',sharp)]:
                c.setAttr(node+'.'+attr,value)
            if density:
                for attr,value in [('density',density),('sizeRand',.395),('spottyness',.308),
                                   ('randomness',.923),('falloff',1)]:
                    c.setAttr(node+'.'+attr,value)
            return node+'.outColorR'
        first=self.pick(k+'Low',sample('East',1,0),sample('',0,0),u)
        last=self.pick(k+'High',sample('Corner',1,1),sample('North',0,1),u)
        return self.pick(k+'Joined',last,first,v)

    def bovine_face(self):
        # The cattle SEM example gives a density scale. Calf and kip
        # factors are authored to separate their grain. A subdued monotonic
        # hollow remains at each follicle. A raised ring would suggest seeds.
        w,h=self.w,self.h
        pitch=math.sqrt(2262.)*self.bovine
        pore=self.continuous('FibreTips',w*pitch,h*pitch,1,.274)
        pocket=self.shape('Pore',pore,(0.,.565),(.14,.555),(.28,.535),(.49,.439),
                          (.68,.28),(.83,.15),(.999,.09))
        grain=self.continuous('Fibrils',w*52.,h*27.,3,sharp=True)
        tips=self.shape('TornEnds',grain,(0,.28),(.051,.39),(.127,.545),
                        (.26,.579),(.43,.598),(.69,.65),(.981,.69))
        # Small fibre ends and pores share a pressure field. The exposed
        # nap changes gradually, even away from a visible opening.
        fibres=self.mix('FibreLay',(tips,.68),(self.grain,.32))
        disturbed=self.pick('OpenFolds',fibres,tips,self.formation)
        return self.mix('NapBed',(pocket,.49),(disturbed,.51))

    def name(self,k):
        if k in self.register:
            raise ValueError('Repeated operation '+self.n+k)
        self.register.add(k)
        return self.n+k

    def mix(self,k,*pairs):
        return blend(self.name(k),pairs)

    def draft(self,k,pattern,ends,picks):
        # The loom helper starts square. Here each sheet gives two
        # independent counts. Register every crossing to both charts.
        pitch=repeat(pattern)
        n=self.name(k)
        cross=tie(n,pattern,pitch*max(1,round(ends/pitch)))
        c.setAttr(n+'ShuttleSpacing.repeatV',max(1,round(picks/pitch)))
        return cross

    def shape(self,k,src,*keys):
        if len(keys)<3:
            raise ValueError(k)
        return pigment(self.name(k),src,[(f,(a,)*3) for f,a in keys])+'R'

    def pick(self,k,first,second,mask):
        node=utility('blendColors',self.name(k))
        for src,inlet in ((first,'color1R'),(second,'color2R'),(mask,'blender')):
            connect(src,node+'.'+inlet)
        return node+'.outputR'

    def noise(self,k,x,y,octaves=4,turn=0,veins=False):
        name=self.name(k)
        self.seed+=.731
        if self.repeat:
            # Independently offset even pairs meet across the repeat.
            x,y=(max(2,2*round(a/2)) for a in (x,y))
        else:
            # The fractal node already emits multiple cycles over one unit.
            # Keep broad formations readable before adding actual fibre tips.
            factor=.27 if max(x,y)<62 else .42
            x,y=x*factor,y*factor
        src=colour(name,x,y/x,self.seed,octaves,veins)
        if not self.repeat:
            c.setAttr(name+'.frequencyRatio',1.93)
            c.setAttr(name+'.ratio',.33 if veins else .43)
        place=name+'Chart'
        if self.repeat:
            for axis in 'UV':
                c.setAttr(place+'.mirror'+axis,True)
        elif turn:
            c.setAttr(place+'.rotateFrame',turn)
        return src

    def mark(self,k,kind,a,b,points,shift=(0.,0.),wobble=0.,turn=0.,stagger=False):
        name=self.name(k)
        if self.repeat:
            a,b=max(1,round(a)),max(1,round(b))
            if stagger and b%2:
                b+=1
        src=ramp(name,kind,(a,b),points,False,0 if self.repeat else wobble)+'R'
        uv=name+'Spacing'
        c.setAttr(uv+'.offset',*shift,type='double2')
        if stagger:
            c.setAttr(uv+'.stagger',True)
        if turn and not self.repeat:
            c.setAttr(uv+'.rotateFrame',turn)
        return src

    def ring(self,k,x,y,shift=(0.,0.),wobble=.015,turn=0.,stagger=True,pattern='round'):
        points={
          'round':[(0,.93),(.13,.88),(.29,.62),(.39,.26),(.46,.062),(.99,.062)],
          'hollow':[(0,.09),(.18,.22),(.26,.88),(.31,.94),(.39,.16),(.44,.05),(.99,.05)],
          'pit':[(0,.04),(.083,.081),(.165,.81),(.223,.86),(.284,.48),(.99,.48)],
          'seed':[(0,.95),(.31,.91),(.58,.76),(.77,.58),(.91,.38),(.986,.065),(.999,.065)],
          'eye':[(0,.24),(.075,.91),(.16,.79),(.21,.51),(.28,.82),(.4,.05),(.99,.05)],
          'scallop':[(0,.12),(.41,.63),(.755,.83),(.788,.22),(.862,.07),(.99,.07)],
          'spiral':[(0,.94),(.105,.32),(.14,.87),(.21,.46),(.34,.89),(.374,.08),(.425,.75),(.49,.18),(.99,.18)]
        }[pattern]
        # Keep the repeat ornaments at their original register. Full-width
        # kernels occupy the larger cell in the market stock.
        if self.repeat and pattern=='seed':
            points=[(0,.95),(.22,.81),(.35,.72),(.43,.41),(.49,.065),(.99,.065)]
        if self.repeat and pattern=='scallop':
            points=[(0,.12),(.21,.63),(.39,.83),(.416,.22),(.48,.07),(.99,.07)]
        return self.mark(k,4,x,y,points,shift,wobble,turn,stagger)

    def line(self,k,x,y,turn=0.,shift=(0.,0.),wobble=.009,shape='fine'):
        points={
          'fine':[(0,.04),(.37,.07),(.45,.46),(.49,.98),(.53,.51),(.59,.09),(1,.04)],
          'rod':[(0,.045),(.13,.3),(.31,.8),(.48,.92),(.69,.71),(.88,.37),(1,.045)],
          'tooth':[(0,.064),(.05,.18),(.38,.38),(.77,.82),(.91,.96),(.977,.12),(1,.064)],
          'double':[(0,.05),(.1,.08),(.29,.92),(.44,.44),(.5,.23),(.58,.66),(.76,.9),(.92,.07),(1,.05)],
          'wick':[(0,.06),(.33,.14),(.382,.43),(.45,.13),(.51,.95),(.57,.27),(.633,.69),(.73,.2),(1,.06)]
        }[shape]
        direction=1 if x and not y else 0 if y and not x else 2
        return self.mark(k,direction,x or 1,y or 1,points,shift,wobble,turn)

    def micro(self):
        dx,dy=details[self.d]
        a,b=(max(10,min(318,round(t))) for t in (dx*self.w,dy*self.h))
        d=self.d
        fine=self.noise('FibreTips',a,b,4,self.angle,True)
        if d in ('hair','nap','barb','tufts','husk','stem'):
            along=d!='barb'
            fibre=self.line('GuardHair',a if along else 0,0 if along else b,
                            self.angle+3,wobble=.0013,shape='wick')
            lower=self.noise('Undercoat',a*.72,b*1.62,4,self.angle-13)
            return self.pick('CombDirection',self.mix('Points',(fibre,.57),(fine,.43)),lower,self.formation)
        if d in ('paper','card','pulp','vellum','ink'):
            across=self.noise('FeltSide',a*.68,b*.33,4,self.angle+63)
            knot=self.shape('FibreEnds',across,(.22,.04),(.48,.39),(.56,.84),(.72,.96))
            return self.mix('ShortFibre',(fine,.51),(knot,.32),(self.grain,.17))
        if d in ('hide','scale','nacre','seed','leaf','cell'):
            pores=self.ring('Punctures',a,b,(.2,.39),.00082,self.angle,True,'pit')
            return self.pick('PoreDensity',pores,fine,self.formation)
        if d in ('woven','braid'):
            flow=self.line('LoomEnd',a,0,wobble=.0012,shape='double')
            cross=self.line('LoomPick',0,b,wobble=.0013,shape='wick')
            draft=self.draft('Twill','22',a,b)
            return self.mix('Thread',(self.pick('Float',flow,cross,draft),.65),(fine,.35))
        chips=self.noise('CrushedDust',a*.33,b*.41,5,self.angle+32,True)
        cut=self.shape('MineralEdges',chips,(.089,.04),(.27,.16),(.34,.81),(.67,.92))
        return self.pick('Fines',cut,fine,self.grain)

    def finish(self,paint,relief,polish):
        # The tooth of the ground survives the tool. Do not tie gloss to
        # pigment, e.g. the darkened underside of a rib can still be burnished.
        p=self.p
        dye=self.mix('Impression',(paint,.70),(self.formation,.14),(self.grain,.10),(self.fine,.06))
        z=self.mix('Contact',(relief,.66),(self.grain,.14),(self.fine,.17),(self.formation,.03))
        gloss=self.mix('Sizing',(polish,.56),(self.fine,.23),(self.formation,.13),(self.grain,.08))
        pigment(self.name('Pigment'),dye,list(zip((.1,.33,.59,.84),map(linear,p['palette']))))
        low,high=p['roughRange']
        mid=.5*(low+high)
        pigment(self.name('Scatter'),gloss,[(.085,(high,)*3),(.42,(mid,)*3),(.89,(low,)*3)])
        self.shape('Section',z,(.06,.03),(.27,.24),(.51,.62),(.92,.97))
        alpha=p['coverage']
        if alpha<1:
            f=self.cover or self.mix('Clarity',(self.formation,.54),(self.grain,.32),(relief,.14))
            if self.cover:
                self.shape('Opacity',f,(.045,.006),(.19,.02),(.34,.95),(.54,1.))
            else:
                self.shape('Opacity',f,(.05,.58*alpha),(.42,alpha),(.88,min(1.,alpha*1.31)))

def fitter(g,k,x,y):
    """Connected ornament in one repeat. Compose continuous fluted stems,
    counterturned leaves and turned tooling in the unwrapped face."""
    def high(name,a,b,op=2):
        node=utility('condition',g.name(name))
        for src,t in ((a,'firstTerm'),(b,'secondTerm'),(a,'colorIfTrueR'),(b,'colorIfFalseR')):
            connect(src,node+'.'+t)
        c.setAttr(node+'.operation',op)
        return node+'.outColorR'

    def lobe(name,dx,dy,fat,centre):
        # Two tapered half-circles intersect in a pointed almond.
        first=g.ring(name+'L',x,y,(centre[0]+dx,centre[1]+dy),stagger=False,pattern='seed')
        second=g.ring(name+'R',x,y,(centre[0]-dx,centre[1]-dy),stagger=False,pattern='seed')
        result=high(name+'Overlap',first,second,4)
        return g.shape(name+'Edge',result,(.04,.03),(.18,.09),(.27,.75),(.39,.91),(.46,fat),(.9,.25))

    def borders():
        # Use even continuous cycles, preserving the phase at the repeat.
        roll=[(0,.91),(.081,.87),(.18,.711),(.25,.50),(.32,.289),(.419,.13),
              (.5,.09),(.581,.13),(.68,.289),(.75,.50),(.82,.711),(.919,.87),(1,.91)]
        h=g.mark('Arch',1,x,1,roll)
        v=g.mark('Crossing',0,1,y,roll)
        field=g.mix('Lattice',(h,.5),(v,.5))
        return g.shape('Ogee',field,(.03,.04),(.39,.04),(.417,.64),(.448,.071),(.47,.13),(.493,.92),
                       (.507,.92),(.53,.13),(.552,.071),(.583,.64),(.61,.04),(.98,.04))

    if k in ('floret','slip','tudor','ogee'):
        border=borders()
        centre=lobe('Crown',.145,0.,.6,(0.,-.127))
        left=lobe('Left',.09,.095,.29,(.102,-.013))
        right=lobe('Right',-.09,.095,.29,(-.102,-.013))
        leaves=high('Fleur',centre,high('LeafPair',left,right))
        seed=g.ring('Bud',x,y,(0,.19),stagger=False,pattern='eye')
        trefoil=high('Trefoil',leaves,seed)
        bud=g.ring('HalfDrop',x,y,(.5,.5),stagger=False,pattern='spiral' if k=='ogee' else 'scallop')
        arm=high('Frame',border,bud)
        raised=high('Relief',arm,trefoil)
        if k=='floret':
            size=g.shape('GlueBed',raised,(.03,.1),(.31,.135),(.41,.59),(.64,.74),(.86,.91))
            wool=g.mix('Velvet',(size,.71),(g.fine,.29))
            return wool,g.pick('CutNap',wool,size,trefoil),g.fine
        if k=='slip':
            ground=g.shape('FirstBlock',arm,(.05,.75),(.34,.66),(.44,.38),(.88,.28))
            leaves=g.shape('Overprint',trefoil,(.043,.79),(.19,.54),(.27,.26),(.6,.089),(.88,.42))
            return g.pick('ImpressionColour',leaves,ground,trefoil),g.mix('BlockPrint',(raised,.25),(g.grain,.75)),arm
        if k=='tudor':
            bead=g.ring('Stamp',x*3,y*3,stagger=False,pattern='eye')
            field=g.pick('Tooling',raised,bead,bud)
            paint=g.mix('Glazed',(raised,.48),(g.formation,.31),(trefoil,.21))
            return paint,field,trefoil
        gold=g.shape('GiltSize',raised,(.03,.09),(.34,.13),(.49,.63),(.62,.69),(.76,.91))
        return g.pick('Foil',gold,arm,trefoil),raised,gold
    if k in ('boss','star'):
        field=borders()
        knobs=g.mark('Rosette',4,x,y,[(0,.82),(.13,.94),(.17,.19),(.20,.72),(.23,.16),(.29,.82),
                                       (.39,.61),(.48,.11),(.51,.78),(.55,.07),(.7,.41),(.735,.09),(.99,.09)])
        half=g.ring('HalfMoon',x,y,(.5,.5),stagger=False,pattern='eye')
        bead=g.ring('Bead',x*4,y*4,stagger=False,pattern='seed')
        dots=g.pick('BeadedBand',bead,field,field)
        die=high('Bosses',knobs,half)
        tool=high('Ribs',field,die)
        if k=='star':
            centre=g.mark('Tablet',5,x,y,[(0,.91),(.23,.71),(.32,.12),(.39,.85),(.64,.06),(.99,.06)])
            mould=g.pick('Coffering',centre,knobs,dots)
            return g.mix('Whitewash',(tool,.48),(mould,.52)),high('Crown',tool,mould),centre
        press=g.mix('Die',(tool,.79),(dots,.21))
        return g.mix('Beads',(die,.54),(press,.46)),press,knobs
    if k in ('octagon','inlay'):
        r=[(0,.94),(.125,.72),(.25,.49),(.375,.25),(.5,.04),(.625,.25),(.75,.49),(.875,.72),(1,.94)]
        u=g.mark('East',1,x,1,r)
        v=g.mark('South',0,1,y,r)
        across=g.mix('Diagonal',(u,.694),(v,.694))
        perimeter=high('Polygon',high('Square',u,v),across)
        # The diagonal measure reaches 1.31. Keep its remap in the unit domain.
        scaled=g.mix('Radius',(perimeter,.742))
        box=g.shape('Border',scaled,(0,.19),(.135,.74),(.182,.67),(.21,.13),(.365,.18),
                    (.398,.74),(.421,.29),(.465,.74),(.531,.71),(.56,.17),(.606,.14),(.623,.72),
                    (.67,.72),(.698,.18),(.771,.13),(.8,.75),(.99,.22))
        dot=g.ring('CornerPin',x,y,(.5,.5),stagger=False,pattern='eye')
        insert=g.mix('Paint',(box,.82),(dot,.18))
        if k=='octagon':
            return insert,g.mix('Canvas',(g.fine,.71),(box,.29)),dot
        pieces=g.shape('Inlay',scaled,(.08,.12),(.29,.11),(.31,.8),(.65,.81),(.67,.17),(.77,.12),(.91,.66))
        return g.pick('ChipColour',pieces,insert,g.grain),g.mix('Rolled',(g.grain,.62),(box,.38)),insert
    if k=='picot':
        # Linked rings share a load path with both rails of the insertion.
        centre=g.mark('Links',4,x,y,[(0,.04),(.5,.06),(.61,.45),(.68,.92),(.73,.17),(.785,.91),(.84,.21),(.96,.04)])
        picot=g.ring('Loops',x*3,y*3,pattern='hollow',stagger=False)
        bars=g.line('Rails',0,y,shape='double')
        tie=g.line('Join',x,0,shape='fine',shift=(.5,.0))
        narrow=g.shape('Bobbins',bars,(.07,.01),(.49,.07),(.66,.45),(.87,.79))
        edge=g.mix('Twists',(narrow,.57),(picot,.43))
        g.cover=high('Lattice',high('Pair',centre,edge),g.mix('Garnish',(tie,.6),(picot,.4)))
        return g.cover,g.pick('Buttonhole',picot,g.cover,edge),bars
    raise ValueError(k)

def furnishing(g,k):
    x,y,_=g.p['formation']
    if k in ('floret','slip','tudor','ogee','star','boss','octagon','inlay','picot'):
        return fitter(g,k,x,y)
    if k=='crumb':
        chip=g.shape('Rubber',g.grain,(.09,.08),(.24,.16),(.3,.66),(.55,.94))
        binder=g.noise('PressedCork',x*.8,y*.72,5,0,True)
        size=g.shape('CorkCut',binder,(.04,.06),(.23,.13),(.26,.76),(.52,.91))
        return g.mix('Blend',(chip,.47),(size,.53)),g.pick('RolledMix',chip,size,g.formation),binder
    if k=='streak':
        roll=g.noise('Calender',x*.67,y*2.64,5)
        cork=g.shape('Granulate',g.grain,(.1,.11),(.24,.26),(.36,.72),(.69,.88))
        return g.pick('Marbling',roll,cork,g.formation),g.mix('Drawn',(roll,.42),(cork,.58)),roll
    if k=='comb':
        lines=g.line('Ground',x,0,shape='tooth')
        rays=g.noise('Rays',2*x,.8*y,4,0,True)
        grain=g.shape('PrintedRay',rays,(.06,.09),(.19,.41),(.22,.17),(.34,.77),(.58,.84))
        return g.pick('Comb',lines,grain,g.formation),g.mix('Roller',(g.fine,.7),(grain,.3)),lines
    if k in ('bookgrain','duo','tent','gusset'):
        warp=g.line('Warp',x,0,shape='double' if k=='duo' else 'rod')
        weft=g.line('Fill',0,y,shape='double' if k=='duo' else 'rod')
        draft=g.draft('Pattern','11' if k!='tent' else '22',x,y)
        faces=g.pick('FloatRow',warp,weft,draft)
        cross=g.line('Emboss',x,y,shape='rod' if k=='tent' else 'wick')
        if k=='bookgrain':
            lozenge=g.mix('Cloth',(faces,.29),(cross,.71))
            return g.pick('Stamp',faces,cross,g.grain),lozenge,cross
        if k=='duo':
            g.cover=g.mix('Crossed',(warp,.5),(weft,.5))
            return faces,g.mix('Paired',(faces,.61),(g.cover,.39)),weft
        if k=='tent':
            bead=g.ring('TentLoop',x,y,pattern='scallop')
            lozenge=g.mix('Needle',(cross,.69),(bead,.31))
            return g.pick('WoolColour',faces,bead,draft),g.pick('Sloping',lozenge,faces,warp),cross
        band=g.line('ElasticCore',x/2,0,shape='rod')
        return g.pick('Rubber',band,warp,weft),g.mix('Gather',(band,.53),(faces,.47)),band
    raise ValueError(k)
