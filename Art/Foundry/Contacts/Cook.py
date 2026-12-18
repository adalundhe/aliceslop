"""Compile contact choices from the registered Maya catalogue and physical stock.

This tool grants no load, moisture or geometry. See README for the evidence
levels and the separate requirements for an intact unit and a fitted film.
"""
import argparse
import csv
from hashlib import sha256
import json
import math
from pathlib import Path
import re
import sys
from uuid import UUID

HERE = Path(__file__).resolve().parent
CONTACTS = 'surface_affinities_config.json'
COLUMNS = 'alcohol emulsion ink mineral oil blood polyol silicone size surfactant'.split()
BASES = set('glass stone sandstone timber linen leather limestone clay painted_metal'.split())
FORMS = set('bundle crust facing film finish inlay leaf loose phase pieces print seam tuft unit'.split())
PASSAGES = set('dense aggregate powder scale network mineral joint fibre cells moisture decay '
               'polymer sized yarn organic soluble grease frozen'.split())


def require(condition, why):
    if not condition:
        raise ValueError(why)


def rows(name, fields):
    with (HERE / (name+'.tsv')).open(newline='', encoding='utf8') as src:
        reader = csv.DictReader(src, delimiter='\t', strict=True)
        require(reader.fieldnames == fields.split(), 'Wrong columns in '+name)
        out = list(reader)
    for row in out:
        require(None not in row and all(v and v==v.strip() for v in row.values()),
                'Malformed '+name+' row')
    return out


def unique(items, key):
    out = {}
    for row in items:
        k = row[key]
        require(k not in out, 'Duplicate '+str(k))
        out[k] = row
    return out


def degrees(value):
    require(re.fullmatch(r'[0-9]+(?:[.][0-9]+)?/[0-9]+(?:[.][0-9]+)?',value), 'Expected advancing/receding')
    a, r = [float(x) if '.' in x else int(x) for x in value.split('/')]
    require(0<=r<=a<=180,'Invalid contact interval '+value)
    return [a,r]


def books(root):
    # One graph reader checks each book, declared UUID, renderer connection,
    # Maya receipt or registered preview, support and transmission section.
    sys.path.insert(0,str(root/'Art/Foundry/Press'))
    import index
    book = index.read(root)
    by_id = unique(book['stock'],'uuid')
    solids = {r['key']: r for r in by_id.values()
              if r['book']!='Courses' and r['domain']=='surfaceHeight'}
    require(len(solids) == sum(1 for r in by_id.values()
                if r['book']!='Courses' and r['domain']=='surfaceHeight'),
            'A source key belongs to two books')
    def resources(name):
        return unique(index.document(root/'OrraMetal/Resources'/(name+'.json'))['resources'],'id')
    fabric, bodies = resources('Fabric'), resources('Matter')
    ids = unique(list(fabric.values())+list(solids.values())+list(bodies.values()),'uuid')
    for key in ids:
        require(UUID(key).int and str(UUID(key))==key,'Non-canonical UUID '+key)
    for face in fabric.values():
        record = by_id[face['uuid']]
        require(record['book']=='Courses' and record['key']==face['id'] and
                record['parent']==face['values']['substance'], 'Stock and print disagree')
    require(not (set(solids)&set(fabric)), 'Ambiguous reference')
    return solids, fabric, bodies


def data():
    return dict(
        faces=rows('Install','book key uuid condition form feature below application'),
        terms=rows('Entry','condition substrate body passage water comparison'),
        seats=rows('Seats','face back state'),
        backings=rows('Backings','below condition'),
        angles=rows('Wetting','comparison '+' '.join(COLUMNS)),
        issued=rows('Fabric','stock substrate orientation comparison exposed'),
        bare=rows('Body','matter cut comparison'))


