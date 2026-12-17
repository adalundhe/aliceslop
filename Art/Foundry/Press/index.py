"""Index the physical charts in Saint Orra's existing Maya workrooms.

This is a source and registration check. A scene is not a printed plate,
a preview is not a production source, and neither establishes residency.
"""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from uuid import UUID
from struct import Struct
import json
import math
import re
import zlib

BOOKS = {
    'Courses': 'Courses',
    'Weaving': 'Cotton Cordage Linen Silk Wool Lace Furnishing',
    'Stonework': 'Quarry Kiln Ground Joiner Binder',
    'Mercery': 'Bindery Haberdashery Market Workshop Tannery',
    'Trades': 'Foundry Glass Painter Compounds Jeweller',
    'Condensates': 'Liquors Accretion Residues',
    'Provisions': 'Greens Orchard Strand Shoal',
    'Liquids': 'Cellar MillVat SlipHouse',
}
# Explicit standardSurface controls. A missing scalar stays absent.
KNOBS = {
    'metalness': 'metalness', 'specular_IOR': 'specularIOR',
    'specular_anisotropy': 'specularAnisotropy', 'coat': 'coat',
    'coat_roughness': 'coatRoughness', 'coat_IOR': 'coatIOR',
    'transmission': 'transmission', 'transmission_depth': 'transmissionDepth',
    'sheen': 'sheen', 'sheen_roughness': 'sheenRoughness',
    'thin_film_thickness': 'thinFilmThickness', 'thin_film_IOR': 'thinFilmIOR',
    'subsurface': 'subsurface', 'subsurface_scale': 'subsurfaceScale',
    'thin_walled': 'thinWalled', 'thicknessCm': 'thicknessCm',
    'endsCm': 'endsCm', 'picksCm': 'picksCm', 'napMm': 'napMm',
    'warpTex': 'warpTex', 'weftTex': 'weftTex',
}
# Maya ASCII uses two different short attributes for the same long
# compound name. The exact owner of the registered colour plug selects it.
PIGMENT_OUTPUTS = {
    'ramp': ('outColor', 'oc'),
    'multiplyDivide': ('output', 'o'),
    'blendColors': ('output', 'op'),
}
MAP = Struct('<4s5I')
ENTRY = Struct('<16s5fI')
COURSES = Struct('<4s3I')


def require(test, hint):
    if not test:
        raise ValueError(hint)


def unique(pairs):
    pairs = list(pairs)
    data = dict(pairs)
    require(len(data) == len(pairs), 'duplicate key')
    return data


def document(p):
    return json.loads(p.read_bytes(), object_pairs_hook=unique)


def sha(src):
    return sha256(src).hexdigest()


def graph(text):
    """Only inspect the registered graphs. Never interpret arbitrary Maya commands."""
    found = list(re.finditer(r'^createNode\s+(\w+)\s+-n "([^"]+)"', text, re.M))
    nodes = {}
    for i, m in enumerate(found):
        stop = found[i+1].start() if i+1 < len(found) else len(text)
        if m[1] in ('aiStandardSurface', 'bump2d', 'shadingEngine', 'mesh') or m[1] in PIGMENT_OUTPUTS:
            require(m[2] not in nodes, 'duplicate ' + m[2])
            nodes[m[2]] = (m[1], text[m.end():stop].split('\nconnectAttr ', 1)[0])
    plugs = {}
    for src, dst in re.findall(r'^connectAttr\s+"([^"]+)"\s+"([^"]+)"', text, re.M):
        if dst.endswith('.dsm') and not dst.startswith(':'):
            require(dst not in plugs, 'ambiguous mesh assignment ' + dst)
            plugs[dst] = src
        if dst.endswith(('.ss', '.bv', '.n', '.base_color', '.specular_roughness',
                         '.i1x', '.i1y', '.i1z', '.coat_roughness', '.transmission_color',
                         '.transmission_scatter', '.v')):
            require(dst not in plugs, 'ambiguous ' + dst)
            plugs[dst] = src
    return nodes, plugs


def authored(block):
    attrs = {}
    for key, default in re.findall(r'\s-ln "(\w+)"\s+-dv\s+([0-9.Ee+-]+)', block):
        attrs[key] = float(default)
    for key, literal in re.findall(r'^\s*setAttr "\.(\w+)"\s+([-\d.]+(?:[Ee][+-]?\d+)?|yes|no);', block, re.M):
        attrs[key] = literal == 'yes' if literal in ('yes', 'no') else float(literal)
    return attrs


def scene_names(r):
    if 'values' in r:
        n = r['id']
        return n, n+'Pigment.outColor', n+'Reading.output'
    m = r['maya']
    if 'warp' in r:
        n = 'Yarn'+r['key']
        return n, n+'Pigment.output', n+'Reading.output'
    return (m.get('surface', m.get('material')),
            m.get('colourPlug', m.get('colour', m.get('pigment'))),
            m.get('detailPlug', m.get('parameters')))


