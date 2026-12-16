"""Organ coatings, fruit, bark and shells read in physical component space."""
def cut(g,f):
    r=g.r
    L,M,T=r['largeMm'],r['midMm'],r['fineMm']
    if f in ('russet','fleck','bloom','downfruit','goose','bladder','cherry','quince'):
        # A seed changes the locations of lenticels, scars and pores together.
        # The two sides of a skin are intentionally different.
        sun=g.shape('SunSide',g.u,(0.,.37),(.23,.75),(.43,.94),(.71,.37),(.92,.15),(1.,.37))
        basal=g.shape('FromStalk',g.v,(0.,.11),(.23,.47),(.68,.873),(.838,.62),(.99,.29),(1.,.21))
        far=g.grain('Flank',L,1.97,levels=4)
        m=g.grain('Patina',M*2.8,1.34,levels=4)
        pore=g.grain('Pore',T,1.,levels=2)
        n=g.grain('Cuticle',T*2.7,1.6,levels=2,sharp=True)
        a=g.grain('Opening',M,1.11,kind='Billow',density=r['veinSpan'])
        rim=g.shape('Ring',a,(0.,.01),(.049,.021),(.091,.448),(.133,.93),(.175,.61),
                    (.236,.099),(.42,.04),(1.,.013))
        pit=g.shape('Puncture',a,(0.,.002),(.153,.032),(.231,.52),(.42,.975),(1.,.99))
        cuticle=g.affine('Pitted',.231,(rim,.226),(pit,-.142),(pore,.275),(far,.21),(n,.17))
        plain=g.mix('Blush',(sun,.193),(far,.334),(basal,.187),(m,.193),(pore,.093))
        oil=g.mix('Gloss',(pore,.25),(m,.34),(n,.185),(far,.225))
        tissue=g.affine('Lenticels',.074,(plain,.774),(rim,.148),(pit,-.056))
        if f in ('russet','quince'):
            split=g.grain('Split',M*1.76,1.28,levels=3,sharp=True)
            ratio=g.mix('Enclosure',(m,.48),(basal,.32),(far,.2))
            cork=g.shape('Cork',ratio,(0.,.98),(.367,.94),(.478,.405),(.542,.066),(.728,.014),(1.,.012))
            low=g.mix('DryCells',(split,.34),(pore,.27),(m,.18),(n,.21))
            bark=g.shape('Scurf',low,(0.,.197),(.31,.29),(.459,.44),(.671,.62),(1.,.86))
            tint=g.layer('Russet',bark,tissue,cork)
            cracks=g.affine('Flakes',.056,(rim,.26),(pore,.27),(split,.29),(n,.117))
            h=g.layer('Crust',cracks,cuticle,cork)
            gloss=g.layer('DryIslands',low,oil,cork)
            if f=='quince':
                hairs=g.grain('Felt',T*2.22,2.6,kind='Billow',density=.63)
                tint=g.mix('Pubescent',(tint,.72),(hairs,.16),(basal,.12))
                gloss=g.mix('Tufts',(gloss,.39),(hairs,.36),(m,.25))
                h=g.mix('HairHeight',(h,.66),(hairs,.34))
        elif f in ('goose','bladder'):
            k=r['warpFraction']
            strand=g.affine('Poles',.082-k*.5,(g.u,.836),(m,k*.23),(far,k*.77))
            bundles=g.lanes('Stripes',strand,r['runs'],.118,.142)
            lattice=g.shape('TranslucentSeams',n,(0.,.91),(.042,.69),(.14,.181),(.31,.016),(1.,.01))
            tint=g.mix('Nerves',(plain,.55),(bundles,.233),(lattice,.116),(cuticle,.101))
            h=g.mix('Channels',(cuticle,.51),(oil,.21),(bundles,.12),(lattice,.16))
            gloss=g.mix('Sheet',(oil,.64),(tissue,.21),(rim,.15))
            if f=='bladder':
                sacs=g.grain('Blisters',M*1.47,.87,kind='Billow',density=.775,levels=2)
                sac=g.shape('OilCells',sacs,(0.,.25),(.056,.36),(.21,.74),(.432,.898),(1.,.92))
                tint=g.mix('Citrus',(tint,.28),(sac,.28),(plain,.44))
                h=g.mix('OilSacs',(h,.29),(sac,.48),(cuticle,.23))
                gloss=g.mix('Polished',(gloss,.52),(sac,.48))
        elif f=='bloom':
            rubbing=g.grain('Rub',M*3.04,2.78,levels=3,sharp=True)
            film=g.mix('Handling',(rubbing,.28),(m,.36),(far,.27),(n,.09))
            bloom=g.shape('PruneWax',film,(0.,.015),(.253,.041),(.387,.54),(.485,.782),(.712,.97),(1.,.99))
            tint=g.mix('Dust',(bloom,.38),(tissue,.47),(pore,.15))
            gloss=g.affine('Rubbed',.436,(bloom,-.328),(oil,.43),(plain,.113))
            h=g.mix('Dusting',(cuticle,.67),(bloom,.14),(n,.19))
        elif f=='downfruit':
            fur=g.grain('PeachFuzz',T*1.45,2.93,kind='Billow',density=.83)
            fibre=g.mix('Nap',(fur,.38),(n,.36),(pore,.26))
            tint=g.mix('RedSide',(fibre,.21),(plain,.61),(basal,.18))
            h=g.mix('StandingNap',(fibre,.61),(cuticle,.39))
            gloss=g.mix('Stroke',(far,.29),(fibre,.51),(m,.2))
        elif f=='cherry':
            line=g.affine('SutureLine',.16,(g.u,.62),(far,.052),(m,.008))
            seam=g.shape('Suture',line,(0.,.01),(.468,.01),(.493,.34),(.501,.96),(.519,.27),(.54,.014),(1.,.01))
            tint=g.affine('Streak',.05,(seam,-.043),(rim,.132),(tissue,.814))
            h=g.affine('Furrow',.335,(seam,-.26),(cuticle,.39),(pore,.155),(m,.116))
            gloss=g.mix('Reflection',(plain,.65),(oil,.35))
        else:
            tint=g.mix('PlainRind',(tissue,.79),(cuticle,.21))
            h=cuticle
            gloss=g.mix('Oil',(oil,.71),(plain,.29))
        return tint,h,gloss
    if f in ('tap','furrows','scar','net','knit','ridge','papery','rib'):
        bulk=g.grain('RindInterior',L,1.66,levels=4)
        root=g.grain('Cork',M*1.38,1.84,levels=3)
        fibre=g.grain('Fibre',M*.63,2.2,levels=3,sharp=True)
        hole=g.grain('Eyes',M*1.11,.68,kind='Billow',density=.29)
        fine=g.grain('Weather',T,1.26,levels=3)
        fleck=g.grain('Grains',T*1.7,.923,kind='Billow',density=.613)
        k=r['warpFraction']
        if f in ('tap','furrows','scar'):
            axis=g.affine('Bands',.13-k*.5,(g.v,.74),(bulk,k*.79),(root,k*.21))
        else:
            axis=g.affine('Stripes',.13-k*.5,(g.u,.74),(bulk,k*.91),(root,k*.09))
        lines=g.lanes('Rows',axis,r['runs'],r['veinSpan'],.171)
        scars=g.shape('Knuckle',hole,(0.,.01),(.059,.048),(.157,.36),(.34,.94),(1.,.98))
        pips=g.shape('Blot',fleck,(0.,.022),(.053,.04),(.23,.476),(.489,.98),(1.,.99))
        trunk=g.mix('Trunk',(bulk,.41),(root,.34),(fine,.13),(fibre,.12))
        if f in ('tap','furrows','scar'):
            fast=g.grain('Scratch',M*2.97,.18,levels=3)
            worn=g.shape('Gaps',fast,(0.,.015),(.245,.15),(.567,.678),(.635,.91),(1.,.98))
            cut=g.mul('Lateral',lines,worn)
            base=g.mix('Bark',(trunk,.51),(fast,.231),(fleck,.086),(fine,.173))
            score=g.mix('StonePits',(cut,.54),(scars,.31),(pips,.15))
            if f=='furrows':
                score=g.mix('Lips',(score,.52),(lines,.48))
            if f=='scar':
                score=g.mix('Bruises',(score,.24),(scars,.56),(root,.20))
            pigment=g.affine('DirtInScars',.197,(score,-.196),(base,.77))
            h=g.affine('Deepening',.385,(score,-.37),(base,.37),(fine,.18),(pips,.063))
            gloss=g.mix('RootShine',(trunk,.55),(fast,.17),(fine,.19),(pips,.09))
        elif f in ('net','knit'):
            cell=g.grain('Net',M*1.38,1.31,sharp=True,levels=2)
            ridge=g.shape('CorkLines',cell,(0.,.998),(.061,.858),(.175,.211),(.24,.022),(1.,.01))
            vein=g.mix('Netting',(ridge,.57),(fibre,.25),(pips,.18))
            h=g.mix('Corky',(vein,.537),(trunk,.27),(lines,.193))
            pigment=g.mix('Warts',(vein,.43),(trunk,.47),(scars,.10))
            gloss=g.affine('Fat',.36,(ridge,-.278),(trunk,.35),(fine,.21),(bulk,.073))
            if f=='knit':
                pigment=g.mix('Dark',(pigment,.46),(fibre,.24),(scars,.18),(fine,.12))
                h=g.mix('Wrinkles',(h,.55),(root,.25),(cell,.2))
        else:
            lamina=g.grain('Sheath',M*.88,4.7,levels=3)
            h=g.mix('Ridge',(lines,.39),(trunk,.25),(lamina,.24),(pips,.12))
            pigment=g.mix('Culm',(h,.19),(lamina,.34),(trunk,.35),(scars,.12))
            gloss=g.mix('Skin',(root,.41),(lamina,.22),(fine,.37))
            if f=='papery':
                h=g.layer('Rag',fibre,h,scars)
                pigment=g.layer('DryRind',fleck,pigment,scars)
            elif f=='rib':
                h=g.mix('Strong',(h,.53),(lines,.47))
                pigment=g.mix('Bunched',(lines,.14),(trunk,.68),(fibre,.18))
        return pigment,h,gloss
    raise ValueError('Unregistered cut '+f)
