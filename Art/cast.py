"""Saint Orra cast. Blender --background --factory-startup --python Art/cast.py

One solid mesh per rigid animation channel. +X is forward, +Y is left.
Forms are generated in metres in rest pose.
"""
import bpy
from math import pi, tau, cos, sin, sqrt
from mathutils import Vector as V, Euler
from pathlib import Path
import sys

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
import orra_anatomy as anatomy
sides = (-1, 1)
witness = None
ink='161625'; blue='27334B'; navy='162037'; bruise='40384C'; black='110F18'
wool='37435B'; wet='465068'; cream='EDD7AC'; white='F6EBD6'; gold='E4AE5D'
brass='B5783F'; old='70432C'; leather='492B32'; tan='855043'; boot='251D2B'
wine='79172D'; red='AC243B'; plum='501C31'; ruby='D23A43'; violet='725582'
copper='C47746'; silver='9DA7B4'; steel='58667B'; teal='367A79'; jade='57C8B7'
amber='FFCB74'; flame='FFE8AD'; paper='EDDAAE'; ochre='C49458'; rose='DA808B'
skin='DBA082'; shadow='A15E52'; hair='4E2423'; lock='7F3628'; pink='EDB8B7'
palette={}
def paint(code):
    if code not in palette:
        def linear(c):
            c /= 255
            return c / 12.92 if c < 0.04045 else ((c+0.055)/1.055)**2.4
        rgba=[linear(c) for c in bytes.fromhex(code)]+[1.]
        light=code in (flame,amber,jade)
        mat=bpy.data.materials.new(('Lit ' if light else 'Dye ')+code)
        mat.diffuse_color=rgba
        mat.use_nodes=True
        node=mat.node_tree.nodes.get('Principled BSDF')
        node.inputs['Base Color'].default_value=rgba
        if code in (brass,gold,silver,copper,steel,old):
            node.inputs['Metallic'].default_value=.67
            node.inputs['Roughness'].default_value=.32
        if light:
            node.inputs['Emission Color'].default_value=rgba
            node.inputs['Emission Strength'].default_value=1.3
        palette[code]=mat
    return palette[code]

import nell_surfaces
active_tag=0
def finish(label):
    global active_tag
    active_tag=nell_surfaces.tag(label)

class Form:
    def __init__(self):
        self.flow={}; self.finishes=[]; self.v=[]; self.f=[]; self.codes=[]; self.smooth=[]
    def face(self,indices,c,smooth=True):
        self.finishes.append(active_tag)
        self.f.append(indices)
        self.codes.append(c)
        self.smooth.append(smooth)
    def row(self,points):
        start=len(self.v)
        self.v.extend(V(p) for p in points)
        return list(range(start,len(self.v)))
    def link(self,a,b,c,closed=True,smooth=True):
        for j in range(len(a) if closed else len(a)-1):
            k=(j+1)%len(a)
            self.face((a[j],a[k],b[k],b[j]),c(j) if callable(c) else c,smooth)

def part(key):
    global g
    if key not in parts: parts[key]=Form()
    g=parts[key]

def shell(rows,c,closed=True,caps=True,smooth=True):
    prev=None
    for i,row in enumerate(rows):
        b=g.row(row)
        if active_tag&255==10:
            # Sweep UVs along the strand instead of projecting through curls.
            for j,index in enumerate(b):
                g.flow[index]=(j/len(b),.007*i,0.)
        if prev is not None:
            col=c[(i-1)%len(c)] if isinstance(c,list) else c
            g.link(prev,b,col,closed,smooth)
        else: a=b
        prev=b
    if caps:
        col=c[0] if isinstance(c,list) else c
        if callable(col): col=col(0)
        g.face(a[::-1],col,False)
        g.face(b,col,False)

def bell(c,profile,n=16,x=0,y=0,folds=0,depth=0,wave=0,tilt=0,smooth=True):
    # Keep fabric edge colours on the original intervals. Interpolate
    # the radii separately from z so narrow hems cannot double back.
    if witness and len(profile)>2 and smooth and n>=12 and max(v[1] for v in profile)>.12:
        from nell import curve
        steps=3
        keys=[V((p[1],p[2],p[3] if len(p)>3 else 0)) for p in profile]
        fine=[]
        for i,(a,b) in enumerate(zip(profile,profile[1:])):
            for j in range(steps):
                u=j/steps
                fine.append((a[0]+(b[0]-a[0])*u,*curve(keys,(i+u)/(len(keys)-1))))
        profile=fine+[profile[-1]]
        if isinstance(c,list): c=[v for v in c for j in range(steps)]
        n=max(n+4,28,folds*6)
    # Lower to upper profile, with optional bias-cut hem and pleated cloth.
    rows=[]
    for i,(z,l,w,*bias) in enumerate(profile):
        t=1-i/(len(profile)-1)
        row=[]
        for j in range(n):
            a=tau*j/n
            r=1+depth*cos(folds*a)*(.12+.88*t)
            row.append((x+(bias[0] if bias else 0)+l*r*cos(a),y+w*r*sin(a),
                        z+t*(wave*sin((folds or 5)*a+.8)+tilt*cos(a))))
        rows.append(row)
    shell(rows,c,smooth=smooth)

def ball(c,center,r,n=10,m=6,rot=None):
    if isinstance(r,(float,int)): r=(r,r,r)
    if witness and max(r)>.112:
        n=max(n,16 if max(r)<.22 else 26)
        m=max(m,10 if max(r)<.22 else 15)
    q=Euler(rot).to_matrix() if rot else None
    def point(x,y,z):
        p=V((x*r[0],y*r[1],z*r[2]))
        return V(center)+(q@p if q else p)
    bottom=g.row([point(0,0,-1)])[0]
    top=g.row([point(0,0,1)])[0]
    for i in range(1,m):
        b=pi*i/m-pi/2
        row=g.row(point(cos(tau*j/n)*cos(b),sin(tau*j/n)*cos(b),sin(b)) for j in range(n))
        if i==1:
            for j in range(n): g.face((bottom,row[j],row[j-1]),c)
        else: g.link(prev,row,c)
        prev=row
    for j in range(n): g.face((top,row[j-1],row[j]),c)

def block(c,p,size,rot=(0,0,0)):
    q=Euler(rot).to_matrix()
    x,y,z=[d*.5 for d in size]
    shell([[V(p)+q@V((i*x,j*y,k*z)) for i,j in [(1,1),(-1,1),(-1,-1),(1,-1)]] for k in sides],c,smooth=False)

