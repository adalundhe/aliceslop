"""Hand cut pictorial blocks and ornaments. A through cut removes the support;
an engraved line opens only the upper skin to show the underlying lining.
"""
from math import sin,cos,pi,hypot
from signwork import Face

def _stroke(f,pts,w):
    normals=[]
    for (x,y),(a,b) in zip(pts,pts[1:]):
        d=hypot(x-a,y-b)
        normals.append(((y-b)/d,(a-x)/d))
    left=[];right=[]
    for (x,y),(a,b),(u,v) in zip(pts,normals[:1]+normals,normals+normals[-1:]):
        ox=a+u;oy=b+v
        length=hypot(ox,oy)
        if length<1.e-7:raise ValueError('Reversed pull')
        factor=w/max(length*length,length)
        left.append((x+ox*factor,y+oy*factor))
        right.append((x-ox*factor,y-oy*factor))
    f.paths.append((False,left+right[::-1]))
    return f

def _leaf(f,x,y,dx,dy,w):
    h=w/hypot(dx,dy);u=-dy*h;v=dx*h
    f.poly(x,y,x+.24*dx+u,y+.24*dy+v,x+.7*dx+.55*u,y+.7*dy+.55*v,
           x+dx,y+dy,x+.64*dx-.85*u,y+.64*dy-.85*v,x+.21*dx-.72*u,y+.21*dy-.72*v)

def _round(f,x,y,r,thick):
    f.circle(x,y,r).circle(x,y,r-thick,hole=True)

def _rosette(f,x,y,r,count,phase=0):
    f.circle(x,y,r*.45)
    for i in range(count):
        t=i*2*pi/count+phase
        _leaf(f,x,y,r*cos(t),r*sin(t),r*.29)

