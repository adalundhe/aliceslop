"""Saint Orra premises. The same hand-written account supplies every sign.
No world activation, rendering, mutable random sequence or locale dependency.
"""
from dataclasses import dataclass, replace
from hashlib import blake2b
from pathlib import Path
from functools import lru_cache
from typing import Callable, Optional
import string

HERE = Path(__file__).resolve().parent
SITES = tuple('shop stall domestic upper office yard works warehouse quay hall'.split())
DISTRICTS = dict(zip('bell quay gardens vale station opera'.split(), (
    'Bell Street','Lily Quay','Winter Gardens',"Vale's Mortuary",'Flower Station',"Vesper's Opera")))
MEDIA = dict(zip('painted gilt glass glass_gilt incised cast cut paper'.split(),
                 'brush leaf reverse reverse_leaf chisel foundry fret press'.split()))
LAYOUTS = {
    'fascia': ('painted','gilt','cast','cut'),
    'hanging': ('painted','gilt'),
    'panel': ('painted','gilt','incised','cast'),
    'window': ('glass','glass_gilt'),
    'door': ('painted','incised','cast'),
    'yard': ('painted','cast','incised','cut'),
    'label': ('paper','painted')
}
EMBLEMS = tuple(('mortar key boot fish sheaf reel watch quill teapot hat book candle '
    'horseshoe bell anchor scissors spectacles rose bottle wheel hammer loaf pearl urn '
    'crown camera scales brush star carriage shell lyre spool saw rope cow').split())
QUALITY = ('plain','sound','fine')
SITE_LAYOUTS = {
    'stall':('hanging','panel','label'),
    'domestic':('hanging','door','window','panel','label'),
    'upper':('fascia','door','window','panel','label'),
    'hall':('fascia','hanging','door','window','panel','label'),
    'shop':('fascia','hanging','door','window','panel','label'),
    'office':('fascia','door','window','panel','label')
}
ALPHABET = frozenset(string.ascii_letters+string.digits+" &.,'-")
SCHEDULES = {
    # Times local, public attendance, Monday to Friday, Saturday, Sunday.
    # Consecutive hours, not a staffing rota or a guarantee of open doors.
    'bread':  ('0600-2000','0600-2200','0700-1000'),
    'fresh':  ('0630-1930','0600-2200','0800-1100'),
    'provision':('0730-2100','0730-2230',''),
    'retail': ('0830-1930','0830-2100',''),
    'fine':   ('0930-1800','0930-1500',''),
    'craft':  ('0800-1800','0800-1400',''),
    'call':   ('0900-1230 1400-1830','0900-1300',''),
    'office': ('1000-1700','1000-1300',''),
    'bank':   ('1000-1600','1000-1300',''),
    'school': ('0900-1200 1330-1630','0900-1200',''),
    'hall':   ('1830-2300','1330-1630 1830-2300',''),
    'rooms':  ('1000-2130','1000-2200',''),
    'coach':  ('0600-2200','0600-2200','0800-1900'),
    'dock':   ('0600-1730','0600-1400',''),
    'market': ('0430-1200','0430-1230',''),
    'dining': ('0630-2100','0630-2130','0900-1500'),
    'inn':    ('0700-2300','0700-2300','1300-1500 1800-2200'),
    'house':  ('0600-2300','0600-2300','0700-2200')
}
FORMS = ('initial','name','family','partners','company','madam','house','sisters','brothers','hotel')
class FitError(ValueError):
    """An allowed message cannot be fitted without changing its sense."""

@dataclass(frozen=True)
class Trade:
    key: str
    category: str
    name: str
    short: str
    emblem: str
    goods: str
    service: str
    sites: tuple[str,...]
    districts: tuple[str,...]
    media: tuple[str,...]
    layouts: tuple[str,...]
    quality: str
    flags: tuple[str,...]
    forms: tuple[str,...]
    schedule: str
    site: str = ''
    medium: str = ''
    district: str = ''

@dataclass(frozen=True)
class Legend:
    lines: tuple[str,...]
    roles: tuple[str,...]
    owner: str
    house: str
    emblem: str
    trade: str
    layout: str
    medium: str
    site: str
    quality: str
    hand: str
    flags: tuple[str,...]
    hours: tuple[tuple[tuple[int,int],...],...]
    district: str
    category: str
    schedule: str

