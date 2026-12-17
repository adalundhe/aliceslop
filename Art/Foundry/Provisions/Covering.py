"""Skin and keratin in native Maya. All wavelengths and charts in the fitted rest frame.
The organic Frontier descriptor owns its pore and short furrow normals on eligible sites.
The Maya skin there stops at large skin lines. Hair shafts have separate ownership.
"""
from Finish import cutout,crest,inset,opposite,oval,sq,between,fixed,wavering,maximum

def panel(g):
    p=g.p
    a,b,c=g.scales
    blush=fixed(g,'Vascular',a,1.4,levels=4,angle=p['bearing'])
    islands=fixed(g,'BasalMelanin',b*1.37,1.3,'Billow',.86,3)
    slack=fixed(g,'DriftTension',a*1.55,2.9,levels=2,angle=p['bearing'])
    grain=fixed(g,'Corneum',c,1.23,'Billow',.72,3)
    fine=fixed(g,'Lay',c*1.83,2.2,levels=3,angle=p['bearing']+14)
    return blush,islands,slack,grain,fine

def ridges(g,method,detail):
    from math import cos,sin,pi
    blush,islands,slack,grain,fine=detail
    p=g.p
    w=p['warp']
    rad=p['bearing']*pi/180.
    x=g.affine('ShiftPivot',-.5,(g.u,1.))
    y=g.affine('RisePivot',-.52,(g.v,1.))
    s=g.affine('Along',0.,(x,cos(rad)),(y,sin(rad)))
    t=g.affine('Across',0.,(x,-sin(rad)),(y,cos(rad)))
    arc=sq(g,'Sweep',s)
    coord=g.affine('Line',.5-w*.5,(t,.65),(arc,p['bend']),(slack,w*.85),(islands,w*.15))
    turns=g.lanes('Crests',coord,p['count'],.217,.052)
    rows=g.shape('Armour',turns,(0.,.06),(.08,.16),(.22,.45),(.51,.79),(.72,.97),(1.,.91))
    sweat=fixed(g,'SweatMarks',g.scales[-1]*2.82,1.11,'Billow',.59,2)
    pits=g.shape('OpenSweat',sweat,(0.,0.),(.5,.01),(.69,.5),(.82,1.),(1.,1.))
    mouths=g.mul('Opening',turns,pits)
    crosses=g.affine('FoldAxis',.476,(s,.54),(t,-.27),(slack,.048))
    folds=g.lanes('Flexure',crosses,p['folds'],.043,.206)
    bruise=g.mul('Suppression',folds,rows)
    height=g.affine('Grips',.29,(rows,.44),(bruise,-.36),(mouths,-.27),(folds,-.284),(slack,.15),(fine,.074))
    colour=g.affine('PalmarPigment',.294,(blush,.33),(islands,-.12),(rows,.21),(folds,-.17),(grain,.14))
    gloss=g.affine('ContactPolish',.172,(rows,.423),(fine,.24),(mouths,.26),(slack,.17))
    if method=='grip':return colour,height,gloss
    cx=g.seat['position']
    stain=oval(g,'BearingPatch',g.u,g.v,cx,p['wearAngle'])
    edge=g.affine('UnevenBearing',-.21,(stain,1.),(islands,.42),(grain,.096))
    bed=inset(g,'Pressure',edge,.48,1.25)
    dust=g.mul('WearDust',grain,bed)
    horn=g.affine('Pad',.36,(rows,.12),(fine,.18),(grain,.21),(slack,.17))
    rind=g.affine('WorkTone',.71,(islands,-.158),(blush,.21),(grain,.224))
    place=g.affine('Drying',.17,(dust,.44),(fine,.21))
    if method=='fissure':
        transverse=g.affine('AlongCrack',.462,(s,.46),(t,.25),(islands,.087),(grain,.026))
        tear=g.lanes('Tears',transverse,p['splits'],.042,.14)
        end=g.shape('NearBorder',edge,(0.,.06),(.26,.41),(.54,.95),(.84,.82),(1.,.43))
        fissure=g.mul('Opened',tear,end)
        horn=g.affine('SplitPad',0.,(horn,1.),(fissure,-.92))
        rind=g.affine('SplitHue',0.,(rind,1.),(fissure,-.835))
    elif method!='callus':raise ValueError(method)
    return (between(g,'Hardened',colour,rind,bed),between(g,'Thickened',height,horn,bed),
            between(g,'Flake',gloss,place,bed))

