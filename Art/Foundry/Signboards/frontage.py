"""Compose an original shop sign in the measured writing field of a Maya backing.
Coordinates are cm, read from the pavement, Y up. A tenant keeps its identity
across signs. A painter keeps tools across neighbouring commissions. Weather
and old finishes belong to the placed face rather than the trade.
"""
from dataclasses import dataclass,asdict
from functools import lru_cache
from hashlib import blake2b
from pathlib import Path
import math, random, sys, json, uuid

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE/p) for p in ('Writing','Boards','Accounts')]
import merchant, placard, bearing
import signwriter as sw
from signwork import Face
import layout

def key(*parts):
    tag=json.dumps(parts,separators=(',',':'),allow_nan=False).encode('utf-8')
    return int.from_bytes(blake2b(tag,digest_size=8,person=b'Orra.Signer.1').digest(),'little')

def limit(x):
    return max(0.,min(1.,x))

@dataclass(frozen=True)
class Address:
    premises:int
    face:int
    maker:int
    district:str
    site:str
    layout:str
    street:str=''
    number:int=0
    trade:str=''
    medium:str=''
    owner:str=''
    board:str=''
    width:float=0.
    height:float=0.
    def __post_init__(self):
        if not self.premises or not self.face or not self.maker:raise ValueError('Missing building, face or shop hand')
        if self.layout not in merchant.LAYOUTS or self.site not in merchant.SITES:raise ValueError('Unknown service')
        if self.width<0 or self.height<0 or not math.isfinite(self.width+self.height):raise ValueError('Invalid size')
        if self.board and placard.PATTERNS[self.board][0]!=self.layout:raise ValueError('Wrong support')

@dataclass(frozen=True)
class Condition:
    # Authoring record. Fractional observations on this side of the shop.
    openSky:float
    windward:float
    drip:float
    handling:float
    chimney:float
    age:float
    repaired:float
    previous:str=''
    def __post_init__(self):
        if any(not 0.<=v<=1. for k,v in asdict(self).items() if k!='previous'):
            raise ValueError('Exposure outside the unit interval')
        if self.previous and not set(self.previous)<=merchant.ALPHABET:raise ValueError('Unsupported old inscription')
    def exposure(self):
        wet=limit(.57*self.openSky*(.46+.54*self.windward)+.31*self.windward+.52*self.drip)
        wear=limit(.05+self.age*(.54+.48*wet+.18*self.chimney)+self.handling*.13-.47*self.repaired)
        return wear,wet
# Distinct cuts, shading, composition and painter's tools. No screen-space effects.
@dataclass(frozen=True)
class Hand:
    display:str
    text:str
    order:str
    decoration:str
    weight:float
    tracking:float
    slant:float
    arch:float
    pressure:float
    small:bool
    def signature(self):
        return (self.display,self.text,self.order,self.decoration,
                self.small,'tilt' if self.slant>.06 else 'upright',
                'bow' if self.arch>.04 else 'straight')