def tube(c,points,r,n=7,smooth=True):
    pts=list(map(V,points))
    if witness and 2<len(pts)<=6 and smooth and isinstance(r,(list,tuple)) and max(r)>=.026:
        from nell import curve
        count=(3 if max(r)>.102 else 2)*(len(pts)-1)
        pts=[curve(pts,i/count) for i in range(count+1)]
        r=[max(.0002,curve(r,i/count)) for i in range(count+1)]
        n=max(n,16 if max(r)>.1 else 9)
    rows=[]; u=None
    for i,p in enumerate(pts):
        d=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
        u=d.orthogonal().normalized() if u is None else (u-d*u.dot(d)).normalized()
        if u.length<.1: u=d.orthogonal().normalized()
        v=d.cross(u)
        radius=r[i] if isinstance(r,(tuple,list)) else r
        rows.append([p+radius*(cos(tau*j/n)*u+sin(tau*j/n)*v) for j in range(n)])
    shell(rows,c,smooth=smooth)

def rod(c,a,b,r,n=8): tube(c,[a,b],r,n)
def hoop(c,p,x,y,r,axis='Z',n=20,t=5):
    pts=[]
    for j in range(n+1):
        u=x*cos(tau*j/n); v=y*sin(tau*j/n)
        pts.append(V(p)+V({'X':(0,u,v),'Y':(u,0,v),'Z':(u,v,0)}[axis]))
    tube(c,pts,r,t)
def panel(c,points,thickness=(.003,0,0)):
    pts=[V(p) for p in points]
    delta=V(thickness)
    if (pts[1]-pts[0]).cross(pts[2]-pts[0]).dot(delta)<0: pts.reverse()
    shell([pts,[p+delta for p in pts]],c,smooth=False)
def studs(c,a,b,count,r=.007):
    for i in range(count): ball(c,V(a).lerp(V(b),i/max(1,count-1)),r,6,4)
def gem(c,x,y,z,r,side=1):
    ball(brass,(x,y,z),(.32*r,r,1.18*r),10,5)
    ball(c,(x+.23*r*side,y,z),(.23*r,.69*r,.85*r),9,5)
def armkey(name,s): return name+('L' if s==1 else 'R')

def glove(p,s,c=boot,q=1.,reach=.0):
    x,y,z=p
    ball(c,p,(.044*q,.034*q,.064*q),10,6)
    for i in range(4):
        u=x+(.025-.016*i)*q
        l=(.056-.006*abs(i-1))*q
        tube(c,[(u,y,z-.023*q),(u+reach*q,y-s*.009*q,z-l),
             (u+reach*q+.003*q,y-s*.019*q,z-l-.021*q)],
             [.011*q,.01*q,.006*q],6)
    rod(c,(x+.022*q,y,z+.008*q),(x+.038*q,y-.026*s*q,z-.034*q),(.019*q,.012*q))

def legs(kind,s):
    part(armkey('leg',s))
    lace=kind=='paper'
    skirt=kind in ('nell','paper')
    y=(.094 if skirt else .107)*s
    trim=ochre if lace else brass if skirt else wet
    hose=paper if lace else bruise if skirt else ink
    bell(hose,[(.195,.05,.041),(.36,.069,.056,-.012),(.48,.059,.053,.014),
        (.55,.071,.061,.011),(.79,.101,.085),(.925,.092,.081)],14,y=y)
    bootc=ochre if lace else boot
    block(black,(-.025,y,.036),(.095,.091,.072))
    bell([black,leather,bootc,bootc,bootc],[(.015,.126,.048,.085),(.033,.132,.055,.085),
         (.049,.13,.055,.085),(.092,.126,.056,.074),(.121,.09,.05,.022),
         (.151,.053,.043)],16,y=y)
    bell([bootc,leather,bootc,bootc,leather,trim],
         [(.083,.078,.056),(.134,.06,.052),(.149,.064,.052),(.195,.058,.05),
          (.387,.082,.068,-.012),(.427,.079,.068),(.434,.078,.069)],14,y=y)
    tube(trim,[(.04,y+s*.041,.133),(.028,y+s*.045,.2),(.026,y+s*.06,.393)],.004,5)
    for i in range(4):
        ball(trim,(.042,y+.041*s+i*.004*s,.173+.053*i),.008,7,4)
    hoop(trim,(.047,y+s*.056,.366),.023,.019,.005,'Y',10,4)
    if skirt:
        hoop(trim,(.011,y,.515),.07,.06,.006)
        rod(wine if not lace else cream,(.01,y,.521),(.01,y,.552),.072,12)

def gown(kind):
    part('skirt')
    pap=kind=='paper'
    for i in range(3):
        r=.323-.027*i
        z=.49+.079*i
        col=[blue,plum,wine][i] if not pap else [ochre,cream,paper][i]
        edge=[brass,red,ruby][i] if not pap else [old,ink,ochre][i]
        bell([edge,col,col,col],[(z,r,r*1.04,-.075),(z+.033,r*.97,r,-.073),
             (z+.124,r*.87,r*.94,-.052),(.895,.185,.225,-.025),
             (1.036,.122,.153)],48,folds=12,depth=.086,wave=.028,tilt=.115,
             smooth=not pap)
    if pap:
        for i in range(16):
            a=tau*i/16
            base=V((-.061+.26*cos(a),.272*sin(a),.664+.11*cos(a)))
            edge=V((-.052*sin(a),.052*cos(a),.013*cos(a)))
            apex=V((.126*cos(a),.157*sin(a),1.014))
            panel([white,paper,cream][i%3],[base-edge,base+edge,apex],(.004*cos(a),.004*sin(a),0))
            for j in range(4):
                center=base.lerp(apex,.13+j*.053)+V((.006*cos(a),.006*sin(a),0))
                rod(ink,center-.48*edge,center+(.5-.08*j)*edge,.0017,4)
        return
    # Split riding coat, red facing, heavy embroidered tails and a looped sash.
    for s in sides:
        a=(-.142,s*.013,1.004); b=(-.145,s*.146,.911)
        c=(-.31,s*.196,.638); d=(-.392,s*.154,.433); e=(-.427,s*.042,.532)
        panel(blue,[a,b,c,d,e],(-.015,0,0))
        tube(brass,[(-.164,s*.014,1.),(-.442,s*.046,.537),(-.409,s*.148,.453),(-.346,s*.183,.625)],.006,5)
        tube(red,[(-.151,s*.018,1.01),(-.202,s*.105,.988),(-.217,s*.156,1.035),
                  (-.164,s*.123,1.08),(-.15,s*.025,1.033)],[.021,.034,.023,.028,.016],9)
        tube(plum,[(-.154,.018*s,1.013),(-.242,.043*s,.859),(-.34,.084*s,.707),(-.414,.107*s,.552)],
             [.022,.027,.018,.002],6)
    gem(jade,-.18,0,1.024,.037,-1)

