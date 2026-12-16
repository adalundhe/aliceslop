"""Source books are UTF-8. Distances in cm, fibre condition in the finish."""
from pathlib import Path
import math, re, unicodedata

books = ('Haberdashery','Tannery','Bindery','Market','Workshop')
here = Path(__file__).resolve().parent

def read_book(book, directory=here):
    if book not in books:
        raise ValueError('Unknown book '+book)
    rows = []
    for line in (Path(directory)/(book+'.stock')).read_text(encoding='utf-8').splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        title,family,composition,structure,finish,tools,size,repeat,dyes,finish_values = line.split('|')
        name=title.removeprefix('+')
        technique,detail,section=tools.split()
        label=unicodedata.normalize('NFKD',name).encode('ascii','ignore').decode().title()
        key=''.join(re.findall('[A-Za-z0-9]+',label))
        width,height,depth=map(float,size.split())
        u,v,angle=map(int,repeat.split())
        low,high,coat,sheen,opacity=map(float,finish_values.split())
        palette=dyes.split()
        if not (key and title.strip() and all([family,composition,structure,finish]) and
                len(palette)==4 and all(re.fullmatch('[0-9a-f]{6}',z) for z in palette) and
                0 < depth < min(width,height) <= max(width,height) < 500 and
                0 < u <= 160 and 0 < v <= 160 and -90 <= angle <= 90 and
                0 < low < high <= 1 and 0 <= sheen <= 1 and 0 <= coat <= 1 and 0 < opacity <= 1):
            raise ValueError('Invalid prescription '+title)
        rows.append(dict(key=key,name=name,source='' if title.startswith('+') else name,
                         family=family,structure=structure,finish=finish,composition=composition,
                         profile=dict(technique=technique,detail=detail,section=section,
                                      chartCm=[width,height,depth],formation=[u,v,angle],
                                      palette=palette,roughRange=[low,high],coat=coat,
                                      sheen=sheen,coverage=opacity,
                                      repeat='paired placements' if section in ('panel','floor','wrap')
                                             else 'finite sample')))
    return rows