def compile_book(db, solids, fabric, bodies):
    keys = {**fabric,**solids}
    uid = lambda name: keys[name]['uuid']
    eligible = unique(db['faces'],'key')
    terms = unique(db['terms'],'condition')
    angles = unique(db['angles'],'comparison')
    stock = unique(db['issued'],'stock')
    seats = unique(db['seats'],'face')
    require(set(seats)<=set(eligible),'Seat not in catalogue')
    allowances = {(r['below'], r['condition']) for r in db['backings']}
    require(len(allowances) == len(db['backings']) and all(k in terms for _, k in allowances),
            'Unknown or repeated backing condition')
    used = set()
    for name, place in seats.items():
        row = eligible[name]
        require(row['below']!='-', 'Unplaced facing '+name)
        mode = row['application']
        host = place['back']
        state = place['state']
        require(host!=name and (host=='-' or host in keys), 'Unknown or self-mounted finish '+name)
        if state in ('formed','opening','film'):
            require(host!='-' and mode==dict(formed='mantle',opening='piece',film='survey')[state],
                    'Wrong receiver class '+name)
            require(host in eligible, 'Unregistered backing '+name)
            base=eligible[host]
            require(base['form']=='unit' and base['below']=='-' and host not in seats and
                    base['application'] in ('body','survey'), 'Unresolved compound backing '+name)
            permitted = (row['below'],base['condition'])
            require(permitted in allowances, 'Backing cannot receive this finish '+name)
            used.add(permitted)
        else:
            require(mode=='mantle' and host=='-' and re.fullmatch('[a-z]+',state),
                    'Missing underlying stock '+name)
    require(used==allowances, 'Unused backing condition')
    require(set(stock)==set(fabric), 'Incomplete physical stock')
    require(set(eligible)==set(solids), 'Missing or extraneous surface')
    require(set(terms)=={x['condition'] for x in eligible.values()},'Uncovered condition')
    wanted = {x['comparison'] for x in list(terms.values())+list(stock.values())}
    require(set(angles)==wanted,'Missing or unused contact reference')
    intervals, plates, finished, bare = [], [], [], []
    for name, row in angles.items():
        owner = stock.get(name) or terms[eligible[name]['condition']]
        require(owner['comparison']==name, 'Reference chain '+name)
        intervals.append(dict(surface=uid(name),**{k:degrees(row[k]) for k in COLUMNS}))
    for name, row in stock.items():
        require(row['substrate'] in BASES,'Unknown support '+name)
        orientation, under = row['orientation'],row['exposed']
        require(orientation in ('uniform','grain','end','composite') and
                (orientation=='composite')==(under!='-'), 'Missing cross section '+name)
        if under!='-':
            require(under in stock and under!=name and stock[under]['orientation']=='end' and
                    fabric[under]['values']['substance']==fabric[name]['values']['substance'],
                    'Mismatched cut '+name)
        plates.append(dict(material=uid(name),angles_from=uid(row['comparison']),
                           support=row['substrate'],handling=orientation,
                           exposed=[] if under=='-' else [dict(uuid=uid(under))]))
    for name, row in eligible.items():
        view = solids[name]
        require(row['book']==view['book'] and row['uuid']==view['uuid'], 'Changed print '+name)
        term = terms[row['condition']]
        mode = row['application']
        require(row['form'] in FORMS and term['substrate'] in BASES and
                term['passage'] in PASSAGES and term['body'] in bodies, 'Unknown solid '+name)
        require(mode in ('survey','body','mantle','piece') and
                (mode=='survey') == (term['passage']!='dense'), 'Wrong route '+name)
        if mode=='body':
            require(row['form']=='unit','Open assembly treated as an intact body '+name)
        if mode=='mantle':
            require(name in seats and row['form']=='facing' and row['below']!='-' and row['feature'] in
                    ('layer','curve','ribs'), 'Unfitted facing '+name)
        if row['form'] in ('inlay','leaf','print','facing'):
            require(row['below']!='-', 'Missing support '+name)
        water = term['water']
        basis = []
        if water.startswith('@'):
            other=water[1:]
            require(other!=name and other in keys, 'Unknown angle model '+name)
            basis=[dict(uuid=uid(other))]
            if other not in stock:
                degrees(terms[eligible[other]['condition']]['water'])
            water=None
        else:
            water=degrees(water)
        require(re.fullmatch('[a-f0-9]{64}',view['scene']) and
                re.fullmatch('[a-f0-9]{64}',view['register']), 'Missing scene witness '+name)
        back=seats[name]['back'] if name in seats else '-'
        waiting=mode=='mantle' and back=='-'
        item=dict(material=uid(name),angles_from=uid(term['comparison']),
                        support=term['substrate'],handling='impermeable' if mode in ('body','mantle') else 'unmeasured',
                        matter=bodies[term['body']]['uuid'],water_from=basis,
                        seats=[] if back=='-' else [dict(uuid=uid(back))],awaiting_seat=waiting,
                        scene=view['scene'],registration=view['register'],application=mode)
        if water is not None:
            item['water']=water
        finished.append(item)
    seen=set()
    for row in db['bare']:
        key,cut=row['matter'],row['cut']
        require(key in bodies and cut in ('grain','end','unoriented') and (key,cut) not in seen,
                'Unknown or duplicate unplaced comparison '+key)
        seen.add((key,cut))
        bare.append(dict(matter=bodies[key]['uuid'],cut=cut,comparison=uid(row['comparison'])))
    return dict(schema_version=1, affinities=intervals, receivers=plates, finished=finished,
                conditions=[], bare=bare)

