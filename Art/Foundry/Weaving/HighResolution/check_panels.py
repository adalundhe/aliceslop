"""Read-only issued / sheltered / face registration and PNT2 checks."""
import argparse,copy,json,math
from pathlib import Path
from articles import catalogue,validate,wire,ROLES,EXPOSURE
from controls import verify,geometry,require,stamp

def same_geometry(actual,expected):
    label='guideChordLengthCm'
    return (actual.keys()==expected.keys() and
            all(x==expected[k] for k,x in actual.items() if k!=label) and
            math.isclose(actual[label],expected[label],abs_tol=1.e-13,rel_tol=2.e-14))

def rejected(r):
    try:validate(r)
    except ValueError:return
    raise AssertionError('Invalid service guide accepted')

def original_state(articles):
    front=articles[2]
    for name in front:
        a,b,c=(k[name] for k in articles)
        for field in ('paths','stockID','stock','widthCm','heightCm','spanCm','kind'):
            require(a[field]==b[field]==c[field],'Layer changed registration')
        require(not a['months'] and not a['cycles'] and b['months']==c['months'] and
                b['cycles']==c['cycles'] and b['months']>0 and
                a['exposure']<b['exposure']<c['exposure'],'Exposure schedule')
        require(any(0<p['month']<=c['months'] for p in c['paths']),'Missing later work')
        require(len({wire(k) for k in (a,b,c)})==3,'Collapsed condition')
        bad=copy.deepcopy(c)
        bad['paths'][0]['points'][0]=bad['paths'][0]['points'][1]
        rejected(bad)
        bad=copy.deepcopy(c)
        bad['paths'][0]['points'][0][0]=-3.
        rejected(bad)
        bad=copy.deepcopy(c)
        bad['paths'].append(bad['paths'][0])
        rejected(bad)
        for line in c['paths']:
            kind=ROLES[line['role']]
            if kind in ('Burnish','Gather','Pierce'):
                bad=copy.deepcopy(c)
                bad['paths'][c['paths'].index(line)]['pitchCm']=.03 if kind in ('Gather','Pierce') else line['breadthCm']
                rejected(bad)
                require((kind=='Gather')==(line['month']==0),'Unregistered work stage')
            if kind=='Patch':
                bad=copy.deepcopy(c)
                bad['paths'][c['paths'].index(line)]['points'][-1][0]+=.15
                rejected(bad)
        print(c['key'],'%0.2f x %0.2f cm'%(c['widthCm'],c['heightCm']),
              len(c['paths']),'paths,',sum(p['month']>0 for p in c['paths']),'later')

def suite(src):
    sets=[catalogue(src,state) for state in EXPOSURE]
    ids={r['uuid'] for items in sets for r in items.values()}
    require(len(ids)==len(sets)*len(sets[0]),'Duplicate article')
    original_state(sets)
    print(len(ids),'distinct registered articles')

def inspect(out,src):
    books={state:catalogue(src,state) for state in EXPOSURE}
    allrows={}
    for receipt in sorted((out/'Outdoor').glob('*.receipt')):
        row=json.loads(receipt.read_text())
        key=row['key']
        items=books[row['condition']]
        base=next(c for c in items.values() if c['key']==key)
        require(receipt.stem==key and row['uuid']==base['uuid'] and row['stockID']==base['stockID'] and
                row['tilePolicy']=='singlePanelClamp','Wrong article')
        workspace=out/'.weaver/Outdoor'/key
        expected=json.loads((workspace/'Drawing.json').read_text())
        verify(receipt.with_suffix('.pnt'),row,expected)
        plate=row['panel']
        require(wire(plate)==(workspace/'Service.txt').read_bytes() and
                stamp(workspace/'Service.txt')==row['service'],'Reopened paths differ')
        yarn=workspace/'Drawing.yrn'
        require(stamp(yarn)==row['drawing'] and
                same_geometry(geometry(yarn.read_bytes(),row['stockID']),row['geometry']),'Stock lost')
        require(row['cm']==[base[a] for a in ('widthCm','heightCm','spanCm')],'Changed physical chart')
        require(plate['uuid']==row['uuid'] and plate['stockID']==base['stockID'],'Stock substitution')
        if not row['externalDrawing']:require(stamp(workspace/'Drawing.ma')==row['scene'],'Changed drawing')
        if plate['kind']==5:require(0<row['coverage']<1,'Gauze must admit light')
        if plate['kind'] in (1,2,3):require(row['coverage']>.9999,'Unexpected losses')
        if plate['kind'] in (6,7):
            pierced=any(ROLES[g['role']]=='Pierce' and g['month']<=plate['months'] for g in plate['paths'])
            if pierced:require(0.<row['coverage']<1.,'Missing former stitches')
            else:require(row['coverage']==1.,'New issue already unpicked')
        require(row['checksum'] not in allrows,'Duplicate surface')
        allrows[row['checksum']]=row
        print(key,row['side'],'coverage',row['coverage'],'height SD mm',row['heightSDmm'],
              'colour SD',row['colourSD'],'sectors',row['distinctSectors'])
    require(bool(allrows),'No finished panels')
    return list(allrows.values())

def compare(a,b):
    matches=0
    for old in a:
        for new in b:
            if old['stockID']!=new['stockID'] or old['side']!=new['side']:continue
            require(old['cm']==new['cm'] and old['drawing']==new['drawing'],'Stock or dimensions changed')
            if old['condition']==new['condition']:
                require(old['service']==new['service'] and old['digest']==new['digest'],'Changed bytes')
            else:
                require(old['checksum']!=new['checksum'],'Condition changed only the label')
                print(old['key'],new['key'],'different decoded planes')
            matches+=1
    require(matches>0,'No corresponding source and resolution')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dest',nargs='?',type=Path)
    p.add_argument('--src',type=Path,default=Path('Art/Foundry/Weaving'))
    p.add_argument('--compare',type=Path)
    opt=p.parse_args()
    suite(opt.src)
    if opt.dest:
        a=inspect(opt.dest,opt.src)
        if opt.compare:compare(a,inspect(opt.compare,opt.src))
