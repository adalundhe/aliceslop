"""Open twin bank grating from the real liquid inlet specification."""
from casting import Cast
FINISH={
    'Black':(44,(.043,.039,.032),.541,0,0),
    'Rust': (44,(.096,.056,.041),.676,0,0),
    'Toe':  (44,(.114,.086,.069),.449,0,0),
    'Polish':(44,(.185,.162,.124),.32,0,0),
    'Bare': (44,(.162,.144,.117),.39,0,0)
}
def casting(lod):
    f=GRATE
    n=int(f['ribsPerBank'])
    extent=f['spanCm']*.5
    outer=f['depthCm']*.5
    spine=f['spineCm']*.5
    foot=f['footCm']*.5
    crown=f['crownCm']*.5
    taper=f['sweepCm']*.5
    step=2.*extent/n
    iron=Cast()
    iron.block('Toe',(0,0,-.79),(2*extent,2*spine,3.02))
    for s in (-1,1):
        # Side shoe and head lands rest on the street surround. The
        # hole through the paving remains the precise throat rectangle.
        iron.block('Black',(s*(extent+3),0,.36),(6,2*outer+8,.72))
        iron.block('Toe',(0,s*(outer+2),.36),(2*extent,4,.72))
        for j in range(n):
            centre=-extent+(j+.5)*step
            def section(y):
                u=centre-taper+2*taper*(y-spine)/(outer-spine)
                # Winding in XZ faces -Y. Reverse for the positive bank.
                path=[(u+a,s*y,z) for a,z in ((-foot,-2.3),(foot,-2.3),(foot,.22),
                                                  (crown,.72),(-crown,.72),(-foot,.22))]
                return path[::-1] if s>0 else path
            a,b=section(spine),section(outer)
            for k in range(6):
                l=(k+1)%6
                key='Black'
                if min(a[k][2],a[l][2])==.72:
                    key=('Polish','Toe','Bare','Toe','Toe')[(3*j+s)%5]
                elif max(a[k][2],a[l][2])>.21:
                    key='Rust' if (j+s)%3 else 'Toe'
                iron.patch(key,(a[k],a[l],b[l],b[k]),[(0,1,2,3)])
            # Top face area is physically open between the ribs.
            for y,ring in ((spine,a),(outer,b)):
                if y==outer:
                    # Only the portion below the shoe can be exposed.
                    toe=[(x,y_, min(.0,z)) for x,y_,z in ring if z<.3]
                    iron.patch('Rust',toe,[tuple(range(len(toe)))])
        if not lod:
            for y in (-16.,16.):
                iron.turn('Toe',(s*(extent+3),y,.72),(0,0,1),[(0,1.87),(.186,1.29)],10)
                iron.block('Black',(s*(extent+3),y,.956),(1.78,.27,.1))
    return iron.shapes

