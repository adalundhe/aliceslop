"""Validate the editable material assignment and the BLT1 catalogue independently."""
from pathlib import Path
from hashlib import sha256
import collections, importlib.util, json, math, os, re, sys, uuid
from catalogue import read_book, books, here

foundry=Path(os.environ.get('ORRA_FOUNDRY',str(here.parent))).resolve()
spec=importlib.util.spec_from_file_location('weaving_check',foundry/'Weaving'/'check.py')
weaving=importlib.util.module_from_spec(spec)
spec.loader.exec_module(weaving)

def connections(scene):
    return set(re.findall(r'connectAttr\s+"([^"]+)"\s+"([^"]+)"',scene))

def assignment(scene,links,row):
    n='Stock'+row['key']
    attrs=row['maya']
    if (attrs['surface'],attrs['shape'],attrs['pigment'],attrs['parameters'])!=(
            n,n+'BenchShape',n+'Pigment.outColor',n+'Reading.output'):
        raise ValueError('Wrong plugs '+n)
    if not str(attrs['version']).startswith('2027') or not attrs['mtoa']:
        raise ValueError('Wrong DCC '+n)
    if 'createNode aiStandardSurface -n "'+n+'";' not in scene:
        raise ValueError('Missing Arnold surface '+n)
    required=[('Pigment.oc','.base_color'),('Scatter.ocr','.specular_roughness'),
              ('Section.ocr','Strike.bv'),('Strike.o','.n'),('.out','SG.ss'),
              ('BenchShape.iog','SG.dsm'),('Section.ocr','Reading.i1x'),('Scatter.ocr','Reading.i1y')]
    if row['profile']['coverage']<1:
        required.extend([('Opacity.oc','.opacity'),('Opacity.ocr','Reading.i1z')])
    for a,b in required:
        if (n+a,n+b) not in links:
            raise ValueError('Disconnected '+n+a)
    for axis,want in zip(('widthCm','heightCm','depthCm'),row['cm']):
        if not (0<want<65536 and abs(attrs[axis]-want)<.0001):
            raise ValueError('Invalid dimension '+n+' '+axis)

def sources(links):
    parents=collections.defaultdict(set)
    for source,destination in links:
        parents[destination.split('.')[0]].add(source.split('.')[0])
    return parents

def reaches(parents,row):
    n='Stock'+row['key']
    for output in ('Section','Scatter','Pigment'):
        seen=set()
        pending=[n+output]
        while pending:
            target=pending.pop()
            if target not in seen:
                seen.add(target)
                pending.extend(parents[target])
        if not all(n+band in seen for band in ('Formation','Striation','FibreTips')):
            raise ValueError('Scale absent from '+n+output)

def demand_failure(operation):
    try:
        operation()
    except ValueError:
        return
    raise AssertionError('Did not catch a broken input')

def verify(packs,work,labels):
    unique=collections.defaultdict(set)
    total=survey=0
    for label in labels:
        scene=(work/(label+'.ma')).read_text(encoding='utf-8')
        links=connections(scene)
        parents=sources(links)
        rows=json.loads((packs/(label+'.json')).read_text(encoding='utf-8'))
        expected=read_book(label)
        if len(rows)!=len(expected):
            raise ValueError('Wrong count '+label)
        raw=(packs/(label+'.orra')).read_bytes()
        for example,(row,texture) in zip(expected,weaving.inventory(raw,rows,label)):
            n=row['key']
            if any(row[key]!=value for key,value in example.items()):
                raise ValueError('Wrong source '+n)
            assignment(scene,links,row)
            reaches(parents,row)
            height=texture[3:65536:4]
            rough=texture[65538::4]
            opacity=texture[65539::4]
            for values,key in ((rough,'roughness'),(opacity,'opacity')):
                if abs(sum(values)/(len(values)*255.)-row[key])>.0021:
                    raise ValueError('Wrong '+key+' '+n)
            if min(height)==max(height) or min(rough)==max(rough):
                raise ValueError('Flat stock '+n)
            if (row['profile']['coverage']==1)!=(min(opacity)==255):
                raise ValueError('Wrong coverage '+n)
            for name,key in [('key',n),('uuid',row['uuid']),('map',row['digest']),
                             ('tool',(label,row['profile']['technique'])),
                             ('height',sha256(height).digest()),
                             ('relief',sha256(texture[65536:]).digest())]:
                if key in unique[name]:
                    raise ValueError('Duplicate '+name+' '+n)
                unique[name].add(key)
            total+=1
            survey+=bool(row['source'])
        for example in (raw[:-1],raw[:44]+bytes([raw[44]^1])+raw[45:],raw[:-1]+bytes([raw[-1]^1])):
            demand_failure(lambda: weaving.inventory(example,rows,label))
        demand_failure(lambda: weaving.inventory(raw,rows[::-1],label))
        n=rows[0]['maya']['surface']
        for a,b in [('Reading.i1x','Section.ocr'),('SG.dsm','BenchShape.iog')]:
            broken=links-{(n+b,n+a)}
            demand_failure(lambda: assignment(scene,broken,rows[0]))
        print(label,len(rows),'distinct surfaces. Registration, three detail bands and assignments verified.')
    print(total,'materials,',survey,'survey entries,',total-survey,'additions,',6*len(labels),'negative controls.')

if __name__=='__main__':
    verify(Path(sys.argv[1]) if len(sys.argv)>1 else here,
           Path(sys.argv[2]) if len(sys.argv)>2 else here,
           sys.argv[3:] or books)
