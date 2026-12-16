"""Design in cm. The curve exports are smooth under a change of print size."""
import hashlib, math, uuid, json, random
import signwriter as sw
from signwork import Face

PASSES=('Earlier','Block','Key','Paint','Pinstriping')
def register(target,group):
    for layer,f in zip(('Paint','Key','Block'),group):
        target[layer].paths.extend(f.paths)
def margin(g,left,bottom,right,top,amount,w,seed):
    # A batten and a lining brush, with a step inside each corner.
    a,b=amount,w
    p=[(left+a,bottom),(right-a,bottom),(right-a,bottom+b),(right,bottom+b),
       (right,top-b),(right-a,top-b),(right-a,top),(left+a,top),(left+a,top-b),
       (left,top-b),(left,bottom+b),(left+a,bottom+b)]
    s=random.Random(seed)
    for q,r in zip(p,p[1:]+p[:1]):
        dx,dy=r[0]-q[0],r[1]-q[1]
        length=math.hypot(dx,dy)
        count=max(2,round(length*.21))
        knots=[q]
        widths=[w*.87]
        for i in range(1,count):
            t=i/count
            slip=s.uniform(-.135,.135)*w
            knots.append((q[0]+dx*t+dy/length*slip,q[1]+dy*t-dx/length*slip))
            widths.append(w*s.uniform(.86,1.08))
        knots.append(r);widths.append(w*s.uniform(.72,1.03))
        path=[]
        for k in (1,-1):
            a=[(x+dy/length*w*.5*k,y-dx/length*w*.5*k)for (x,y),w in zip(knots,widths)]
            path.extend(a if k==1 else a[::-1])
        g.paths.append((False,path))

def lettering():
    ink={j:Face() for j in PASSES}
    register(ink,sw.write('TEA',family='roman',height=29.1,x=-37.92,y=-14.75,width=74.64,
                        tracking=.086,slant=.013,arch=.68,weight=1.01,outline=.273,
                        shadow=(.993,-1.057),hand=.79,seed=2007))
    prior=sw.write('COCOA',family='egyptian',height=13.57,x=-39.25,y=-8.56,width=78.38,tracking=.107,
                    hand=.66,weight=.89,seed=231)[0]
    ink['Earlier']=prior
    border=ink['Pinstriping']
    margin(border,-49.11,-22.49,49.09,22.62,3.23,.486,3923)
    margin(border,-48.14,-21.53,48.14,21.63,4.13,.158,3976)
    for i in (-1,1):
        x=42.7*i
        border.poly(x-2.91,-.25,x-.88,.59,x,3.63,x+.86,.61,x+2.89,-.23,x+.78,-1.02,x,-3.59,x-.94,-1.02)
        for y in (4.87,-4.93):border.circle(x,y,.323,.353)
    # The detail fence and inscribed word deliberately have separate dies.
    for sign in (1,-1):
        y=18.22*sign
        for shift in (1,-1):
            group=sw.scroll('vine',shift*19.72,y,27.8,2.23,1 if sign==1 else 3)
            border.paths.extend(group[0].paths)
        border.poly(-4.52,y,-.48,y+.44,0,y+1.15,.48,y+.44,4.52,y,.48,y-.44,0,y-1.15,-.48,y-.44)
    return ink

def label():
    return dict(key='GreenLeaf',text='TEA',uuid=str(uuid.uuid5(uuid.NAMESPACE_URL,'orra:shop:tea:joinery:103')),
                seed=55139,weather=.722,handling=.47,smoke=.68,tool=.73,maintenance=.286,wetting=.877,
                faceUp=.0,support=0,ink=1,relettered=True,colours=('164034','83342a','281413','44211a','e7b966','bc8a4a'),
                rangeCm=.295)
def encode(plate,s,marks,extent,out):
    def line(*xs):out.write(' '.join(map(str,xs))+'\n')
    def pts(pp):
        a=list(pp)
        line(len(a),*(v for xy in a for v in xy))
    w,h=plate['size']
    line('SIGN4',uuid.UUID(s['uuid']).hex,*extent,w,h,s['rangeCm'])
    line(*(s[k] for k in ('seed','weather','handling','smoke','tool','maintenance','wetting','faceUp','support','ink')),{'':0,'cast iron':1,'sheet brass':2,'rolled copper':3,'zinc':4}[s.get('letterMetal','')],int(s['relettered']))
    line(*s['colours'])
    import bearing
    bearing.encode(plate,line,pts)
    for k in PASSES:
        line(len(marks[k].paths))
        for hole,curve in marks[k].paths:
            line(int(hole))
            pts(curve)
    line('sealed')