# Nameplate surface and below-paint primer, then shade, key, caption and ornament.
# The brighter dark stocks use deep base pigments. Specular, dirt, chips, and
# translucency are separate outputs read from the actual chart.
PIGMENTS={
    'GreenOil':('124137 8f3c21 18120f 3b1813 f0cf80 ba904f','1d3530 774326 080e11 691c1b edd9ad bd7147','103e32 a24328 1d1210 081e1a e9e5be aa9c66'),
    'OxideOil':('72271a 977444 200913 300b0b f3dea1 d69d63','602323 45301c 1a1010 3a1412 e5c176 a77843'),
    'TarOil':('171918 743121 070904 542d22 d4b787 aa8b65','24211d 955635 120f0d 671b17 efd991 c17e41','1b211e 693923 100910 3d1414 e9e3ca c9bd8c'),
    'RoyalOil':('152639 603625 0d101b 632720 e0b258 c4914b','1f3344 8b4122 111116 4d1f15 f0db9c bbb4a2'),
    'IvoryOil':('cfbe93 a17f45 6a4a35 e3d3a3 1a2720 701d11','d3c3a4 6a523b 94633a e3c797 63211f 303a34'),
    'WineOil':('511d22 6a3120 210d0e 300a0c e9bd68 be8145','42181c 9c432c 170a0c 372213 efdfb1 c1864a'),
    'BlackCasting':('171b1c 843321 120b0a 4b251d f3dbab ba8349',),
    'Slate':('45433e 806d51 1d1714 1e2722 d3bc85 a69579',),
    'Freestone':('b2a186 8c7047 514434 6f5942 301f15 513720',),
    'BlueEnamel':('192e48 904b2c 041429 1d2026 f4efdf e6c770',),
    'Porcelain':('e6dcc1 9a834f 764331 bfaf83 192339 812216',),
    'Brass':('8c642e 6f350a 2a1f0a 632a0a 191511 302614',),
    'Rag':('d3c3a0 997044 816651 975437 221d18 6f2422',),
    'Straw':('ad8659 957144 6d462c 523023 20191a 421917',),
    'GroundGlass':('b2b7a3 8b5d2c 322215 8a6329 24271e 783c19',),
    'ClearGlass':('15251c 673925 100e14 36150d e4d8ad c8aa64','262422 543626 0f191a 142026 e6b75e b48539')
}
BACKING=dict(GreenOil=0,OxideOil=1,TarOil=1,RoyalOil=0,IvoryOil=1,WineOil=9,
             Slate=2,Freestone=10,BlackCasting=3,Brass=5,BlueEnamel=6,
             GroundGlass=7,ClearGlass=7,Rag=8,Straw=8,Porcelain=11)
TOOLS=dict(painted=0,gilt=1,glass=2,glass_gilt=3,incised=4,cast=5,cut=6,paper=7)

def make_hand(place,material,quality):
    # The trade of the maker is a stable part of the street. Borrowed tools
    # and a customer's budget constrain the commission without randomising
    # the structure anew for every glyph or opposite face.
    h=random.Random(key(place.maker,'tools'))
    r=random.Random(key(place.face,place.maker,'order'))
    raised=material in ('cut','cast')
    rigid=raised or material in ('incised','paper')
    families=('roman','egyptian','facet') if rigid else sw.FAMILIES
    display=h.choice(families)
    second=h.choice(('roman','egyptian','brush') if not rigid else ('roman','facet'))
    if material=='incised':display=h.choice(('roman','roman','facet'))
    order=h.choice(('single','double','step','divided','chain','fans'))
    detail=h.choice(sw.SCROLLS)
    stroke=h.choice((.86,.95,1.,1.08,1.16))
    spacing=h.choice((.078,.097,.126,.145)) if not raised else h.choice((.164,.19,.217))
    handicap={'plain':.9,'sound':.66,'fine':.46}[quality]
    if quality=='plain':
        order=r.choice(('single','divided','step','none'))
        detail=r.choice(('','',detail))
    if quality=='fine' and order=='single':order='double'
    if material in ('incised','paper'):order=r.choice(('single','double','divided','none'))
    if raised and place.layout!='fascia':order=r.choice(('none','single','double'))
    if material in ('incised','cast','cut'):detail=''
    slant=h.choice((.0,.0,.0,.105,.156)) if not rigid else 0.
    arch=r.choice((.0,.0,.0,.092,.167,.258)) if not rigid and place.layout not in ('label','door') else 0.
    return Hand(display,second,order,detail,stroke,spacing,slant,arch,
                0. if rigid else handicap*h.uniform(.69,1.), h.random()<.38)

# Writing arrangements. Ratios partition the depth of the allocated writing box
# between the larger shop name, secondary goods, proprietor, address and service.
@dataclass(frozen=True)
class Setting:
    name:str
    bands:tuple
    symbol:str=''
    justify:int=0
    line:str=''
    def signature(self):
        return (self.name,self.symbol,self.justify,self.line)

