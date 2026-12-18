"""Late arrivals for Saint Orra. Blender -b --factory-startup --python Art/lastcall.py."""
from pathlib import Path
from math import tau, pi, sin, cos
from mathutils import Vector as V
import sys
import bpy

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from cast import (make, reset_scene, part, armkey, sides, bell, panel, ball, rod, tube,
                  block, studs, hoop, gem, glove, fingers, legs, shell, amber, jade,
                  plum, wine, red, brass, leather, gold, black, silver, copper, steel,
                  navy, cream, white, tan, boot, blue, ink, old, flame, bruise, teal, violet)
from export_meshes import export_meshes

soot='201E27'
coal='312934'
dust='60525B'
rust='AC5731'
cheek='915B54'
coral='DC6857'
pearl='E8D8CF'
seaglass='78ACA8'
pale='BCA995'
smoke='AAAFAB'

from mathutils import Euler
from math import exp, sqrt
from random import Random

# Clay study in metres. The plane of the mouth, sag of the cheek and
# position of each lid can be driven independently on the same skull.
marrow='CEB699'
gristle='8F453F'
clot='431B25'
dry='553A3B'
sinew='B68072'

def bent_arm(c,a,b,d,r,folds=False):
    """A tapered deltoid, elbow joint and rotated paired forearm muscles."""
    a,b,d=V(a),V(b),V(d)
    arm=(b-a).normalized()
    fore=(d-b).normalized()
    axis=arm.cross(fore).normalized()
    if axis.length<.25:
        axis=arm.orthogonal().normalized()
    inside=axis.cross(arm)
    radial=axis.cross(fore)
    rows=[]
    # Deltoid tapers into the biceps, then narrows at the crook.
    for t,radius,lobe in ((-.12,.24,.04),(-.06,.81,.08),(.09,1.05,.13),
                           (.24,.97,.04),(.38,.84,.021),(.57,.813,.129),
                           (.74,.746,.11),(.909,.641,.03),(1,.637,.03)):
        p=a.lerp(b,t)+inside*r*lobe
        rows.append([p+r*radius*((1-.071*cos(3*u))*cos(u)*inside+
                     .913*sin(u)*axis) for u in [tau*j/12 for j in range(12)]])
    # Long tendons at the wrist sit at an angle to the elbow.
    for t,radius,bulk in ((.074,.69,.013),(.184,.747,.092),(.341,.724,.085),
                           (.502,.584,.043),(.681,.453,.02),(.872,.398,.004),
                           (.951,.374,.004),(1.061,.381,.008)):
        p=b.lerp(d,t)-radial*(bulk*r)
        row=[]
        for j in range(12):
            u=tau*j/12
            amount=radius*(1+.069*cos(3*u+3*t)+.051*sin(u+.9))
            row.append(p+r*amount*(radial*cos(u)+axis*sin(u)*.887))
        rows.append(row)
    shell(rows,c)
    if folds:
        for j,t in enumerate((.127,.184,.357,.734,.824)):
            w=r*(.694 if t<.4 else .424)
            p=b.lerp(d,t)
            points=[]
            for i in range(15):
                u=tau*i/14
                points.append(p+w*(axis*sin(u)+radial*cos(u))+fore*.15*r*cos(2*u+.7*j))
            tube(c,points,[r*(.111+.037*sin(j+.9*i)) for i in range(15)],5)
    else:
        for sign in sides:
            tube(dry,[b+axis*r*sign*.502,b.lerp(d,.27)+axis*r*sign*.669,
                    b.lerp(d,.61)+axis*r*sign*.453,d+axis*r*sign*.254],
                [.071*r,.047*r,.029*r,.018*r],5)


def polish():
    """Retain milled edges on brass and joinery while rounding organic forms."""
    for obj in bpy.context.scene.objects:
        if not obj.get('asset') or obj.type!='MESH':
            continue
        mesh=obj.data
        hard={}
        for poly in mesh.polygons:
            # Flat strips are metal, wood, paper or leather. Smooth shells
            # often end in a polygonal cap. Preserve its edge, not its facets.
            if not poly.use_smooth:
                crease=.94 if len(poly.vertices)<=4 else .735
                for edge in poly.edge_keys:
                    hard[edge]=max(crease,hard.get(edge,0.))
            poly.use_smooth=True
        crease=mesh.attributes.get('crease_edge') or mesh.attributes.new('crease_edge','FLOAT','EDGE')
        crease.data.foreach_set('value',[hard.get(e.key,0.) for e in mesh.edges])
        mod=obj.modifiers.new('Silk, skin and rolled edges','SUBSURF')
        mod.levels=mod.render_levels=1
        mod.quality=3
        mod.use_creases=True
    bpy.context.view_layer.update()


