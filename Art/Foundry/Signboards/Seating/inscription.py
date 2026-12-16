"""Regular Python only. python3 -B inscription.py /path/to/Sign104"""
from pathlib import Path
from struct import pack,unpack
from math import dist
import sys

sys.path.insert(0,str(Path(sys.argv[1]).resolve()))
from frontage import Address,Condition,design,paint
sys.path.insert(0,str(Path(__file__).resolve().parent))
import mount
from check import solid

def details(plate,drawing,copy):
    count=mount.verify(plate,drawing,copy)
    parts={part['name']:part for part in copy['parts']}
    rings=mount.groups(mount.loops(drawing))
    triangles=sum(solid(part) for part in parts.values())
    holes=0
    pegs=0
    for shape,seat in zip(rings,copy['seats']):
        item=parts[seat['letter']]
        pts=item['vertices']
        level=len(pts)//3
        holes+=seat['holes']
        # Back and bevelled front have different profiles. Check signed area
        # directly against the rings at each level, subtracting every counter.
        for start,direction in ((0,-1),(2*level,1)):
            cap=[f for f in item['faces'] if all(start<=k<start+level for k in f)]
            assert len(cap)==level+2*seat['holes']-2
            cover=[direction*mount.area([pts[k][:2] for k in tri]) for tri in cap]
            assert min(cover)>5.e-8
            expected=0.
            head=start
            for path in shape:
                expected+=mount.area([pt[:2] for pt in pts[head:head+len(path)]])
                head+=len(path)
            assert abs(sum(cover)-expected)<1.e-7
        hardware=seat['anchors']
        assert hardware
        gap=seat['backZ']
        assert .001<gap<.45 and all(gap<2.25*a['shaftRadius']for a in hardware)
        if seat['kind']=='stud':
            l,b,r,t=mount._bounds(shape[0])
            assert max(dist(a['xy'],j['xy'])for a in hardware for j in hardware)>.8*max(r-l,t-b)
        for a in hardware:
            pegs+=1
            assert a['embed']>.50
            assert min(a['boardClearance'],a['letterClearance'])>a['shoulderRadius']+.03
    return count,holes,pegs,triangles

def sample(i,t,z,b,m):
    a=Address(i,i*2+13,257+i,z,'shop','fascia','Fleet Lane',47,trade=t,medium=m,board=b)
    q,plate,state=design(a,Condition(.53,.78,.8,.1,.69,.8,.2))
    marks=paint(plate,state)
    stand=mount.make(plate,marks['Paint'],medium=m,depth=.81,bevel=.058)
    totals=details(plate,marks['Paint'],stand)
    for part in stand['parts']:
        part['vertices']=[unpack('fff',pack('fff',*p))for p in part['vertices']]
    assert totals==details(plate,marks['Paint'],stand)
    print(i,b,state['text'],totals)
    return totals

def main():
    assert sample(1607,'undertaker','vale','LetterRail','cast')[:3]==(33,9,66)
    assert sample(1616,'clock','bell','Italianate','cut')[:3]==(24,9,48)
    sample(719,'clock','bell','CountingHouse','cut')
    sample(718,'undertaker','vale','Arcade','cast')
    sample(748,'clock','bell','LetterRail','cut')
    sample(587,'undertaker','vale','Italianate','cut')
    try:mount._cap_diagonals([(40.,0.,0.),(43.,0.,0.),(42.,1.e-10,0.)],[(0,1,2)])
    except ValueError as ex:assert 'stable diagonal' in str(ex)
    else:raise AssertionError('Singular cap accepted')

if __name__=='__main__':main()