def _pick(seed, lane, entries):
    if not entries:
        raise ValueError('No matching choices in '+lane)
    payload=(str(int(seed))+'|'+lane).encode('ascii')
    key=blake2b(payload,digest_size=8,person=b'OrraMerchant').digest()
    return entries[int.from_bytes(key,'big') % len(entries)]

def _fields(values, allowed):
    if values=='*':
        return tuple(allowed)
    tokens=tuple(values.split())
    if not tokens or len(set(tokens))!=len(tokens) or set(tokens)-set(allowed):
        raise ValueError('Invalid selection '+values)
    return tokens

def _text(text):
    if not text.strip() or text.strip()!=text or set(text)-ALPHABET or '  ' in text:
        raise ValueError('Unprintable text '+repr(text))
    return text

@lru_cache(maxsize=4)
def read(path=HERE/'Premises.trade'):
    trades={}
    group=None
    for i,s in enumerate(Path(path).read_text(encoding='utf-8').splitlines(),1):
        if not s or s.startswith('#'):
            continue
        if s[0]=='@':
            category,sites,districts,media,layouts,quality,forms,schedule,flags=s[1:].split('|')
            group=(_fields(sites,SITES),_fields(districts,DISTRICTS),_fields(media,MEDIA),
                   _fields(layouts,LAYOUTS),_fields(quality,QUALITY)[0],
                   tuple(flags.split()),_fields(forms,FORMS),_fields(schedule,SCHEDULES)[0])
            if any(not set(group[2]).intersection(LAYOUTS[t]) for t in group[3]):
                raise ValueError('Unmakeable layout in '+category)
            continue
        if not group:
            raise ValueError('Missing category')
        key,name,short,emblem,goods,service=s.split('|')
        if key in trades or not key.isidentifier() or emblem not in EMBLEMS:
            raise ValueError('Check row '+str(i)+' '+key)
        trades[key]=Trade(key,category,_text(name),_text(short),emblem,_text(goods),_text(service),*group)
    if not trades:
        raise ValueError('Missing business accounts')
    return tuple(trades.values())

def _district(value):
    if value in DISTRICTS or not value:
        return value
    for key,title in DISTRICTS.items():
        if value==title:
            return key
    raise ValueError('No commercial district '+value)

def _select(record,site,district,medium):
    permitted=SITE_LAYOUTS.get(site,tuple(LAYOUTS))
    faces=tuple(t for t in record.layouts if t in permitted and
                (not medium or medium in LAYOUTS[t]))
    media=tuple(m for m in record.media if any(m in LAYOUTS[f] for f in faces))
    if not faces or (medium and medium not in media):
        raise ValueError('Incompatible sign support')
    return replace(record,site=site,medium=medium,district=district,
                   layouts=faces,media=media)

def choose(seed:int, site:str, district:str='', medium:str='', trade:str='', *,
           layout:str='', quality:str='') -> Trade:
    district=_district(district)
    permitted=SITE_LAYOUTS.get(site,tuple(LAYOUTS))
    options=[r for r in read() if site in r.sites and (not trade or trade==r.key)
             and (not district or district in r.districts) and (not quality or quality==r.quality)
             and (not medium or medium in r.media)
             and any(f in permitted and (not layout or layout==f) and
                     (not medium or medium in LAYOUTS[f]) for f in r.layouts)]
    if not options:
        raise ValueError('Ineligible premises '+repr((site,district,medium,trade,layout,quality)))
    result=_pick(seed,'tenant/'+site+'/'+district,sorted(options,key=lambda r:r.key))
    return _select(result,site,district,medium)

FAMILY = tuple(('Alderwick Alton Ashbell Aveling Bellrose Bexford Bowerby Bracken Bramell Brindle '
    'Brinlow Broadby Brownlow Candell Cartland Cherrit Clayworth Copperby Corston Cressall '
    'Croft Dale Darnett Delrow Denning Dore Dowsett Drayle Durnford Everden Fallow Fenby '
    'Fenton Finch Fogg Fotherby Frost Fullerton Garnell Gaskell Gilding Gorse Greaves Hadlow '
    'Hale Halkett Hartley Harwell Heath Hensell Hester Hinding Holloway Holme Inchley Ingram '
    'Keene Kersall Kettleby Langridge Lark Littledale Lockwood Luff Marsh Mere Merrow Merton '
    'Mills Millward Morley Nairn Northcott Oakham Orton Page Penrose Pettifer Pike Plowden '
    'Porter Pryce Quill Reed Roper Rounce Rowell Salt Selwyn Shore Sill Skelton Slate Somerby '
    'Southall Spalding Stannard Stokes Swan Thorne Truelove Turnell Underwood Vale Venn '
    'Wadding Wade Wakeford Waller Webb Westcott Wickham Wills Withers Wray Yardley').split())
