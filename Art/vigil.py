"""Three apparitions of Saint Orra: dry shade, midnight and storm.
Build via Blender -b --factory-startup -P Art/vigil.py.
"""
import sys
from pathlib import Path
from math import pi, sin, cos, tau
import bpy
from mathutils import Vector as V

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
from cast import (make,reset_scene,part,armkey,ball,bell,block,glove,gem,
                  panel,shell,rod,tube,hoop,studs,sides,ink,brass,gold,copper,black,
                  cream,white,wet,navy,leather,amber,flame,plum,wine,blue,steel,
                  silver,jade,teal,boot,bruise,violet,old,ochre)
from export_meshes import export_meshes
from lastcall import polish, bake_tint, bent_arm
from lastcall import mask, reach, rags, dry, gristle, clot, marrow, sinew
from random import Random

bone='D5C4B5'
bluegrey='515765'
ash='817D78'
soot='201B23'
sienna='934431'
cinder='342435'
gilt='E0AD6E'
sallow='BD9F94'


def moth():
    part('body')
    ball(soot,(-.068,0,.627),(.211,.19,.368),16,10,(0,.39,0))
    for j in range(6):
        t=j/5
        ball((ink,old)[j%2],(-.114-.236*t,0,.537-.431*t),
             (.171-.123*t,.146-.093*t,.126-.047*t),13,8,(0,.46,0))
    # The larva still holds its last match. Wax has eaten the face away.
    rng=Random(260)
    for i in range(38):
        a=i*2.4
        r=rng.uniform(.15,.34)
        tube([dry,soot,clot,cinder,ash][i%5],[(.026,0,.817),(.037+.17*cos(a),.17*sin(a),.761),
            (.042+r*cos(a),r*sin(a),.584+rng.uniform(-.185,.141))],[.029,.021,.001])
    part('head')
    mask((.112,0,.917),1.15,(.23,-.42,.14),'9C7964','moth')
    for j in range(23):
        a=j*tau/23
        r=.169+.023*cos(6*a)
        x=.117+r*cos(a); y=r*sin(a)
        t=rng.uniform(.043,.309)
        h=1.129-.017*cos(a*4)
        tube(['9E836C','D1B495','A18C73'][j%3],[(.076,0,1.052),(x,y,h),(x+.021,y+.015,h-t)],[.05,.043,.006])
        ball('BDAB8F',(x+.021,y+.015,h-t),.013,7,4)
    # Ruined wick sits on top of the head.
    tube(soot,[(.104,0,1.003),(.112,0,1.117),(.119,0,1.241),(.096,-.027,1.284)],[.037,.026,.02,.006])
    tube(amber,[(.119,0,1.197),(.105,.009,1.276),(.143,.035,1.415)],[.019,.037,.001],8)
    for j in range(4):
        tube([clot,old,soot,dry][j],[(.26,-.011,.868),(.352+j*.007,-.016,.761),
             (.393,.014,.557),(.476,.021,.466),(.535,.023,.543+j*.02)],[.019,.012,.009,.007,.001])
    for s in sides:
        part('head')
        tube(dry,[(.166,.117*s,.981),(.357,.192*s,1.194),(.334,.307*s,1.361),(.183,.429*s,1.537+.041*s)],
             [.021,.017,.011,.002])
        for j in range(15):
            p=V((.352-j*.0035,s*(.204+j*.009),1.213+j*.012))
            rod(ash,p,p+V((.005,.105*s,.054*sin(j))),(.007,.001),5)
        part(armkey('arm',s))
        p=(.39,s*.267,.398)
        bent_arm(boot,(.0,s*.158,.729),(.125,s*.368,.514),p,.074)
        rod(brass,(.299,s*.3,.444),p,(.041,.058))
        reach(p,s,1.31,'B09579')
        if s<0:
            rod(old,(.496,-.301,.087),(.451,-.3,.51),.008)
            ball(clot,(.451,-.3,.511),.021)
        part(armkey('wing',s))
        # Scalloped silk, charcoal, and gaslamp eyespots on both sides.
        def pt(y,z,bias=0):
            return (-.09-.143*y+bias,y*s,z)
        for upper in (False,True):
            profile=([(0.151,.787),(.38,1.097),(.81,1.322),(1.164,1.46),
                  (1.291,1.396),(1.32,1.169),(1.28,1.041),(1.15,1.039),
                  (1.084,.924),(.976,.941),(.914,.816),(.788,.819),(.699,.75),
                  (.546,.734),(.408,.696)] if upper else
                 [(.132,.749),(.559,.906),(.921,.804),(1.034,.64),(.939,.593),
                  (.976,.474),(.828,.474),(.793,.346),(.643,.368),(.61,.25),
                  (.517,.248),(.39,.063),(.348,.238),(.241,.428)])
            # The membrane has pulled apart on one side, exposing long
            # phalanges and radial nerve bundles. Scorched lamellae hang loose.
            edge=[]
            for j,(y,z) in enumerate(profile):
                if s>0 and j in [6,8,10]:
                    y=.67*y+.065
                    z=.74+(z-.74)*.62
                edge.append((y,z))
            for j,((y,z),(v,w)) in enumerate(zip(edge,edge[1:])):
                center=V(pt(.164,.758))
                A=V(pt(y,z)); B=V(pt(v,w))
                col=([dry,'513031','703D3A',clot] if upper else [ink,'302028',soot])
                if (s>0 and j in [8,11]) or (s<0 and j==6 and not upper): continue
                # A bowed membrane between two radial veins. The silk
                # wrinkles at the root and billows toward the torn fringe.
                rows=[]
                for u in (.003,.139,.316,.529,.682,.887,1.):
                    row=[]
                    for v in (0.,.195,.46,.79,1.):
                        p=center.lerp(A.lerp(B,v),u)
                        p.x+=(.047*sin(pi*v)+.058*sin(3.07*u+.38*j))*sin(pi*u)
                        p.z+=.021*sin(pi*v)*u
                        row.append(p)
                    rows.append(row)
                tone=col[j%len(col)]
                shell(rows,tone,False,False)
                shell([list(reversed(r)) for r in rows],tone,False,False)
                for i in (0,2):
                    tube(dry if i==0 else cinder,[row[i]+V((.004,0,0)) for row in rows],
                         [.009,.008,.007,.006,.004,.003,.001],5)
                if j%2:
                    tube(marrow if j==3 else dry,[center,A.lerp(center,.54)+V((.025,0,.028)),A],
                         [.029,.013,.003],6)
                for t in range(4):
                    D=A.lerp(B,t/4)
                    F=D.lerp(center,rng.uniform(.12,.38))
                    tube([soot,clot,'814337'][t%3],[F+V((.024,0,0)),D,D+V((.027,s*.019,-rng.uniform(.012,.169)))],
                        [.006,.011,.0008],5)
            for j in range(29):
                # Fine dull silver scales gather around the strongest ribs.
                i=rng.randrange(1,6)
                edgept=V(pt(*edge[i],.023))
                base=V(pt(.17,.76,.019))
                flake=base.lerp(edgept,rng.uniform(.25,.96))
                ball([ash,clot,'9B5642'][j%3],flake,(.011,.018,.011),6,4)
            # Bare fingers growing past the broken leading edge.
            if upper:
                for j in range(4):
                    H=1.43+.066*sin(j*1.47)
                    tube([dry,gristle,'A4846E',clot][j],[pt(.13,.809),pt(.583,1.232,.011),
                        pt(1.033,1.403,.029),pt(1.336+.079*j,H,.051),pt(1.307+.075*j,H-.138-j*.048,.044)],
                        [.037,.029,.016+.004*j,.014,.002])
                # An ossified lamp cage set into one wing.
                if s<0:
                    ball(old,pt(.849,1.106,.041),(.049,.156,.148),13,8)
                    ball(soot,pt(.849,1.106,.06),(.041,.128,.121),12,8)
                    tube(amber,[pt(.85,1.016,.115),pt(.857,1.093,.12),pt(.823,1.206,.11)],[.024,.047,.001])
                    for j in range(5):
                        y=.85+.049*(j-2)
                        rod(boot,pt(y,.993,.141),pt(y,1.215,.141),.009)

