"""Read-only inscription and schedule checks. No imports from Maya."""
from pathlib import Path
import argparse, ast
from merchant import (read, choose, write, FitError, attending, next_change,
                      SITES, DISTRICTS, LAYOUTS, EMBLEMS, QUALITY, MEDIA)

def require(ok,why):
    if not ok:
        raise ValueError(why)

def reject(operation,exc=ValueError):
    try:
        operation()
    except exc:
        return
    raise ValueError('Invalid case accepted')

def check(boards=None):
    rows=read()
    keys=[t.key for t in rows]
    require(len(set(keys))==len(rows) and len(rows)>=400,'Missing index')
    for attr in ['name','goods','service']:
        values={getattr(t,attr) for t in rows}
        require(len(values)==len(rows),'Indistinct '+attr)
    require(set(t.emblem for t in rows)==set(EMBLEMS),'Missing emblem')
    supports={(l,m) for l,ms in LAYOUTS.items() for m in ms}
    if boards:
        decl=ast.parse(Path(boards).read_text(encoding='utf-8'))
        actual=next(ast.literal_eval(n.value) for n in decl.body if isinstance(n,ast.Assign)
                    and getattr(n.targets[0],'id','')=='PATTERNS')
        require(supports=={(l,m)for l,ms,*_ in actual.values() for m in ms.split()},'Board compatibility')
    panel=set()
    kinds=set()
    count=0
    for i,t in enumerate(rows):
        seed=431707-i*2453
        person=None
        for l in t.layouts:
            signs=write(t,seed,l,(38,40,44),street='Bell Street',number=12)
            require(signs==write(t,seed,l,(38,40,44),street='Bell Street',number=12),'Replay')
            require(signs.medium in t.media and signs.medium in LAYOUTS[l],'Incompatible medium')
            kinds.add(signs.quality)
            require(signs.hand==MEDIA[signs.medium] and signs.emblem in EMBLEMS,'Surfaces')
            identity=(signs.trade,signs.owner,signs.house,signs.emblem,signs.hours)
            require(person is None or person==identity,'Identity changed on another face')
            person=identity
            require(signs.site in t.sites and signs.trade==t.key,'Out of scope')
            require(len(signs.lines)==len(set(s.upper()for s in signs.lines))==3,'Repeated line')
            require(len(signs.roles)==3 and all(0<len(x)<=w for x,w in zip(signs.lines,(38,40,44))),'Fit')
            panel.update((l,m) for m in t.media if m in LAYOUTS[l])
            count+=1
        week=signs.hours
        require(len(week)==7,'Incomplete week')
        for weekday,day in enumerate(week):
            last=-1
            for a,b in day:
                require(last<a<b<1440 and a>=0,'Overlapping interval')
                require(attending(week,weekday,a) and not attending(week,weekday,b),'Closing boundary')
                require(next_change(week,weekday,a)==b-a,'Elapsed minutes')
                last=b
            delta=next_change(week,weekday,1439)
            require(delta and 0<delta<=10080,'No next opening')
            newdate,newminute=divmod(1439+delta,1440)
            require(attending(week,(weekday+newdate)%7,newminute),'Next day')
    require(supports==panel and kinds==set(QUALITY),'Missing hardware use')
    for site in SITES:
        for k,full in DISTRICTS.items():
            a=choose(-99,site,k)
            require(a==choose(-99,site,full) and a.site==site and k in a.districts,'Signed site')
    tea=choose(-1,'shop',trade='tea')
    require(write(tea,-1,'hanging',(3,),medium='painted').lines==('TEA',),'Tea control')
    require(write(tea,1,'hanging',(6,),measure=lambda s:2*len(s)).lines==('TEA',),'Custom measure')
    require(write(tea,9,'door',(23,23),owner='T. Orley').owner=='T. Orley','Named owner')
    reject(lambda: write(tea,-1,'hanging',(1,)),FitError)
    reject(lambda: write(tea,-1,'window',(32,),medium='cast'))
    reject(lambda: write(tea,-1,'hanging',(0,)))
    reject(lambda: choose(8,'quay',trade='tea'))
    reject(lambda: choose(3,'shop','The Black Conduit'))
    reject(lambda: choose(1,'stall',layout='window'))
    reject(lambda: choose(0,'office',layout='yard'))
    reject(lambda: write(tea,-1,'hanging',(24,),owner='A~B'))
    reject(lambda: attending(week,7,1))
    require(next_change(((),)*7,0,0) is None,'Closed week')
    print(len(rows),'accounts,',len({t.category for t in rows}),'groups,',count,
          'face choices,',len(panel),'support pairs,',len(EMBLEMS),'emblems, nine rejection controls')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--boards',type=Path,help='Optional Boards/patterns.py for literal vocabulary comparison')
    check(parser.parse_args().boards)
