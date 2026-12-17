"""Physical surface of an attached colony, independent of its support.

All feature coordinates are local. The host decides where a colony may live.
The Occupied channel is coverage of the individual laminae and is the only
mask supplied by the material. It carries neither external water nor substrate.
"""
import math


def warp(g,name,direction,large,small,amount):
    stop = g.shape(name+'Edge',direction,(0.,0.),(.16,.83),(.44,1.),(.78,.94),(1.,0.))
    wander=g.affine(name+'Flow',-.5*amount,(large,.73*amount),(small,.27*amount))
    return g.affine(name,.0,(direction,1.),(g.mul(name+'Drift',wander,stop),1.))


def centre(g,name,u,v,x,y,a,b):
    xx=g.affine(name+'U',-x/a,(u,1./a))
    yy=g.affine(name+'V',-y/b,(v,1./b))
    return g.affine(name+'Distance',0.,(g.mul(name+'U2',xx,xx),.32),(g.mul(name+'V2',yy,yy),.32))


def cup(g,name,r,u,v,x,y,a,b,openArc):
    d=centre(g,name,u,v,x,y,a,b)
    bowl=g.shape(name+'Basin',d,(0.,.94),(.12,.77),(.26,.19),(.347,0.),(1.,0.))
    rim=g.shape(name+'Lip',d,(0.,0.),(.116,.014),(.257,.89),(.307,1.),(.362,.28),(.425,0.),(1.,0.))
    if openArc:
        # One open side of a crescent-shaped receptacle points up the thallus.
        edge=g.affine(name+'End',.5-y/(3.*b),(v,1./(3.*b)))
        arc=g.shape(name+'Arc',edge,(0.,1.),(.429,1.),(.522,.045),(.619,0.),(1.,0.))
        rim=g.mul(name+'Crescent',rim,arc)
        bowl=g.mul(name+'Tongue',bowl,arc)
    return bowl,rim


def buttons(g,p,u,v,axial=False):
    # Allow a radial collection of apothecia and rows of axially attached
    # chambers. Widths in mm are registered to U and V independently.
    discs=p['discs']
    rng=g.random
    bowls=[];lips=[]
    seed=rng.uniform(-1.,1.)
    for i in range(discs):
        if axial:
            y=.205+(.62*i/max(1,discs-1))+rng.uniform(-.039,.04)
            x=p['mid']+rng.uniform(-.13,.13)
        else:
            theta=seed+math.pi*(3.-math.sqrt(5.))*i
            rd=p['reach']*math.sqrt((i+.8)/discs)
            x=p['mid']+rd*p['radii'][0]*math.cos(theta)
            y=g.r['offset']+rd*p['radii'][1]*math.sin(theta)
        scale=min(g.r['midMm']*.41,min(g.h,g.w)*.098)
        a,b=scale*rng.uniform(.64,1.38)/g.w,scale*rng.uniform(.76,1.16)/g.h
        bowl,rim=cup(g,'Cup%d'%i,g.r,u,v,x,y,a,b,p['detail']=='crescent')
        bowls.append((bowl,1.));lips.append((rim,1.))
    return (g.bounded('Bowls',g.affine('Centres',0.,*bowls)),
            g.bounded('Lips',g.affine('RaisedLips',0.,*lips)))


