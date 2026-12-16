"""Pure Python checks. Pass Signwriter and the current Boards source directories."""
from pathlib import Path
from copy import deepcopy
from collections import Counter
import sys
sys.path[:0]=[str(Path(q).resolve()) for q in sys.argv[1:3]]
from placard import make as board
from signwriter import write,contours
from struct import pack,unpack
from signwork import Face
from mount import make,verify,lands
from check import solid

def reject(action):
    try:action()
    except (ValueError,KeyError):return
    raise AssertionError('Invalid seat accepted')

def check():
    tallies=Counter()
    for key,medium in [('Arcade','cast'),('LetterRail','cut'),('CountingHouse','cut'),
            ('Italianate','cut'),('Depot','cut'),('Tally','cut'),
            ('Escutcheon','cast'),('Patent','cast'),('Traffic','cast'),('Banded','cast')]:
        p=board(key,731)
        w,h=p['size']
        height=min(h*.38,w*.12)
        f=write('B8.i','roman',height,-height*1.32,-height*.48,height*2.64,cut=True)[0]
        assembly=make(p,f,medium)
        assert verify(p,f,assembly)==5
        for part in assembly['parts']:solid(part)
        assert sum(q['holes'] for q in assembly['seats'])==4
        tallies.update(s['kind'] for s in assembly['seats'])
    p=board('Arcade',-918)
    f=write('R8',family='egyptian',x=-14.,y=-10.,width=29.,height=20.,cut=True)[0]
    original=deepcopy(p)
    big=make(p,f,gap=.32)
    assert big==make(p,f,gap=.32) and p==original
    assert verify(p,f,big)==2
    assert sum(solid(part) for part in big['parts'])==1536
    assert all(s['backZ']==.32 and len(s['anchors'])>=2 for s in big['seats'])
    def rounded(obj):
        for part in obj['parts']:
            part['vertices']=[unpack('fff',pack('fff',*v)) for v in part['vertices']]
        return obj
    plate=rounded(deepcopy(p))
    drawing=contours(f)
    quantized=rounded(make(plate,drawing,gap=.32))
    assert verify(plate,drawing,quantized)==2
    assert sum(solid(part) for part in quantized['parts'])==1536
    small=write('i.','roman',4.,-4.,5.,5.,cut=True)[0]
    slim=make(p,small)
    assert verify(p,small,slim)==3
    for part in slim['parts']:solid(part)
    assert {'lug','flush'}=={s['kind']for s in slim['seats']}
    for style in ('TeaBoard','SignGlass','Vitreous','BoneTag','Slab','Fleur'):
        reject(lambda:make(board(style,6),small))
    reject(lambda:make(p,Face().box(0.,0.,200.,10.)))
    reject(lambda:make(p,small,gap=.33))
    reject(lambda:make(p,f,gap=-.5))
    reject(lambda:make(p,f,depth=.13,bevel=.12))
    broken=deepcopy(big)
    broken['parts'][0]['vertices'][0]=(0,0,0)
    reject(lambda:verify(p,f,broken))
    broken=deepcopy(big)
    broken['parts'].pop()
    reject(lambda:verify(p,f,broken))
    broken=deepcopy(big)
    a=broken['seats'][0]['anchors'][0]
    a['xy']=(0.,200.)
    reject(lambda:verify(p,f,broken))
    # Deliberately put a dot in the true open seam between the planks.
    joins=p['charts'][0]['seam'][0]
    u,v=min(joins,key=lambda q:abs(q[0]))
    reject(lambda:make(p,Face().box(u-.04,v-.04,u+.04,v+.04)))
    p1=deepcopy(p)
    for part in p1['parts']:
        if part['role']=='blank':part['vertices']=[(x,y,z-.05)for x,y,z in part['vertices']]
    reject(lambda:lands(p1))
    print('10 registered backing designs, 2 seeds, B8.i and R8, 15 negative controls',dict(tallies))

if __name__=='__main__':check()