def bake_tint(group):
    """Blend adjacent dye colours directly in the Unreal vertex stream.

    Preserve independent materials where shells overlap and all lit vertices.
    The velvet and skin acquire a graded, continuous patina instead of bands
    of constant hue on individual polygons.
    """
    import numpy as np
    import struct
    path=ART.parent/'AliceSlop/Content/Orra'/f'{group}.orra'
    data=bytearray(path.read_bytes())
    magic,batches=struct.unpack_from('<4sI',data,0)
    assert magic==b'ORR1'
    offset=8
    for _ in range(batches):
        name,part,count=struct.unpack_from('<32s16sI',data,offset)
        offset+=52
        stream=np.frombuffer(data,dtype='<f4',count=count*10,offset=offset).reshape(count,10)
        offset+=40*count
        mask=stream[:,9]==0.
        corners=stream[mask]
        # Mesh coordinates are in cm. Split normals keep seams and hard edges.
        positions,idx=np.unique(corners[:,:6],axis=0,return_inverse=True)
        idx=idx.reshape(-1)
        weights=np.bincount(idx)
        colors=np.stack([np.bincount(idx,weights=corners[:,j])/weights for j in (6,7,8)],axis=1)
        x,y,z,nx,ny,nz=positions.T
        grain=np.sin(.101*x+.167*z)*np.cos(.172*y+.037*z)
        detail=np.sin(.682*y+.411*x)*np.sin(.971*z+.104*x)
        k=.913+.121*grain+.062*detail+.086*nz
        stream[mask,6:9]=np.clip((k[:,None]*colors)[idx],0.,1.)
        assert np.isfinite(stream).all()
    assert offset==len(data) and len(data)<75000000, (offset,len(data))
    path.write_bytes(data)