def upper(kind):
    part('body')
    pap=kind=='paper'; heroine=kind=='nell'; man=not (pap or heroine)
    c={'nell':blue,'paper':paper,'watch':navy,'vesper':ink}[kind]
    edge=brass if heroine else ochre if pap else steel
    if man:
        bell([boot,c,c,c,c,c,c],[(.722,.174,.206),(.743,.182,.205),(.93,.14,.17),
            (1.036,.124,.155),(1.197,.144,.195),(1.326,.152,.216),
            (1.392,.116,.201),(1.439,.076,.106)],20)
        for s in sides:
            panel(c,[(-.091,s*.018,1.11),(-.09,s*.159,.894),(-.156,s*.184,.568),
                     (-.243,s*.044,.372),(-.186,s*.01,.723)],(-.02,0,0))
            tube(edge,[(-.137,s*.098,1.337),(-.13,s*.074,1.086),(-.159,s*.131,.863)],.006,5)
    else:
        bell([c,c,c,c,c,c,c],[(.886,.152,.206),(.963,.134,.175),(1.055,.106,.123),
            (1.17,.119,.142),(1.258,.143,.173,.016),(1.331,.132,.177,.008),
            (1.374,.099,.173),(1.425,.068,.095)],20)
        for s in sides:
            tube(edge,[(-.122,.055*s,.969),(-.104,.041*s,1.068),(-.109,.082*s,1.244),
                       (-.116,.048*s,1.328)],.0045,5)
        bell([edge,leather if heroine else ochre,edge],[(.992,.135,.158),(.999,.132,.157),
             (1.042,.117,.143),(1.049,.116,.144)],20)
    panel(white if not pap else cream,[(.153,0,1.124),(.115,-.109,1.382),(.104,0,1.437),(.115,.109,1.382)])
    for s in sides:
        col=black if man else ochre if pap else navy
        panel(col,[(.153,s*.009,1.13),(.155,s*.132,1.303),(.141,.095*s,1.31),
                   (.131,s*.137,1.351),(.103,s*.063,1.416)],(.013,0,0))
        tube(edge,[(.17,s*.01,1.125),(.168,.127*s,1.306),(.15,.099*s,1.31),
                   (.144,.137*s,1.353)],.004,5)
        for j in range(4):
            ball(edge,((.146 if man else .127)+.012*j,.039*s,1.067+.053*j),.008,8,5)
    rod(skin if not pap else cream,(.006,0,1.367),(.012,0,1.531),.058,14)
    bell([edge,white if man else cream,edge],[(1.382,.083,.096),(1.398,.085,.091),
         (1.457,.077,.079),(1.464,.077,.08)],18)
    gem(red if man else jade,.131,0,1.379,.027)
    if heroine:
        bell([brass,wine,red,wine],[(1.224,.169,.266),(1.244,.176,.268),
             (1.358,.148,.258),(1.416,.116,.178),(1.45,.09,.104)],
             40,folds=10,depth=.044,tilt=.064,wave=.013)
        for s in sides:
            tube(gold,[(-.12,0,1.415),(-.151,s*.081,1.37),(-.169,.064*s,1.323),
                  (-.182,s*.018,1.297),(-.162,0,1.362)],.005,6)
            tube(gold,[(-.18,.014*s,1.29),(-.183,.048*s,1.265),(-.188,0,1.218)],.004,5)
        gem(jade,-.18,0,1.32,.023,-1)
    if pap:
        bell([ochre,paper,cream],[(1.365,.128,.133),(1.38,.134,.141),(1.457,.129,.142),
             (1.559,.165,.166,-.046)],32,folds=16,depth=.11,smooth=False)

def human_arm(kind,s):
    part(armkey('arm',s))
    hero=kind=='nell'; pap=kind=='paper'; man=not (hero or pap)
    c={'nell':blue,'watch':navy,'vesper':ink,'paper':paper}[kind]
    edge=ochre if pap else brass if hero else silver if kind=='watch' else bruise
    y=.215 if not man else .237
    elbow=(-.032,s*(y+.063),1.052)
    wrist=(.109,s*(y+.086),.856)
    if kind=='vesper':
        elbow=(-.012,s*.301,1.08)
        wrist=(.24,s*.34,1.055 if s<0 else 1.225)
    if pap:
        anatomy.sleeve(sys.modules[__name__],paper,s,(0,y*s,1.36),elbow,wrist,.065)
        bell([ochre,paper,paper,cream],[(1.157,.074,.071),(1.181,.079,.074),
            (1.269,.101,.092),(1.363,.091,.087),(1.403,.029,.036)],34,
            y=s*(y+.028),folds=8,depth=.054,smooth=True)
        glove(V(wrist)+V((.022,0,-.043)),s,cream)
        return
    if kind=='watch':
        anatomy.sleeve(sys.modules[__name__],c,s,(0,s*y,1.36),elbow,wrist,.078)
        anatomy.curled_hand(sys.modules[__name__],.129,s*.322,.811,s,.25,boot)
        return
    tube(c,[(0,y*s,1.36),(.004,s*(y+.021),1.271),(-.005,s*(y+.048),1.176),
            elbow],[.067,.083,.065,.058],12)
    ball(c,(0,s*y,1.327),(.09,.083,.078))
    if not man:
        bell([edge,c,c,c],[(1.167,.081,.073),(1.189,.079,.072),(1.285,.105,.093),
             (1.354,.099,.084),(1.389,.056,.066)],24,y=s*(y+.039),folds=8,
             depth=.088,smooth=not pap)
    else:
        block(black,(0,y*s,1.393),(.146,.065,.026))
        ball(edge,(.044,y*s,1.411),.011)
    ball(c,elbow,.062)
    tube(c,[elbow,V(elbow).lerp(V(wrist),.46),wrist],[.062,.064,.05],12)
    for a,b,r,clr in ((.64,.83,.067,leather if hero else c),(.65,.69,.068,edge),
                      (.83,.882,.066,edge),(.888,1.,.056,cream)):
        rod(clr,V(elbow).lerp(V(wrist),a),V(elbow).lerp(V(wrist),b),r,12)
    if kind=='vesper':
        hand=V(wrist)+V((.046,0,.009))
        ball(boot,hand,(.075,.034,.056))
        for i in range(4):
            p=hand+V((.043,0,.041-i*.024))
            tube(black,[p,p+V((.054-i*.006,.005*s,.024-i*.01)),
                 p+V((.094-i*.01,-.012*s,.004-i*.012)),p+V((.101-i*.009,-.023*s,-.029-i*.012))],
                 [.015,.013,.012,.007],7)
        rod(black,hand+V((.005,-.01*s,.032)),hand+V((.069,-.044*s,.063)),(.021,.012))
        return
    glove(V(wrist)+V((.022,0,-.043)),s,cream if pap else boot)
    if hero and s>0:
        p=(.103,.401,.905)
        ball(navy,p,(.199,.061,.199),24,10)
        for radius in [.193,.173,.087]:
            hoop(gold if radius>.19 else brass,(.103,.426 if radius>.15 else .461,.905),
                 radius,radius,.009,'Y',28)
        for i in range(12):
            a=i*tau/12
            d=V((cos(a),0,sin(a)))
            ball(gold,V(p)+d*.18+V((0,.04,0)),.007,6,4)
            if i%3==0: rod(brass,V(p)+d*.077+V((0,.06,0)),V(p)+d*.16+V((0,.033,0)),(.016,.004))
        ball(brass,(.103,.461,.905),(.081,.041,.081))
        ball(jade,(.103,.496,.905),(.028,.009,.028))
    if hero and s<0:
        rod(old,(.065,-.373,.929),(.065,-.423,.929),.109,24)
        for r,y0 in ((.104,-.428),(.084,-.432),(.039,-.436)):
            hoop(gold,(.065,y0,.929),r,r,.007,'Y',26)
        for i in range(8):
            d=V((cos(tau*i/8),0,sin(tau*i/8)))
            rod(brass,(.065,-.43,.929),V((.065,-.43,.929))+d*.082,.008,6)
        ball(jade,(.065,-.441,.929),(.028,.019,.028))
        tube(gold,[(.14,-.4,.954),(.21,-.4,.967),(.222,-.4,.928),
                   (.194,-.4,.913)],[.017,.014,.011,.001],7)