GIVEN = tuple(('Ada Alfred Alice Arthur Beatrice Benjamin Clara David Edith Edward Eleanor Edwin '
    'Ellen Eliza Emily Emma Florence Francis Frederick George Grace Hannah Harriet Henry James '
    'Jane John Joseph Louisa Lydia Martha Mary Matilda Nellie Oliver Percy Richard Robert '
    'Sarah Sophia Stephen Thomas Walter William').split())
FEMALE = tuple('Ada Beatrice Clara Edith Eliza Ellen Florence Jane Louisa Mary Ruth Sarah'.split())
HOUSES = ('Albion','Arcade','Arcadian','Crescent','Crown','Exchange','Jubilee','Regent',
          'Riverside','Orra','Victoria','Imperial','Parade','Pavilion','Central','Union')
INNS = ('The Golden Bell','The Copper Kettle','The Barley Sheaf','The Red Rose','The Evening Star',
        'The Anchor & Crown','The Horseshoe','The Three Keys','The Golden Wheel','The Gilt Crown')

def _identity(trade,seed,owner):
    def pick(k,items):
        return _pick(seed,trade.key+'/'+k,items)
    family=pick('family',FAMILY)
    person=pick('given',GIVEN)
    second=pick('partner',tuple(t for t in FAMILY if t!=family))
    form=pick('form',trade.forms)
    title=pick('place',HOUSES)
    house=pick('house',INNS) if form=='hotel' else title+' '+trade.name if form=='house' else ''
    if owner:
        owner=_text(owner)
        return owner,owner if house else '',(owner,)
    elder=pick('woman',FEMALE)[0]
    younger=pick('sister',tuple(t for t in FEMALE if t[0]!=elder))[0]
    full={
        'initial':person[0]+'. '+family, 'name':person+' '+family,
        'madam':pick('prefix',('Mrs.','Miss'))+' '+family,
        'family':family+pick('familyform',(' & Son',' & Sons',' & Daughter')),
        'partners':family+' & '+second, 'brothers':family+' Brothers',
        'sisters':elder+'. & '+younger+'. '+family,
        'company':family+' & Co.', 'house':house, 'hotel':house
    }[form]
    short=full.replace(' Brothers',' Bros.')
    if form=='name':
        short=person[0]+'. '+family
    if form in ('house','hotel'):
        return full,house,(full,) if form=='house' else (full,full.removeprefix('The '))
    return full,house,tuple(dict.fromkeys((full,short,family)))

def hours(trade:Trade,seed:int):
    daily,sat,sun=SCHEDULES[trade.schedule]
    def day(text):
        def minute(z):
            return int(z[:2])*60+int(z[2:])
        return tuple(tuple(map(minute,t.split('-'))) for t in text.split())
    week=[day(daily)]*5+[day(sat),day(sun)]
    if trade.schedule in ('retail','craft','provision','fine'):
        early=_pick(seed,trade.key+'/halfday',(1,2,3,None,None,None))
        if early is not None:
            week[early]=((week[early][0][0],17*60 if trade.schedule=='provision' else 14*60),)
    return tuple(week)

def attending(week,weekday:int,minute:int)->bool:
    if not 0<=weekday<7 or not 0<=minute<1440:
        raise ValueError('Local weekday and minute required')
    return any(a<=minute<b for a,b in week[weekday])

def next_change(week,weekday:int,minute:int)->Optional[int]:
    """Minutes until the next change. A constant week has no event."""
    start=attending(week,weekday,minute)
    for i in range(8):
        day=(weekday+i)%7
        for at in sorted({t for pair in week[day] for t in pair} | {0}):
            delta=i*1440+at-minute
            if 0<delta<=10080 and at<1440 and attending(week,day,at)!=start:
                return delta
    return None