def mask(center,q,rot,skin,mode):
    mat=Euler(rot).to_matrix()
    def pt(x,y,z):return V(center)+mat@V((x*q,y*q,z*q))
    def strand(col,ps,r,n=6):
        tube(col,[pt(*k) for k in ps],[v*q for v in r],n)
    def oval(col,pos,r):
        ball(col,pt(*pos),[v*q for v in r],14,8,rot)
    def gauss(d,w):return exp(-(d/w)**2)
    def surface(a,z):
        jaw=gauss(z+.117,.061)
        y=.142*sqrt(max(.01,1-(z/.203)**2))*sin(a)*(1-.14*jaw)
        x=.125*sqrt(max(.02,1-(z/.205)**2))*cos(a)
        if cos(a)>0:
            # plane change at the cheekbone and narrow nasolabial folds
            f=cos(a)**.7
            u=abs(y)
            x+=f*(.045*jaw+.014*gauss(z,.12)-
                  .043*gauss(u-.058,.039)*gauss(z-.029,.024)+
                  .025*gauss(u-.062,.051)*gauss(z-.063-.11*u,.018)+
                  .021*gauss(u-.078,.037)*gauss(z+.013,.023)-
                  .029*gauss(u-.071,.037)*gauss(z+.063,.032)+
                  .042*gauss(u,.016)*gauss(z,.062)+
                  .025*gauss(u,.025)*gauss(z+.039,.017)-
                  .009*gauss(u-(.033-.25*(z+.042)),.006)*gauss(z+.065,.037))
        return (x,y+.009*jaw+.004*sin(22*z),z)
    rows=[]; colors=[]
    for i in range(42):
        z=-.199+i*.00975
        row=[surface(tau*j/56,z) for j in range(56)]
        rows.append([pt(*k) for k in row])
        cs=[]
        for x,y,z in row:
            stain=sin(67*y+11*z)+.3*cos(183*z+7*y)
            c=skin
            if x>0:
                if ((abs(y)-.057)/.044)**2+((z-.03)/.029)**2 < 1.05:c=dry
                if mode=='plate' and y<-.056+.019*stain and z<.138:c=gristle
                if mode=='sweep' and (z>.09+.025*stain or y>.064):c='453A39'
                if mode=='knell' and y>.058+.02*stain and z<.04:c=clot
            cs.append(c)
        colors.append(cs.__getitem__)
    shell(rows,colors)
    for sign in sides:
        oval(dry,(.176,.018*sign,-.043),(.016,.009,.006))
        if mode!='plate':
            # Bluish hollow sockets with the tiniest sliver of sclera.
            z=.023+sign*.004
            oval('291F26',(.111,.056*sign,z),(.018,.036,.016))
            if sign<0 or mode=='bride':
                oval('ACADA0',(.127,.056*sign,z-.003),(.005,.018,.004))
            for d in sides:
                strand(skin,[(.144,.021*sign,z-.002),(.132,.05*sign,z+.01*d),
                    (.114,.075*sign,z+.009*d),(.097,.094*sign,z+.003)],[.004,.007,.005,.001])
            for j in range(3):
                y=sign*(.029+.014*j)
                strand(dry,[(.14,y,z-.011),(.149,y+.003,-.008),
                    (.128,y-.003,-.039-.019*j)],[.002,.003,.0004])
        strand(skin,[(.01,.133*sign,.044),(-.001,.155*sign,.019),(.017,.138*sign,-.041)],[.012,.019,.007])
    if mode=='plate':
        # A single exposure burnt into a stretched mask, threads under strain.
        oval(clot,(.145,0,.024),(.048,.093,.065))
        oval('0A070E',(.196,0,.024),(.006,.071,.046))
        for count,radius in enumerate([.065,.058,.042]):
            arc=[(.203,radius*cos(i*tau/20),.024+radius*.677*sin(i*tau/20)) for i in range(21)]
            strand([old,clot,'352527'][count],arc,[.003]*21)
        for k in range(8):
            a=tau*k/8
            strand('534039',[(.205,.04*cos(a),.024+.026*sin(a)),(.205,.021*cos(a+.47),.024+.015*sin(a+.47))],[.002,.001])
        for j in range(13):
            a=j*tau/13
            strand(dry,[(.17,.077*cos(a),.022+.05*sin(a)),(.129,.092*cos(a),.022+.085*sin(a)),
                  (.009,.159*cos(a),.08+.168*sin(a))],[.005,.0035,.001])
    # Open throat with uneven, bruised edges. Make a few recognisable incisors.
    h={'bride':.05,'knell':.074,'sweep':.034,'moth':.041,'plate':.014}.get(mode,.028)
    oval('160E14',(.146,.006,-.102),(.018,.05,h))
    for d in sides:
        lip=[]
        for i in range(13):
            a=pi*i/12
            lip.append((.163-.024*cos(a)**2,.006+.051*cos(a),-.1+d*h*sin(a)+.006*cos(a)))
        strand(dry if d>0 else gristle,lip,[.004+.005*sin(i*pi/12) for i in range(13)])
    for i in (0,1,3,4):
        block('B9A38F',pt(.17,.015*i-.03,-.11+h-.004*abs(i-2)),(.011*q,.012*q,(.011+.004*cos(i))*q),rot)
    if mode in ('bride','gutter','moth'):
        # Fine clotted fissures over the brow and temples.
        for s in sides:
            for k in range(4):
                a=(.16+k*.23)*s
                coords=[surface(a+.055*sin(i*2.9+k),.039+i*.015) for i in range(8)]
                strand(dry if k%2 else gristle,[(x+.002,y,z) for x,y,z in coords],
                    [.0017,.0015,.0013,.002,.0022,.0016,.0011,.0005],4)
    return pt

def rags(base,rx,ry,length,seed,palette,n):
    rng=Random(seed)
    for j in range(n):
        a=(j+rng.random()*.6)*tau/n
        edge=V((cos(a)*rx,sin(a)*ry,0))
        width=V((-sin(a),cos(a),0))*rng.uniform(.012,.061)
        A=V(base)+edge
        B=A+rng.uniform(.16,.48)*edge+V((-.06,.014*sin(j),-.51*length))
        C=B+V((-.07,rng.uniform(-.07,.07),-length*rng.uniform(.19,.64)))
        c=palette[j%len(palette)]
        panel(c,[A-width,A+width,B+width*.58,C,B-width*.71],edge*.025)
        tube(c,[B,C,C+V((-.046,.013,-.103*rng.random()))],[.007,.003,.0005],5)