def face(kind):
    part('head')
    pap=kind=='paper'; girl=kind=='nell'
    c=cream if pap else skin if girl else 'BC998D'
    bell(c,[(1.437,.026,.031,.065),(1.454,.058,.058,.036),(1.497,.078,.073,.023),
       (1.535,.091,.092,.017),(1.569,.106,.096,.009),(1.598,.108,.094,.004),
       (1.665,.109,.098,-.002),(1.705,.083,.084,-.006),(1.724,.043,.052,-.012)],24)
    tube(c,[(.105,0,1.594),(.123,0,1.54),(.108,0,1.526)],[.006,.015,.014],10)
    for s in sides:
        ball(c,(0,s*.094,1.534),(.021,.013,.03))
        ball(black if pap else leather if girl else '58393E',(.105,.043*s,1.562),
             (.008,.031,.021 if not girl else .015),12,6,(.2*s,0,.44*s))
        if pap:
            tube(ink,[(.104,.052*s,1.555),(.103,.05*s,1.532),(.09,.046*s,1.48)],[.005,.004,.001],5)
            continue
        ball(white,(.109,.042*s,1.565),(.008,.021,.009),12,6,(.17*s,0,.42*s))
        ball(teal if girl else black,(.116,s*.04,1.565),(.004,.009,.01))
        ball(white,(.12,s*.041,1.568),.0025,6,4)
        tube(hair if girl else black,[(.117,.017*s,1.583),(.105,.049*s,1.596),(.081,.069*s,1.592)],[.004,.007,.002],6)
        if girl: gem(jade,.012,.103*s,1.496,.01)
    tube(wine if not pap else black,[(.098,-.032,1.494),(.105,-.012,1.49),(.105,.011,1.49),(.098,.032,1.494)],[.001,.006,.005,.001],7)
    if pap:
        for i in range(9):
            x=.101-.005*i; z=1.622+i*.009
            rod(old,(x,-.042,z),(x,.037-.013*(i%3),z+.004),.0017,5)
        return
    c=hair if girl else black
    ball(c,(-.042,0,1.622),(.106,.109,.119),18,10)
    ball(c,(-.068,0,1.556),(.071,.095,.101),14,8)
    for s in sides:
        for i in range(8):
            h=i*.008
            tube((lock if girl else bruise) if i%3==0 else c,
                 [(.106-h*.92,.004*s,1.64+h*1.6),(.085-h,.061*s,1.664+h),
                  (.041-h,.087*s,1.637+h),(-.021-h,.096*s,1.599+h),
                  (-.101-h,.064*s,1.56+h*1.5),(-.14,0,1.54+h*1.76)],
                 [.012,.018,.021,.018,.018,.006],7)
        tube(c,[(.056,.08*s,1.643),(.043,.098*s,1.557),(.032,.092*s,1.495),(.068,.089*s,1.446 if girl else 1.497)],
            [.017,.016,.009,.001],8)
    if girl:
        ball(hair,(-.152,0,1.636),(.093,.104,.094),16,8)
        for i in range(12):
            a=tau*i/12
            tube(lock if i%3==0 else hair,[(-.119,cos(a)*.067,1.637+.067*sin(a)),
                 (-.164,.094*cos(a+.44),1.63+.094*sin(a+.44)),
                 (-.21,.071*cos(a+.85),1.63+.071*sin(a+.85)),
                 (-.245,.042*cos(a+1.52),1.63+.042*sin(a+1.52)),(-.235,0,1.63)],
                 [.02,.017,.016,.011,.009],7)
        rod(gold,(-.216,-.116,1.593),(-.174,.117,1.688),.005)
        gem(jade,-.174,.121,1.688,.016,-1)
        for s in sides:
            tube(red,[(-.155,0,1.555),(-.168,.06*s,1.529),(-.154,.073*s,1.432),
                      (-.212,.047*s,1.37),(-.21,.102*s,1.304)],[.014,.025,.019,.012,.002],7)
    else:
        tube(black,[(.041,-.064,1.696),(.105,-.037,1.691),(.129,.011,1.665),
                     (.109,.031,1.626),(.103,.04,1.622)],[.031,.025,.011,.006,.001],7)
        for s in sides:
            ball(black,(.113,.03*s,1.4),(.022,.034,.024),10,6,(.4*s,0,0))

