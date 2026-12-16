"""Editable trade-sheet schema. This module also works without Maya."""
from pathlib import Path
import re, unicodedata, math

BOOKS = dict(Foundry='Foundries and engineering', Jeweller='Decorative metalwork',
             Glass='Glassworks and optics', Painter='Painters and polishers',
             Compounds='Natural and early industrial compounds')
NETWORKS = ('layer', 'spin', 'stamp', 'pull', 'cut', 'powder', 'wash',
            'etch', 'fire', 'pour', 'lamina', 'grain', 'inlay', 'flake')
# All named profiles are interpolated in editable Maya coordinates.
# A pair gives phase and cross-sectional height or coverage.
SHAPE = {
 'fly': [(0,.18),(.12,.27),(.38,.82),(.53,.93),(.82,.34),(1,.18)],
 'roll': [(0,.12),(.14,.76),(.35,.88),(.72,.62),(.91,.33),(1,.12)],
 'flute': [(0,.14),(.39,.78),(.51,.9),(.6,.83),(.96,.16),(1,.14)],
 'tooth': [(0,.13),(.05,.16),(.81,.92),(.87,.95),(.95,.22),(1,.13)],
 'step': [(0,.12),(.12,.18),(.24,.74),(.66,.72),(.8,.9),(.9,.27),(1,.12)],
 'rib': [(0,.13),(.24,.17),(.37,.38),(.46,.92),(.53,.94),(.68,.22),(1,.13)],
 'lap': [(0,.48),(.12,.81),(.28,.56),(.69,.54),(.84,.25),(.91,.13),(1,.48)],
 'slot': [(0,.72),(.15,.69),(.24,.81),(.43,.21),(.52,.055),(.63,.66),(.7,.86),(1,.72)],
 'hatch': [(0,.22),(.17,.83),(.32,.3),(.48,.48),(.67,.95),(.71,.8),(.92,.19),(1,.22)],
 'file': [(0,.66),(.16,.74),(.27,.21),(.32,.18),(.39,.81),(.68,.65),(.82,.44),(1,.66)],
 'comb': [(0,.16),(.12,.84),(.2,.16),(.54,.38),(.63,.96),(.71,.31),(.86,.72),(1,.16)],
 'fold': [(0,.63),(.24,.54),(.33,.14),(.46,.15),(.53,.86),(.57,.43),(.71,.75),(1,.63)],
 'curl': [(0,.49),(.21,.78),(.39,.3),(.45,.24),(.61,.87),(.77,.56),(1,.49)],
 'wire': [(0,.08),(.15,.35),(.42,.96),(.68,.76),(.85,.6),(1,.08)],
 'dome': [(0,.96),(.39,.87),(.64,.59),(.84,.14),(.91,.23),(1,.2)],
 'boss': [(0,.79),(.18,.89),(.24,.48),(.33,.28),(.52,.56),(.68,.34),(.84,.39),(1,.38)],
 'pit': [(0,.045),(.29,.16),(.49,.71),(.56,.86),(.71,.56),(.84,.58),(1,.58)],
 'eye': [(0,.13),(.14,.27),(.28,.88),(.33,.73),(.49,.27),(.66,.78),(.77,.57),(1,.52)],
 'bead': [(0,.71),(.21,.98),(.63,.74),(.79,.43),(.92,.18),(1,.18)],
 'ring': [(0,.45),(.21,.47),(.44,.25),(.58,.85),(.69,.76),(.82,.29),(.95,.45),(1,.45)]
}
CIRCULAR={'dome','boss','pit','eye','bead','ring'}
GRAIN={'swell','rind','cord','frost','vein','pore','scale','crazing','slag','dust','fleck','blow'}
MATERIAL = ('widthCm','heightCm','thicknessCm','reliefCm')
LOBE = ('roughMin','roughMax','metalness','coat','specularAnisotropy')
OPTIC = ('specularIOR','transmission','subsurface')
FILM = ('thinFilmThickness','thinFilmIOR')

def mark(token):
    m=re.fullmatch(r'([a-z]+)(\d+(?:\.\d+)?)(?:x(\d+(?:\.\d+)?))?(?:@([-+]?\d+(?:\.\d+)?))?(?:~(\d*\.\d+))?',token)
    if not m:
        raise ValueError('Malformed tool '+token)
    kind,u,v,degrees,wave=m.groups()
    if kind not in GRAIN and kind not in SHAPE:
        raise ValueError('Unknown treatment '+kind)
    x=float(u)
    y=float(v or (u if kind in GRAIN or kind in CIRCULAR else 1))
    if not (0 < x <= 720 and 0 < y <= 720):
        raise ValueError(token)
    return kind,x,y,float(degrees or 0),float(wave or 0)

def code(name):
    plain=unicodedata.normalize('NFKD', name).encode('ascii','ignore').decode()
    return ''.join(x[0].upper()+x[1:] for x in re.findall('[a-zA-Z0-9]+',plain))

def load(path):
    book=path.stem
    rows=[]
    for i,entry in enumerate(path.read_text(encoding='utf8').splitlines(),1):
        if not entry.strip() or entry.startswith('#'):
            continue
        try:
            raw,base,structure,finish,size,palette,lobes,optics,mode,marks=entry.split('|')
            extra=raw.startswith('+')
            label=raw.lstrip('+')
            r=dict(key=book+code(label), name=label, source='' if extra else label,
                   family=BOOKS[book], structure=structure, finish=finish,
                   composition=base, method=mode, palette=palette.split(), tools=marks.split())
            optical=OPTIC+FILM if len(optics.split())==5 else OPTIC
            for fields,text in ((MATERIAL,size),(LOBE,lobes),(optical,optics)):
                values=[float(v) for v in text.split()]
                if len(values)!=len(fields) or not all(map(math.isfinite,values)):
                    raise ValueError(text)
                r.update(zip(fields,values))
            if 'thinFilmThickness' in r and not(0<r['thinFilmThickness']<=1600 and 1<r['thinFilmIOR']<3):
                raise ValueError('Invalid interference layer')
            if not(0<r['reliefCm']<min(r['widthCm'],r['heightCm']) and r['thicknessCm']>0
                   and 0<r['roughMin']<r['roughMax']<=1 and 1<=r['specularIOR']<=3
                   and all(0<=r[k]<=1 for k in LOBE+OPTIC[1:])
                   and r['transmission']+r['subsurface']<=1 and mode in NETWORKS
                   and len(r['tools'])==5 and len(r['palette'])==3
                   and all(re.fullmatch('[0-9a-f]{6}',s) for s in r['palette'])):
                raise ValueError(label)
            stages=[mark(m) for m in r['tools']]
            if min(max(t[1:3]) for t in stages[-2:]) < 64:
                raise ValueError('Missing two fine cuts '+label)
            if any(r['key']==old['key'] or r['tools']==old['tools'] for old in rows):
                raise ValueError('Duplicate construction '+label)
            rows.append(r)
        except Exception as err:
            raise ValueError(f'{path}:{i} {err}') from err
    if not rows:
        raise ValueError('Empty trade '+book)
    return rows