def reach(p,s,q,c):
    # The metacarpal fan widens between wrist and knuckles. Fingers
    # come away at different angles, keeping the thumb opposed.
    def k(x,y,z):return V(p)+V((x,y*s,z))*q
    rows=[]
    for x,z,w,d in ((.061,-.086,.032,.012),(.057,-.077,.059,.018),
                   (.052,-.063,.061,.026),(.041,-.041,.057,.036),
                   (.03,-.02,.046,.032),(.014,.004,.034,.029),
                   (.001,.021,.029,.022),(-.012,.034,.018,.014)):
        row=[]
        for i in range(16):
            a=tau*i/16
            u=w*sin(a)
            row.append(k(x+d*cos(a)-.009*abs(sin(a)),u,
                         z+.009*cos(a)+.14*u))
        rows.append(row if s>0 else row[::-1])
    shell(rows,c)
    for j in range(4):
        y=(j-1.5)*.026
        l=.141-.013*abs(j-1)
        knuckle=k(.066,y,-.07+.17*y)
        kn1=k(.102,y*1.37,-l)
        kn2=k(.107+.019*sin(j),y*1.49,-l-.056)
        end=k(.058+.017*cos(j*q*7),y*1.28,-l-.084-.013*sin(q*j*5))
        ks=[k(.049,y*.913,-.045),knuckle,
            knuckle.lerp(kn1,.18),knuckle.lerp(kn1,.75),
            kn1,kn1.lerp(kn2,.42),kn2,end]
        tube(c,ks,[q*r for r in (.019,.017,.014,.012,.014,.011,.009,.005)],8)
        tube(dry,[kn2.lerp(end,.47)+V((.003,0,-.005*q)),end,
            end+V((-.018,0,-.011))*q],[.005*q,.006*q,.0006*q],6)
        tube(c,[k(.036,y*.51,.016),k(.065,y*.77,-.029),
               k(.079,y,-.062),knuckle.lerp(kn1,.34)],
              [.003*q,.005*q,.007*q,.003*q],5)
        tube(sinew,[kn1+V((.009,-.008,0))*q,kn1+V((.015,0,0))*q,
              kn1+V((.009,.008,0))*q],[.001*q,.002*q,.001*q],5)
    tube(c,[k(.02,-.013,.004),k(.044,-.038,-.022),k(.054,-.066,-.046),
             k(.094,-.093,-.067),k(.107,-.087,-.087)],
         [q*v for v in (.022,.026,.017,.012,.006)],9)

