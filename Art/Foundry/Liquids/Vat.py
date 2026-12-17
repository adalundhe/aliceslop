"""Editable Maya samples for a placed making process.

U crosses the section. V is upward in a bath or along the tool on a tray.
Optical thickness is a chord through the liquid body. The phase boundary,
supply, removal and remaining stain belong to the placed receiver.
"""
from master import utility, c, connect


def clamp(g,key,x):
    node=utility('clamp',g.name(key+'Bound'))
    c.setAttr(node+'.minR',0.)
    # Ramps repeat at the right endpoint. Never wrap a contact to the far edge.
    c.setAttr(node+'.maxR',.99999)
    connect(x,node+'.inputR')
    return node+'.outputR'


def section(g,u,v):
    r=g.r
    spec=r['transfer']
    mode=spec['section']
    effect=r['process'].removeprefix('bench_')
    strength=spec['strength']
    at,span=spec['toolU'],spec['radiusU']
    L,M,t=r['largeMm'],r['midMm'],r['fineMm']
    load,stretch=r['loading'],r['stretch']
    paint=g.affine
    dot=g.mul
    def shape(tag,x,*pairs):return g.shape(tag,clamp(g,tag,x),*pairs)
    def field(tag,pivot,w):
        x=pivot
        return shape(tag,journey,(0.,0.),(x-w,0.),(x-.6*w,.66),(x-.19*w,.92),
                     (x+.22*w,1.),(x+w*.74,.53),(x+w,0.),(1.,0.))
    scatter=g.grain('Shreds',M,stretch,levels=4)
    current=g.grain('Circulation',L,max(.8,stretch*.63),levels=3)
    trace=g.grain('Pollen',t,1.17,levels=2)
    distance=g.grain('Drops',M*1.57,.88,kind='Billow',density=load,levels=2)
    pull=g.grain('Shear',M*.63,stretch*2.6,levels=3,angle=11*strength)
    # Source pressure, sweep direction and sections are artistic parameters.
    shift=span*(.27+.83*strength)
    arc=shape('Wake',v,(0.,.23),(.14,.078),(.34,.36),(.69,.81),(.87,.91),(1.,.65))
    journey=paint('Drift',-.58*shift,(u,1.),(arc,shift*.67),(current,shift*.44),(scatter,.05*shift))
    tool=field('Scoop',at,span)
    contact=dot('Fingers',pull,tool)
    lip=shape('UpperTrace',v,(0.,.001),(.53,.004),(.81,.016),(.921,.174),(.978,.91),(1.,.98))
    foot=shape('Settling',v,(0.,.96),(.047,.922),(.081,.527),(.233,.185),(.37,.031),(1.,0.))
    edge=shape('Fronts',distance,(0.,.01),(.07,.033),(.145,.346),(.214,.95),
               (.239,.752),(.44,.031),(.6,.014),(1.,.004))
    floc=shape('Motes',distance,(0.,.943),(.1,.89),(.167,.549),(.243,.145),(.51,.04),(1.,.006))
    bleed=shape('DropOut',scatter,(0.,.026),(.23,.032),(.36,.513),(.41,.94),(.64,.546),(.79,.219),(1.,.035))
    # Sightline across the actual carrier. The visual film cannot swell the bed.
    if mode=='pot':
        chord=shape('Pot',u,(0.,.037),(.047,.382),(.179,.749),(.41,.974),
                    (.54,.987),(.79,.797),(.952,.391),(1.,.045))
    elif mode=='plane':
        chord=paint('ThinDraw',.32,(current,.18),(scatter,.24),(tool,.29*strength),(pull,.103))
    elif mode=='lift':
        chord=paint('TrailingBath',.055,(tool,.44),(contact,.22),(pull,.127),(foot,.107),(current,.093))
    elif mode=='trough':
        chord=paint('UnderFlow',.75,(current,.135),(lip,-.163),(tool,.124))
    elif mode=='loop':
        chord=paint('FullTub',.637,(current,.22),(foot,.1),(contact,.074))
    elif mode=='still':
        chord=paint('StillWater',.823,(current,.094),(scatter,.063),(lip,-.13))
    else:raise ValueError('Unsupported receiver '+mode)
    # A vat may contain a dense body, sediment, a broken surface scum
    # and a tool wake together. Only an occupied coating can be transferred.
    fieldBase=g.mix('Liquor',(current,.43),(scatter,.217),(trace,.08),(bleed,.177),
                    (foot,.068),(lip,.028))
    marks=g.mix('Mottle',(floc,.51),(edge,.38),(scatter,.11))
    if effect=='fibre':
        # Undispersed rag knots and short strands in the same suspension.
        drift=g.grain('Thread',M*.232,2.6*stretch,levels=2,angle=-23.*strength)
        spun=shape('Frays',drift,(0.,.01),(.32,.015),(.43,.21),(.53,.74),(.78,.974),(1.,.98))
        knot=dot('Bale',bleed,spun)
        loadField=paint('Pulp',.035,(marks,.241),(spun,.224),(knot,.42),(fieldBase,.16),(contact,-.13))
    elif effect=='wash':
        waste=dot('Carry',edge,flow(g,journey,arc,contact,stretch))
        loadField=paint('Rinse',.068,(current,.167),(marks,.151),(waste,.24),(foot,.116),
                    (tool,.39),(pull,.116),(trace,.07))
    elif effect=='skin':
        seam=paint('Crust',-.057,(v,.99),(pull,.09),(scatter,.104),(tool,-.113))
        frozen=shape('Skim',seam,(0.,0.),(.691,.014),(.801,.194),(.884,.866),(.983,.976),(1.,.816))
        skin=dot('Crackle',frozen,bleed)
        loadField=paint('Pellicle',.031,(frozen,.37),(skin,.17),(fieldBase,.481),
                        (marks,.119),(trace,.077),(contact,-.171))
    elif effect=='settle':
        sediment=paint('Floor',.07,(v,1.),(current,-.103),(scatter,-.063),(pull,.037),
                       (tool,.154*strength))
        height=.14+.27*load
        deep=shape('Bed',sediment,(0.,.979),(height*.57,.958),(height,.73),
                   (height*1.11,.19),(height*1.56,.045),(.867,.014),(1.,.013))
        loadField=paint('Settled',.066,(deep,.413),(fieldBase,.431),(marks,.116),
                        (contact,.27),(trace,.059))
    elif effect=='swirl':
        # A point on a swept trough has a different family of contacts
        # from an axisymmetric bowl. The return turns towards the tool.
        axis=paint('Side',-at,(u,1.),(current,.082))
        height=paint('Cross',-.513,(v,1.),(pull,.084))
        radius=paint('Eddies',-.042,(dot('Lat',axis,axis),.82),(dot('Vert',height,height),1.1),
                    (current,.077),(scatter,.037),(trace,.017),(pull,.052))
        wave=shape('Ribbons',radius,(0.,.136),(.038,.871),(.086,.247),(.159,.681),(.203,.347),
                   (.252,.953),(.29,.39),(.41,.71),(.63,.198),(1.,.551))
        loadField=paint('Stir',.041,(wave,.497),(fieldBase,.352),(marks,.154),(contact,-.096))
    elif effect in ('cord','paste','lift'):
        stick=shape('Dragged',pull,(0.,.001),(.17,.136),(.33,.772),(.387,.929),(.472,.124),
                    (.67,.693),(.853,.961),(1.,.635))
        comb=dot('Tongues',stick,tool)
        if effect=='cord':
            loadField=paint('Fold',.019,(pull,.214),(comb,.283),(marks,.237),(fieldBase,.429),(tool,-.065))
        elif effect=='paste':
            skin=dot('Stroke',stick,bleed)
            loadField=paint('Slake',.103,(comb,.38),(fieldBase,.369),(marks,.205),(skin,.31),(tool,-.254))
        else:
            track=paint('Submerged',.058,(v,.86),(pull,.139),(current,-.111),(comb,.19))
            rind=shape('Emersion',track,(0.,.21),(.53,.14),(.81,.37),(.931,.937),(.971,.664),(1.,.196))
            loadField=paint('Lift',.035,(comb,.31),(fieldBase,.396),(marks,.154),(rind,.366))
    elif effect in ('float','comb','pepper'):
        trail=paint('WakeDraw',-.17,(current,.42),(v,.453),(pull,.025),(scatter,.053),(tool,.136))
        if effect=='comb':
            count=max(4,round(g.w/M))
            teeth=g.lanes('Teeth',clamp(g,'Sweep',journey),count,.203,.061)
            wake=dot('Downstream',teeth,arc)
            trail=paint('CombPass',-.011,(trail,.894),(teeth,.238),(wake,.143))
        else:
            trail=paint('Spreading',.018,(trail,.34),(current,.12),(distance,.478),(marks,.1))
        veins=shape('ContactLines',trail,(0.,.06),(.136,.265),(.24,.069),(.321,.848),(.353,.121),
                    (.46,.219),(.513,.77),(.589,.86),(.62,.083),(.656,.682),(.764,.911),
                    (.842,.103),(.937,.468),(1.,.821))
        if effect=='pepper':
            void=g.grain('Holes',t*3.9,1.01,kind='Billow',density=.46,levels=2)
            air=shape('Puncture',void,(0.,.919),(.13,.911),(.214,.11),(.271,.015),(1.,.001))
            veins=paint('DropsInBath',.012,(veins,.763),(air,.467))
        loadField=paint('Rafts',.021,(veins,.807),(trace,.062),(fieldBase,.105),(marks,.084))
    else:raise ValueError('Unknown preparation '+effect)
    # Keep geometric path and spatial absorption separate. A cleared lane
    # only affects the local colour and microfacet response, never the volume.
    pigment=paint('MaterialRead',.079,(loadField,.888),(trace,.049),(contact,.05*strength))
    path=g.mix('LineIntegral',(chord,.939),(current,.041),(trace,.02))
    rough=paint('FinishRead',.014,(marks,.243),(pull,.225),(scatter,.101),(trace,.148),
                (loadField,.26),(tool,.115*strength))
    return tuple(clamp(g,key,signal) for key,signal in
                (('DensityOut',pigment),('ChordOut',path),('SurfaceOut',rough)))


def flow(g,shift,arc,drag,stretch):
    trail=g.grain('Drag',g.r['midMm']*.184,3.81*stretch,levels=3)
    return g.mix('Drain',(trail,.51),(drag,.243),(shift,.139),(arc,.108))