SETTINGS=(
    Setting('Plain',(1.,)),
    Setting('Folio',(.69,.31),'',0,'plain'),
    Setting('Two lines',(.55,.45)),
    Setting('House',(.52,.275,.205),'',0,'diamond'),
    Setting('Record',(.405,.26,.19,.145),'',-1,'plain'),
    Setting('Medal',(1.,),'top'),
    Setting('Crest',(.615,.385),'top',0,'star'),
    Setting('Arms',(.615,.385),'left',-1,'plain'),
    Setting('Riverside',(1.,),'left'),
    Setting('Return',(.5,.29,.21),'right',1,'plain'),
    Setting('Badge',(1.,),'right'),
    Setting('Seal',(.45,.30,.25),'left',-1,'star'),
    Setting('Counter',(.61,.39),'',0,'cross'),
    Setting('Ordinal',(.38,.62),'',0,'plain'),
    Setting('Standard',(1.,),'both'),
    Setting('College',(.44,.315,.245),'top',0,'plain'),
    Setting('Gazette',(.36,.23,.18,.13,.1),'',0,'diamond'),
    Setting('Ticket',(.49,.276,.234),'',0,'cross'),
    Setting('Device',(1.,),'between'),
)
def options(a,hand,ratio,quality,metal):
    if a.layout=='fascia':
        allowed=(0,0,1,2,7,8,8,10,10,12,13,14,14) if ratio>3. else (0,1,2,3,6,7,8,12,13)
    elif a.layout=='door':
        allowed=(0,1,1,2,3,4,5,6,12,13,15,17)
    elif a.layout=='label':
        allowed=(1,3,3,4,4,6,9,11,15,16,16,17,18)
    elif a.layout=='window':
        allowed=(1,2,3,5,5,6,6,11,12,13,15,15,16,17,18)
    elif a.layout=='yard':
        allowed=(0,1,1,2,2,3,4,7,8,9,11,12,17)
    elif a.layout=='hanging':
        allowed=(0,0,1,2,3,5,5,6,6,7,8,10,12,13,14,18)
    else:allowed=tuple(range(len(SETTINGS)))
    choices=[]
    for i in allowed:
        s=SETTINGS[i]
        if metal and (s.symbol or len(s.bands)>2):continue
        if quality=='plain' and s.symbol=='both':continue
        if s.symbol in ('left','right','both') and ratio<1.78:continue
        if s.symbol in ('top','between') and ratio>2.8:continue
        if s.symbol=='both' and ratio<2.3:continue
        if len(s.bands)>3 and ratio>2.46:continue
        choices.append(s)
    r=random.Random(key(a.face,'setting'))
    r.shuffle(choices)
    return list(dict.fromkeys(choices+[SETTINGS[1],SETTINGS[0]]))

def partition(plate,painter,setting):
    x0,y0,x1,y1=plate['clear']
    cx,cy=.5*(x0+x1),.5*(y0+y1)
    width=x1-x0;height=y1-y0
    scale=min(width,height)
    margin=(.049 if painter.order=='none' else .073)*scale
    x0+=margin;x1-=margin;y0+=margin;y1-=margin
    l=setting.symbol
    symbol=[]
    h=y1-y0;w=x1-x0
    if l in ('left','right','both'):
        side=min(h*.84,w*(.178 if l=='both' else .287))
        gap=min(.041*w,.14*h)
        if l in ('left','both'):
            symbol.append((x0+.5*side,cy,side))
            x0+=side+gap
        if l in ('right','both'):
            symbol.append((x1-.5*side,cy,side))
            x1-=side+gap
    if l in ('top','between'):
        height=min(.60*w,h*(.536 if l=='between' else .354))
        symbol.append((cx,y1-.5*height,height*.925))
        y1-=height+.056*h
    ornament=[]
    # The swags serve the name or frame. Do not leave a curly motif directly
    # behind a fine letter or a stud. A pictorial trade sign has its own area.
    if painter.decoration and not l and len(setting.bands)<=2:
        depth=min(.085*h,.046*w)
        if depth>.63:
            if len(setting.bands)==1:
                ornament.append((cx,y1-.5*depth,min(4.81*depth,.68*w),depth))
                y1-=1.34*depth
            ornament.append((cx,y0+.5*depth,min(5.45*depth,.68*w),depth))
            y0+=1.34*depth
    # Blank between lines scales with the writing friction and nib rather
    # than display resolution. Do not spend a line on empty text.
    gap=(y1-y0)*(.063 if len(setting.bands)<3 else .038)
    span=(y1-y0)-gap*(len(setting.bands)-1)
    y=y1;boxes=[];bars=[]
    for i,r in enumerate(setting.bands):
        baseline=y-span*r
        if baseline>=y or x0>=x1:raise ValueError('No writing field')
        boxes.append((x0,baseline,x1,y))
        if i+1<len(setting.bands) and (i==0 or setting.line=='plain') and setting.line:
            bars.append((.5*(x0+x1),baseline-.5*gap,x1-x0,gap))
        y=baseline-gap
    return boxes,symbol,ornament,bars