def sweep():
    # Build upside-down to keep the single suspension point over the centre of mass.
    part('body')
    bell([wine,red,coal,soot,black,tan,boot],[
        (.783,.101,.115,.077),(.844,.114,.202,.049),(.89,.126,.238,.026),
        (.999,.125,.203,-.012),(1.151,.094,.114,-.048),(1.27,.108,.132,-.056),
        (1.305,.109,.141,-.056),(1.461,.107,.15,-.069)],22)
    for s in sides:
        panel(soot,[(-.161,.04*s,1.265),(-.138,.142*s,1.247),(-.189,.217*s,.786),
             (-.243,.153*s,.522),(-.237,.046*s,.754)],(-.028,0,0))
        tube(old,[(.121,.152*s,.896),(.079,.114*s,1.013),(.054,.073*s,1.166),
                  (.054,.072*s,1.273)],.014)
        block(brass,(.063,.069*s,1.222),(.023,.045,.048))
        studs(copper,(.15,.048*s,.901),(.062,.023*s,1.216),5,.01)
        tube(red,[(.144,.08*s,.866),(.191,.156*s,.757),(.148,.179*s,.634),
                (.236,.207*s,.462-.076*s)],[.046,.031,.022,.001])
    hoop(wine,(.051,0,.856),.146,.218,.028)
    # Hanging shirttails break the straight waistline.
    for i in range(13):
        a=tau*i/13
        x=-.048+.117*cos(a)
        y=.141*sin(a)
        tube([soot,coal,boot][i%3],[(x,y,1.432),(x+.011,y*1.136,1.317),
            (x+.016,y*1.164,1.268),(x-.042,y*1.533,1.015+.152*sin(i))],
            [.033,.037,.031,.001],6)
    part('legR')
    tube(coal,[(-.071,-.066,1.34),(-.048,-.138,1.671),(.025,-.053,1.947),
               (.005,0,2.167)],[.084,.067,.052,.036],14)
    ball(soot,(-.042,-.133,1.68),(.079,.083,.101))
    tube(boot,[(.019,-.047,1.949),(.004,0,2.143),(.062,0,2.181),(.196,0,2.187)],
               [.064,.058,.061,.036],12)
    block(black,(.091,0,2.22),(.238,.105,.045))
    for j in range(5):
        hoop(tan,(.011,-.006,2.015+j*.027),.066,.066,.014,n=14)
    tube(tan,[(-.032,.041,2.026),(-.065,.022,2.211),(0,0,2.25)],.017)
    rags((-.052,-.128,1.736),.064,.069,.289,928,[dry,soot,black],16)
    for i in range(7):
        p=V((-.053,-.122,1.685));d=V((.016,.011,.04))
        tube([dry,soot,gristle][i%3],[p+V((.069,0,0)),p+d*i+V((.06,-.045,.003)),(.105,-.028,2.04)],[.014,.009,.004])
    part('legL')
    tube(soot,[(-.062,.075,1.351),(.067,.204,1.536),(.206,.327,1.637),
         (-.06,.404,1.73),(-.225,.397,1.76)],[.084,.076,.064,.055,.043],13)
    ball(coal,(.171,.306,1.63),(.098,.08,.081))
    tube(boot,[(-.071,.398,1.743),(-.226,.397,1.76),(-.271,.396,1.702),
               (-.301,.414,1.548)],[.081,.052,.061,.039],12)
    rod(black,(-.299,.406,1.785),(-.332,.419,1.525),(.054,.04))
    rod(old,(-.052,.404,1.738),(-.077,.402,1.745),.083)

    for s in sides:
        part(armkey('arm',s))
        elbow=(-.161,.38,.704) if s>0 else (-.028,-.417,.784)
        wrist=(.172,.411,.49) if s>0 else (.239,-.35,.931)
        bent_arm(soot,(.012,.201*s,.926),elbow,wrist,.093,True)
        ball(coal,elbow,.068)
        rod(dust,V(elbow).lerp(V(wrist),.72),V(elbow).lerp(V(wrist),.89),.061)
        ball(boot,wrist,(.065,.054,.071))
        for j in range(4 if s>0 else 0):
            p=V(wrist)+V((.038,0,.036-j*.022))
            tube(cheek,[p,p+V((.045,.027*s,0)),p+V((.061,-.015*s,-.011)),
                  p+V((.058,-.041*s,-.018))],[.014,.013,.009,.004],6)
        if s>0:
            rod(old,(.224,.418,.102),(.224,.418,1.204),.018,10)
            ball(brass,(.224,.418,1.209),.024)
            rod(boot,(.224,.418,.081),(.224,.418,.254),.056,12)
            for j in range(37):
                a=j*tau/37
                r=.146+.028*sin(j*24)
                for k in range(3):
                    b=a+.066*k
                    origin=V((.224,.418,.089+.064*k))
                    d=V((r*cos(b),r*sin(b),-.021))
                    tube([black,soot,dust][(k+j)%3],[origin,origin+.71*d,origin+d+V((.008,0,-.041))],
                      [.016,.013,.001],5)
            hoop(brass,(.224,.418,.23),.057,.058,.013)
    part('armR')
    reach((.216,-.355,.912),-1,1.41,'9F8171')
    part('body')
    rags((.01,0,1.09),.099,.168,.37,119,[soot,'32232A',boot,'514341'],20)
    # Blossoming ribs beneath the waistcoat.
    tube(clot,[(.14,-.035,.876),(.146,-.024,1.06),(.067,-.052,1.284)],[.09,.078,.038])
    for j in range(6):
        z=.93+.054*j
        x=.157-.016*j
        tube(marrow,[(x-.07,-.175,z-.048),(x+.043,-.137,z),(x+.059,-.038,z+.023),
            (x+.047,.047-.018*cos(j*4),z+.007)],[.02,.017,.013,.004],8)
    part('head')
    mask((.141,-.019,.615),1.13,(3.03,.16,-.12),'998273','sweep')
    rng=Random(459)
    # Carbonised hair, flaring out of the throat in wisps of chimney brush.
    ball(black,(.033,-.032,.496),(.144,.159,.148))
    for i in range(65):
        a=tau*i/65
        r=.11+rng.random()*.06
        path=[(.061+r*cos(a),-.018+r*sin(a),.597),(.061+r*1.21*cos(a),-.018+r*1.1*sin(a),.437),
               (.048+r*cos(a+.15),-.08+r*sin(a+.15),.341),(.141+r*cos(a),-.05+.274*sin(a),rng.uniform(.03,.297))]
        tube([black,soot,'393036',dry][i%4],path,[.021,.014,.007,.001],6)
    for j in range(26):
        s=(-1)**j
        u=rng.uniform(-.11,.14)
        tube([black,dry,clot,gristle][j%4],[(.093,.19*s,.887),(.247,.155*s,.796),
             (.303,.13*s,.749+u),(.389,.313*s,.802+u*2.23)],[.022,.015,.007,.0009])
    for j in range(7):
        tube(gristle if j%2 else coal,[(.301,-.044,.746),(.357,.015*sin(j),.835),
            (.364,.095+.06*cos(j),.934),(.117,.215,1.09+j*.026)],[.006,.009,.005,.001])

