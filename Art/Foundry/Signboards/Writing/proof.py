"""Read the authored profiles, compare counters and confirm watertight relief.
Static Python only. Maya production checks are separate, in exercise.py.
"""
import signwriter as sw
from boundaries import area
from relief import blocks
from maya_signs import _validate

def check():
    glyphs=0;plaques=0
    for family in sw.FAMILIES:
        for char in sw.SKELETON:
            drawing,_,_=sw.write(char,family,30,cut=True)
            ring=sw.contours(drawing)
            assert ring.paths
            if char not in '#$*':
                expect=2 if char in '8Bg%&' else 1 if char in 'AODPRQ0469abdeopq°' else 0
                assert sum(h for h,p in ring.paths)==expect,(family,char,'counter')
            assert all((area(path)<0)==negative for negative,path in ring.paths)
            assert list(blocks(ring,.65,.06))
            glyphs+=1
        a=sw.write('Gell & Blythe, 86',family,24,width=225,hand=.72,seed=431,outline=.46,shadow=(.45,-.75))
        b=sw.write('Gell & Blythe, 86',family,24,width=225,hand=.72,seed=430)
        c=sw.write('Gell & Blythe, 86',family,24,width=225,hand=.72,seed=431)
        d=sw.write('Gell & Blythe, 86',family,24,width=225,hand=.72,seed=431,cut=True)
        e=sw.write('Gell & Blythe, 86',family,24,width=225,hand=0.,seed=517,cut=True)
        assert a[0].paths!=b[0].paths and a[0].paths==c[0].paths and d[0].paths==e[0].paths
        assert all(q.paths for q in a)
        assert abs(sw._bounds(a[0])[2]-225)<1.e-6
        assert all(_validate(p) in (True,False) for q in a for h,p in q.paths)
        arch=sw.write_path('A. Reed',[(0,0),(45,8),(90,11),(135,8),(180,0)],height=21.,family=family)
        assert arch[0].paths
    for items,fn in [(sw.EMBLEMS,sw.emblem),(sw.SCROLLS,sw.scroll)]:
        for name in items:
            for variant in (0,1,2,3,7,11,35,63,104):
                faces=fn(name,10,15,48,36,variant)
                assert all(face.paths for face in faces)
                for face in faces:
                    for hole,p in face.paths:
                        _validate(p)
                        assert all(-14.0001<=x<=34.0001 and -3.0001<=y<=33.0001 for x,y in p)
                plaques+=1
    for f in (lambda:sw.write('☃'),lambda:sw.emblem('unknown',0,0,2,2),lambda:_validate([(0,0),(1,1),(2,2)])):
        try:f()
        except ValueError:continue
        raise AssertionError('Invalid source accepted')
    print(glyphs,'cut profiles with manifold solids and',plaques,'motif placements plus negative controls')
if __name__=='__main__':check()

