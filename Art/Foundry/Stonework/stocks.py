"""Construction cards shared by the Maya author and the independent pack check."""
from pathlib import Path
import re
import unicodedata
import uuid

ROOT = Path(__file__).resolve().parent
FAMILY = uuid.UUID('1af54d86-7fe2-491b-aeb9-19977e38e592')
BOOKS = {
    'Quarry': ('Quarries and masons', 20, 'mineral', 'natural bed, U along strike'),
    'Binder': ('Lime, plaster and composites', 17, 'composite', 'U along float travel'),
    'Kiln': ('Kilns and tileworks', 23, 'fired clay', 'U along bed or throwing line'),
    'Joiner': ('Joiners, coopers and boatyards', 32, 'plant tissue', 'U along stock length'),
    'Ground': ('Ground, waterlines and neglect', 35, 'deposit', 'U along drift, V up a wall'),
}
# Small cross-trade bench for a first read and clean-process comparison.
PILOT = {'Portland roach','Welsh purple slate','Fibrous plaster','Terrazzo',
         'Encaustic tiles','Salt-glazed stoneware','Quarter-sawn oak',
         'Caulked deck planks','Duckweed mat','Salt efflorescence'}


def identity(title, key):
    return uuid.uuid5(FAMILY, title + '/' + key)


def cards(title, pilot=False):
    trade, count, substrate, axis = BOOKS[title]
    rows = []
    sheet = (ROOT/(title+'.yard')).read_text(encoding='utf-8')
    for index, line in enumerate(sheet.splitlines(), 1):
        if not line or line.startswith('#'):
            continue
        term, method, composition, finish, structure, dims, sizes, limits, palette, technique = line.split('|')
        name = term.lstrip('+')
        if pilot and name not in PILOT:
            continue
        key = ''.join(re.findall('[A-Za-z0-9]+', unicodedata.normalize('NFKD',name).encode('ascii','ignore').decode().title()))
        width, height, relief = map(float, dims.split())
        spacing, inclusion, tooth = map(float, sizes.split())
        lo, hi = map(float, limits.split())
        if not (0 < width <= 200 and 0 < height <= 200 and 0 < relief < min(width,height)*5
                and .02 <= tooth < inclusion < spacing and 0 < lo < hi < 1
                and re.fullmatch(r'[0-9a-f]{6}( [0-9a-f]{6}){3}',palette)):
            raise ValueError(f'{title}.yard line {index} has invalid dimensions, finish or pigment')
        profile = dict(widthCm=width,heightCm=height,reliefMm=relief,spacingMm=spacing,
                       inclusionMm=inclusion,toothMm=tooth,roughMin=lo,roughMax=hi)
        uid = str(identity(title,key))
        rows.append(dict(key=key, name=name, source='' if term.startswith('+') else name,
                         family=title, structure=structure, finish=finish, composition=composition,
                         trade=trade, substrate=substrate, technique=technique, method=method,
                         orientation=axis, profile=profile, palette=palette, uid=uid,
                         variant=method+'/'+finish,
                         calibration='Authored dimensions and responses, no measured BRDF'))
    if not pilot and sum(bool(r['source']) for r in rows) != count:
        raise ValueError('Incomplete survey in '+title)
    if pilot and len(rows) != 2:
        raise ValueError('Incomplete pilot in '+title)
    return rows