def challenge(db, sources):
    from copy import deepcopy
    n = 0
    def deny(table, change):
        nonlocal n
        bad = deepcopy(db)
        change(bad[table])
        try:
            compile_book(bad,*sources)
        except (KeyError,ValueError):
            n += 1
            return
        raise AssertionError('Accepted changed '+table)
    # Exercise the complete scope even when an entire valid group disappears.
    for book in sorted({x['book'] for x in db['faces']}):
        deny('faces', lambda r: r.__setitem__(slice(None), [x for x in r if x['book']!=book]))
    for term in sorted({x['condition'] for x in db['faces'] if x['application']=='survey'}):
        deny('faces', lambda r: next(x for x in r if x['condition']==term).update(application='body'))
    deny('faces', lambda r: r.pop())
    deny('faces', lambda r: r.append(r[0]))
    deny('faces', lambda r: r[0].update(uuid=r[1]['uuid']))
    deny('faces', lambda r: r[0].update(book='Glass'))
    deny('faces', lambda r: next(v for v in r if v['form']=='inlay').update(application='body'))
    deny('faces', lambda r: next(v for v in r if v['application']=='mantle').update(below='-'))
    deny('faces', lambda r: next(v for v in r if v['application']=='survey').update(application='mantle'))
    deny('seats',lambda r:r[0].update(back=r[0]['face']))
    deny('seats',lambda r:r[0].update(back='Nonexistent'))
    deny('seats',lambda r:r[0].update(back=r[1]['face']))
    deny('seats',lambda r:r[0].update(back='-'))
    deny('seats',lambda r:r.pop(0))
    deny('seats',lambda r:r.append(r[-1]))
    deny('seats',lambda r:r[0].update(back='Rosewood'))
    deny('seats',lambda r:r[0].update(back='FoundryBrass'))
    deny('seats',lambda r:r[0].update(back='Oak'))
    deny('seats',lambda r:r[-1].update(back='FoundryMildSteel'))
    deny('backings',lambda r:r.pop())
    deny('backings',lambda r:r.append(r[-1]))
    deny('backings',lambda r:r.append(dict(below='iron',condition='board')))
    deny('terms', lambda r: r[0].update(water='4/90'))
    deny('terms', lambda r: r[0].update(water='@GlassCrownGlass'))
    deny('terms', lambda r: r[0].update(body=''))
    deny('angles', lambda r: r[0].update(oil='nan/0'))
    deny('angles', lambda r: r[0].update(blood='181/12'))
    deny('angles', lambda r: r.pop())
    deny('issued', lambda r: r.pop())
    deny('issued', lambda r: next(v for v in r if v['exposed']!='-').update(exposed='Oak'))
    deny('bare', lambda r: r.append(r[-1]))
    # Input order affects neither comparison ownership nor assignment.
    permuted = compile_book({k:v[::-1] for k,v in db.items()},*sources)
    original = compile_book(db,*sources)
    for k,v in original.items():
        if isinstance(v,list):
            stable = lambda a: sorted(json.dumps(t,sort_keys=True) for t in a)
            require(stable(v)==stable(permuted[k]),'Changed association after reorder')
    print(n,'changes rejected. Reordered data retains each assignment.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('destination',type=Path,nargs='?')
    parser.add_argument('--verify',action='store_true')
    parser.add_argument('--audit',action='store_true')
    args = parser.parse_args()
    sources = books(args.root.resolve())
    db = data()
    result = compile_book(db,*sources)
    if args.audit:
        challenge(db,sources)
    cooked = (json.dumps(result,indent=2,allow_nan=False)+'\n').encode()
    if args.destination:
        path=args.destination/CONTACTS
        if args.verify:
            require(path.read_bytes()==cooked,'Contact configuration requires a new cook')
        else:
            path.parent.mkdir(parents=True,exist_ok=True)
            with path.open('xb') as stream:
                stream.write(cooked)
    elif args.verify:
        parser.error('--verify requires a destination')
    from collections import Counter
    print('Contact data',sha256(cooked).hexdigest(),len(cooked),'bytes')
    print(len(result['receivers']),'issued',len(result['finished']),'finishes',
          len(result['affinities']),'comparisons',len(db['terms']),'conditions')
    print(sorted(Counter(x['application'] for x in result['finished']).items()))


if __name__=='__main__':
    main()