def write(trade:Trade, seed:int, layout:str, widths:tuple[int,...], *, owner:str='',
          street:str='', number:int=0, measure:Optional[Callable[[str],float]]=None, medium:str='')->Legend:
    """Return one complete line per slot, in display order. No ellipses or clipping.
    Supply widths normalized for each slot's letter height, or measure with len.
    The selected proprietor is stable across artwork, sites and fit attempts.
    """
    if not widths or len(widths)>6 or any(not w>0 or w==float('inf') for w in widths):
        raise ValueError('Expected one to six finite positive measures')
    site=trade.site or next((s for s in trade.sites if layout in SITE_LAYOUTS.get(s,LAYOUTS)),None)
    if layout not in trade.layouts or not site:
        raise ValueError('No '+layout+' for '+trade.key)
    if not isinstance(number,int) or number<0:
        raise ValueError('Invalid house number')
    if street:
        _text(street)
    draw=measure or len
    def pick(key,seq):
        return _pick(seed,trade.key+'/'+key,seq)
    if medium and trade.medium and medium!=trade.medium:
        raise ValueError('Different specified medium')
    allowed=tuple(t for t in LAYOUTS[layout] if t in trade.media)
    finish=medium or trade.medium or pick('finish/'+layout,allowed)
    if finish not in allowed:
        raise ValueError('No '+finish+' on this '+layout)
    full,house,names=_identity(trade,seed,owner)
    if 'hotel' in trade.forms and full in INNS:
        emblem=('bell','teapot','sheaf','rose','star','anchor','horseshoe','key','wheel','crown')[INNS.index(full)]
    else:
        emblem=trade.emblem
    heading=trade.name.upper()
    shorter=trade.short.upper()
    def head(s):
        return s.upper() if layout in ('fascia','hanging','yard') or trade.quality=='plain' else s
    text={
        'trade':(heading,shorter),
        'owner':tuple(map(head,names)),
        'joint':tuple(head(t)+' - '+head(trade.short) for t in names if trade.short.lower() not in t.lower()),
        'goods':(trade.goods,),
        'service':(trade.service,),
        'address':tuple(t for t in (((str(number)+', ') if number and street else '')+street,
                                   'No. '+str(number) if number else '') if t),
        'product':(trade.short,trade.name),
        'city':('Saint Orra','St. Orra')
    }
    # Each composition has one principal. An inscription can give a trade,
    # a named house, or a single line including both. Do not repeat a short
    # title beside its long version on the same face.
    if layout=='label':
        seqs=[('goods','owner','service','address','city','trade'),
              ('product','owner','goods','service','address','city')]
    elif layout=='door':
        seqs=[('owner','trade','service','goods','address','city'),
              ('trade','owner','address','service','goods','city')]
    elif layout=='yard':
        seqs=[('trade','service','owner','goods','address','city'),
              ('owner','trade','goods','service','address','city')]
    elif layout=='window':
        seqs=[('trade','goods','service','owner','address','city'),
              ('owner','trade','goods','service','address','city')]
    elif layout=='hanging':
        seqs=[('trade','goods','owner','service','address','city'),
              ('owner','trade','service','goods','address','city')]
    elif layout=='fascia':
        seqs=[('owner','trade','goods','service','address','city'),
              ('trade','owner','service','goods','address','city')]
    else:
        seqs=[('owner','trade','goods','service','address','city'),
              ('trade','owner','service','goods','address','city')]
    if pick('order/'+layout,(0,1)):
        seqs.reverse()
    if len(widths)==1 and layout=='fascia':
        seqs.insert(0,('joint',))
    # Prefer named premises to an unrelated family alone on a projecting sign.
    if len(widths)==1 and layout=='hanging' and full!=house:
        seqs.sort(key=lambda s:s[0]!='trade')
    seqs.extend([('trade','owner','goods','service','address','city'),
                 ('trade','goods','service','owner','address','city'),
                 ('owner','goods','service','trade','address','city')])
    for seq in seqs:
        lines=[]
        roles=[]
        for component in seq:
            if len(lines)==len(widths):
                break
            if not lines and component!=seq[0]:
                break
            for s in text[component]:
                if any(x.upper()==s.upper() or (component=='trade' and s.upper() in x.upper()) for x in lines):
                    continue
                if 0<draw(s)<=widths[len(lines)]:
                    lines.append(s)
                    roles.append(component)
                    break
        if len(lines)==len(widths):
            return Legend(tuple(lines),tuple(roles),full,house,emblem,trade.key,layout,finish,
                          site,trade.quality,MEDIA[finish],trade.flags,
                          hours(trade,seed),trade.district,trade.category,trade.schedule)
    raise FitError('No unabridged inscription for '+trade.key+' '+layout+' '+str(widths))