def link(r, nodes, plugs):
    n, color, reading = scene_names(r)
    kind, block = nodes[n]
    require(kind == 'aiStandardSurface', n)
    sg = [d[:-3] for d, source in plugs.items() if d.endswith('.ss') and source == n+'.out']
    require(len(sg)==1 and nodes[sg[0]][0]=='shadingEngine', 'unbound shader '+n)
    coupon = r.get('maya', {}).get('shape', n+('CouponShape' if sg[0]==n+'Casting' else 'BenchShape'))
    require(nodes[coupon][0]=='mesh' and plugs.get(sg[0]+'.dsm')==coupon+'.iog', 'unbound sample '+n)
    args = authored(block)
    knobs = {dst: args[src] for src, dst in KNOBS.items() if src in args}
    root = reading.split('.')[0]
    a, b = color.split('.')
    require(a in nodes and nodes[a][0] in PIGMENT_OUTPUTS, 'pigment node ' + n)
    declared, short = PIGMENT_OUTPUTS[nodes[a][0]]
    require(b == declared, 'pigment attribute ' + n)
    pigment = a + '.' + short
    require(plugs.get(n+'.base_color') == pigment, 'pigment ' + n)
    require(plugs.get(n+'.specular_roughness') == plugs[root+'.i1y'], 'roughness ' + n)
    signal = plugs[root+'.i1x']
    field = r.get('domain', 'surfaceHeight')
    if field == 'surfaceHeight':
        bump = plugs[n+'.n'].split('.')[0]
        require(nodes[bump][0] == 'bump2d' and plugs[bump+'.bv'] == signal, 'relief ' + n)
        span = authored(nodes[bump][1])['bd']
    elif field == 'opticalThickness':
        require(n+'.n' not in plugs and args['transmission'] > 0, 'liquid ' + n)
        require(plugs.get(n+'.transmission_color')==pigment, 'transmitted pigment '+n)
        scatter=plugs[n+'.transmission_scatter'].split('.')
        require(len(scatter)==2 and scatter[1]=='oc' and nodes[scatter[0]][0]=='ramp' and
                plugs.get(scatter[0]+'.v')==signal, 'unregistered scatter section '+n)
        span = args['depthCm']
    else:
        raise ValueError(field)
    if 'values' in r:
        size = [args['plateCm'], args['plateCm'], span]
        require(root+'.i1z' in plugs, 'aggregate ' + n)
    else:
        size = [args['widthCm'], args['heightCm'], span]
        require(len(r['cm'])==3 and all(abs(u-v) < 1e-4 for u,v in zip(size, r['cm'])), 'scale ' + n)
        for k in KNOBS.values():
            if k not in r['maya']:
                continue
            # The reopened receipt includes a number of default values Maya
            # need not write as setAttr (zero nap, no coat, no metal, etc).
            if k in knobs:
                require(abs(knobs[k] - r['maya'][k]) < 1e-4, n+' '+k)
            knobs[k] = r['maya'][k]
    require(all(math.isfinite(v) and v>0 for v in size), 'chart ' + n)
    return dict(material=n, colour=color, detail=reading, cm=size, optics=knobs,
                roughnessLink=plugs[n+'.specular_roughness'], sectionLink=signal, domain=field,
                coatLink=plugs.get(n+'.coat_roughness'))


