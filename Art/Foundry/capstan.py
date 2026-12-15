"""Hand capstan for the towpath. The bars are stowed.
Cast square mortises enter a six-faced drum head. Each pocket has
returns and a closed back. The lower dogs sit against the stop ring.
"""
from math import cos, sin, tau, sqrt
from casting import Cast, plus, mul

FINISH={
    'Plinth':(43,(.203,.192,.164),.706,0,0),
    'Slate':(43,(.067,.077,.085),.819,0,0),
    'Lacquer':(44,(.04,.074,.068),.373,0,0),
    'Iron':(44,(.055,.049,.045),.486,0,0),
    'Liner':(44,(.106,.064,.029),.426,0,0),
    'Bronze':(44,(.249,.132,.043),.322,0,0),
    'Polish':(44,(.365,.287,.172),.245,0,0),
    'Blister':(44,(.201,.051,.012),.79,0,0),
    'Carbon':(44,(.018,.016,.013),.679,0,0)
}
for i in range(1,9):
    FINISH['DogNut%02d'%i]=(44,(.204,.114,.078),.336+(i%3)*.058,0,i)

DISTANCES=("Near","Street","Skyline")

def distant():
    s=Cast()
    up=(0,0,1)
    s.turn("Plinth",(0,0,0),up,[(0,51),(13,46)],8)
    s.turn("Lacquer",(0,0,0),up,[(13,44),(22,38),(39,20),(75,19),(90,29)],8)
    s.turn("Bronze",(0,0,0),up,[(90,29),(109,30),(118,7)],8)
    return s.shapes


def casting(lod):
    if lod==2:
        return distant()
    cast=Cast()
    turn,bar,tube=cast.turn,cast.bar,cast.tube
    zero=(0,0,0)
    up=(0,0,1)
    n=12 if lod else 32
    k=6 if lod else 9
    turn('Slate',zero,up,[(0,51),(5,51),(6.5,49.5)],12)
    turn('Plinth',zero,up,[(6.5,48),(11,48),(13,46)],12)
    turn('Iron',zero,up,[(13,44),(17.6,44),(19.2,38)],n)
    for j in range(8):
        a=(j+.15)*tau/8
        x,y=39*cos(a),39*sin(a)
        turn("Blister",(x,y,17.6),up,[(0,4.54),(1.67,4.44)],k,a)
        turn("DogNut%02d"%(j+1),(x,y,19.2),up,[(0,3.49),(3.37,3.49)],6,a+.15)
    turn('Carbon',zero,up,[(18,29.5),(23.6,29.5),(24.8,27)],n)
    # The teeth and heel of each pawl are behind the flange. A rounded
    # pivot pin emerges at the circumference, away from the teeth.
    if not lod:
        for j in range(28):
            a=tau*j/28
            u=(cos(a),sin(a),0)
            v=(-sin(a),cos(a),0)
            def pt(x,y,z):
                return plus(plus(mul(u,x),mul(v,y)),(0,0,z))
            ring=[(28.6,-2.85),(32.9,1.15),(32.9,3.09),(28.6,2.8)]
            cast.sheets('Iron',[[pt(x,y,z) for x,y in ring] for z in (19.1,23.7)])
            if j%4==0:
                bar('Liner',pt(32.4,.2,22.6),pt(24,7,29.1),5.2,4.7)
                tube('Bronze',pt(21,7,28.3),pt(29,7,28.3),2.84,8)
                tube('Polish',pt(28,7,28.3),pt(30,7,28.3),1.63,7)
    else:
        turn('Liner',zero,up,[(19,32),(24,32)],12)
    turn('Lacquer',zero,up,[(24,27),(29,28.53),(33,22.6),(40,17),(62,16),(75,18),(88,24),(90,26.2)],n)
    # Eight raised whelps. A broad interior shadow separates the paint
    # from the parts rubbed clean by the turns of a hawser.
    for j in range(8):
        a=tau*(j+.13)/8
        axis=(cos(a),sin(a),0)
        tangent=(-sin(a),cos(a),0)
        def p(z,r):
            return plus((0,0,z),mul(axis,r))
        rows=[(30,27),(40,17.6),(60,16.9),(75,18.7),(88,24)]
        for i,((z,r),(h,s)) in enumerate(zip(rows,rows[1:])):
            bar('Lacquer',p(z,r),p(h,s),6.64,5,tangent)
            if not lod:
                bar('Polish' if j!=5 else 'Liner',p(z,r+2.52),p(h,s+2.52),4.3,1.24,tangent)
        if not lod:
            for z,r in [(35,26),(81,24)]:
                tube('Bronze',p(z,r-4),p(z,r+1),1.32,7)
    turn('Liner',zero,up,[(87,27.4),(88,30),(91,30),(92,29.6)],n)
    # Return every face of each mortise. Do not place a cylinder or a
    # complete outer facet through the socket.
    radius=28.52
    outer=radius*sqrt(3)/2
    half=radius*.5
    for j in range(6):
        a=tau*j/6
        u=(cos(a),sin(a),0)
        v=(-sin(a),cos(a),0)
        def at(r,y,z):
            return plus(plus(mul(u,r),mul(v,y)),(0,0,z))
        def face(name,r,x1,x2,h1,h2):
            cast.patch(name,[at(r,y,z) for y,z in [(x1,h1),(x2,h1),(x2,h2),(x1,h2)]],[(0,1,2,3)])
        face('Bronze',outer,-half,half,92,96)
        face('Bronze',outer,-half,half,104,108)
        face('Bronze',outer,-half,-4,96,104)
        face('Bronze',outer,4,half,96,104)
        def aperture(depth,span):
            return [at(outer-depth,y,100+z) for y,z in [(-span,-span),(span,-span),(span,span),(-span,span)]]
        cast.sheets('Polish',[aperture(0,4),aperture(.59,3.42)],cap=False)
        cast.sheets('Liner',[aperture(.59,3.42),aperture(11.24,3.42)],cap=False)
        face('Carbon',outer-11.24,-3.42,3.42,96.58,103.42)
    turn('Lacquer',zero,up,[(108,30),(110,30),(113,25.55),(114,19.2)],n)
    turn('Liner',zero,up,[(114,12),(116,11),(117.3,9)],n)
    turn('Polish',zero,up,[(117.3,6),(118,6)],8,.1)
    if not lod:
        for i in range(12):
            a=tau*i/12
            x,y=16*cos(a),16*sin(a)
            turn('Bronze',(x,y,114),up,[(0,1.67),(.62,1.67),(.91,1.31)],6,a)
    return cast.shapes