def vesper():
    """A receding hairline, a funeral coat tailored too close, rings sewn to the gloves."""
    pallor='D8C4B8'; coat='151421'
    part('body')
    # His tails lengthen to the back. A narrow silk waistcoat and a long V of shirt.
    api=sys.modules[__name__]
    anatomy.suit(api)
    bell(pallor,[(1.37,.061,.065),(1.49,.059,.063,.005),(1.593,.058,.072,.013)],28)
    bell([silver,white,white,cream],[(1.366,.092,.086),(1.379,.096,.082),
        (1.433,.079,.076),(1.482,.083,.074),(1.488,.082,.073)],30)
    anatomy.shirt(api)
    for s in sides:
        panel(cream,[(.105,.013*s,1.415),(.15,s*.084,1.347),(.071,.061*s,1.467)])
        ball(wine,(.124,.041*s,1.402),(.019,.041,.029),12,7,(.25*s,0,0))
        for i in range(4):
            gem(gold,(.134,.124,.114,.109)[i],.052*s,.927+.048*i,.009)
    ball(plum,(.149,0,1.401),(.016,.021,.02))
    for i in range(23):
        u=i/22
        ball(brass,(.132-.059*u*u,-.142*u,1.007-.257*u*(1-u)),.005,7,4)
    gem(red,.147,.137,1.313,.023)
    # Pressed trousers and narrow patent evening shoes.
    for s in sides:
        part(armkey('leg',s))
        anatomy.trousers(api,s)
        part(armkey('arm',s))
        a=(0,s*.215,1.355); b=(-.047,s*.269,1.073)
        p=V((.212,s*.341,1.082 if s<0 else 1.288))
        anatomy.sleeve(api,coat,s,a,b,p,.071)
        anatomy.puppeteer(api,s,p)

    from vesper import portrait
    portrait(sys.modules[__name__])

def human(kind):
    if kind=='nell':
        from nell import make_nell
        return make_nell(sys.modules[__name__])
    if kind=='vesper':
        return vesper()
    upper(kind)
    if kind in ('nell','paper'): gown(kind)
    for s in sides:
        legs(kind,s)
        human_arm(kind,s)
    if kind!='watch':
        face(kind)
        return
    part('head')
    bell(black,[(1.42,.12,.125),(1.55,.123,.114),(1.72,.106,.108)],24,folds=8,depth=.12)
    bell([brass,ink,steel,navy,navy,brass],[(1.638,.172,.145,.022),(1.648,.177,.144,.022),
         (1.661,.158,.143),(1.675,.14,.129),(1.77,.139,.121),(1.814,.102,.093),(1.834,.027,.021)],24)
    gem(brass,.14,0,1.739,.042)
    gem(jade,.154,0,1.739,.02)
    ball(amber,(.122,0,1.582),(.023,.095,.019),14,6)
    for i in range(-6,7):
        y=.016*i
        tube(steel,[(.17-.36*abs(y),y,1.64),(.145-1.9*y*y,y,1.557),(.119,y,1.483),(.155,y,1.403-.054*cos(i))],
             [.004,.006,.004,.001],5)
    part('body')
    bell([brass,ink,blue,black],[(1.085,.181,.314),(1.128,.18,.311),(1.312,.177,.305),
         (1.408,.15,.216),(1.481,.107,.122)],32,folds=8,depth=.044,wave=.047,tilt=.19)
    hoop(leather,(0,0,1.006),.134,.173,.026)
    for s in sides:
        part(armkey('arm',s))
        for j in range(4):
            tube(steel,[(.168-j*.021,.328*s,.791),(.183-j*.02,.338*s,.715),(.236-j*.022,.309*s,.663)],
                 [.009,.009,.001],7)

def fingers(x,y,z,s,k,c,bent=False):
    return anatomy.curled_hand(sys.modules[__name__],x,y,z,s,k,c,k>1)

def maw(p,w,h,c=wine,n=24):
    x,y,z=p
    ball(black,p,(.24*w,w,h),16,9)
    hoop(c,(x+.019,y,z),w,h,.102*w,'X',30,8)
    for i in range(n):
        a=tau*i/n; u=w*cos(a); v=h*sin(a)
        f=.58+.18*sin(31.4*a)
        rod(cream,(x+.02*w,y+u,z+v),(x+.344*w,y+u*f,z+v*f),(.096*w,.006*w),6)

def usher():
    # The ticket taker has grown a mouth where his ribcage should be.
    for s in sides:
        legs('usher',s)
        part(armkey('arm',s))
        tube(plum,[(-.13,.37*s,1.806),(-.22,.549*s,1.479),(-.235,.638*s,1.134),
                   (.148,.673*s,.878),(.434,.589*s,.663)],[.154,.138,.085,.142,.067],14)
        ball(wine,(-.149,.39*s,1.722),(.187,.161,.242),14,9,(.24*s,0,0))
        rod(brass,(.363,.614*s,.728),(.429,.593*s,.666),.108,16)
        fingers(.49,.57*s,.581,s,.749,'A5706B')
    part('body')
    bell([brass,plum,wine,ink,plum,wine],[(.47,.234,.264,-.126),(.517,.238,.26,-.122),
        (.885,.155,.219),(1.068,.18,.225),(1.33,.265,.353,-.066),
        (1.703,.339,.41,-.12),(1.93,.147,.243,-.129)],32,folds=8,depth=.093,tilt=.188)
    from orra_horror import jaw
    jaw(sys.modules[__name__],(.209,0,1.493),.252,.402,torso=True)
    for s in sides:
        for i in range(7):
            t=i*.125
            tube(brass,[(-.106,.363*s,1.73-t*.48),(.112,.347*s,1.736-.473*t),
              (.221,.29*s,1.744-.547*t),(.261,.224*s,1.724-.592*t)],[.019,.027,.019,.003],7)
    part('head')
    ball(black,(.025,0,1.961),(.177,.164,.204),14,9)
    ball(paper,(.15,0,1.943),(.116,.118,.141),16,9)
    for s in sides:
        ball(black,(.245,.048*s,1.966),(.036,.032,.044))
        ball(amber,(.279,.049*s,1.968),(.009,.008,.012))
        tube(black,[(.243,.049*s,1.944),(.256,.039*s,1.911),(.204,.039*s,1.838)],[.012,.006,.002])
    bell([brass,wine,brass],[(2.054,.171,.163),(2.071,.176,.167),
         (2.192,.146,.141),(2.211,.154,.149)],18,x=.012)
    gem(amber,.162,0,2.139,.042)

