"""Record road grain at the material's physical pitch from the project root."""
import argparse,ast,hashlib,json,math,re,uuid
from functools import lru_cache
from pathlib import Path

HERE=Path(__file__).resolve().parent
BOOK=Path('Art/Foundry/Courses')
FABRIC=Path('OrraMetal/Resources/Fabric.json')
SCENE=BOOK/'Courses.ma'
# slot, key, process, broad span, accessory width, relief weight, finish bias,
# and handwork. Spans, weights and accessory sizes are author selections.
# Particle diameter comes from the placed material, never from photographs.
TYPES=[
 (0,'BlueWhin','Dyke',44,2.15,.72,.08,.82),
 (1,'Cornish','Granite',55,5.65,.84,.07,.94),
 (2,'GreySett','Granite',36,3.17,.76,.06,.91),
 (3,'Pennant','Bedding',24,2.15,.69,.13,.74),
 (4,'YorkFlag','Bedding',45,3.17,.62,.18,.55),
 (5,'SplitFlag','Shale',31,5.44,.95,.06,.62),
 (11,'KentRag','Ragstone',37,5.31,.82,.22,.61),
 (20,'Mastic','PavingTar',58,3.44,.65,.12,.15),
 (21,'WoodPavior','Endgrain',28,3.81,.83,.07,.71),
 (22,'TarBlock','PitchWood',37,3.41,.54,.23,.41),
 (23,'Macadam','BrokenRock',72,16.6,.91,.11,.12),
 (26,'Flint','Chert',48,9.17,.87,.17,.68),
 (27,'Engineering','Paver',29,1.38,.61,.08,.59),
 (16,'LimePoint','Lime',23,2.31,.82,.17,.13),
 (17,'JointSand','Granular',18,1.83,.81,.07,.06),
 (12,'CoalDust','Dust',22,.92,.60,.17,.00),
 (14,'WheelClay','Clay',28,1.18,.62,.12,.00),
 (15,'Wort','Husk',21,2.98,.78,.22,.00),
 (18,'Grit','Granular',39,5.33,.89,.08,.00),
 (19,'DockSilt','Clay',42,1.72,.56,.14,.00),
 (28,'BrickDust','Dust',27,1.85,.76,.07,.00),
 (29,'Ash','Dust',34,1.91,.82,.21,.00),
 (31,'StableSweep','Husk',49,6.54,.89,.18,.00)]
SOLID=tuple(r[1] for r in TYPES[:13])
JOINT=tuple(r[1] for r in TYPES[13:15])
FINES=tuple(r[1] for r in TYPES[15:])


def require(test,err):
    if not test:
        raise ValueError(err)


def digest(file):
    h=hashlib.sha256()
    with file.open('rb') as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b''):
            h.update(chunk)
    return h.hexdigest()


def graph_number(txt,key,pattern):
    items=re.findall(pattern,txt)
    require(len(items)==1,'Check '+key+' '+pattern)
    return float(items[0])


def lookup(blocks,key,mode):
    node=blocks[key]
    require(node.startswith(mode+' '),'Bad node '+key)
    return node


def ramp(blocks,key):
    block=lookup(blocks,key,'ramp')
    require('setAttr ".in" 2;' in block,'Interpolation '+key)
    positions={int(i):float(k) for i,k in re.findall(r'setAttr "\.cel\[(\d+)\]\.ep" ([^;]*);',block)}
    rgb={int(i):list(map(float,k.split())) for i,k in re.findall(
        r'setAttr "\.cel\[(\d+)\]\.ec" -type "float3" ([^;]*);',block)}
    require(positions.keys()==rgb.keys() and len(positions)>=3 and all(len(q)==3 for q in rgb.values()),
            'Incomplete ramp '+key)
    return [[positions[i],rgb[i]] for i in sorted(positions,key=positions.get)]