def register(data, rows, course):
    if course:
        magic, side, count, crc = COURSES.unpack_from(data)
        require((magic, side, count, len(data)) ==
                (b'FAB1', 1024, len(rows), 16+len(rows)*16+side*side*4*len(rows)//8)
                and zlib.crc32(data[16:]) == crc, 'street atlas')
        for i, r in enumerate(rows):
            require(data[16+i*16:32+i*16] == UUID(r['uuid']).bytes and
                    r['values']['stockId'] == i, 'street stock '+r['id'])
        return 240
    magic, ver, side, count, stride, crc = MAP.unpack_from(data)
    require((magic,ver,side,count,stride) == (b'BLT1',1,128,len(rows),ENTRY.size+2*4*128*128)
            and len(data)==MAP.size+count*stride and zlib.crc32(data[MAP.size:])==crc, 'preview book')
    for i, r in enumerate(rows):
        begin = MAP.size+i*stride
        uid,w,h,d,rough,coverage,code = ENTRY.unpack_from(data,begin)
        sample = data[begin+ENTRY.size:begin+stride]
        require(UUID(r['uuid']).bytes==uid and zlib.crc32(sample)==code and sha(sample)==r['digest'],
                'preview identity '+r['key'])
        fields = r['cm']+[r['roughness'],r['opacity']]
        require(len(fields)==5 and all(abs(a-b)<1e-4 for a,b in zip(fields, (w,h,d,rough,coverage))),
                'preview scale '+r['key'])
    return side


def validate_readings(path, rows, receipt, scene):
    """Match signed Maya graphs with the original unlit reopen samples."""
    from importlib.util import module_from_spec, spec_from_file_location
    liquid = path.parent.name == 'Liquids'
    parser = 'Bottles' if liquid else 'Stall'
    spec = spec_from_file_location(parser, path.parent/(parser+'.py'))
    module = module_from_spec(spec)
    spec.loader.exec_module(module)
    expected = module.book(path.with_suffix('.charge')) if liquid else module.stock(path.with_suffix('.stock'))
    require([{k:v for k,v in row.items() if k!='maya'} for row in rows]==expected,
            'Changed material registration '+path.stem)
    require(receipt['scene']==scene and receipt['book']==path.stem and receipt['negativeChecks']==3 and
            receipt['side']>=128 and str(receipt['versions']['maya'])=='2027' and
            len(receipt['outputs'])==len(rows), 'Missing reopen evidence '+path.stem)
    for row, signal in zip(rows,receipt['outputs']):
        require(signal['uuid']==row['uuid'] and signal['key']==row['key'] and
                re.fullmatch('[0-9a-f]{64}',signal['digest']), 'Unregistered sample '+row['key'])
        require(row['liquid']==liquid and row['domain']==('opticalThickness' if liquid else 'surfaceHeight'),
                'Misidentified profile '+row['key'])
        limits=signal['quantiles']
        require(len(limits)==5 and all(len(q)==3 and all(math.isfinite(v) for v in q) for q in limits) and
                all(list(col)==sorted(col) and col[0]<col[-1] for col in zip(*limits)), 'Flat chart '+row['key'])
    unique((r['digest'],r) for r in receipt['outputs'])



def validate_receiver(row, by_id):
    receiver = row['transfer']['receiver']
    support = by_id[receiver['uuid']]
    require(row['domain'] == 'opticalThickness' and support['domain'] == 'surfaceHeight' and
            support['book'] == receiver['book'] and support['key'] == receiver['key'] and
            support['register'] == receiver['registration'], 'Unbound receiving surface ' + row['key'])


def read(root):
    stock = []
    sealed = {}
    for room, books in BOOKS.items():
        for book in books.split():
            path = root/'Art'/'Foundry'/room/book
            scene = path.with_suffix('.ma').read_bytes()
            nodes, plugs = graph(scene.decode('utf8'))
            course = room=='Courses'
            src = root/'OrraMetal/Resources/Fabric.json' if course else path.with_suffix('.json')
            raw = document(src)
            rows = raw['resources'] if course else raw
            required = {n for n,(kind,b) in nodes.items() if kind=='aiStandardSurface'}
            entry = dict(folder=room,scene=sha(scene),metadata=sha(src.read_bytes()),count=len(rows))
            if room in ('Provisions','Liquids'):
                proof = path.with_suffix('.check.json')
                receipt = document(proof)
                validate_readings(path, rows, receipt, entry['scene'])
                entry.update(approval=sha(proof.read_bytes()),sampleSide=receipt['side'])
            else:
                preview = path.with_suffix('.orra').read_bytes()
                side = register(preview, rows, course)
                entry.update(thumbnail=sha(preview),previewSide=side)
            sealed[book] = entry
            for i, row in enumerate(rows):
                key = row['id'] if course else row['key']
                view = link(row,nodes,plugs)
                required.remove(view['material'])
                card = dict(book=book,key=key,uuid=row['uuid'],sourceIndex=i,
                            register=sealed[book]['metadata'] if course else row['digest'],
                            scene=sealed[book]['scene'], **view)
                if course:
                    card.update(parent=row['values']['substance'], roughness=row['values']['roughness'],
                                opacity=1., groupId=row['values']['groupId'])
                else:
                    card.update({k:row[k] for k in ('opacity','roughness','name','composition',
                                 'structure','finish','warp','weft','draft','method','source') if k in row})
                if room in ('Provisions','Liquids'):
                    card.update({k:row[k] for k in ('sources','family','process','placement',
                                 'evidence','carrierComponentUuids','partNames','phase','hydraulics','calibration',
                                 'orientation','forbidden','units','transfer') if k in row})
                stock.append(card)
            require(not required, 'not assigned '+str(required))
    by_id = unique((row['uuid'],row) for row in stock)
    lookup = unique(((row['book'],row['key']),row['uuid']) for row in stock)
    require(len(by_id)==len(lookup),'ambiguous stock')
    for row in stock:
        if 'transfer' in row:
            validate_receiver(row, by_id)
    return dict(scenes=sealed,stock=stock)


def main():
    arg=ArgumentParser()
    arg.add_argument('--root',type=Path,default=Path.cwd())
    arg.add_argument('--out',type=Path,required=True)
    opt=arg.parse_args()
    book=read(opt.root)
    cards=book['stock']
    print('Verified',len(cards),'UIDs in',len(book['scenes']),'Maya books')
    print(Counter(s['domain'] for s in cards))
    print(Counter(k for r in cards for k in r['optics']))
    opt.out.mkdir(parents=True,exist_ok=True)
    (opt.out/'Stock.json').write_text(json.dumps(book,sort_keys=True,indent=1,allow_nan=False)+'\n')


if __name__=='__main__':
    main()