def nail(g,method,detail):
    blush,islands,slack,grain,fine=detail
    p=g.p
    bend=g.affine('Arch',-.5,(g.u,1.))
    arch=sq(g,'ArchCurve',bend)
    drag=g.affine('Distal',0.,(g.v,.95),(arch,.512),(slack,.066))
    growth=g.affine('PlateGrowth',.026,(g.u,.926),(slack,.043),(islands,.009))
    # Each layer is a separate material. Pin the outlines and shared ruling to
    # the same component frame, including the clipped ends of the plate.
    import random
    from Finish import seed
    g.random=random.Random(seed(g,'Ruling'))
    stria=g.lanes('LongFlutes',growth,p['count'],.16,.14)
    corners=sq(g,'CornerCut',arch)
    rise=g.affine('Rising',-.495,(g.v,1.))
    sides=sq(g,'Shoulder',rise)
    board=g.affine('Shape',-.064,(corners,23.1),(sides,4.43),(islands,.069),(slack,.031))
    extent=inset(g,'Perimeter',board,.988,1.012)
    limit=g.shape('EndBed',drag,(0.,1.),(p['tip']-.006,1.),(p['tip']+.006,0.),(1.,0.))
    stamp=g.mul('BedEnd',extent,limit) if method=='bed' else extent
    cutout(g,stamp,.5,.43)
    root=oval(g,'PaleMoon',g.u,g.v,g.seat['position'],p['bearing'])
    moon=inset(g,'Lunula',root,.82,1.117)
    margin=g.shape('Join',drag,(0.,0.),(p['tip']-.06,.04),(p['tip'],.31),(p['tip']+.045,.98),(1.,1.))
    if method=='bed':
        filaments=g.grain('NarrowPink',g.scales[1],6.2,'Billow',.89,3)
        tone=g.affine('DermalRed',.302,(filaments,-.324),(blush,.36),(moon,.388),(fine,.21),(margin,.22))
        return tone,g.mix('SoftBed',(stria,.35),(fine,.29),(blush,.36)),g.mix('Nap',(filaments,.77),(grain,.23))
    if method!='plate':raise ValueError(method)
    clip=g.mul('Clipped',margin,grain)
    tone=g.affine('Milk',.27,(stria,.181),(slack,.31),(fine,.193),(grain,.11))
    height=g.affine('Arc',.51,(arch,-1.62),(stria,.18),(fine,.174),(clip,-.34))
    gloss=g.affine('Polished',.632,(stria,-.318),(clip,-.346),(fine,.198),(islands,.104))
    return tone,height,gloss

def dermis(g,method,detail):
    blush,islands,slack,grain,fine=detail
    p=g.p
    a,b,c=g.scales
    w=p['warp']
    q=g.affine('Flexion',.056-.5*w,(g.v,.635),(g.u,.244),(slack,.74*w),(blush,.26*w))
    r=g.affine('Bend',.38-.4*w,(g.v,-.259),(g.u,.432),(blush,.56*w),(islands,.24*w))
    primary=g.lanes('Valleys',q,p['count'],p['cut'],.154)
    secondary=g.lanes('Plateaux',r,p['cross'],p['cut']*.66,.18)
    fade=g.mul('Segment',secondary,slack)
    oil=fixed(g,'Lipid',b*1.43,1.49,'Billow',.82,2,angle=p['bearing'])
    mottling=g.shape('Mottle',islands,(0.,0.),(.274,.068),(.566,.183),(.69,.72),(.811,.964),(1.,1.))
    pigment=g.affine('Undertone',.333,(blush,.317),(mottling,-p['spots']),(fine,.118),(grain,.144),
                       (primary,-.115),(fade,-.112))
    height=g.affine('TensionLines',.429,(slack,.215),(primary,-.414),(fade,-.337),(blush,.11),(islands,.078))
    gloss=g.affine('OilLayer',.18,(oil,.56),(fine,.245),(slack,.144),(primary,-.19))
    if method=='fold': return pigment,height,gloss
    if method=='sheen':
        region=inset(g,'TZone',oval(g,'Glaze',g.u,g.v,g.seat['position'],p['bearing']),.26,1.42)
        gloss=g.affine('Highlight',.041,(gloss,.748),(region,.41))
        return pigment,height,gloss
    if method!='scar':raise ValueError(method)
    wav=wavering(g,'Strain',g.u,p['bends'])
    v=g.affine('Path',-.071,(g.v,1.),(wav,.086),(slack,.041),(islands,.015))
    rad=oval(g,'Repair',g.u,v,g.seat['position'],p['angle'])
    boundary=inset(g,'ScarMargin',rad,.36,1.28)
    seam=crest(g,'ScarRim',g.affine('Ring',0.,(rad,.479)),.34,.241)
    recross=g.lanes('FineTethers',g.u,p['sutures'],.147,.117)
    notched=g.mul('Tether',recross,seam)
    hue=g.affine('RepairColour',p['healed'],(fine,.185),(notched,-.22),(blush,.119))
    form=g.affine('Welt',p['height'],(fine,.114),(notched,-.355),(seam,-.116))
    coat=g.affine('SmoothPatch',.54,(seam,-.14),(fine,.33))
    return (between(g,'Streak',pigment,hue,boundary),between(g,'Ridge',height,form,boundary),
            between(g,'CleanLustre',gloss,coat,boundary))

def draw(g,method):
    base=panel(g)
    if method in ('grip','callus','fissure'):return ridges(g,method,base)
    if method in ('bed','plate'):return nail(g,method,base)
    return dermis(g,method,base)