def crawler(fish=False):
    meat='365E61' if fish else '9F2735'
    raw='74AD9D' if fish else 'D94B46'
    rib='C8D4AE' if fish else 'D98670'
    part('body')
    ball(meat,(-.063,0,.479),(.615,.29,.318),18,10)
    ball(leather if not fish else teal,(-.162,0,.539),(.431,.323,.298),16,9)
    for i in range(10):
        x=-.57+i*.094
        h=.76-.73*(x+.133)**2
        ball(rib,(x,0,h+.038),(.076,.076,.089))
        for s in sides:
            tube(raw,[(x,0,h+.05),(x-.049,.217*s,h),(x,.317*s,h-.157),(x+.102,.276*s,h-.289),
                   (x+.181,.126*s,h-.419)],[.037,.046,.038,.031,.005],7)
        if fish:
            panel(teal,[(x,-.01,h),(x-.134,-.01,h+.265),(x+.112,-.01,h)],(0,.02,0))
    for s in sides:
        for tiny in (True,False):
            part(armkey('leg' if tiny else 'arm',s))
            x=-.424 if tiny else .218
            q=.855 if tiny else 1.
            tube(meat,[(x,.225*s,.431),(x-.116,.401*s,.657),(x-.022,.525*s*q,.583),
                   (x+.191,.507*s*q,.099),(x+.213,.492*s*q,.057)],
                   [.109,.099,.068,.042,.023],10)
            ball(raw,(x-.116,.411*s,.649),(.107,.112,.112))
            for i in range(4):
                d=(.427+.05*i)*s*q
                tube(rib,[(x+.19,.508*s*q,.087),(x+.262,d,.031),(x+.364-.014*i,d,.018)],[.026,.027,.002],6)
            if fish:
                panel(teal,[(x+.139,.401*s,.322),(x-.171,.519*s,.254),
                     (x-.027,.547*s,.443),(x-.24,.523*s,.59),(x,.398*s,.581)],(0,.041,0))
    part('head')
    ball(meat,(.411,0,.487),(.231,.281,.302),14,9)
    from orra_horror import jaw
    jaw(sys.modules[__name__],(.598,0,.433),.222,.244,fish=fish)
    for s in sides:
        for i in range(4):
            p=V((.59-i*.069,(.132+.044*i)*s,.671-i*.036))
            ball(black,p,.062-.005*i)
            ball(jade if fish else amber,p+V((.023,.033*s,.023)),.025)
        tube(raw,[(.511,.211*s,.573),(.436,.329*s,.432),(.568,.391*s,.226),(.793,.39*s,.116)],
            [.038,.034,.022,.002],7)
    if fish:
        tube(steel,[(.36,0,.737),(.413,0,1.061),(.711,0,1.094),(.816,0,.935)],[.029,.023,.017,.011])
        ball(jade,(.816,0,.909),.06)
        part('extra')
        tube(teal,[(-.401,0,.441),(-.959,.119,.398),(-1.338,.171,.614),(-1.63,.141,.562)],[.233,.151,.072,.021],12)
        panel(raw,[(-1.271,.17,.521),(-1.769,.17,.218),(-1.663,.17,.623),
              (-1.818,.17,1.),(-1.29,.17,.689)],(0,.043,0))

def shade():
    part('body')
    bell(['43646D','5A797E','385667',blue],[(.152,.213,.329,-.262),(.478,.232,.371,-.13),
          (.814,.117,.131),(1.212,.117,.194),(1.409,.142,.237)],
          36,folds=9,depth=.214,tilt=.16,wave=.117)
    for i in range(12):
        a=tau*i/12
        tube('7D959E',[(.129*cos(a),.232*sin(a),1.336),(.241*cos(a),.261*sin(a),.912),
            (-.221+.294*cos(a),.416*sin(a),.51),(-.549+.231*cos(a),.431*sin(a),.069+.116*cos(4*a))],
            [.051,.021,.036,.002],7)
    part('head')
    ball(black,(.053,0,1.566),(.159,.133,.18),16,9)
    for s in sides:
        ball(jade,(.205,.041*s,1.568),(.012,.024,.014))
    bell(['587C83',teal,'718A91'],[(1.193,.209,.308,-.112),(1.629,.214,.189,-.034),
         (1.743,.168,.144),(1.813,.044,.036)],32,folds=8,depth=.065,wave=.108)
    for s in sides:
        part(armkey('arm',s))
        tube(teal,[(0,.158*s,1.32),(-.072,.563*s,1.211),(.132,.858*s,1.486)],
            [.116,.072,.038],11)
        fingers(.163,.91*s,1.453,s,.399,'A1CECB')
        for i in range(7):
            u=.286+.084*i
            tube(['547780','769499'][i%2],[(.014,u*s,1.304+.012*i),
                (-.113,(u+.078)*s,.944+.041*i),(-.342,(u+.142)*s,.59+.093*i)],
               [.071,.082,.002],9)

def vale():
    # A hollow corset rising from the wirework of a monumental crinoline.
    part('skirt')
    for j in range(8):
        t=j/7; r=1.-.53*t*t
        hoop(brass if j in (1,7) else steel,(0,0,.157+2.902*t),1.88*r,2.08*r,.034,'Z',44,6)
    for i in range(22):
        a=tau*i/22
        def hem(t,b):
            r=1.-.53*t*t
            return (1.89*r*cos(b),2.09*r*sin(b),.157+2.902*t)
        tube(steel,[hem(j/7,a) for j in range(8)],.028,6)
        ball(gold,hem(.146,a),.047,6,4)
        if cos(a)>.51: continue
        end=.104 if i%4 else .24
        shell([[hem(t,a+d) for d in (-.179,-.082,0,.088,.18)] for t in [end,.36,.71,.905,1]],
             [bruise,ink,black,ink],False,False)
    bell([steel,black,blue,ink],[(2.443,1.326,1.44),(2.504,1.294,1.381),
        (2.681,1.18,1.316),(3.071,.941,1.076),(3.614,.464,.525)],
         56,folds=14,depth=.119,wave=.24,tilt=.444)
    part('body')
    bell([ink,black,bruise,black,ink,black],[(2.865,.884,1.041),(3.174,.674,.768),
         (3.581,.409,.486),(4.072,.607,.703),(4.597,.733,.899,.041),
         (4.874,.577,.826),(5.155,.432,.489)],32,folds=8,depth=.034)
    hoop(brass,(0,0,3.587),.426,.51,.029)
    for s in sides:
        tube(steel,[(.188,.39*s,3.128),(.357,.288*s,3.602),(.398,.559*s,4.098),
             (.521,.726*s,4.631),(.326,.727*s,4.919)],.022,7)
        for i in range(5):
            z=3.641+i*.182; x=.437+i*.076
            rod(brass,(x,-.091*s,z),(x+.078,.109*s,z+.179),.015)
            ball(gold,(x,.104*s,z),.029)
    gem('A13552',.791,0,4.595,.157)
    # Tall lace collar, open throat, alternating scallops and raised beads.
    part('head')
    bell(black,[(5.117,.388,.418),(5.176,.382,.418)],26)
    for j in range(16):
        a=tau*j/16
        def lace(h,d):
            return ((.356+.304*h)*cos(d),(.412+.366*h)*sin(d),
                   5.111+(.739-.269*cos(d))*h)
        tube(black,[lace(.01,a),lace(.437,a),lace(.741,a),lace(.95,a+.174),lace(.741,a+.393)],
             [.069,.056,.037,.034,.033],7)
        tube(bruise,[lace(.451,a),lace(.764,a+.193),lace(.451,a+.393)],.027,6)
        ball(silver,lace(.95,a+.174),.036,7,5)
    for side in sides:
        s=side
        part(armkey('arm',s))
        ball(black,(-.036,s*1.159,4.537),(.77,.712,.864),20,14,(.332*s,0,0))
        for j in range(11):
            a=tau*j/11
            tube(ink,[(.33*cos(a),s*1.026+.372*sin(a),5.097),
                (.719*cos(a),1.141*s+.691*sin(a),4.748),
                (.648*cos(a),1.298*s+.605*sin(a),4.271),
                (.328*cos(a),1.459*s+.336*sin(a),3.794)],[.077,.105,.094,.063],8)
            for k in range(2):
                b=a+.14*k
                p=V((0,1.12*s,4.511))
                d=V((cos(b),sin(b),.81-.544*k))
                tip=p+(1.176+.264*cos(5*b))*d
                rod(silver,p+.361*d,tip,.016,5)
                ball(gold if (j+k)%3 else red,tip,.055,7,4)
        tube(ink,[(-.014,1.243*s,4.19),(-.123,1.601*s,3.51),(.531,1.961*s,3.236),
                  (1.572,2.017*s,2.841)],[.418,.286,.333,.177],16)
        rod(brass,(1.315,1.995*s,2.912),(1.371,2.006*s,2.893),.27,16)
        rod(bruise,(1.402,2.012*s,2.883),(1.656,2.013*s,2.789),(.228,.338),16)
        parts[armkey('arm',s)].tips=fingers(1.832,2.011*s,2.641,s,1.927,'BCA695')