def cut(g):
    r=g.r
    p=r['placementRules']
    detail=p['detail']
    l,m,t=r['largeMm'],r['midMm'],r['fineMm']
    # The footprints are physical chart lengths. Finer grain does not move
    # the entire colony, and handedness is stable across load and placement.
    patch=g.grain('MoistureIslands',l,1.19,levels=4)
    fork=g.grain('Neighbour',l*.56,.81,levels=3)
    small=g.grain('Cluster',m,1.24,levels=4)
    tip=g.grain('Tooth',t,.94,levels=2)
    seam=g.grain('Pockets',m*.68,1.13,kind='Billow',density=.93,levels=2)
    grit=g.grain('Gaps',t*2.91,1.52,kind='Billow',density=.81,levels=2)
    drift=r['warpFraction']
    u=warp(g,'Width',g.u,patch,small,drift)
    v=warp(g,'Reach',g.v,fork,seam,drift*.71)
    d=centre(g,'Foot',u,v,p['mid'],r['offset'],*p['radii'])
    shoulder=g.shape('Lobe',d,(0.,.984),(.085,.87),(.2,.697),(.368,.309),(.528,.03),(1.,0.))
    basal=g.shape('Heart',d,(0.,.94),(.056,.79),(.201,.295),(.284,.041),(.366,0.),(1.,0.))
    flank=g.shape('Front',d,(0.,.016),(.149,.065),(.227,.51),(.313,.945),(.405,.17),(.59,0.),(1.,0.))
    # The irregularity of the margin follows the same pore and growth
    # structure as the interior. A disconnected grain cannot fill bare rock.
    edge=g.affine('Extent',-.615*p['wander'],(shoulder,1.),(patch,.5*p['wander']),
                  (small,.44*p['wander']),(tip,.13*p['wander']),(grit,-.16*p['wander']))
    if p['pattern']=='cushion':
        head=g.grain('Heads',1.56*m,1.13,kind='Billow',density=.89,levels=3)
        rows=g.grain('Shoots',3.1*t,2.2 if detail=='tuft' else 5.4,levels=3,angle=17.)
        hair=g.grain('Awns',t,5.7,levels=2,sharp=True,angle=-26.)
        hairs=g.shape('PaleEnds',hair,(0.,.0),(.319,.018),(.57,.15),(.85,.89),(1.,.91))
        tops=g.mul('Grown',rows,g.mix('Tips',(head,.46),(hairs,.54)))
        body=g.mix('Mound',(shoulder,.38),(patch,.18),(head,.31),(small,.13))
        turf=g.affine('Ragged',-.093,(edge,.88),(head,.23),(rows,.19),(grit,-.098))
        shadow=g.shape('Under',seam,(0.,.02),(.254,.09),(.696,.52),(.9,.944),(1.,.979))
        fig=g.affine('Pads',.021,(body,.435),(rows,.316),(tip,.125),(tops,.323),
                     (hairs,.247),(shadow,-.251))
        z=g.affine('Hair',.041,(body,.51),(head,.175),(rows,.203),(tops,.238),(grit,-.133))
        gloss=g.affine('Cuticle',.078,(head,.242),(patch,.191),(tip,.23),(tops,.419),(shadow,-.087))
    elif p['pattern']=='lichen':
        centreDot,rim=buttons(g,p,u,v)
        lobes=g.grain('Rosette',m*1.26,1.62,kind='Billow',density=.94,levels=2)
        flecks=g.grain('Areoles',m*.49,.874,levels=3,sharp=True)
        gaps=g.shape('Crack',flecks,(0.,.002),(.42,.059),(.72,.841),(1.,.972))
        thallus=g.mix('Scales',(small,.46),(patch,.22),(lobes,.32))
        papilla=g.mul('Clusters',flank,lobes)
        turf=g.affine('Lobate',-.027,(edge,.842),(papilla,.36),(thallus,.24),(gaps,-.31 if detail=='crust' else -.109))
        fig=g.affine('Crust',.053,(thallus,.591),(flank,.19),(tip,.158),(centreDot,-.283),
                     (rim,.409),(gaps,-.145),(papilla,.179))
        z=g.affine('Thallus',.112,(thallus,.361),(basal,.075),(flank,.129),(tip,.09),
                   (rim,.431),(centreDot,.14),(gaps,-.236 if detail=='crust' else -.091))
        gloss=g.affine('Plate',.177,(small,.23),(rim,.37),(centreDot,.158),(tip,.241),(grit,-.17))
    elif p['pattern']=='liverwort':
        bowl,rim=buttons(g,p,u,v,True)
        band=g.affine('Laterals',-.5*p['mid']+.25,(u,.5))
        median=g.shape('Median',band,(0.,.02),(.46,.0),(.487,.687),(.5,.94),(.516,.43),(.57,.02),(1.,0.))
        notch=g.shape('TipSplit',v,(0.,0.),(.54,.008),(.71,.341),(.886,.956),(1.,1.))
        cleft=g.mul('Dividing',notch,median)
        clear=g.grain('Chambers',m*.313,.93,kind='Billow',density=.921,levels=2)
        pores=g.mul('Pores',clear,grit)
        turf=g.affine('Fork',-.016,(edge,1.),(seam,.083),(cleft,-.779),(rim,.27))
        fig=g.affine('Lamina',.193,(small,.356),(rim,.265),(pores,-.19),(flank,.163),
                     (tip,.19),(median,-.284 if detail=='cup' else -.081),(bowl,-.21))
        z=g.affine('Cups',.153,(patch,.176),(small,.149),(pores,-.07),(rim,.524),(bowl,-.161),(flank,.211))
        gloss=g.affine('Polished',.191,(small,.244),(tip,.233),(pores,-.213),(flank,.199),(rim,.248),(bowl,.143))
    elif p['pattern']=='film':
        growth=g.grain('Thickening',m*.66,1.43,levels=3)
        veins=g.grain('Seepage',m*.41,4.72,levels=3,angle=-9.)
        thin=g.grain('Rootlets',t,2.76,levels=2,sharp=True)
        gutter=g.lanes('Rivulets',u,r['runs'],r['veinSpan'],.148)
        waterline=g.mul('Lowest',veins,gutter)
        screen=g.mix('Tufts',(growth,.291),(thin,.213),(patch,.31),(seam,.186))
        fall=.43 if detail=='sheet' else .125
        turf=g.affine('Deposit',-.17,(edge,.86),(screen,.37),(waterline,fall),(grit,-.16),(veins,.185))
        fig=g.affine('Pellicle',.017,(screen,.595),(waterline,fall),(veins,.221),(tip,.26),(seam,-.146))
        z=g.affine('Nap',.058,(waterline,fall),(screen,.496),(thin,.178),(tip,.211),(grit,-.093))
        gloss=g.affine('Seal',.156,(seam,.231),(tip,.278),(veins,.215),(waterline,fall),(thin,-.124))
    elif p['pattern']=='shore':
        rib=g.lanes('Weft',u,r['runs'],r['veinSpan'],.13)
        raised=g.grain('Compressed',m*.48,3.19,levels=3)
        tube=g.grain('Tubelets',m*.54,6.11,levels=3,angle=4.)
        mid=p['mid']
        ridge=g.shape('Midrib',u,(0.,.01),(mid-.114,.01),(mid-.048,.394),(mid,.95),
                      (mid+.036,.749),(mid+.092,.026),(1.,.0))
        membrane=g.mix('Sheath',(patch,.37),(small,.219),(tube,.193),(tip,.218))
        if detail=='blade':
            slit=g.shape('Branch',v,(0.,0.),(.42,.021),(.638,.238),(.858,.963),(1.,1.))
            cleft=g.mul('Division',ridge,slit)
            support=g.mul('Stipe',ridge,g.shape('Lower',v,(0.,1.),(.54,.982),(.79,.0),(1.,0.)))
            turf=g.affine('Branching',-.08,(edge,.99),(raised,.143),(support,.26),(cleft,-.781))
            flesh=g.affine('Nerve',.047,(membrane,.431),(support,.417),(rib,.131),(raised,.121))
        else:
            pit,lip=buttons(g,p,u,v,True)
            swell=g.mix('Pustules',(tube,.51),(raised,.235),(seam,.255))
            hollow=.41 if detail=='tube' else -.179
            turf=g.affine('Inflated',-.137,(edge,.962),(swell,.394),(rib,.12),(grit,-.217))
            flesh=g.affine('Swelling',.063,(swell,.51),(lip,.317),(pit,hollow),(membrane,.23),(rib,.11))
        fig=g.affine('BladeFlesh',.062,(membrane,.599),(flesh,.295),(tip,.148),(seam,-.11))
        z=g.affine('Strand',.05,(flesh,.711),(tip,.128),(membrane,.143),(grit,-.124))
        gloss=g.affine('Frill',.17,(membrane,.362),(tip,.27),(flesh,.313),(grit,-.071))
    else:
        raise ValueError('Unknown growth construction')
    # No chart-to-chart repetition at a cropped border. Except for the host
    # geometry, no colour, opacity, relief or roughness is owed at the rim.
    x=g.shape('OnWidth',g.u,(0.,0.),(.013,0.),(.056,1.),(.94,1.),(.989,0.),(1.,0.))
    y=g.shape('OnLength',g.v,(0.,0.),(.018,0.),(.069,1.),(.941,1.),(.986,0.),(1.,0.))
    crop=g.mul('Inside',x,y)
    field=g.mul('Seated',crop,turf)
    g.shape('Occupied',field,(0.,0.),(.28,0.),(.32,.014),(.397,.946),(.431,1.),(1.,1.))
    return fig,z,gloss
