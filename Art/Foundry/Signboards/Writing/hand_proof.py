"""Physical join and registered lettering controls on the current Maya paths."""
from pathlib import Path
from unittest.mock import patch
from math import hypot,dist
import sys
root=Path(__file__).resolve().parents[1]
sys.path.extend(map(str,[root/'Writing',root/'Boards',root]))
import layout,signwriter as sw,brackets,placard
from signwork import polyline
from boundaries import area
from relief import inside,orient,line_distance
from maya_signs import _validate

def unbracketed(fn,*args,**kwargs):
    """Use the straight construction retained for stencils as a removal control."""
    sw._shape.cache_clear()
    try:
        with patch.object(brackets,'CAPS',''):
            return fn(*args,**kwargs)
    finally:
        sw._shape.cache_clear()

def bearing(row,level):
    return sorted(a+(level-b)*(u-a)/(v-b)
              for (a,b),(u,v) in polyline(row)if (b>level)!=(v>level))

def proper(a,b,c,d):
    if max(a[0],b[0])<min(c[0],d[0]) or max(c[0],d[0])<min(a[0],b[0]):return False
    if max(a[1],b[1])<min(c[1],d[1]) or max(c[1],d[1])<min(a[1],b[1]):return False
    return orient(a,b,c)*orient(a,b,d)<=0. and orient(c,d,a)*orient(c,d,b)<=0.

def enclose(small,big):
    assert all(inside(p,big)for p in small)
    assert not any(proper(a,b,c,d)for a,b in polyline(small)for c,d in polyline(big))

def intact(drawing,expected):
    assert len(drawing.paths)==expected
    assert len(sw.contours(drawing).paths)==expected
    for hole,ring in drawing.paths:
        assert _validate(ring)!=hole
        assert min(dist(p,q)for p,q in polyline(ring))>1.e-6
    if drawing.paths[-1][0]:enclose(drawing.paths[-1][1],drawing.paths[-2][1])

def registers(mark,key,block,offset):
    assert len(mark.paths)==len(key.paths)==len(block.paths)
    for (h,p),(j,q),(k,r) in zip(mark.paths,key.paths,block.paths):
        assert h==j==k and len(q)==len(r)
        enclose(q,p) if h else enclose(p,q)
        assert max(hypot(c-a-offset[0],d-b-offset[1])for (a,b),(c,d)in zip(q,r))<1.e-8

def profile():
    hands=0
    for char in brackets.CAPS:
        for weight in (.52,.86,1.,1.42):
            assert abs(sw.measure(char,weight=weight)-unbracketed(sw.measure,char,weight=weight))<1.e-8
            for maker in (0,2007):
                art=sw.write(char,height=16.,weight=weight,hand=.89,seed=maker,
                             arch=.22,outline=.3,shadow=(.362,-.55))
                intact(art[0],1+(char=='A'))
                intact(art[1],1+(char=='A'))
                registers(*art,(.362,-.55))
                hands+=1
    for family in sw.FAMILIES:
        for cut in (False,True):
            if family=='roman' and not cut:continue
            sample=dict(family=family,height=16.,weight=.87,outline=.26,shadow=(.1,-.18),
                        hand=.77,seed=-100,cut=cut)
            assert [q.paths for q in sw.write(brackets.CAPS,**sample)]==[
                    q.paths for q in unbracketed(sw.write,brackets.CAPS,**sample)]
    assert sw.write('HELVE',hand=.8,seed=9)[0].paths!=sw.write('HELVE',hand=.8,seed=8)[0].paths
    print(hands,'registered profiles, four weights, all cut and other family controls intact')

def tablet():
    plate=placard.make('TeaBoard',0)
    joins=sorted(set(y for c in plate['charts']for line in c['seam']for x,y in line))
    frozen=unbracketed(layout.lettering)
    leaves=layout.lettering()
    for k in ('Pinstriping','Earlier'):assert frozen[k].paths==leaves[k].paths
    registers(leaves['Paint'],leaves['Key'],leaves['Block'],(.993,-1.057))
    for k in ('Paint','Key','Block'):
        drawing=leaves[k]
        intact(drawing,4)
        tr,er,ar,hole=[p for _,p in drawing.paths]
        # Through every measured joint row the terminals stay on their
        # own plank, only the downstrokes and two lower legs cross.
        for y in joins:
            assert len(bearing(tr,y))==len(bearing(er,y))==2
            assert len(bearing(ar,y))==(2 if y>0 else 4)
            assert not bearing(hole,y)
        high=min(min(y for x,y in tr if x<-33. or x>-21.),
                 min(y for x,y in er if x>4 and y>5.))
        low=max(y for x,y in er if x>4. and y<-4.)
        assert min(high-max(joins),min(joins)-low)>.2
        assert max(y for x,y in hole)<min(y for y in joins if y>0)-2.5
        print(k,'limiting terminal margins in mm',round(10*(high-max(joins)),3),
              round(10*(min(joins)-low),3))
    # Earlier shadow crosses an extra two points on E and four on T.
    a,b,*_=sw.contours(frozen['Block']).paths
    assert len(bearing(a[1],max(joins)))==6 and len(bearing(b[1],max(joins)))==4
    # The caption has one full top edge, no overlapping cap bars or
    # reentrant spur between the two diagonals of A.
    apex=leaves['Paint'].paths[2][1]
    top=max(y for x,y in apex)
    for depth in (.1,.3,.52,.65,.9):assert len(bearing(apex,top-depth))==2
    oldA=sw.contours(frozen['Paint']).paths[2][1]
    assert len(bearing(oldA,max(y for x,y in oldA)-.52))==4

if __name__=='__main__':profile();tablet()
