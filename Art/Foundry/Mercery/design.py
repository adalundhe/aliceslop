"""Editable Maya texture tools. Native graphs at every stage.
All dimensions apply to an unwrapped face. No pixels are supplied here.
"""
from courses import c, utility, connect, colour, pigment, blend, linear
from loom import ramp, tie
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
        self.formation=self.noise('Formation',2.1,2.67,4)
        self.grain=self.noise('Striation',self.u*1.36,self.v*1.58,5,self.angle,True)
        self.fine=self.micro()

    def name(self,k):
        if k in self.register:
            raise ValueError('Repeated operation '+self.n+k)
        self.register.add(k)
        return self.n+k

    def mix(self,k,*pairs):
        return blend(self.name(k),pairs)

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
        src=colour(name,x,y/x,self.seed,octaves,veins)
        place=name+'Chart'
        if self.repeat:
            for axis in 'UV':
                c.setAttr(place+'.mirror'+axis,True)
        elif turn:
            c.setAttr(place+'.rotateUV',turn)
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
            c.setAttr(uv+'.rotateUV',turn)
        return src

    def ring(self,k,x,y,shift=(0.,0.),wobble=.015,turn=0.,stagger=True,pattern='round'):
        points={
          'round':[(0,.93),(.13,.88),(.29,.62),(.39,.26),(.46,.062),(.99,.062)],
          'hollow':[(0,.09),(.18,.22),(.26,.88),(.31,.94),(.39,.16),(.44,.05),(.99,.05)],
          'pit':[(0,.04),(.083,.081),(.165,.81),(.223,.86),(.284,.48),(.99,.48)],
          'seed':[(0,.95),(.22,.81),(.35,.72),(.43,.41),(.49,.065),(.99,.065)],
          'eye':[(0,.24),(.075,.91),(.16,.79),(.21,.51),(.28,.82),(.4,.05),(.99,.05)],
          'scallop':[(0,.12),(.21,.63),(.39,.83),(.416,.22),(.48,.07),(.99,.07)],
          'spiral':[(0,.94),(.105,.32),(.14,.87),(.21,.46),(.34,.89),(.374,.08),(.425,.75),(.49,.18),(.99,.18)]
        }[pattern]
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
            draft=tie(self.name('Twill'), '22',4*max(1,round(min(a,b)/4)))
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

def furnishing(g,k):
    x,y,_=g.p['formation']
    if k in ('floret','slip','tudor','boss','star','ogee'):
        rim=g.ring('Outline',x,y,pattern='hollow',stagger=False)
        bead=g.ring('Button',x,y,pattern='eye',stagger=False)
        left=g.ring('Petal',x,y,(.196,.0),pattern='round',stagger=False)
        right=g.ring('Bud',x,y,(-.196,.0),pattern='round',stagger=False)
        petal=g.mix('Leaves',(left,.5),(right,.5))
        r=g.line('Reed',x,y,shape='double')
        if k=='floret':
            relief=g.mix('SizeBlock',(rim,.37),(bead,.15),(petal,.35),(r,.13))
            ink=g.shape('GlueBed',relief,(.15,.04),(.32,.08),(.365,.83),(.55,.92))
            return ink,g.pick('WoolTips',g.mix('CutNap',(ink,.72),(g.fine,.28)),relief,ink),g.fine
        if k=='slip':
            leaf=g.ring('ThirdPetal',x,y,(0.,.214),pattern='round',stagger=False)
            layer=g.mix('Drawing',(petal,.56),(leaf,.22),(bead,.12),(r,.10))
            print1=g.shape('GroundBlock',layer,(.1,.04),(.27,.11),(.294,.74),(.47,.88))
            print2=g.shape('KeyBlock',rim,(.1,.92),(.56,.72),(.64,.16),(.77,.08))
            return g.pick('KeyColour',print2,print1,rim),g.mix('InkFilm',(layer,.21),(g.grain,.79)),print1
        if k=='boss':
            return rim,g.mix('Press',(bead,.41),(rim,.53),(petal,.06)),bead
        if k=='tudor':
            lower=g.ring('South',x,y,(0.,-.25),stagger=False)
            upper=g.ring('North',x,y,(0.,.25),stagger=False)
            leaf=g.mix('Quatrefoil',(petal,.5),(upper,.25),(lower,.25))
            die=g.mix('RaisedPanel',(rim,.27),(leaf,.39),(bead,.19),(r,.15))
            return g.mix('Glaze',(r,.53),(die,.47)),g.shape('Relief',die,(.15,.02),(.29,.18),(.44,.74),(.63,.98)),rim
        if k=='star':
            box=g.mark('Mould',5,x,y,[(0,.89),(.32,.73),(.42,.19),(.57,.05),(.99,.05)])
            star=g.mix('Carving',(box,.35),(r,.32),(bead,.33))
            return star,g.pick('Pressing',rim,star,petal),box
        loop=g.ring('Chain',x,y,(.5,.5),pattern='spiral')
        die=g.mix('GiltBand',(rim,.42),(loop,.32),(petal,.18),(bead,.08))
        raised=g.shape('Stamp',die,(.15,.07),(.37,.34),(.43,.84),(.57,.94))
        return raised,die,g.pick('Bronze',raised,g.fine,r)
    if k in ('octagon','inlay'):
        seam=g.line('Mosaic',x,y,shape='double')
        box=g.mark('Tool',5,x,y,[(0,.11),(.28,.3),(.31,.88),(.42,.9),(.45,.06),(.99,.06)])
        cut=g.ring('Insert',x,y,(.5,.5),stagger=False,pattern='scallop')
        join=g.mix('Block',(box,.38),(seam,.17),(cut,.45))
        colour=g.shape('Border',join,(.16,.1),(.23,.15),(.29,.85),(.45,.81),(.57,.45))
        if k=='octagon':
            return colour,g.mix('Canvas',(g.fine,.71),(join,.29)),box
        return g.pick('CorkMix',colour,box,seam),g.mix('PressedGranules',(g.grain,.54),(cut,.3),(seam,.16)),cut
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
        draft=tie(g.name('Pattern'),'11' if k!='tent' else '22',x)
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
    if k=='picot':
        lace=g.ring('Rings',x,y,stagger=False,pattern='hollow')
        picot=g.ring('Loops',x*3,y*3,pattern='eye')
        bars=g.line('Links',0,y,shape='double')
        g.cover=g.mix('Bridges',(lace,.54),(bars,.31),(picot,.15))
        return lace,g.pick('Buttonhole',picot,lace,bars),bars
    raise ValueError(k)