def widow():
    part('body')
    glass='78ADB1'; rim='BFE1D8'; deep='29555E'; vein='B77284'
    bell([deep,teal,glass,deep],[(1.517,.334,.322,-.246),(1.794,.294,.342,-.179),
        (2.024,.153,.201),(2.349,.299,.299,.037),(2.639,.187,.21,.078)],18)
    for i in range(7):
        z=1.821+i*.098
        r=.238+.068*sin(i*1.13+2.47)
        hoop(rim if i%3==0 else vein,(-.135+i*.044,0,z),r,r+.044,.022,n=18)
    part('head')
    ball(black,(.059,0,2.968),(.366,.356,.551),17,11)
    ball('CBCAC1',(.293,0,3.04),(.211,.261,.34),16,11)
    for s in sides:
        ball(ink,(.478,.094*s,3.021),(.034,.082,.071))
        ball(jade,(.508,.099*s,3.021),.022)
        for i in range(8):
            y=s*(.162+.019*i); x=.299-i*.067
            tube(black if i%3 else ink,[(.042,.109*s,3.391),(x,y,3.271),(x+.056,y+.044*s,2.941),
                  (x-.011,y+.059*s,2.418),(x-.121,y+.11*s,1.719+.204*cos(5*i))],
                  [.063,.081,.065,.035,.003],8)
    # Open rib cage and individual back panes give the bell depth in an opaque renderer.
    for i in range(18):
        a=tau*i/18
        def pane(u):
            return [(.104+.612*cos(u),.619*sin(u),2.482),(.102+.519*cos(u),.526*sin(u),2.774),
                 (.092+.519*cos(u),.526*sin(u),3.327),(.106+.392*cos(u),.399*sin(u),3.571),
                 (.084+.183*cos(u),.182*sin(u),3.717),(.081+.05*cos(u),.05*sin(u),3.752)]
        anatomy.line(sys.modules[__name__],rim if i%3 else glass,pane(a),.015,7)
        if cos(a)<-.19:
            from nell import curve
            panels=[]
            for v in (a+.349,a+.1745,a):
                keys=list(map(V,pane(v)))
                panels.append([curve(keys,j/15) for j in range(16)])
            shell(panels,glass,False,False)
        else:
            ball(rim,pane(a)[0],(.023,.021,.049))
    for z,r in [(2.481,.616),(2.556,.589),(3.328,.526)]:
        hoop(gold if z<2.5 else glass,(.104,0,z),r,r,.027,n=36)
    for j in range(8):
        a=tau*j/8
        ball(pink if j%3 else white,(.171*cos(a),.171*sin(a),3.82),(.224,.082,.037),
             10,7,(0,-.472,a))
    ball(gold,(0,0,3.833),.081)
    for s in sides:
        for back in (False,True):
            part(armkey('leg' if back else 'arm',s))
            sign=-1 if back else 1
            start=(-.208,.237*s,1.78) if back else (.092,.281*s,2.369)
            knee=(sign*1.188,1.211*s,2.511 if back else 3.108)
            ankle=(sign*.876,1.482*s,.679)
            foot=(sign*1.312,1.636*s,.013)
            for a,b in ((start,knee),(knee,ankle),(ankle,foot)):
                mid=V(a).lerp(V(b),.56)
                tube(deep,[a,mid,b],[.074,.087,.032],10)
                for i in range(5):
                    d=V((cos(tau*i/5),sin(tau*i/5),.17))
                    tube([glass,rim,teal,vein,glass][i],[V(a)+.064*d,mid+.119*d,V(b)+.039*d],
                         [.034,.026,.009],7)
            for p,r in ((knee,.137),(ankle,.091)):
                ball(glass,p,r,12,8)
                hoop(gold,p,r,r,.022,n=12)
                ball(jade,V(p)+V((.834*r,0,0)),.41*r)
            for j in range(3):
                end=V(foot)+V((sign*.281,(j-1)*.149,0))
                tube(rim,[ankle,V(foot)+V((0,(j-1)*.147,.109)),end],[.044,.038,.004],7)