def knell():
    part('body')
    # Faded striped silk becomes tattered mist towards his feet.
    bell([bluegrey,blue,navy,black,ink,bluegrey],
         [(.292,.394,.437,-.136),(.362,.391,.436,-.153),(.453,.37,.414,-.128),
          (1.071,.169,.236,-.071),(1.364,.189,.219,-.04),(1.612,.203,.301),
          (1.802,.163,.252,.043)],56,folds=14,depth=.087,wave=.092)
    for j in range(23):
        a=tau*j/23
        tube((steel,bluegrey,wet)[j%3],[(-.091+.319*cos(a),.372*sin(a),.483),
               (-.17+.386*cos(a),.437*sin(a),.255),
               (-.302+.401*cos(a),.441*sin(a),.11+.096*sin(5*a))],
             [.069,.04,.001],6)
    # Church bell fused to the stooped back.
    bell([old,gold,copper,brass,old,brass,gold],
          [(.831,.447,.447),(.878,.457,.457),(.903,.441,.441),(1.09,.339,.339),
           (1.475,.271,.271),(1.593,.242,.242),(1.692,.154,.154),(1.734,.082,.082)],
          32,x=-.423)
    for z,r in ((.93,.432),(1.013,.395),(1.476,.278),(1.536,.264)):
        hoop(gold,(-.423,0,z),r,r,.015,n=28)
    hoop(old,(-.423,0,1.751),.129,.119,.034,'Y')
    rod(black,(-.423,0,.844),(-.423,0,.679),.056)
    ball(brass,(-.423,0,.665),.099)
    for j in range(8):
        a=j*tau/8
        ball(teal,(-.423+.304*cos(a),.304*sin(a),1.255),(.069,.074,.114))
    for s in sides:
        panel(steel,[(.182,.228*s,1.691),(.211,.065*s,1.787),
                   (.201,.033*s,1.173),(.229,.164*s,1.514)])
        rod(brass,(-.301,.288*s,1.578),(.178,.206*s,1.604),.031)
        studs(gold,(.107,.048*s,1.086),(.173,.046*s,1.447),6,.016)
    rags((-.164,0,.562),.368,.416,.486,27,[black,soot,'4B4240',boot],49)
    rags((0,0,1.692),.197,.288,.57,31,[black,soot,'523F3B',boot],22)
    # A ragged procession of funeral tokens sewn to the skirt.
    for j in range(13):
        y=-.283+.047*j; x=.201-.83*y*y
        z=.492+.099*sin(5*j)
        tube(dry,[(.128,.067*y,1.035),(x,y,z+.147),(x+.024,y,z)],.004,4)
        rod(old,(x+.024,y,z+.036),(x+.024,y,z-.047),.008)
        rod(old,(x+.024,y-.026,z+.014),(x+.024,y+.026,z+.014),.006)
    # Repeated tolls have dislocated the jaw. Its clapper is attached to
    # the same rigging as the bell on the sexton's shoulders.
    part('head')
    tube(dry,[(0,0,1.571),(.095,.033,1.828),(.25,-.04,1.946)],[.165,.089,.121])
    f=mask((.245,-.05,1.937),1.22,(-.246,.12,-.118),'A28A7C','knell')
    ball(old,f(.175,.004,-.157),.049)
    tube(clot,[f(.171,0,-.095),f(.215,0,-.18),(.443,-.096,1.47),(.374,-.101,1.332)],
         [.024,.031,.019,.012],9)
    bell([black,dry,black,boot,black],[(2.082,.248,.239),(2.109,.253,.228),
         (2.132,.154,.173),(2.23,.162,.164),(2.312,.109,.139)],29,x=.169,y=-.021,folds=11,depth=.04,wave=.031)
    rng=Random(268)
    for j in range(25):
        y=rng.uniform(-.249,.231)
        x=.112+rng.uniform(-.017,.037)
        s=-1 if y<0 else 1
        tube([ink,soot,dry,ash][j%4],[(x,0,2.106),(x,y,2.056),(x,y*1.09,1.88),
             (.185,.258*s,1.64+rng.uniform(-.21,.13))],[.017,.011,.006,.001])
    # Long, salt-stiffened side whiskers follow the fallen jaw.
    for s in sides:
        for j in range(16):
            u=j/15
            l=rng.uniform(.146,.31)
            root=V(f(.142-.066*u,(.026+.085*u)*s,-.046+.075*u))
            tube([ash,'8C8076','AA9F8F',dry,'B5A895'][j%5],[root,
                 root+V((.024,.047*s,-.028)),root+V((.052,.089*s,-.414*l)),
                 root+V((.024,.092*s,-l)),root+V((-.037,.123*s,-1.119*l))],
                 [.019,.013,.008,.006,.001],6)
    for s in sides:
        # Corroded hooks suspend the bell by the two corners of his mouth.
        for j in range(3):
            a=.042+j*.012
            tube([gristle,clot,'976554'][j],[f(.131,a*s,-.111),f(.114,(a+.055)*s,-.135),
                (.144,.258*s,1.643+j*.051),(-.352,.306*s,1.528+j*.048)],[.007,.012,.015,.008])
        part('body')
        for j in range(7):
            t=j/6
            tube([dry,marrow,'B09682'][j%3],[(-.355,s*.271,1.426-.064*j),
                (-.035,s*(.359-.076*t),1.467-.083*j),(.201,s*.181,1.473-.069*j),
                (.25,s*(.026+.066*t),1.529-.068*j)],[.029,.037,.016,.003])
        tube(clot,[(.071,.091*s,1.629),(.237,.021*s,1.423),(.211,.04*s,1.134),
             (.229,.091*s,.839),(.283,.128*s,.438)],[.026,.055,.043,.018,.001])
        part(armkey('arm',s))
        p=(.482,.317,1.288) if s>0 else (.253,-.463,.993)
        bent_arm(ink,(.047,.258*s,1.642),(.081,.409*s,1.215),p,.151,True)
        ball(wet,(.043,.276*s,1.578),(.134,.131,.182))
        reach(p,s,1.48 if s>0 else 1.94,'9F8275')
        rags((.071,.394*s,1.266),.107,.106,.272,15+s,[ink,dry,black],15)
        if s<0: continue
        hoop(brass,(.533,.314,1.103),.181,.171,.019,'X')
        for j in range(7):
            a=(j-3)*.339
            y=.314+.181*sin(a)
            z=1.099-.171*cos(a)
            x=.552
            h=z-.246-.074*cos(2*j)
            hoop(gold,(x,y,z),.032,.043,.009,'X',12)
            rod(brass,(x,y,z-.041),(x,y,h),.014)
            block(gold,(x,y+.024,h+.014),(.034,.065,.027))
            block(brass,(x,y+.016,h+.056),(.027,.041,.014))



