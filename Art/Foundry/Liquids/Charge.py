"""Editable Maya sections through a filled vessel. All paths are in the
vessel's own coordinates. Sampling here reports dye, optical path and
roughness. This does not add a wave, solid relief or extra material mass."""
from Plant import Plant
from uuid import UUID
import random

class Charge(Plant):
    def detail(self):
        r=self.r
        self.random=random.Random(UUID(r['uuid']).int)
        f=r['process']
        u=self.axis('Transverse','u')
        v=self.axis('Upward','v')
        L,M,t=r['largeMm'],r['midMm'],r['fineMm']
        if 'transfer' in r:
            from Vat import section
            return section(self,u,v)
        amount,ratio=r['loading'],r['stretch']
        column=self.grain('Strata',L,ratio,levels=3)
        middle=self.grain('Turbidity',M*1.93,max(.51,ratio*.7),levels=4)
        fleck=self.grain('Fine',t,1.15,levels=2)
        cellular=self.grain('Interfaces',M,1.14,kind='Billow',density=amount,levels=2)
        # Depth through a rounded section, never a radial falloff in light.
        axis=self.shape('Section',u,(0.,.037),(.09,.487),(.286,.819),(.51,.927),
                        (.78,.741),(.93,.457),(1.,.051))
        rise=self.shape('Upper',v,(0.,.019),(.43,.027),(.77,.153),(.93,.642),(.99,.964),(1.,.973))
        bed=self.shape('Lower',v,(0.,.976),(.067,.719),(.22,.186),(.39,.045),(1.,.015))
        ring=self.shape('EnclosedRim',cellular,(0.,.018),(.065,.036),(.119,.366),(.19,.93),
                        (.261,.285),(.412,.024),(1.,.012))
        interior=self.shape('Inclusion',cellular,(0.,.011),(.12,.051),(.193,.267),(.36,.928),(1.,.993))
        field=self.mix('Solution',(column,.363),(middle,.28),(axis,.249),(fleck,.108))
        core=self.mix('Depth',(axis,.78),(column,.14),(middle,.08))
        if f in ('sparkle','froth','scum','foam'):
            bubble=self.grain('Bubbles',t*2.11,1.04,kind='Billow',density=.63,levels=2)
            lace=self.shape('Lamella',bubble,(0.,.02),(.116,.162),(.179,.97),(.219,.48),(.341,.073),(1.,.02))
            air=self.mix('Crown',(interior,.38),(ring,.289),(lace,.21),(middle,.121))
            if f=='sparkle':
                load=self.mix('Cap',(rise,.66),(column,.26),(middle,.08))
                broken=self.mul('IndividualBubbles',air,column)
                tint=self.affine('Gas',.106,(field,.621),(broken,.29),(ring,-.078))
                path=self.affine('Interrupted',.136,(core,.756),(broken,-.107),(ring,.076))
                rough=self.mix('Burst',(load,.26),(ring,.29),(bubble,.13),(field,.32))
            else:
                spec=r['settings']['froth']
                depth=spec['headMm']
                coarse=spec['coarseCellMm']
                fine=spec['fineCellMm']
                span=spec['clumpMm']
                adhesion=spec['glassCreepMm']
                spread=spec['brokenEdgeMm']
                crest=spec['crestCover']
                entrain=spec['entrainment']
                # Use the actual vertical chart extent. At the glass the
                # gutter bends upward. Gas pockets are nested within the
                # floating fraction. The surrounding liquid stays connected.
                front=self.grain('Drainage',span,1.23,levels=3)
                high=self.grain('HeadMass',1.19*span,2.22,levels=2,sharp=True)
                sides=self.shape('AtGlass',u,(0.,.985),(.018,.61),(.066,.047),(.19,.014),
                        (.86,.01),(.974,.23),(1.,.991))
                # Map into an interior interval to avoid a wrapped ramp at V=1.
                t0=.1+.8*(1.-depth/self.h)
                blur=min(.041,.8*fine/self.h*2.)
                ridge=.8*spread/self.h
                offset=.8*adhesion/self.h
                height=self.affine('WetLine',.10-ridge*.5,(v,.8),(front,ridge*.78),
                                 (column,ridge*.22),(sides,offset))
                crown=self.shape('CrownLine',height,(0.,.0),(t0-2*blur,.004),(t0,.44),
                        (t0+blur,.982),(1.,1.))
                depth_rate=self.shape('DrainFront',height,(0.,.01),(t0-blur,.029),
                        (t0+.024,.17),(.9,.97),(1.,.995))
                opened=self.shape('IncompleteHead',high,(0.,.02),(.15,.15),(.30,.92),(.44,.966),(1.,.995))
                skin=self.affine('Compactness',max(0.,2.*crest-1.),
                                   (opened,1.-abs(2.*crest-1.)))
                mantle=self.mul('Front',skin,crown)
                small=self.grain('NewFoam',fine,1.03,kind='Billow',density=amount,levels=1)
                mature=self.grain('OpenFoam',coarse,.91,kind='Billow',density=crest,levels=1)
                size=self.layer('Walls',mature,small,depth_rate)
                edge=self.shape('Valve',size,(0.,.56),(.079,.87),(.157,.995),(.299,.58),
                                (.582,.14),(1.,.06))
                lines=self.grain('Tails',spec['plumeSpacingMm']*.316,ratio*1.95,sharp=True,levels=2)
                plumes=self.shape('ScatteredStrings',lines,(0.,.018),(.236,.021),(.373,.085),(.612,.88),(1.,.992))
                gas=self.mul('FreeClusters',air,plumes)
                body=self.affine('DeepColour',.042,(field,.577),(gas,.435*entrain),(fleck,.017))
                body=self.shape('DyeTransfer',body,(0.,.041),(.193,.126),(.349,.29),(.536,.481),(.81,.528),(1.,.54))
                froth=self.affine('BubbleLayer',.531,(edge,.293),(high,.096),(air,.067))
                tint=self.layer('Head',froth,body,mantle)
                voids=self.affine('ThinVoids',.067,(size,.143),(air,.098),(front,.047))
                lower=self.affine('DeepPath',.083,(core,.847),(gas,-.072*entrain))
                path=self.layer('Voids',voids,lower,mantle)
                rough=self.layer('BetweenBubbles',self.mix('FluidFilm',(edge,.72),(fleck,.28)),
                                 self.mix('BelowHead',(middle,.23),(core,.33),(plumes,.26),(field,.18)),mantle)
        elif f in ('silt','pips','curd','grounds','fines'):
            clump=self.grain('Cloud',M*1.39,.667,levels=3,sharp=True)
            grains=self.grain('Suspended',t*2.26,ratio,kind='Billow',density=amount)
            base=self.mix('LowerCloud',(bed,.63),(middle,.22),(column,.15))
            mass=self.mix('Sediment',(interior,.29),(clump,.21),(base,.367),(grains,.133))
            if f=='pips':
                mass=self.mix('Floating',(mass,.37),(interior,.17),(rise,.247),(grains,.213))
            elif f=='curd':
                mass=self.mix('Rafts',(mass,.27),(interior,.34),(ring,.23),(column,.16))
            elif f=='grounds':
                mass=self.mul('Dregs',base,mass)
            elif f=='fines':
                mass=self.mix('SettledFines',(grains,.34),(base,.27),(clump,.22),(fleck,.17))
            tint=self.affine('Transmitted',.347,(field,.559),(mass,-.315),(ring,.085))
            path=self.mix('Path',(core,.646),(mass,.354))
            rough=self.mix('SuspendedBody',(mass,.41),(middle,.34),(grains,.25))
        elif f in ('resin','cords','colloid','rind','bath'):
            swirl=self.grain('Stretch',M*.913,ratio,levels=4,sharp=True)
            turn=self.affine('Twist',.057,(u,.67),(middle,.069),(column,.143),(v,.054))
            strands=self.lanes('Strings',turn,max(4,min(40,round(self.w/M*.53))),.176,.152)
            field2=self.mix('Ropes',(swirl,.34),(strands,.3),(column,.36))
            if f=='cords':field2=self.mix('Thick',(strands,.49),(field2,.32),(middle,.19))
            elif f=='colloid':
                field2=self.mix('Slow',(field2,.27),(interior,.27),(middle,.29),(column,.17))
            elif f=='rind':
                field2=self.mix('Fragments',(ring,.23),(interior,.29),(field2,.26),(rise,.22))
            elif f=='bath':
                field2=self.mix('ColourCloud',(column,.44),(swirl,.22),(middle,.28),(fleck,.06))
            tint=self.mix('Absorption',(field,.47),(field2,.53))
            path=self.mix('Travel',(core,.68),(field2,.25),(ring,.07))
            rough=self.mix('Pores',(field2,.37),(fleck,.27),(middle,.21),(ring,.15))
        elif f in ('cream','oil','marble','slick'):
            glob=self.grain('Globules',t*2.8,1.09,kind='Billow',density=amount)
            string=self.grain('Dispersed',M,ratio,levels=4,sharp=True)
            floating=self.mix('Unmixed',(string,.34),(column,.32),(rise,.22),(ring,.12))
            mix=self.mix('Continuous',(glob,.29),(fleck,.18),(floating,.33),(middle,.2))
            if f=='oil':mix=self.mix('Clearing',(column,.39),(field,.29),(interior,.18),(fleck,.14))
            elif f=='marble':
                band=self.shape('Coils',floating,(0.,.08),(.278,.19),(.343,.74),(.441,.19),(.584,.94),(1.,.72))
                mix=self.layer('Marbling',band,mix,middle)
            elif f=='slick':
                mix=self.mix('Surface',(mix,.34),(ring,.26),(floating,.4))
            tint=self.mix('OilAndWater',(field,.37),(mix,.63))
            path=self.mix('Turbid',(core,.71),(mix,.19),(floating,.1))
            rough=self.mix('Clarity',(glob,.31),(floating,.25),(mix,.28),(fleck,.16))
        elif f in ('clear','extract','suspension'):
            traces=self.grain('Wisps',M,ratio,sharp=True,levels=3)
            diffuse=self.mix('Infusion',(field,.63),(traces,.18),(core,.19))
            if f=='extract': diffuse=self.mix('Pigment',(middle,.28),(diffuse,.48),(bed,.24))
            if f=='suspension': diffuse=self.mix('Spots',(interior,.19),(ring,.25),(diffuse,.56))
            tint=diffuse
            path=self.mix('Lens',(core,.907),(traces,.093))
            rough=self.mix('Balm',(column,.213),(traces,.216),(fleck,.26),(field,.311))
        else:raise ValueError('Unknown physical section '+f)
        return tint,path,rough