def emblem(kind,v):
    f=Face();cut=Face()
    a,b,c=v%3,(v//3)%4,(v//12)%5
    if kind=='mortar':
        shoulder=57+a*3
        f.poly(13,53,87,53,80,32,69,21,59,17,70,11,70,6,30,6,30,11,41,17,31,21,20,32)
        f.box(9,51,91,shoulder).rule(41,53,76-b*7,87,14)
        f.circle(76-b*7,87,10)
        cut.box(11,53,89,55).box(29,9,71,11)
        cut.star(49,35,13,5+b,.21*a)
        cut.poly(70,47,76,47,70,31,62,25,67,35)
    elif kind=='key':
        f.box(24,45,93,55).box(35,40,40,60)
        f.box(42,42,45,58)
        if a==0:_round(f,19,50,18,7)
        elif a==1:
            for x,y in ((11,50),(24,63),(24,37)):_round(f,x,y,11,6)
        else:f.poly(1,50,19,73,37,50,19,27).poly(9,50,19,61,29,50,19,39,hole=True)
        for i in range(3+b):f.box(55+i*6,22+((c+2*i)%5)*4,60+i*6,46)
        cut.box(47,51,91,53).box(36,40,37.4,60)
    elif kind=='boot':
        high=73+5*b
        f.poly(12,high,58,high+7,52,56,54,46,68,34,88,30,95,22,90,13,68,10,37,18,
               36,9,13,9,12,22,19,42)
        f.poly(8,high-6,10,high+4,62,high+11,58,high+1)
        cut.rule(12,high-2,59,high+5,2).rule(29,high-6,30,42,1.6)
        _stroke(cut,[(14,19),(31,22),(53,17),(71,15),(90,18)],2.3)
        for i in range(4+b):
            y=44+4.5*i
            cut.circle(42,y,1.55).rule(42,y,55,y+2,1.3)
        cut.star(25,31,5,4+a)
    elif kind=='fish':
        h=14+3*a
        f.poly(3,49,12,59,30,50+h,51,50+h,77,54,94,68+b*3,90,50,97,32-b*3,76,46,
               51,50-h,32,50-h,12,40,5,44,12,47)
        f.poly(28,61,43,72+4*a,69,66,58,56).poly(24,41,32,20,48,36)
        cut.circle(18,52,3).poly(26,62,31,56,32,48,26,39,28,51)
        for i in range(3+c):
            x=35+i*5
            cut.poly(x,58,x+4,52,x,46,x+1.6,52)
        cut.rule(79,50,94,61+b*2,1.8).rule(79,50,95,38-b*2,1.8)
    elif kind=='sheaf':
        for i in range(-2-a,3+a):
            x=50+i*(9-a);y=83-4*abs(i)
            f.rule(50-i*4,12,x,y,2.8)
            for j in range(3+b%2):
                for k in (-1,1):
                    _leaf(f,x-i*j*.7,y-5*j,3.3*k+.6*i,8-j,2.4)
            f.rule(x,y,x+1.5*i,y+12,1.2)
        f.poly(20,9,35,32,65,32,80,9).rule(27,30,72,40,6).rule(26,39,73,30,6)
        cut.rule(24,40,78,29,1.7).star(50,19,6,4+c)
    elif kind=='reel':
        f.box(24,20,76,80).box(14,11,86,23).box(14,77,86,89)
        cut.box(17,81,83,84).box(17,16,83,19)
        for i in range(5+b):cut.rule(23,25+i*42/(4+b),77,33+i*42/(4+b),2+a*.6)
        _stroke(f,[(65,53),(93,27),(91,15),(97,9)],2.8)
    elif kind=='watch':
        f.circle(50,41,38).box(43,77,57,82)
        _round(f,50,89,9,3.7)
        cut.circle(50,41,3.5)
        for j in range(12):
            t=pi*j/6
            cut.rule(50+27*sin(t),41+27*cos(t),50+33*sin(t),41+33*cos(t),3.3 if j%3==0 else 1.5)
        for j,r in ((-2-b,19),(1+a,26)):
            t=pi*j/6
            cut.rule(50,41,50+r*sin(t),41+r*cos(t),3.8)
        if c%2:cut.star(50,25,4.8,6)
    elif kind=='quill':
        f.poly(20,19,29,52,45,73,71,90,90,93,81,73,61,65,77,64,65,53,43,45,55,44,37,35)
        f.rule(14,11,59,61,3.3)
        cut.rule(27,29,84,88,1.9)
        for j in range(2+b):
            cut.rule(34+6*j,45+6*j,32+6*j,69+6*j,2.6)
        f.box(4,5,37,18).box(9,16,32,26).box(6,24,35,29)
        cut.box(10,9,14,15).box(10,24,31,25.5)
    elif kind=='teapot':
        f.circle(53,44,31,22+4*a).box(33,17,71,23)
        f.poly(21,34,11,51,3,65,15,65,25,52,41,49)
        f.circle(81,50,17,17).circle(87,50,6,11,True)
        y=66+3*a
        f.box(28,y-4,78,y).circle(53,y,20,10).circle(53,y+11,5)
        cut.rule(31,y-1,76,y-1,1.5)
        _rosette(cut,52,43,13,4+b,.27*c)
        cut.poly(20,48,23,46,12,62,9,62)
    elif kind=='hat':
        f.circle(50,22,48,11)
        top=64+7*b
        f.poly(21,24,14+3*a,top,22,top+5,75,top+5,86-3*a,top,79,24)
        cut.box(14,30,86,37).poly(26,top-4,33,top-4,32,42,28,44)
        if c%2:_leaf(cut,69,35,7,23,3)
    elif kind=='book':
        f.poly(4,22,4,78,24,82,44,76,50,71,58,78,78,82,96,78,96,22,78,26,60,22,50,15,40,22,23,26)
        cut.rule(50,16,50,76,2.6)
        for x,k in ((11,1),(89,-1)):
            for j in range(4+b):
                y=31+6*j
                _stroke(cut,[(x,y),(x+12*k,y+2),(x+(23+3*a)*k,y-2)],1.8)
        cut.star(27,69,7,4+c)
    elif kind=='candle':
        f.box(37,20,63,69).box(13,13,87,20).box(23,6,77,15)
        f.rule(50,66,50,80,2.2)
        f.poly(50,72,42,78,44,88,53-4*a,97,58,86,58,78)
        cut.rule(42,21,42,56,2.1).box(16,16,85,18)
        for i in range(1+b):
            cut.rule(42+5*i,68,42+5*i,60-3*i,2.1)
        f.star(23,71,6+a).star(78,80,4+c)
    elif kind=='horseshoe':
        f.poly(20,88,36,83,27,56,31,36,40,26,50,24,60,26,69,36,73,56,64,83,80,88,
               91,55,86,29,69,11,50,6,31,11,14,29,9,55)
        f.box(14,82,38,92).box(62,82,86,92)
        for i in range(7+b):
            t=(i/(6+b)-.5)*3.78
            cut.circle(50+32*sin(t),51-35*cos(t),2.8+a*.3,facets=8)
    elif kind=='bell':
        f.poly(7,17,7,23,20,33,24,58,30,73,46,81,54,81,70,73,76,58,80,33,93,23,93,17)
        _round(f,50,87,8,3.4)
        f.circle(50,16,9)
        cut.box(10,21,90,24).poly(29,36,34,60,42,71,38,50,36,36)
        for i in range(3+b):cut.star(40+6*i,31,2+a*.4)
    elif kind=='anchor':
        f.rule(50,18,50,73,10).box(19,58,81,65)
        _round(f,50,83,13,5)
        f.poly(49,5,12,33,4,28,6,52,28,43,20,39,48,20,52,20,80,39,72,43,94,52,96,28,88,33)
        cut.rule(49,24,49,55,2.2)
        for i in range(2+b):cut.rule(43,30+5*i,56,34+5*i,1.8+a*.3)
    elif kind=='scissors':
        for k in (-1,1):
            _round(f,50+22*k,21,15,5)
            f.rule(50+14*k,30,50-3*k,54,6)
            f.poly(50,50,50-29*k,92,50-17*k,64,50-4*k,47)
        f.circle(50,50,7);cut.circle(50,50,2+a*.6)
        for k in (-1,1):cut.rule(50+8*k,60,50+22*k,79,1.25)
        if b%2:f.star(50,83,4+c)
    elif kind=='spectacles':
        for x,k in ((25,-1),(75,1)):
            f.circle(x,47,23,17+2*a).circle(x,47,18,12+2*a,True)
            f.rule(x+19*k,55,x+22*k,76+b,3)
            cut.rule(x-7,60+2*a,x+8,60+2*a,1.4)
        f.rule(44,52,50,58,4).rule(50,58,56,52,4)
    elif kind=='rose':
        _rosette(f,50,63,32,5+b,pi*a/7)
        f.rule(50,56,46,6,3.6)
        _leaf(f,47,18,35,16,9);_leaf(f,48,29,-34,9,8)
        cut.circle(50,63,6)
        for i in range(5+b):
            t=pi*a/7+2*pi*i/(5+b)
            cut.rule(50+9*cos(t),63+9*sin(t),50+19*cos(t),63+19*sin(t),2.5)
        cut.rule(48,18,75,30,1.3)
    elif kind=='bottle':
        d=18+a*3
        f.poly(50-d,7,50+d,7,50+d,52,58,66,58,90,42,90,42,66,50-d,52)
        f.box(39,86,61,94)
        cut.rule(54,68,54,84,2.2).box(51-d,17,49+d,20).box(51-d,45,49+d,48)
        cut.star(50,33,9,4+b,.25*c)
    elif kind=='wheel':
        for i in range(6+2*a):
            t=2*pi*i/(6+2*a)
            f.rule(50,50,50+44*cos(t),50+44*sin(t),4+b*.5)
        # A ring and hub share the same continuous metal.
        f.circle(50,50,46)
        for i in range(6+2*a):
            t=2*pi*i/(6+2*a)
            points=[]
            for r,start,delta in ((38,.1,2*pi/(6+2*a)-.2),(11,2*pi/(6+2*a)-.22,-2*pi/(6+2*a)+.44)):
                for j in range(6):
                    p=t+start+delta*j/5;points.append((50+r*cos(p),50+r*sin(p)))
            f.paths.append((True,points))
        cut.circle(50,50,5+a)
        for i in range(6+2*a):
            t=2*pi*i/(6+2*a)
            cut.circle(50+42*cos(t),50+42*sin(t),1.5+b*.3)
    elif kind=='hammer':
        f.rule(18,8,69,77,10+a)
        f.poly(33,79,40,90,55,83,77,65,92,61,83,43,75,54,51,70)
        cut.rule(19,12,51,55,2).circle(62,70,3)
        for j in range(2+b):cut.rule(12+3*j,13+4*j,23+3*j,5+4*j,1.6)
        f.star(24,76,5+c)
    elif kind=='loaf':
        f.poly(5,40,7,55,20,68,41,75,65,72,83,65,94,52,95,40,89,31,69,27,33,26,13,31)
        for i in range(3+a):
            x=13+58*i/(2+a)
            cut.poly(x,40,x+4,54,x+14,67+b,x+12,55)
        cut.rule(23,33,72,33,1.8)
    elif kind=='pearl':
        f.poly(6,49,15,63,24,68,32,78,43,76,50,84,57,76,68,78,76,68,85,63,94,49,
               86,42,58,18,42,18,14,42)
        for i in range(5+b):
            t=(i/(4+b)-.5)*1.86
            cut.rule(50+16*sin(t),23+16*cos(t),50+51*sin(t),23+51*cos(t),1.8)
        cut.circle(50,41,11+a)
    elif kind=='urn':
        f.poly(25,72,75,72,73,49,60,28,55,24,67,15,67,9,33,9,33,15,45,24,40,28,27,49)
        f.box(19,71,81,77).circle(50,76,25,9).circle(50,88,5)
        for i in range(5+b):cut.rule(34+32*i/(4+b),62,43+14*i/(4+b),32,1.7)
        cut.box(19,73,81,75).star(50,20,3+a)
    elif kind=='crown':
        f.poly(10,68,28,52,32,77,44,57,50,88,56,57,68,77,72,52,90,68,79,27,21,27)
        f.box(17,17,83,29)
        cut.box(18,24,82,26)
        for x,y in ((10,68),(32,77),(50,88),(68,77),(90,68)):f.circle(x,y,4+a*.7)
        for i in range(3+b):cut.star(30+40*i/(2+b),39,5,4+c)
    elif kind=='camera':
        # Bellows, brass objective, stand and dark slide. No modern flash.
        f.box(14,45,25,85).box(10,38,77,46).box(65,42,72,83)
        f.poly(22,46,22,80,66,73,66,52)
        f.box(71,54,91,69).box(89,51,96,72)
        f.rule(43,40,19,5,4).rule(43,40,46,8,4).rule(43,40,71,5,4)
        for i in range(5+b):
            x=29+32*i/(4+b)
            cut.rule(x,46+5*i/(4+b),x+3,79-6*i/(4+b),2.5)
        cut.box(80,54,82+a,69).box(15,48,18,82)
    elif kind=='scales':
        f.box(28,6,72,13).box(37,12,63,19).box(47,16,53,87).star(50,88,8,4+a)
        f.circle(50,71,8);cut.circle(50,71,3)
        for k in (-1,1):
            x=50+k*31;y=70+k*(b-1)*3
            f.rule(50,71,x,y,5)
            f.rule(x,y,x-15,y-32,2).rule(x,y,x+15,y-32,2)
            f.poly(x-18,y-32,x-10,y-42,x+9,y-42,x+18,y-32)
            cut.rule(x-14,y-35,x+14,y-35,1.5)
    elif kind=='brush':
        f.poly(17,6,10,10,37,50,52,64,66,48,48,35)
        f.poly(49,61,70,91,76,84,89,76,63,46)
        f.rule(43,54,59,40,7)
        cut.circle(19,15,2).rule(45,56,61,42,2)
        for i in range(3+b):
            x=54+14*i/(2+b)
            cut.rule(x,61-2*i,x+18,87-2*i,1.2)
    elif kind=='star':
        f.star(50,50,46,5+b,pi*a/9)
        cut.star(50,50,21,5+b,pi*a/9)
        for i in range(5+b):
            t=i*2*pi/(5+b)+pi*a/9
            f.circle(50+43*sin(t),50+43*cos(t),2+c*.45)
    elif kind=='carriage':
        f.poly(8,47,16,53,11,77,61,77,58,52,78,48,82,57,90,57,87,36,66,34,17,34)
        f.box(6,75,67,81).rule(83,42,98,39,3)
        f.box(19,55,34,71,True).box(39,55,54,71,True)
        for x,y,r in ((22,27,18),(75,23,14)):
            f.circle(x,y,r)
            for i in range(6+a):
                t=2*pi*i/(6+a)
                cut.rule(x+.18*r*cos(t),y+.18*r*sin(t),x+.83*r*cos(t),y+.83*r*sin(t),2.)
        cut.box(30,40,47,42+b)
    elif kind=='shell':
        f.poly(45,9,20,14,6,33,4,51,14,72,34,83,58,82,75,71,85,55,94,51,84,38,69,34,52,21)
        pts=[]
        for i in range(28):
            t=i*.32;r=30-i*.93
            pts.append((41+r*cos(t),47+r*sin(t)))
        _stroke(cut,pts,2.45+a*.6)
        for i in range(3+b):cut.rule(65+i*4,38+i*2,71+i*3,41+i*3,1.3)
    elif kind=='lyre':
        f.poly(28,12,21,27,16,50,26,73,15,84,12,90,23,88,34,76,31,56,35,36,
               44,28,56,28,65,36,69,56,66,76,77,88,88,90,85,84,74,73,84,50,79,27,72,12)
        f.box(26,5,74,15).box(26,65,74,71)
        for i in range(4+b):f.rule(36+28*i/(3+b),66,40+20*i/(3+b),22,2)
        cut.box(23,8,76,10).star(50,20,6,4+a)
    elif kind=='spool':
        # Horizontal spindle with two flanges and wrapped thread.
        f.box(3,43,97,57).box(20,31,80,69).box(12,20,23,80).box(77,20,88,80)
        cut.box(15,25,18,75).box(82,25,85,75)
        for i in range(6+b):cut.rule(23+47*i/(5+b),32,30+47*i/(5+b),68,2+a*.4)
        _stroke(f,[(54,35),(68,17),(79,13),(88,17)],2)
    elif kind=='saw':
        f.poly(6,65,71,73,71,39,7,46)
        f.poly(64,74,88,78,96,64,88,27,73,27,77,40,62,42)
        f.poly(73,63,82,67,87,60,83,46,74,49,hole=True)
        for i in range(8+b):
            x=7+60*i/(8+b)
            f.poly(x,48,x+2,37-i*.62,x+8,47)
        cut.rule(9,61,63,67,1.8).circle(67,55,2+a*.4)
    elif kind=='rope':
        # Open coil, nested turns and the descending bitter end.
        turns=2+(b%2);pts=[]
        for i in range(24*turns+1):
            t=-i*pi/12;r=40-i*31/(24*turns)
            pts.append((44+r*cos(t),51+r*sin(t)))
        for (x,y),(u,h) in zip(pts[::3],pts[1::3]):
            cut.rule(x+(h-y)*.18,y-(u-x)*.18,u-(h-y)*.18,h+(u-x)*.18,1.2)
        _stroke(f,pts,6+a)
        _stroke(f,[(83,51),(91,30),(88,7)],6+a)
    elif kind=='cow':
        f.poly(20,65,41,68,69,65,82,71,95,62,92,48,84,48,72,55,69,38,71,17,65,17,58,39,
               34,38,28,16,22,16,21,41,14,52)
        f.poly(22,45,16,16,10,16,15,54).poly(61,45,53,16,48,16,51,42)
        f.rule(16,58,5,39,2.8).circle(5,37,3)
        for x,k in ((82,-1),(92,1)):f.poly(x-4,66,x+5*k,83,x+4,65)
        cut.circle(85,61,2.1).rule(86,51,96,54,1.6)
        for i in range(2+a):cut.circle(28+11*i,56-(i%2)*7,5,8,facets=7)
    else:raise ValueError('Unknown trade mark '+kind)
    return f,cut


def scroll(kind,v):
    f=Face();cut=Face()
    n=3+v%4
    if kind=='vine':
        p=[(3+94*i/42,50+9*sin(2*pi*i/42))for i in range(43)]
        _stroke(f,p,3.5)
        for i in range(2*n):
            x=11+76*i/(2*n-1);y=50+9*sin(2*pi*(x-3)/94)
            d=1 if i%2 else -1
            _leaf(f,x,y,10,d*22,5.5)
            cut.rule(x,y,x+7,y+d*15,1.1)
            f.circle(x-2,y+d*8,2.)
    elif kind=='fan':
        f.rule(6,26,94,26,5).circle(50,27,8)
        for k in range(-n,n+1):
            t=k*pi/(2*n+1);u,h=38*sin(t),50*cos(t)
            _leaf(f,50,28,u,h,4.8)
            cut.rule(50+u*.24,28+h*.24,50+u*.8,28+h*.8,1.3)
        cut.circle(50,28,4)
    elif kind=='volute':
        for d in (-1,1):
            points=[]
            for k in range(25):
                t=.29*k;r=21-k*.7
                points.append((50+d*(22-r*cos(t)),50+r*sin(t)))
            _stroke(f,points,4.2)
            x,y=points[-1];f.circle(x,y,4.5);cut.circle(x,y,1.7)
        f.star(50,50,9,n+1)
    elif kind=='ribbon':
        f.poly(3,30,18,34,14,56,16,73,82,73,85,55,80,34,97,30,90,42,97,53,76,61,72,45,
               28,45,24,61,3,53,10,42)
        cut.poly(16,54,25,59,27,45,20,40).poly(82,54,74,59,73,45,80,40)
        for i in range(n):cut.star(34+32*i/(n-1),61,5.5)
    elif kind=='chain':
        n+=2
        for i in range(n):
            x=(i+.5)*100/n
            f.circle(x,50,54/n,7+(i%2)*5)
            f.circle(x,50,35/n,4+(i%2)*4,True)
            cut.rule(x-10/n,56+5*(i%2),x+16/n,56+5*(i%2),1.6)
    elif kind=='wings':
        f.star(50,50,11,n+1)
        for d in (-1,1):
            for i in range(n):
                _leaf(f,50+d*6,48,d*(40-3*i),25-i*47/(n-1),5)
            cut.rule(50+d*6,48,50+d*23,56,1.75)
        cut.circle(50,50,3.)
    else:raise ValueError('Unknown scroll '+kind)
    return f,cut

def draw(mode,kind,x,y,width,height,variant):
    if min(width,height)<=0:raise ValueError('Dimensions')
    variant=int(variant)
    body,cut=(emblem if mode=='emblem' else scroll)(kind,variant)
    px,py=zip(*(p for hole,poly in body.paths if not hole for p in poly))
    u,v=min(px),min(py);w,h=max(px)-u,max(py)-v
    # Project a different block orientation or a different lay into its
    # reserved rectangle, including the small print shade in that extent.
    k=-1 if variant//60%2 else 1
    dx=width*(.015+.004*(variant%4))
    dy=height*(.018+.004*(variant%3))
    sx=k*(width-dx)/w;sy=(height-dy)/h
    tx=x-width*.5-sx*(u if k==1 else u+w)
    ty=y-height*.5-sy*v+dy
    def layer(dx,dy):
        return Face().mount(body,tx+dx,ty+dy,sx,sy)
    ink=layer(0,0);lining=layer(0,0);shadow=layer(dx,-dy)
    for _,p in cut.paths:
        ink.paths.append((True,[(tx+sx*min(u+w,max(u,a)),ty+sy*min(v+h,max(v,b))) for a,b in p]))
    return ink,lining,shadow