@lru_cache(maxsize=16384)
def measure(s,family,spacing,small,stroke):
    return sw.measure(s,family=family,height=1.,tracking=spacing,smallcaps=small,weight=stroke)
def design(a,condition):
    # Changing a neighbouring roof or a coat of varnish should never evict
    # the tenant or choose a different face. Each decision has its own key.
    tenant=merchant.choose(a.premises,a.site,a.district,a.medium,a.trade,layout=a.layout)
    choices=[m for m in tenant.media if m in merchant.LAYOUTS[a.layout]
             and (not a.board or m in placard.PATTERNS[a.board][1].split())]
    if not choices or a.medium and a.medium not in choices:raise ValueError('No matching stock and service')
    medium=a.medium or random.Random(key(a.face,'method')).choice(choices)
    board=a.board or placard.select(a.layout,medium,tenant.quality,a.face)
    size=placard.SITES[a.layout][0]
    spec=dict(key=board,seed=key(a.face,'shape')&0xffffffff,width=a.width or size[0],height=a.height or size[1])
    plate=placard.make(**spec)
    hand=make_hand(a,medium,tenant.quality)
    metal=medium in ('cut','cast')
    x0,y0,x1,y1=plate['clear']
    # A compositor may pick a shorter complete legend or another arrangement
    # on a tight casting. Truncating an owner's inscription is forbidden.
    for setting in options(a,hand,(x1-x0)/(y1-y0),tenant.quality,metal):
        boxes,*_=partition(plate,hand,setting)
        capacity=[]
        for i,(l,b,r,t) in enumerate(boxes):
            floor=(.43 if i==0 else .355)*(t-b)
            minimum=(.74 if metal else .13)
            capacity.append((r-l)/max(floor,minimum)/(.84 if metal else .709))
        def breadth(s):
            return max(measure(s,f,hand.tracking,hand.small,hand.weight) for f in (hand.display,hand.text))
        try:
            legend=merchant.write(tenant,a.premises,a.layout,tuple(capacity),owner=a.owner,
                                  street=a.street,number=a.number,medium=medium,measure=breadth)
            break
        except merchant.FitError:pass
    else:raise merchant.FitError('Writing space is too small at '+str(a))
    r=random.Random(key(a.face,'coats'))
    palette=list(r.choice(PIGMENTS[plate['surface']]).split())
    if medium in ('gilt','glass_gilt'):
        palette[4:]=r.choice([['ddad5e','c3904b'],['ebc477','cda969'],['d3a150','d5a662']])
    if medium=='glass' and plate['surface']=='ClearGlass':
        palette[4]=r.choice(('e7d8b9','e9ddc4','d3ab76'))
    if medium=='incised' and plate['surface']=='Slate':
        palette[4]=r.choice(('d5ba82','dacdb5','b18145'))
    wear,wet=condition.exposure()
    previous=condition.previous if BACKING[plate['surface']] in (0,1,9) else ''
    state=dict(key=board,seed=key(a.face,'coat')&0xffffffff,
               uuid=str(uuid.uuid5(uuid.NAMESPACE_URL,'orra:sign:'+str(a.premises)+'/'+str(a.face))),
               weather=wear,handling=condition.handling,smoke=condition.chimney,tool=hand.pressure,
               maintenance=condition.repaired,wetting=wet,faceUp=0.,support=BACKING[plate['surface']],
               ink=TOOLS[medium],relettered=bool(previous),previous=previous,
               colours=palette,rangeCm=.284 if plate['surface'].endswith('Oil') else min(.116,plate['depth']*.44),
               medium=medium,text=' / '.join(legend.lines),setting=asdict(setting),
               trade=asdict(legend),hand=asdict(hand),placement=asdict(a))
    if metal:
        state['letterMetal']=('sheet brass' if plate['surface']=='Brass' else 'cast iron' if medium=='cast' else r.choice(('sheet brass','rolled copper','zinc')))
        state.update(reliefCm=min(.81,plate['depth']*.43),bevelCm=min(.058,plate['depth']*.061))
    return spec,plate,state