@lru_cache(None)
def book():
    doc=json.loads(FABRIC.read_text())
    stocks=next(ast.literal_eval(x.value) for x in ast.parse((BOOK/'courses.py').read_text()).body
                if isinstance(x,ast.Assign) and getattr(x.targets[0],'id','')=='stocks')
    rows=doc['resources']
    graph=SCENE.read_text()
    blocks={m.group(1):t for t in graph.split('createNode ') if
            (m:=re.search('^[^ ]+ -n "([^"]+)"',t))}
    require(len(rows)==len(stocks)==32 and len({q["uuid"] for q in rows})==32,'Course count')
    scene=digest(SCENE)
    registration=digest(FABRIC)
    def card(meta):
        index,key,model,spacing,inclusion,relief,bias,work=meta
        entry=rows[index]
        uid=str(uuid.UUID(entry['uuid']))
        fields=entry['values']
        grain=fields['grainDiameterM']*1000
        unresolved=fields['roughnessM']*1000
        require(entry['id']==stocks[index][0]==key and fields['stockId']==index,'Registration '+key)
        require(spacing>inclusion>grain>0 and unresolved>0,'Scale '+key)
        body=lookup(blocks,key,'aiStandardSurface')
        width=graph_number(body,key,r'"plateCm" -dv ([^ ]+) -min')
        depth=graph_number(lookup(blocks,key+'Strike','bump2d'),key,r'setAttr "\.bd" ([^;]+);')
        require(width==32 and math.isclose(depth,stocks[index][6],abs_tol=1.e-6),'Maya units '+key)
        ramps={q:ramp(blocks,key+q) for q in ('Pigment','Section','Scatter')}
        require(all(math.isclose(ramps['Scatter'][e][1][0],stocks[index][r],abs_tol=2.e-6)
                    for e,r in [(0,-1),(-1,-2)]),'Changed scatter range')
        require(all(math.isclose(a,b,abs_tol=2.e-6) for q,pos in
                    [('Pigment',[.23,.355,.492,.615]),('Section',[.1,.27,.37,.57]),('Scatter',[.14,.28,.51])]
                    for a,b in zip([e[0] for e in ramps[q]],pos)),'New ramp input')
        return dict(key=key,stockId=index,uuid=uid,sourceChart=registration,sourceScene=scene,
                    process='street-'+str(index),kind='face' if key in SOLID else 'joint' if key in JOINT else 'deposit',
                    construction=model,physicalMm=[width*10,width*10,depth*10,spacing,inclusion,grain],
                    coarseRelief=relief,finishBias=bias,toolDensity=work,
                    unresolvedMm=unresolved,dryRoughness=fields['roughness'],
                    connectedFraction=fields['connectedFraction'],ramps=ramps,
                    characteristicMm=dict(grain=grain,accessory=inclusion,broad=spacing),
                    bothSides=list(map(float,[320./2048.,320./4096.])))
    return {meta[1]:card(meta) for meta in TYPES}


def input_spec(row,variant):
    require(type(variant) is int and 0<variant<2**64,'Missing stock variation')
    key=uuid.UUID(row['uuid']).bytes+row['process'].encode()+variant.to_bytes(8,'little')
    return row['physicalMm'],(int.from_bytes(hashlib.sha256(key).digest()[:4],'little')&0x7fffffff) or 1


def declaration(rows):
    classes=sorted({q['construction'] for q in rows})
    lines=['#pragma once','#include "Section.hpp"','namespace orra::section::street {',
           'enum class Fabric { '+', '.join(classes)+' };',
           'struct Recipe { unsigned slot; Fabric fabric; float depth, spacing, inclusion, particle, relief, bias, tools, pore; };',
           'inline constexpr Recipe records[] = {']
    for q in rows:
        values=[*q['physicalMm'][2:],q['coarseRelief'],q['finishBias'],q['toolDensity'],q['connectedFraction']]
        lines.append('    { %du, Fabric::%s, %s }, // %s'%(q['stockId'],q['construction'],
                      ', '.join(('%.10f'%t).rstrip('0')+'0f' for t in values),q['key']))
    return '\n'.join(lines+['};','} // namespace orra::section::street',''])


def verify(save=False):
    menu=book()
    files={'Profiles.json':json.dumps(menu,indent=2,allow_nan=False,sort_keys=True)+'\n',
           'Recipes.hpp':declaration(list(menu.values()))}
    for name,content in files.items():
        path=HERE/name
        if save:
            with path.open('x') as h:h.write(content)
        require(path.read_text()==content,'Stale '+name)
    print('Maya course records',len(menu),'face/joint/deposit',len(SOLID),len(JOINT),len(FINES),flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--create',action='store_true')
    verify(p.parse_args().create)