stone='706D62'
worn='A39A88'
moss='58774F'
algae='2C5346'
verdure='83AB62'

def gutter():
    part('body')
    ball(stone,(-.089,0,.668),(.619,.391,.392),14,9,(0,-.316,0))
    tube(stone,[(.188,0,.586),(.274,0,.833),(.344,0,1.021)],
         [.293,.358,.246],16)
    for j in range(6):
        ball(algae,(-.154+.076*j,.064*sin(j),1.062+.037*sin(j)),
             (.131,.197-.013*j,.076),8,5)
    for s in sides:
        ball(stone,(-.422,.251*s,.478),(.328,.237,.354),11,7)
        tube(worn,[(-.311,.348*s,.568),(-.576,.366*s,.232),(-.321,.383*s,.096)],
              [.159,.111,.088],16)
        ball(stone,(-.297,.403*s,.109),(.204,.167,.098))
        for j in range(3):
            ball(worn,(-.161,.326*s+.066*s*j,.073),(.091,.053,.07),7,5)
    part('tail')
    tube(algae,[(-.497,0,.51),(-.864,0,.398),(-1.126,.021,.563),(-1.184,.092,.893),
                (-.93,.126,1.086),(-.831,.148,.947)],
         [.201,.178,.137,.104,.076,.045],16)
    for i in range(7):
        t=(i-3)/3
        rod(stone,(-.836,.148,.957),(-.947,.174+t*.234,.683+.072*t*t),
            (.069,.024),7)
    for i in range(8):
        a=pi*i/7
        ball(moss,(-.894-.322*sin(a),.071,.702-.283*cos(a)),(.09,.116,.089),7,5)
    part('head')
    # A cathedral spout. A human face has grown through the glaze, with
    # impossibly large fluted ears and a lead drain replacing its lower jaw.
    rng=Random(817)
    ball(stone,(.428,.013,.963),(.249,.224,.226),13,9)
    face=mask((.594,.017,1.023),1.54,(-.147,-.17,-.245),'99917D','gutter')
    for k in range(17):
        a=k*.43
        tube((gristle,clot,stone)[k%3],[(.681,.139*sin(a),.88+.139*cos(a)),
             (.848,.126*sin(a)-.019,.869+.124*cos(a)),(.942,.116*sin(a)-.017,.843+.093*cos(a))],[.018,.012,.003])
    # A warped lead spout emerges in an oval from the distended jaw.
    drain=[]
    for x,z,w,h in ((.711,.907,.091,.073),(.781,.893,.097,.082),(.811,.901,.11,.087),
                    (.835,.881,.097,.074),(.924,.867,.112,.093),(.981,.856,.129,.102),
                    (1.019,.849,.112,.076),(1.024,.849,.089,.062),(.971,.862,.083,.054)):
        row=[]
        for i in range(22):
            a=tau*i/22
            v=1+.094*cos(5*a+.18)
            row.append((x+.01*cos(a)+.014*sin(a),-.024+w*v*cos(a),z+h*v*sin(a)))
        drain.append(row)
    shell(drain,[stone,bluegrey,old,dry,algae,worn,bluegrey,ink])
    for j in range(9):
        a=tau*j/9
        u=V((0,cos(a),sin(a)))
        tube([stone,algae,worn][j%3],[V((.701,-.021,.925))+.112*u,
                  V((.796,-.021,.901))+.095*u,V((.914,-.021,.883))+.099*u,
                  V((1.002,-.021,.853))+.116*u],[.012,.015,.011,.007],6)
    for j in range(9):
        y=-.102+j*.018
        z=rng.uniform(.125,.635)
        tube([algae,'878978',clot,teal][j%4],[(1.,y,.785),(1.013,y,.776),(1.016,y,z)],
             [.012,.008,.001],5)
        ball('87AF9D',(1.016,y,z-.047),(.009,.009,.026),6,4)
    for s in sides:
        part('head')
        # Asymmetric helix, concha, bifurcated antihelix and perforated lobe.
        c=V((.427,.308*s,1.032))
        size=1 if s>0 else 1.43
        def ear(y,z,x=0):
            return c+V((x-.23*y,(y+.29*z)*s*size,z*size))
        ball(dry,c,(.113,.151*size,.265*size),17,11,(-.24*s,.18,.18*s))
        ball(clot,ear(.019,.034,.087),(.066,.093*size,.189*size),14,9,(-.24*s,.18,.18*s))
        path=[]
        for k in range(28):
            a=k/27*1.93*pi-.64
            path.append(ear(.173*cos(a)*(.94+.24*sin(a)),.268*sin(a),.09))
        tube('AA9381',path,[.034+.013*sin(k*.48) for k in range(28)],9)
        tube('826257',[ear(.038,-.176,.133),ear(.094,-.034,.167),ear(.043,.089,.168),ear(-.037,.167,.133)],[.031,.025,.022,.009])
        tube('826257',[ear(.091,-.072,.16),ear(.074,.14,.16),ear(.112,.169,.14)],[.029,.019,.003])
        tube(dry,[ear(-.037,-.118,.158),ear(-.052,-.044,.179),ear(.01,-.074,.182)],[.052,.034,.007])
        for j in range(29):
            a=j*2.49
            u=V((.396,.193*s,1.138))
            scale=rng.uniform(.139,.425)
            tube((stone,algae,dry,clot)[j%4],[u,u+V((-.063,.171*s,.215*sin(a))),
                u+V((-.194,scale*s,.269*sin(a))),u+V((-.281,1.18*scale*s,.515*sin(a)))],[.031,.019,.012,.001])
        # Moss and calcified blisters trail out of the cartilage.
        for j in range(20):
            t=rng.random()*pi
            ball((moss,stone,algae,gristle)[j%4],ear(.154*cos(t),.274*sin(t),.129),
                 rng.uniform(.011,.049),7,4)
        part(armkey('arm',s))
        y=.383*s
        tube(stone,[(.169,.24*s,.823),(.153,y,.496),(.461,.425*s,.208),
                    (.457,.439*s,.098)],[.183,.134,.097,.112],16)
        ball(worn,(.504,y,.111),(.183,.149,.099))
        for k in range(5):
            z=.689-.127*k
            tube([dry,gristle,stone][k%3],[(.349,.276*s,z+.131),(.288,.427*s,z),
                    (.334,.518*s,z-.029),(.377,.379*s,z-.205)],[.019,.032,.013,.001])
        # A second arm presses the ear to the masonry to hear through it.
        if s>0:
            bent_arm(dry,(.123,.199,.748),(.121,.633,.493),(.479,.596,1.032),.098)
            for j in range(4):
                tube('A48D79',[(.479,.596,1.032),(.496,.55,1.019+j*.047),
                    (.507,.446,1.037+j*.053),(.576,.408,1.076+j*.053)],[.028,.017,.013,.006])
        for i in range(4):
            v=y+(i-1.5)*.071
            ball(stone,(.651,v,.085),(.094,.052,.067))
            rod(bluegrey,(.681,v,.08),(.762,v,.014),(.034,.008),7)
        vine=[(.254,y,.742),(.271,y+s*.091,.663),(.19,y+s*.171,.542),
              (.157,y+s*.161,.309),(.259,y+s*.121,.134)]
        tube(algae,vine,[.022,.017,.018,.014,.005])
        for i,(x,v,z) in enumerate(vine[1:]):
            ball(moss if i%2 else verdure,(x,v,z),(.057,.019,.096),7,5,
                 (.057*s,.537*(1-2*(i%2)),0))
        part(armkey('wing',s))
        # Broken rain-spotted stone vanes, shorter on one side.
        shoulder=V((-.178,s*.242,.845))
        w=.628 if s<0 else .781
        peak=V((-.508,s*w,1.554 if s>0 else 1.339))
        rod(stone,shoulder,peak,(.137,.037),9)
        if s<0:
            for j in range(9):
                u=shoulder.lerp(peak,j/9)
                tube([dry,gristle,marrow][j%3],[u,u+V((-.144,-.132,.067)),
                    u+V((-.31,-.22,.219+.165*cos(j*3.4)))],[.057,.026,.001])
            continue
        for j in range(6):
            t=j/6
            p=shoulder.lerp(peak,t)
            q=V((p.x-.285+.084*sin(j*2),s*(abs(p.y)+.274+.12*cos(j)),
                 p.z-.208+.15*t+.037*sin(j)))
            tube((bluegrey,stone,worn)[j%3],[p,(p+q)*.5+V((0,0,.033)),q],
                 [.087,.117,.047 if j%3==0 else .014],10)
            ball(moss,(p.x-.02,p.y,p.z+.104),(.065,.083,.036),7,4)
    part('body')
    for i in range(11):
        x=-.56+.064*i
        z=.854+.16*sin(i*.227)
        tube((worn,dry,marrow)[i%3],[(x,0,z-.206),(x,.021,z+.113),
             (x-.18,.051*sin(5*i),z+.15+rng.uniform(.01,.23))],[.085,.037,.001])



if __name__=='__main__':
    reset_scene()
    for j,actor in enumerate((moth,knell,gutter)):
        make(actor.__name__,(0.,j*3.3,0.),actor)
    bpy.context.preferences.filepaths.save_version=0
    polish()
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/'vigil.blend'),compress=True)
    export_meshes('vigil')
    bake_tint('vigil')