def fingerprint(state):
    """Excludes trade name, wording, paint, seed, address, dimensions and distress."""
    setting=Setting(**state['setting'])
    painter=Hand(**state['hand'])
    field=(painter.order if painter.order in ('single','double','step','divided','chain','fans') else '')
    return (state['key'],state['medium'],tuple(setting.bands),setting.justify,setting.line,setting.symbol,painter.display,
            painter.text if len(setting.bands)>1 else '',field,
            painter.decoration if not setting.symbol and len(setting.bands)<=2 else '',
            state['trade']['emblem'] if setting.symbol else '',
            bool(painter.arch),painter.slant>.06,state.get('letterMetal',''))


def fit(group,box,align=0):
    x,y,w,h=extents(group)
    l,b,r,t=box
    # Uniform shrinks keep the pen and counter width, even on an arched
    # inscription. Recompute the offset on the exact outer shade path.
    scale=min(1.,(r-l)/w,(t-b)/h)
    if not 0.<scale<=1.:raise ValueError('Cannot fit')
    dx=l+.5*(align+1)*(r-l-w*scale)-x*scale
    dy=.5*(b+t-h*scale)-y*scale
    return tuple(Face().mount(layer,dx,dy,scale,scale)for layer in group)

def extents(group):
    xy=[p for pass_ in group for _,loop in pass_.paths for p in loop]
    if not xy:raise ValueError('Missing group')
    xs,ys=zip(*xy)
    return min(xs),min(ys),max(xs)-min(xs),max(ys)-min(ys)
def ruling(face,x,y,span,gap,kind):
    h=gap*.67
    l=x-span*.38
    r=x+span*.38
    if kind=='plain':
        face.rule(l,y,r,y,max(.027,h*.166))
    else:
        t=min(span*.042,h*1.18)
        if kind=='star':face.star(x,y,h*.62,6,math.pi/6)
        elif kind=='cross':
            for i in (-1,0,1):face.star(x+i*t*.557,y,h*(.47 if i==0 else .214))
        else:face.poly(x-t*.82,y,x,y+h*.43,x+t*.82,y,x,y-h*.43)
        for u in (-1,1):
            face.poly(x+u*t,y-.112*h,x+u*t,y+.112*h,x+u*span*.41,y)