def hearse():
    part('body')
    # Coach built around six pointed stained-glass lights along either side.
    for size,z,c in [((9.42,3.23,.44),2.33,boot),((9.66,3.54,.116),2.575,brass),
        ((9.39,3.27,2.39),3.753,black),((9.59,3.47,.155),3.232,brass),
        ((9.69,3.51,.112),4.931,gold),((9.93,3.71,.18),5.081,ink),
        ((9.71,3.58,.114),5.181,brass),((9.38,3.31,.316),5.351,black)]:
        anatomy.coachwork(sys.modules[__name__],c,size,z)
    for s in sides:
        for j in range(7):
            x=-4.53+j*1.51
            y=1.681*s
            rod(boot,(x,y,2.61),(x,y,4.97),.109,10)
            for z in (2.76,3.197,4.715):
                rod(brass,(x,y,z),(x,y,z+.097),.134)
            if j==6: continue
            x+=.755
            panel('8356A6',[(x-.603,y,3.31),(x+.603,y,3.31),(x+.603,y,4.19),
                (x+.437,y,4.523),(x,y,4.841),(x-.437,y,4.523),(x-.603,y,4.19)],(0,.02*s,0))
            for d in sides:
                tube(brass,[(x+.598*d,y*1.021,3.32),(x+.598*d,y*1.021,4.19),
                   (x+.431*d,y*1.021,4.522),(x,y*1.021,4.866)],.038,6)
                block(ink,(x+.221*d,y*1.026,3.94),(.057,.056,1.252))
                block('D190C5',(x+.421*d,y*1.023,3.8),(.239,.037,.818))
                tube(gold,[(x,y*1.041,2.711),(x+.424*d,y*1.043,2.826),(x+.584*d,y*1.044,3.077),
                    (x+.308*d,y*1.044,3.013),(x,y*1.046,2.73)],.028,5)
            block(amber,(x,y*1.02,3.964),(.183,.043,1.237))
            hoop(gold,(x,y*1.04,4.292),.29,.278,.036,'Y',14)
            gemc=violet if j%2 else amber
            ball(gemc,(x,y*1.046,2.882),(.098,.079,.12))
            if j%2==0:
                for k in range(4):
                    tube(ink,[(x+.1*k,y,5.061),(x-.19+.16*k,y*1.19,4.131),
                          (x-.51+.21*k,y*1.21,3.54),(x-1.+.227*k,y*1.231,2.44-.521*sin(k))],
                         [.141,.161,.097,.007],6)
        for d in sides:
            x=d*4.545; y=s*1.482
            tube(brass,[(x,y,5.434),(x,y,5.572),(x,y,5.854),(x,y,6.121)],
                 [.191,.102,.131,.005],9)
            ball(gold,(x,y,5.705),.132)
        for j in range(5):
            fore=j>1
            part(armkey('arm' if fore else 'leg',s))
            x=3.762-1.88*j
            tube(bruise,[(x-.247,1.107*s,2.301),(x-.402,1.671*s,1.679),
                 (x+.022,1.888*s,1.341),(x+.403,1.879*s,.69)],
                 [.394,.302,.284,.182],12)
            rod(white,(x+.277,1.875*s,.931),(x+.437,1.87*s,.67),(.233,.297),12)
            ball(brass,(x+.371,s*2.112,.761),.074,7,5)
            anatomy.bearing_hand(sys.modules[__name__],x,s,j)
        part('body')
        for j in range(3):
            block('9961A5',(s*4.712,.863*(j-1),4.11),(.079,.706,1.273))
            for d in sides:
                block(brass,(s*4.761,.863*(j-1)+.372*d,4.11),(.056,.044,1.407))
    part('head')
    rod(boot,(4.604,0,3.586),(4.985,0,3.586),.801,24)
    ball(flame,(4.98,0,3.586),(.139,.61,.611),24,12)
    for r in (.713,.644,.557):
        hoop(gold,(5.012,0,3.586),r,r,.041,'X',32)
    for i in range(16):
        a=tau*i/16
        rod(brass,(5.01,.733*cos(a),3.586+.733*sin(a)),(4.855,1.116*cos(a),3.586+1.116*sin(a)),(.081,.004),6)
    for s in sides:
        tube(gold,[(4.917,.114*s,2.641),(4.876,1.391*s,3.099),
                (4.854,1.33*s,4.433),(4.862,.014*s,5.04)],.051)
        for j in range(4):
            y=s*(.079+.143*j)
            tube(steel,[(4.816,y,2.493),(5.017,y,2.044),(5.187,y,1.697+.118*j)],
                 [.121,.084,.01],7)

def reset_scene():
    global scene
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    palette.clear()

def make(asset,offset,builder=None):
    global parts,witness
    witness=asset if not builder and asset not in ('nell','vesper','paper') else None
    parts={}
    finish("")
    if builder:
        builder()
    elif asset in ('nell','paper','watch','vesper'):
        human(asset)
    elif asset in ('crawler','drowned'):
        crawler(asset=='drowned')
    else:
        {'usher':usher,'shade':shade,'vale':vale,'widow':widow,'hearse':hearse}[asset]()
    if not builder and asset!='nell':
        from orra_horror import age
        age(sys.modules[__name__],asset)
    witness=None
    collection=bpy.data.collections.new(asset.title())
    scene.collection.children.link(collection)
    for key,geo in parts.items():
        name=asset+'.'+key
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(geo.v,[],geo.f)
        slots={}
        for c in geo.codes:
            if c not in slots:
                slots[c]=len(slots)
                mesh.materials.append(paint(c))
        mesh.polygons.foreach_set('material_index',[slots[c] for c in geo.codes])
        mesh.polygons.foreach_set('use_smooth',geo.smooth)
        if asset=='nell':
            tags=mesh.attributes.new('orra_tag','INT','FACE')
            tags.data.foreach_set('value',geo.finishes)
            if key=='head': nell_surfaces.map_head(mesh,ART,geo.flow)
        mesh.update()
        ob=bpy.data.objects.new(name,mesh)
        collection.objects.link(ob)
        ob.location=offset
        ob['origin']=offset
        ob['asset']=asset
        ob['part']=key
        if asset=='paper' and not key.startswith('arm'):
            # Subdivide organic surfaces and preserve paper edges and lapels.
            sharp=set()
            for poly in mesh.polygons:
                if not poly.use_smooth:
                    sharp.update(poly.edge_keys)
            creases=mesh.attributes.new('crease_edge','FLOAT','EDGE')
            for e in mesh.edges:
                creases.data[e.index].value=1. if e.key in sharp else 0.
            sub=ob.modifiers.new('Hand finished','SUBSURF')
            sub.levels=sub.render_levels=1

if __name__ == '__main__':
    reset_scene()
    for i,name in enumerate(('nell','watch','usher','paper','vesper','crawler','shade','drowned')):
        make(name,(0.,i*2.2,0.))
    make('vale',(-5.,0.,0.))
    make('widow',(-5.,6.,0.))
    make('hearse',(-8.,12.,0.))
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'cast.blend'),compress=True)
    from export_meshes import export_meshes
    export_meshes('cast')