def veil():
    part('head')
    # A collapsed bridal crown with a drowning face held under the gauze.
    bell(['6E787A','B6AD9D','878A84','BBB6A7'],[(1.028,.358,.415),(1.164,.373,.442),
        (1.344,.327,.407),(1.513,.209,.28),(1.58,.036,.054)],54,folds=9,depth=.065,wave=.079)
    mask((.338,.008,1.297),1.52,(.18,-.31,-.17),'C9BBAD','bride')
    rng=Random(618)
    for i in range(39):
        a=tau*i/39
        r=rng.uniform(.293,.745)
        u=.13*sin(a*3)
        tube([gristle,dry,'77645C',marrow][i%4],[(.08*cos(a),.092*sin(a),1.41),(.21*cos(a),.25*sin(a),1.484+u),
             (.304*cos(a),.362*sin(a),1.583+u),(r*cos(a),r*sin(a),1.53+rng.uniform(-.28,.38)+u)],
             [.029,.03,.014,.001])
    for j in range(23):
        a=j*tau/23
        if cos(a)>.6:continue
        def dome(r,z,b=a):return (r*cos(b),r*sin(b)*1.133,z)
        tube([sinew,'634040',marrow][j%3],[dome(.036,1.592),dome(.222,1.507),dome(.349,1.35),
            dome(.381,1.202),dome(.379,1.034),dome(.494,.819+.141*sin(j))],[.003,.006,.008,.009,.012,.002])
        for k in range(6):
            u=k/6
            ball('B69C80',dome(.414,1.069-.12*sin(u*pi),a+u*tau/23),.011+.004*cos(j),6,4)
    # Thin, torn net dragged askew across one eye.
    for j in range(14):
        y=-.227+.025*j
        tube('BEB6A9',[(.197,y,1.567),(.53-3*y*y,y,1.563),(.633-2*y*y,y-.018,1.4),
              (.595-1.8*y*y,y-.066,1.282),(.541-1.7*y*y,y-.095,1.09+.124*cos(j*.423))],
             [.004,.004,.002,.003,.001],5)
    for s in sides:
        bent_arm('7C7774',(.117,s*.197,1.2),(.241,s*.48,.839),(.458,s*.333,.902),.102)
        reach((.458,s*.333,.902),s,1.39+s*.18,'ADAAA4')
        for j in range(19):
            a=j*.7
            base=V((.351,s*.245,1.321))
            tube([dry,clot,'6F5B54','9C8672'][j%4],[base,base+V((.012,s*.091,-.096)),
                 (.311,s*.372+.035*cos(a),1.065),(.267+.107*cos(a),s*.486,.781),
                 (.386+.198*sin(a),s*.751,.403+.273*sin(a))],[.018,.012,.008,.006,.001])
    # Side curtains of wedding tulle are open lattice rather than opaque cloth.
    for j in range(6):
        z=1.338-.041*j
        tube('C3B8A7',[(.593-.012*j-1.95*y*y,y,z+.056*y) for y in [-.245+i*.03 for i in range(11)]],.0015,4)
    part('body')
    bell([dry,clot,gristle],[(.706,.086,.114),(.827,.226,.228),(.961,.298,.339),
            (1.166,.26,.291)],24,folds=8,depth=.096)
    for s in sides:
        part(armkey('arm',s))
        # Tulle panels, openwork lattice and knotted pearl fringe.
        for j in range(5):
            y=(.242+.035*j)*s
            x=.193-.108*j
            u=.113*j
            end=.13+.071*j
            path=[(x,y,1.164),(x+.129,(.331+u*.59)*s,.838),
                  (x+.044,(.427+u*.46)*s,.667),(x-.208,(.348+u*.447)*s,.394),
                  (x-.32,(.507+.568*u)*s,end)]
            tube(sinew if j%2 else marrow,path,[.047,.056,.037,.031,.005],9)
            for k in range(4):
                ball(gold if j%2 else pearl,path[k+1],.018,7,5)
    part('extra')
    for j in range(19):
        a=tau*j/19
        path=[]
        for k in range(9):
            u=k/8
            path.append((.211*cos(a+u*2)-.11*u,.269*sin(a+u*.914)+.098*sin(8*u+a),
                         .979-u*(.831+.133*cos(j*2.39))))
        tube([dry,gristle,clot,marrow][j%4],path,[.027,.026,.022,.021,.016,.012,.01,.007,.001],6)
        ball(jade if j%4==0 else pearl,path[-1],.016,7,4)

    for j in range(9):
        a=tau*j/9
        end=rng.uniform(.026,.35)
        trail=[]
        for k in range(15):
            u=k/14
            trail.append((.211*cos(a+2*u)+.188+u*.24*sin(j),(.203+u*.33)*sin(a+2.8*u),1.095-u*(1.095-end)))
        tube([gristle,clot,'94625C'][j%3],trail,[.048-.037*k/14 for k in range(15)],9)
        for d in sides:
            tube('D3A08C',[V(v)+.025*(1-i/19)*V((sin(i*1.7),cos(i*1.7),0))*d for i,v in enumerate(trail)],.006,5)
    rags((0,0,1.151),.364,.426,.65,714,['B6AF9E','6B7170','A69E89'],28)