def frame(plate,hand,orn,seed):
    rule=hand.order
    if rule=='none':return
    x,y,a,b=plate['clear']
    m=min(a-x,b-y)
    q=m*.0139
    w=m*.0093
    line=Face()
    if rule in ('step','double','chain','fans'):
        layout.margin(line,x+q,y+q,a-q,b-q,m*.069,w,seed)
    if rule=='single' or rule=='divided':
        for x0,y0,x1,y1 in ((x+q,y+q,a-q,y+q),(a-q,b-q,x+q,b-q)):
            if rule=='divided':
                mid=.5*(x0+x1)
                for end,f in ((x0,-1),(x1,1)):
                    line.rule(end,y0,mid+math.copysign(.13*m,end-mid),y1,w*.64)
                line.star(mid,y0,.012*m,4,0.)
            else:line.rule(x0,y0,x1,y1,w*.79)
        if rule=='single':
            for t in (x+q,a-q):line.rule(t,y+q,t,b-q,w*.76)
    if rule=='double':
        layout.margin(line,x+2.37*q,y+2.37*q,a-2.37*q,b-2.37*q,.061*m,w*.4,seed+1)
    if rule in ('fans','chain'):
        for u in (x+.052*m,a-.052*m):
            for v in (y+.047*m,b-.047*m):
                line.star(u,v,.018*m,8 if rule=='fans' else 4,math.pi/4)
        if rule=='chain':
            for u in (x+.041*m,a-.041*m):
                k=min(23,max(3,int((b-y)/(.064*m))))
                for j in range(1,k):
                    line.circle(u,y+.05*m+(b-y-.1*m)*j/k,.004*m,facets=10)
    orn.mount(line)

def paint(plate,state):
    face={k:Face() for k in layout.PASSES}
    hand=Hand(**state['hand'])
    setting=Setting(**state['setting'])
    boxes,symbols,ornaments,bars=partition(plate,hand,setting)
    src=state['trade'];medium=state['medium']
    relief=medium in ('cast','cut')
    brush=medium in ('painted','gilt','glass','glass_gilt')
    seed=state['seed']
    if len(boxes)!=len(src['lines']):raise ValueError('No body in allocation')
    if state['previous']:
        a,y,b,t=plate['clear']
        w=(b-a)*.893;h=(t-y)*.54
        old=state['previous']
        h=min(h,w/sw.measure(old,'egyptian',1.))
        face['Earlier']=fit(sw.write(old,'egyptian',h,tracking=.123,hand=.75,seed=seed^2173),(a,y,b,t))[0]
    frame(plate,hand,face['Pinstriping'],seed)
    for i,(box,text) in enumerate(zip(boxes,src['lines'])):
        x0,y0,x1,y1=box
        w=x1-x0;h=y1-y0
        family=hand.text if i else hand.display
        heading=not i
        spacing=hand.tracking
        weight=hand.weight if heading else min(1.,hand.weight)
        nominal=measure(text,family,spacing,hand.small,weight)
        cap=min(h*.963,w/nominal*(1.28 if not relief else 1.151))
        width=min(w*.992,cap*nominal*(1.21 if heading else 1.1))
        outline=cap*.021 if heading and brush else 0.
        shadow=(cap*.047,-cap*.061) if heading and brush else (0.,0.)
        curve=hand.arch*h if heading else 0.
        group=sw.write(text,family,cap,width=width,tracking=spacing,slant=hand.slant,
                       arch=curve,weight=weight,hand=hand.pressure,outline=outline,
                       shadow=shadow,seed=key(seed,i),smallcaps=hand.small,cut=relief)
        layout.register(face,fit(group,box,setting.justify))
    for i,(x,y,w)in enumerate(symbols):
        group=sw.emblem(src['emblem'],x,y,w,w,key(state['seed'],'emblem')%120)
        layout.register(face,group)
    for i,(x,y,w,h)in enumerate(ornaments):
        group=sw.scroll(hand.decoration,x,y,w,h,seed%4+i)
        face['Pinstriping'].mount(group[0])
    for bar in bars:ruling(face['Pinstriping'],*bar,setting.line)
    x0,y0,x1,y1=plate['clear']
    for k,layer in face.items():
        for _,path in layer.paths:
            if len(path)<3:raise ValueError('Open stroke')
            for x,y in path:
                if not (x0-.00001<=x<=x1+.00001 and y0-.00001<=y<=y1+.00001):
                    raise ValueError('Outside clearance '+str((k,(x,y),plate['clear'],state['text'])))
    if not face['Paint'].paths:raise ValueError('Empty inscription')
    return face

