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
import sys
import zlib

BOOKS = {
    'Courses': 'Courses',
    'Weaving': 'Cotton Cordage Linen Silk Wool Lace Furnishing',
    'Stonework': 'Quarry Kiln Ground Joiner Binder',
    'Mercery': 'Bindery Haberdashery Market Workshop Tannery',
    'Trades': 'Foundry Glass Painter Compounds Jeweller',
    'Condensates': 'Liquors Accretion Residues',
    'Provisions': 'Greens Orchard Strand Shoal Dairy Pinion Fruiting Damp TimberLoss Integument NailUnit Lumina Serosa Margin',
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
        if m[1] in ('aiStandardSurface', 'bump2d', 'shadingEngine', 'mesh', 'multDL', 'plusMinusAverage') or m[1] in PIGMENT_OUTPUTS:
            require(m[2] not in nodes, 'duplicate ' + m[2])
            nodes[m[2]] = (m[1], text[m.end():stop].split('\nconnectAttr ', 1)[0])
    plugs = {}
    for src, dst in re.findall(r'^connectAttr\s+"([^"]+)"\s+"([^"]+)"', text, re.M):
        if dst.endswith('.dsm') and not dst.startswith(':'):
            require(dst not in plugs, 'ambiguous mesh assignment ' + dst)
            plugs[dst] = src
        if dst.endswith(('.ss', '.bv', '.n', '.base_color', '.specular_roughness',
                         '.i1x', '.i1y', '.i1z', '.coat_roughness', '.transmission_color',
                         '.transmission_scatter', '.opacity', '.opacityR', '.opacityG', '.opacityB',
                         '.v', '.thin_film_thickness')) or \
                (dst.endswith(('.i1','.i2','.op','.i2z')) and dst.split('.')[0] in nodes and
                 nodes[dst.split('.')[0]][0] in ('multiplyDivide','multDL')):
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


def coverage_mode(row):
    mode=row.get('coverageMode')
    trace=row.get('maya',{}).get('coveragePlug')
    if mode is not None:
        require(mode=='cutout' and row.get('domain')=='surfaceHeight' and
                trace and trace.endswith('.outColorR'),'Unregistered silhouette')
        return mode
    require(trace is None,'Missing coverage declaration')
    if row.get('domain')=='opticalThickness':return 'opticalThickness'
    return 'gradedOpacity' if row.get('opacity',1.)<.99999 else 'opaqueBacked'

def expected_checks(rows):
    require(rows,'Missing book')
    base=5 if coverage_mode(rows[0])=='cutout' else 3
    require(all(coverage_mode(r)==coverage_mode(rows[0]) for r in rows),'Mixed test coverage')
    return base+sum(1 for r in rows if (r.get('placementRules') or {}).get('film'))+sum(
        1 for r in rows if solid_interval(r) is not None)


def solid_interval(row):
    profile=(row.get('placementRules') or {}).get('profile') or {}
    return profile.get('solidTransmission') if isinstance(profile,dict) else None


def solid_path(row,n,signal,args,plugs):
    part=solid_interval(row)
    if part is None:
        return
    require(row['domain']=='surfaceHeight' and not row['liquid'] and
            set(part)=={'amount','referenceMm'} and 0<part['amount']<1 and
            0<part['referenceMm']<=25 and plugs.get(n+'.transmission_color')==signal,
            'Unbound solid transmission '+n)
    for values,scale in ((args,'transmission_depth'), (row['maya'],'transmissionDepth')):
        require(abs(values['transmission']-part['amount'])<1.e-6 and
                abs(values[scale]*10.-part['referenceMm'])<1.e-5,'Solid depth or transmission '+n)


def section_identity(row):
    ids=('componentUuid','layerUuid','objectUuid')
    if 'layerUuid' not in row:
        return {}
    require(row['maya']['surface']=='Material'+row['key'] and
            row['maya']['pigment']==row['maya']['surface']+'Body.outColor' and
            row['maya']['parameters']==row['maya']['surface']+'Read.output','Aliased section')
    return {k:row[k] for k in ids}


def validate_section(row, by_id):
    # A receiving stock and a signed plan in a neighbouring assembly are
    # different kinds of evidence. Only registered stock enters by_id.
    info=row['placementRules']
    host=info['support']
    require(row['domain']=='surfaceHeight' and row['uuid']!=row['layerUuid'] and
            info['side'] in (-1,1),'Misidentified section')
    opposite=info['opposite']
    if opposite is not None:
        mate=by_id[opposite]
        other=mate['placementRules']
        require(mate['book']==row['book'] and other['opposite']==row['uuid'] and
                mate['componentUuid']==row['componentUuid'] and mate['objectUuid']==row['objectUuid'] and
                mate['layerUuid']!=row['layerUuid'] and other['side']==-info['side'] and
                other['seat']==info['seat'] and other['support']==host,'Detached face')
    contact=info['profile'].get('contact')
    if host is None:
        require(contact is None,'Detached contact')
        return
    if host['kind']=='support':
        parent=by_id[host['uuid']]
        require(contact is None and parent['domain']=='surfaceHeight' and parent['uuid']!=row['uuid'] and
                parent['book']==host['book'] and parent['key']==host['asset'] and
                parent['register']==host['digest'],'Wrong supporting stock '+row['key'])
    else:
        require(host['kind']=='contact' and contact is not None and
                contact['uuid']==host['uuid'] and contact['key']==host['asset'] and
                contact['frame']==host['book'] and contact['objectUuid']==row['objectUuid'] and
                contact['layerUuid']!=row['layerUuid'] and contact['mate']=='outer' and
                contact['normal']=='+N' and contact['seat']=='plan' and contact['nMm'][1]==0 and
                sha(json.dumps(contact,sort_keys=True,separators=(',',':')).encode())==host['digest'],
                'Wrong neighbouring plane '+row['key'])

def placed_film(row,node,nodes,plugs,knobs):
    """Check each interface upstream of the actual shader, including the bare shaft.
    Keep nanometres conditional on coverage in the print. A scalar IOR belongs
    to the materials table. The thickness field remains a spatial input.
    """
    spec=(row.get('placementRules') or {}).get('film')
    m=row.get('maya',{})
    if not spec:
        require('filmThickness' not in m and 'filmIOR' not in m,'No film record for '+node)
        return None
    require(coverage_mode(row)=='cutout' and
            abs(float(knobs['thinFilmIOR'])-spec['ior'])<1.e-5 and
            abs(float(knobs['specularIOR'])-spec['underIor'])<1.e-5 and
            abs(m['filmIOR']-spec['ior'])<1.e-5 and
            m['filmThickness']==node+'CortexDepth.output','Mismatch in optical boundary '+node)
    for name in ('CortexDepth','TipFacetsBy1','TipFacetsBy0'):
        require(nodes[node+name][0]=='multDL','No area product '+node+name)
    require(nodes[node+'LayerNm'][0]=='plusMinusAverage','Thickness field '+node)
    for dst,source in film_inputs():
        require(plugs.get(node+dst)==node+source,'Unbound film '+node+dst)
    return dict(area=node+'TipFacetsBy1.output',depthNm=node+'LayerNm.output1D',
                display=m['filmThickness'],specification=spec)

def film_inputs():
    return (('.thin_film_thickness','CortexDepth.o'),
            ('CortexDepth.i1','TipFacetsBy1.o'),('CortexDepth.i2','LayerNm.o1'),
            ('TipFacetsBy1.i1','TipFacetsBy0.o'),('TipFacetsBy1.i2','Cortex.ocr'),
            ('TipFacetsBy0.i1','Occupied.ocr'),('TipFacetsBy0.i2','OffShaft.o1'))

# Aperture is independent of absorption. The thumbnail scalar is a register
# cross-check. It never supplies a pixel or establishes a physical cutout.
_AREA_FEEDS = ('endsCm','picksCm','warpTex','weftTex')
_AREA_KEYS = ('coverageMode','coveragePlug')
_AREA_GRAPH = ('gradedOpacity','cutout')
_AREA_PROOF = frozenset(('schema_version','plane','n','zero','partial','full',
                         'aboveHalf','sum','crc32'))


def requested_area(row):
    """What the recipe obliges us to find on the master, before the graph check."""
    if 'values' in row or row.get('mineralChart') or row.get('domain')=='opticalThickness':
        return None
    intent=coverage_mode(row)
    if intent=='cutout':return intent
    drawing=('warp','weft','draft','ends','picks','warpTex','weftTex','mark')
    if 'warp' in row or 'weft' in row:
        require(all(k in row for k in drawing) and all(k in row['maya'] for k in _AREA_FEEDS),
                'Partial textile registration')
        # Art/Foundry/Weaving/loom.py. A later strand drawing with the
        # same registration still has to prove its own geometric opening.
        mask=row['mark'] in ('eye','open') or row['draft']=='leno'
        require(mask or intent!='gradedOpacity','Missing opening in weaving recipe')
        return 'gradedOpacity' if mask else 'opaqueBacked'
    p=row.get('profile')
    if isinstance(p,dict) and 'coverage' in p and 'technique' in p:
        require(0<p['coverage']<=1,'Invalid stock coverage requirement')
        return 'gradedOpacity' if p['coverage']<1 else 'opaqueBacked'
    # Preserve earlier validation for other charts whose nominal reading
    # flags a required aperture. They also have to present a real owner.
    return 'gradedOpacity' if intent=='gradedOpacity' else None


def aperture(row,ramp,detail,opaque):
    """Same evidence required from Maya ASCII and the live, reopened DAG."""
    mode=requested_area(row)
    if not mode:return {}
    require(detail.endswith('.output'),'Unregistered detail output')
    if mode=='opaqueBacked':
        require(ramp is None and opaque,'Missing unit opacity on '+detail)
        return dict(coverageMode=mode)
    require(not opaque and isinstance(ramp,str) and bool(ramp) and '.' not in ramp,
            'Missing common coverage source on '+detail)
    plug=ramp+'.outColorR'
    if mode=='cutout':
        require(row['maya']['coveragePlug']==plug,'Wrong registered cutout')
    return dict(coverageMode=mode,coveragePlug=plug)


def area_record(card):
    """Validate the issuer contract only. STK1 keeps the nominal value for lookup."""
    mode=card.get('coverageMode')
    optics=card['optics']
    feeds=set(_AREA_FEEDS).intersection(optics)
    if feeds or 'warp' in card or 'weft' in card:
        require(len(feeds)==len(_AREA_FEEDS) and mode in ('opaqueBacked','gradedOpacity'),
                'Missing cloth graph proof')
    if mode is None:
        require('coveragePlug' not in card and 'coverageMode' not in card,'Missing area kind')
        return
    require(card['domain']=='surfaceHeight' and mode in ('opaqueBacked',*_AREA_GRAPH),
            'Unsupported Maya aperture kind')
    if mode in _AREA_GRAPH:
        plug=card.get('coveragePlug')
        require(isinstance(plug,str) and re.fullmatch(r'[^.\s]+\.outColorR',plug),
                'Missing area ramp')
    else:
        require('coveragePlug' not in card and abs(card['opacity']-1.)<1.e-6,
                'Unexpected opaque chart source')


def area_stamp(row,issued,side):
    """Verify the *measured* native PNT2 report. Shelf rechecks the cooked pixels."""
    require(all((k in row)==(k in issued) and issued.get(k)==row.get(k) for k in _AREA_KEYS),
            'Coverage registration changed')
    mode=row.get('coverageMode')
    if mode is None:
        require('coverageProof' not in issued,'Unregistered plate proof')
        return
    require(mode in ('opaqueBacked',*_AREA_GRAPH) and issued['domain']=='surfaceHeight' and
            issued.get('producer') is None,'Wrong source of chart coverage')
    q=issued.get('coverageProof')
    n=side*side
    require(isinstance(q,dict) and set(q)==_AREA_PROOF and
            all(type(i) is int and i>=0 for i in q.values()) and
            side in (2048,4096,8192) and issued['side']==side and q['schema_version']==1 and
            q['plane']==6 and q['n']==n and q['crc32']<=0xffffffff and
            q['zero']+q['partial']+q['full']==n and q['full']<=q['aboveHalf']<=n-q['zero'],
            'Invalid aperture statistics')
    lo=n-q['aboveHalf']-q['zero']
    hi=q['aboveHalf']-q['full']
    full=q['full']*255
    require(full+lo+128*hi<=q['sum']<=full+127*lo+254*hi,'Invalid aperture integral')
    if mode=='opaqueBacked':require(q['full']==n,'Masked opaque plate')
    if mode=='gradedOpacity':require(q['partial']>0,'Missing graded readings')
    if mode=='cutout':require(q['zero']>0 and q['full']>0,'Missing cutout or body')


def triple(block,key):
    pattern=r'^\s*setAttr "\.'+key+r'"\s+-type "(?:float|double)3"\s+([^;]+);'
    rows=re.findall(pattern,block,re.M)
    require(len(rows)<=1,'Multiple constant reads '+key)
    if not rows:return None
    values=tuple(map(float,rows[0].split()))
    require(len(values)==3 and all(map(math.isfinite,values)),'Bad reading tuple')
    return values


def check_mask(row,node,mesh,root,nodes,plugs):
    mode=requested_area(row)
    if mode is None:return {}
    detail=scene_names(row)[2]
    source=plugs.get(node+'.opacity')
    mask=plugs.get(root+'.i1z')
    kind,block=nodes[root]
    attrs=authored(block)
    inputs=triple(block,'i2')
    require(kind=='multiplyDivide' and detail==root+'.output' and
            not any(root+k in plugs for k in ('.i1','.i2','.i2z','.op')) and
            not any(node+'.opacity'+k in plugs for k in ('R','G','B')) and
            attrs.get('op',1)==1 and attrs.get('i2z',1)==1 and
            (inputs is None or inputs[2]==1),'Changed opacity reader '+root)
    if source is None and mask is None:
        first=triple(block,'i1')
        colour=triple(nodes[node][1],'opacity')
        solid=(attrs.get('i1z',first[2] if first else None)==1 and
               (first is None or first[2]==1) and (colour is None or colour==(1.,1.,1.)) and
               all(authored(nodes[node][1]).get('opacity'+c,1)==1 for c in 'RGB'))
        return aperture(row,None,detail,solid)
    owner=(source or '').removesuffix('.oc')
    require(owner in nodes and nodes[owner][0]=='ramp' and source==owner+'.oc' and
            mask==owner+'.ocr','Disconnected coverage '+node)
    if mode=='cutout':
        require(authored(nodes[mesh][1]).get('ai_opaque') is False,'Missing silhouette '+node)
    return aperture(row,owner,detail,False)

def check_reading(row,reading,n):
    if coverage_mode(row)!='cutout':return
    require(type(n) is int and n>0,'Coverage extent')
    empty=reading.get('bare');full=reading.get('full')
    a=reading.get('area')
    require(type(empty) is int and type(full) is int and empty>0 and full>0 and empty+full<=n*n and
            type(a) in (float,int) and math.isfinite(a) and
            full*(254/255)/(n*n)<=a<=1-empty*(254/255)/(n*n) and
            type(reading.get('coverageDigest')) is str and re.fullmatch('[0-9a-f]{64}',reading['coverageDigest']),
            'Missing mask readback '+row['key'])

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
    solid_path(r,n,pigment,args,plugs)
    require(plugs.get(n+'.base_color') == pigment, 'pigment ' + n)
    require(plugs.get(n+'.specular_roughness') == plugs[root+'.i1y'], 'roughness ' + n)
    signal = plugs[root+'.i1x']
    field = r.get('domain', 'surfaceHeight')
    terms=check_mask(r,n,coupon,root,nodes,plugs)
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
    optical=placed_film(r,n,nodes,plugs,knobs)
    if optical:terms['filmField']=optical
    return dict(material=n, colour=color, detail=reading, cm=size, optics=knobs,**terms,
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
    # Helper modules for named placement rules live next to their own stock data.
    sys.path.insert(0,str(path.parent.resolve()))
    try:
        expected = module.book(path.with_suffix('.charge')) if liquid else module.stock(path.with_suffix('.stock'))
    finally:
        sys.path.pop(0)
    require([{k:v for k,v in row.items() if k!='maya'} for row in rows]==expected,
            'Changed material registration '+path.stem)
    require(receipt['scene']==scene and receipt['book']==path.stem and receipt['negativeChecks']==expected_checks(rows) and
            receipt['side']>=128 and str(receipt['versions']['maya'])=='2027' and
            len(receipt['outputs'])==len(rows), 'Missing reopen evidence '+path.stem)
    for row, signal in zip(rows,receipt['outputs']):
        require(signal['uuid']==row['uuid'] and signal['key']==row['key'] and
                re.fullmatch('[0-9a-f]{64}',signal['digest']), 'Unregistered sample '+row['key'])
        require(row['liquid']==liquid and row['domain']==('opticalThickness' if liquid else 'surfaceHeight'),
                'Misidentified profile '+row['key'])
        check_reading(row,signal,receipt['side'])
        limits=signal['quantiles']
        require(len(limits)==5 and all(len(q)==3 and all(math.isfinite(v) for v in q) for q in limits) and
                all(list(col)==sorted(col) and col[0]<col[-1] for col in zip(*limits)), 'Flat chart '+row['key'])
    unique((r['digest'],r) for r in receipt['outputs'])
    samples={r['uuid']:r for r in receipt['outputs']}
    for row in rows:
        other=(row.get('placementRules') or {}).get('opposite')
        if other and 'layerUuid' in row:
            require(samples[other]['coverageDigest']==samples[row['uuid']]['coverageDigest'],
                    'Crossed silhouette '+row['key'])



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
                    card.update(section_identity(row))
                    card.update({k:row[k] for k in ('sources','family','process','placement',
                                 'evidence','carrierComponentUuids','partNames','phase','hydraulics','calibration',
                                 'orientation','forbidden','units','placementRules','trade','transfer') if k in row})
                stock.append(card)
            require(not required, 'not assigned '+str(required))
    by_id = unique((row['uuid'],row) for row in stock)
    lookup = unique(((row['book'],row['key']),row['uuid']) for row in stock)
    require(len(by_id)==len(lookup),'ambiguous stock')
    unique((r['layerUuid'],r) for r in stock if 'layerUuid' in r)
    for row in stock:
        if 'layerUuid' in row:
            validate_section(row,by_id)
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