def plate():
    part('body')
    bell([black,ink,soot,black,coal],[(.634,.216,.254,-.133),(.761,.22,.252,-.113),
         (1.077,.152,.189,-.082),(1.267,.181,.239),
         (1.449,.211,.239,.032),(1.539,.128,.157,.048)],22,folds=7,depth=.055,tilt=.117)
    part('head')
    mask((.27,-.044,1.575),1.14,(-.165,.155,.068),'CCA792','plate')
    # The single aperture is sewn into a second skin across the bellows.
    for i in range(14):
        a=tau*i/14
        tube(dry,[(.291,.168*cos(a)-.038,1.574+.201*sin(a)),
            (.316,.196*cos(a)-.02,1.594+.22*sin(a)),(.161,.207*cos(a),1.581+.245*sin(a))],[.01,.005,.003])
    for j in range(8):
        y=-.09+j*.014
        tube(black,[(.449,y,1.463),(.465,y+.007,1.443),(.423,y+.008,1.414)],[.003,.004,.002])
    # Black velvet cloth curves over the crown, leaving the face exposed.
    part('body')
    bell([dust,black,soot,black,ink],[(.649,.233,.409,-.262),(.704,.241,.399,-.256),
         (1.262,.247,.339,-.055),(1.513,.228,.314,.012),
         (1.699,.209,.213,.114),(1.818,.104,.076,.135)],40,
         folds=10,depth=.081,wave=.113,tilt=.369)
    rags((-.213,0,.943),.244,.385,.652,91,[black,soot,coal,'30252B'],30)
    for s in sides:
        legs('watch',s)
        part('body')
        tube(soot,[(.216,.071*s,1.721),(.243,.189*s,1.569),(.272,.204*s,1.298),
                   (.092,.292*s,.914)],[.063,.081,.056,.021],11)
        part(armkey('arm',s))
        p=(.361,.473,1.46) if s>0 else (.405,-.367,1.06)
        bent_arm(black,(.073,.197*s,1.376),(-.033,.341*s,1.071),p,.124,True)
        if s>0:
            ball(sinew,p,.061)
            for j in range(4):
                z=1.435+j*.025
                tube(marrow,[(.344,.456,z),(.363,.512,z),(.441,.493,z),(.436,.443,z-.008)],[.015,.014,.011,.005])
        if s>0:
            rod(old,(.399,.462,1.217),(.399,.462,1.724),.026)
            rod(brass,(.398,.462,1.66),(.398,.462,1.746),.062)
            ball(silver,(.383,.462,1.769),(.051,.167,.167),18,8)
            hoop(brass,(.402,.462,1.769),.163,.163,.014,'X',22)
            ball(flame,(.453,.462,1.769),.068,12,8)

    part('extra')
    # Mahogany, seven concertina pleats, two hands beneath the baseboard.
    block(old,(.271,0,1.125),(.123,.594,.416))
    block(tan,(.381,0,.897),(.422,.658,.052))
    for j in range(7):
        t=j/6
        block(gristle if j%2 else dry,(.342+.044*j,0,1.116),
               (.054,.581-.184*t-.037*(j%2),.396-.085*t-.036*(j%2)))
    block(brass,(.652,0,1.123),(.037,.451,.371))
    block(old,(.673,0,1.123),(.018,.412,.319))
    for s in sides:
        for d in sides:
            ball(gold,(.694,.18*s,1.123+.133*d),.014,8,5)
        bent_arm(dry,(.021,.149*s,1.034),(.174,.273*s,.811),(.49,.303*s,.819),.092)
        ball(sinew,(.541,.311*s,.839),(.117,.07,.058),12,7)
        for j in range(4):
            x=.473+.042*j
            tube(marrow,[(x,.336*s,.821),(x,.364*s,.914),(x,.33*s,.958),
                 (x,.293*s,.97)],[.021,.017,.014,.007],7)
    for i,c in enumerate([black,gold,old,brass,black,gold]):
        x=.671+i*.033
        rod(c,(x,0,1.117),(x+.034,0,1.117),.144+.013*(i%2),24)
    ball(ink,(.87,0,1.117),(.061,.132,.132),24,12)
    hoop(old,(.92,0,1.117),.071,.069,.009,'X')
    for j in range(9):
        a=j*tau/9
        tube('615446',[(.93,.069*sin(a),1.117+.069*cos(a)),(.934,.035*sin(a+.35),1.117+.035*cos(a+.35))],[.006,.002],5)
    for j in range(24):
        a=tau*j/24
        rod(boot,(.766,.141*sin(a),1.117+.141*cos(a)),(.759,.159*sin(a),1.117+.159*cos(a)),.007,5)
    # Overlapping aperture leaves catch alternating glints at the lens.
    for i in range(10):
        a=tau*i/10
        tip=(.933,.026*cos(a+.42),1.117+.026*sin(a+.42))
        leaf=[tip,(.934,.081*cos(a),1.117+.081*sin(a)),
               (.931,.081*cos(a+.51),1.117+.081*sin(a+.51))]
        panel(soot if i%2 else coal,leaf,(.005,0,0))
    ball(jade,(.937,-.036,1.168),.014)
    ball(white,(.921,.075,1.125),.011)

    for j in range(16):
        x=.329+.019*j; t=j/16
        for d in sides:
            tube(sinew if j%3 else clot,[(x,-.29+.076*t,1.046),(x,.021*d,1.345-.046*t),
                 (x,.292-.074*t,1.021+.056*cos(j))],[.019,.008,.011],7)
    for d in sides:
        for i in range(13):
            u=i/12
            tube([dry,gristle,sinew][i%3],[(.229,d*.212,1.583-u*.19),(.298,d*(.39-.024*sin(i)),1.292-.139*u),
                (.511,d*(.329-.014*i*.37),1.237-.152*u),(.662,d*.209,1.222-.139*u)],
                 [.012,.006,.006,.002],5)
    # Long shutter-release tendon loops to his flash hand.
    for j in range(3):
        tube([gristle,dry,clot][j],[(.445,.271,.964),(.469,.424,.745),(.473,.508,.664),(.48,.587,.644+j*.026),
             (.481,.654,.677+j*.025),(.465,.729,.834),(.433,.71,1.12),(.417,.617,1.33),(.441,.469,1.454)],
             [.021,.018,.012,.011,.013,.009,.016,.014,.012])
    part('armR')
    reach((.405,-.367,1.06),-1,1.46,marrow)

if __name__=='__main__':
    reset_scene()
    for i,builder in enumerate((sweep,veil,plate)):
        make(builder.__name__,(0.,2.8*i,0.),builder)
    polish()
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'lastcall.blend'),compress=True)
    export_meshes('lastcall')
    bake_tint('lastcall')

