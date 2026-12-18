"""Saint Orra's street fittings and stage props. Unit scale in metres.

Run from the project root: blender -b --factory-startup -P Art/relics.py
"""
import random
import sys
from math import pi, sin, cos, tau
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from district import Stock, lantern
from export_meshes import export_meshes

rng = random.Random(1089)


def radial(m,mat,x,y,z,r,d,n=12):
    m.panel(mat,x,d,[(y+r*cos(i*tau/n),z+r*sin(i*tau/n)) for i in range(n)])


def decal(m,mat,x,y,z,w,h):
    m.panel(mat,x,.012,[(y+w,z),(y,z+h),(y-w,z),(y,z-h)])


def candle(m,x,y,z,h=.17,r=.031):
    """Cast candle, cup, dripped tallow and two-tone light."""
    m.spindle('Brass',x,y,[(z,r*1.53),(z+.012,r*1.96),(z+.045,r*1.42)])
    m.spindle('Lace',x,y,[(z+.033,r),(z+h-.015,r*1.062),(z+h,r*.962),
                            (z+h-.008,r*.667)])
    for a in (.86,5.91):
        m.spindle('Petal',x+r*cos(a),y+r*sin(a),
                  [(z+h*.716,r*.117),(z+h-.006,r*.154)],5)
    m.spindle('Amber',x,y,[(z+h,.004),(z+h+.016,.018),
                            (z+h+.039,.017),(z+h+.087,.001)],6)


def winch(m):
    m.taper('Iron',[(0,0,0,.81,1.013),(0,0,.068,.81,1.013),(0,0,.15,.64,.862)])
    m.box('Oxide',-.045,0,.534,.541,.69,.836)
    m.box('IronBlue',-.059,0,.345,.571,.742,.306)
    for y in (-.351,.351):
        m.spindle('Iron',-.136,y,[(.146,.095),(.228,.08),(.786,.076),(.951,.099)])
        for z in (.216,.708):
            m.spindle('Copper',-.136,y,[(z,.103),(z+.037,.102)])
        m.box('IronBlue',.18,y,.558,.097,.077,.77)
        for x in (-.289,.278):
            m.spindle('Brass',x,y*1.18,[(.063,.042),(.112,.042)],6)
    for j in range(5):
        m.box('Ink',.24,0,.277+j*.032,.048,.402,.023)
        m.box('Patina',.27,0,.28+j*.032,.015,.409,.007)
    m.box('Iron',-.045,0,.967,.657,.857,.076)
    m.box('Brass',-.045,0,1.009,.67,.865,.025)
    # Copper feed line with a pair of bolted collars.
    m.path('Copper',[(-.369,0,.081),(-.452,0,.183),(-.452,0,.923),
                     (-.397,0,1.091),(-.294,0,1.112)],.119)
    for z in (.283,.781):
        m.spindle('Patina',-.452,0,[(z,.132),(z+.043,.132)],8)
    for t in (-1,1):
        m.box('Tarnish',-.037,.348*t,.527,.412,.072,.639)
        m.box('Oxide',-.037,.371*t,.527,.344,.051,.554)
        for j in range(4):
            m.box('Patina',-.073,.404*t,.375+j*.098,.238,.017,.029)
    # Pressure chamber and gauge
    m.spindle('Copper',-.225,0,[(1.017,.197),(1.232,.204),(1.386,.118),(1.449,.066)],12)
    for z in (1.051,1.193):
        m.spindle('Tarnish',-.225,0,[(z,.227),(z+.043,.227)],12)
    m.path('Brass',[(-.232,0,1.103),(-.232,.384,1.103),(-.232,.384,1.354),
                    (-.151,.384,1.447),(.237,.384,1.526)],.058)
    start=len(m.verts)
    yc=.364
    zc=1.483
    radial(m,'Brass',-.037,yc,zc,.179,.148,20)
    radial(m,'Ink',.041,yc,zc,.159,.021,20)
    radial(m,'Lace',.056,yc,zc,.139,.013,20)
    for i in range(13):
        a=pi*(i/9-.168)
        m.beam('Velvet' if i<3 else 'Iron',(.072,yc+.089*cos(a),zc+.089*sin(a)),
               (.072,yc+.131*cos(a),zc+.131*sin(a)),.009)
    m.beam('Maroon',(.077,yc-.014,zc-.014),(.077,yc+.065,zc+.088),.016)
    radial(m,'Iron',.076,yc,zc,.022,.027,6)
    for idx in range(start,len(m.verts)):
        x,y,z=m.verts[idx]
        m.verts[idx]=(x+.316,y+.026,z+.062)
    # Relief gear, stepped enamel wheel, offset grip.
    radial(m,'Iron',.205,0,1.154,.214,.182,18)
    radial(m,'Tarnish',.251,0,1.154,.234,.083,18)
    for j in range(16):
        a=j*tau/16
        m.beam('Brass',(.25,.22*cos(a),1.154+.22*sin(a)),
               (.25,.261*cos(a),1.154+.261*sin(a)),.097,.05)
    radial(m,'Brass',.303,0,1.154,.118,.183,12)
    m.arch('Brass',.393,0,1.154,.421,.421,.078,.052,32,0,tau)
    m.arch('Velvet',.401,0,1.154,.445,.445,.062,.053,32,0,tau)
    m.arch('Gold',.435,0,1.154,.436,.436,.009,.01,32,0,tau)
    for j in range(8):
        a=j*tau/8
        m.beam('Brass',(.385,.064*cos(a),1.154+.064*sin(a)),
               (.385,.414*cos(a),1.154+.414*sin(a)),.047,.039)
        radial(m,'Or',.428,.384*cos(a),1.154+.384*sin(a),.031,.031,8)
    radial(m,'Gold',.413,0,1.154,.097,.072,12)
    radial(m,'Iron',.449,0,1.154,.056,.043,6)
    radial(m,'Brass',.501,.271,1.425,.036,.163,8)
    radial(m,'Walnut',.557,.271,1.425,.048,.121,8)
    radial(m,'Gold',.619,.271,1.425,.042,.019,8)
    # Lit slot at the foot of the machine.
    m.box('Brass',.245,0,.65,.047,.275,.136)
    m.box('Flame',.273,0,.65,.03,.223,.086)
    for y in (-.083,0,.083):
        m.box('Iron',.293,y,.65,.028,.019,.112)


def shelter(m):
    """An old sheltered chair ringed by vigils in a tiny gothic niche."""
    m.taper('Stone',[(0,0,.0,1.357,1.744),(0,0,.052,1.357,1.744),
                     (0,0,.107,1.263,1.638)])
    m.box('Walnut',-.49,0,.853,.208,1.577,1.491)
    m.box('Maroon',-.368,0,.956,.074,1.354,1.34)
    m.panel('Walnut',-.49,.208,[(.799,1.573),(0,2.346),(-.799,1.573)])
    m.panel('Maroon',-.38,.083,[(.708,1.573),(0,2.226),(-.708,1.573)])
    radial(m,'Brass',-.338,0,1.748,.222,.09,16)
    radial(m,'Walnut',-.284,0,1.748,.169,.029,16)
    for i in range(8):
        a=i*tau/8
        m.beam('Or',(-.258,.047*cos(a),1.748+.047*sin(a)),
               (-.258,.193*cos(a),1.748+.193*sin(a)),.021)
    radial(m,'Or',-.26,0,1.748,.065,.072,8)
    m.box('Burl',.041,0,.522,.684,.846,.088)
    m.taper('Velvet',[(.047,0,.561,.683,.839),(.047,0,.643,.609,.781)])
    m.box('Wine',-.259,0,1.003,.114,.734,.799)
    m.arch('Velvet',-.253,0,1.39,.307,.086,.158,.082)
    for i in range(3):
        for j in range(3):
            radial(m,'Brass',-.192,(i-1)*.203,.819+j*.206,.014,.028,7)
    # Bargeboards, turned legs, brass piping, candle shelves
    for s in (-1,1):
        for x in (-.32,.312):
            m.spindle('Varnish',x,.391*s,[(.08,.059),(.17,.043),(.236,.061),
                      (.41,.033),(.454,.067),(.826,.049),(.891,.074),(.95,.04)])
        m.box('Oak',.0,.39*s,.884,.794,.117,.067)
        m.box('Brass',.029,.391*s,.849,.752,.083,.018)
        m.box('Tarnish',-.256,.402*s,1.112,.175,.102,.857)
        m.box('Walnut',.002,.624*s,.339,.974,.365,.479)
        m.box('Brass',.0,.623*s,.596,.997,.372,.071)
        m.box('Varnish',.49,.627*s,.32,.067,.279,.34)
        decal(m,'Gold',.535,.627*s,.336,.089,.127)
        m.spindle('Varnish',.382,.751*s,[(.594,.082),(.789,.061),(1.606,.052),
                                          (1.699,.089),(1.795,.076)],8)
        m.spindle('Gold',.382,.751*s,[(1.584,.067),(1.648,.091)],8)
        m.beam('Slate',(-.675,.066*s,2.42),(.633,.066*s,2.42),.151,.157)
        m.beam('Slate',(-.682,0,2.422),(-.682,.889*s,1.632),.091)
        m.beam('Slate',(.566,0,2.422),(.566,.889*s,1.632),.127)
        m.beam('Gold',(.641,0,2.38),(.641,.886*s,1.593),.035)
        m.beam('Tarnish',(.641,0,2.448),(.641,.886*s,1.661),.023)
        # Scallops and pendants trace the fascia.
        for j in range(4):
            v=(.113+j*.21)*s
            h=2.369-.888*abs(v)
            m.arch('Brass',.58,v,h,.118,.162,.051,.032,8,pi,tau)
            m.spindle('Gold',.578,v,[(h-.239,.005),(h-.198,.028),
                                       (h-.186,.026),(h-.129,.014)],6)
        # Cast iron braces supporting the roof.
        m.path('Tarnish',[(.394,.753*s,1.273),(.394,.714*s,1.47),
                           (.394,.628*s,1.632),(.394,.412*s,1.785),
                           (.394,.288*s,2.168)],.042)
        for x in (-.459,-.234,-.021,.212,.425):
            m.beam('IronBlue',(x,.891*s,1.672),(x,0,2.508),.024,.064)

        m.beam('Slate',(-.069,.894*s,1.632),(-.069,0,2.452),1.28,.089)
        for i in range(6):
            x=-.216+.243*(i//2)
            y=s*(.554+.127*(i%2))
            candle(m,x,y,.634,.18+.184*rng.random(),.035)
        for j in range(3):
            candle(m,.548,s*(.47+.116*j),.105,.114+rng.random()*.103,.031)
    m.box('Gold',-.068,0,2.508,1.357,.133,.085)
    m.spindle('Brass',.561,0,[(2.393,.047),(2.561,.029),(2.628,.063),(2.748,.007)])


def plaque(m):
    m.spindle('Oxide',0,0,[(0,.217),(.078,.217),(.179,.173),(.366,.121),
              (.404,.167),(.518,.101),(.609,.066),(2.823,.066),(2.919,.117)],10)
    m.spindle('Brass',0,0,[(2.893,.146),(2.946,.136),(2.971,.08),
                            (3.061,.146),(3.124,.135),(3.263,.009)],10)
    for j,(h,s,a) in enumerate(((2.684,1,0),(2.271,-1,0),(1.864,1,-.686))):
        start=len(m.verts)
        def arrow(mat,x,d,shrink):
            yz=[(.053,.146),(1.107,.146),(1.19,.204),(1.563,0),(1.19,-.204),
                (1.107,-.146),(.053,-.146)]
            m.panel(mat,x,d,[(s*(.779+(y-.779)*shrink),h+z*shrink)
                               for y,z in yz[::-s]])
        arrow('Brass',0,.112,1.)
        for side in (-1,1):
            arrow(('Oxide','IronBlue','Wine')[j],.056*side,.024,.888)
            for k in range(3):
                decal(m,'Or' if k==j else 'Brass',.069*side,s*(.47+.195*k),h,.046,.06)
            for k in (1.067,1.182):
                m.path('Lace',[(side*.082,k*s,h-.073),(side*.082,(k+.091)*s,h),
                               (side*.082,k*s,h+.073)],.027)
            for t in (-1,1):
                m.box('Gold',side*.081,.626*s,h+.094*t,.008,.707,.013)
        for idx in range(start,len(m.verts)):
            x,y,z=m.verts[idx]
            m.verts[idx]=(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z)
        m.spindle('Tarnish',0,0,[(h-.178,.09),(h+.178,.09)])
        m.spindle('Gold',0,0,[(h+.154,.103),(h+.19,.103)])
    m.spindle('Brass',0,0,[(.391,.182),(.453,.156)])


def coffin(m):
    def case(mat,z1,z2,s,t):
        xy=[(1.01,-.233),(1.01,.233),(-.556,.406),(-1.013,.308),
            (-1.013,-.308),(-.556,-.406)]
        m.loft(mat,[[(x*k,y*k,z) for x,y in xy] for k,z in ((s,z1),(t,z2))])
    case('Iron',.011,.07,1.025,1.012)
    case('Tin',.059,.081,1.019,1.019)
    case('Pall',.079,.473,.987,1.009)
    case('Lead',.432,.454,1.016,1.016)
    case('Ebony',.461,.487,1.031,1.031)
    case('Brass',.487,.497,1.022,1.022)
    case('Tar',.497,.583,1.019,.911)
    case('Tarnish',.582,.591,.915,.915)
    case('Pall',.59,.616,.884,.863)
    m.box('Tarnish',-.341,0,.618,.321,.208,.019)
    m.box('Gold',-.341,0,.629,.284,.179,.011)
    m.box('Tarnish',-.341,0,.635,.205,.013,.009)
    for s in (-1,1):
        for x in (-.66,-.114,.527):
            y=(.354-.109*x)*s
            for t in (-1,1):
                m.beam('Tarnish',(x+t*.117,y-.063*s,.292),
                       (x+t*.117,y+.031*s,.292),.121,sides=8)
                m.beam('Gold',(x+t*.117,y+.026*s,.292),
                       (x+t*.127,y+.08*s,.241),.041,sides=6)
            m.beam('Brass',(x-.142,y+.081*s,.241),(x+.142,y+.081*s,.241),.038,sides=8)
        for j in range(13):
            x=-.56+j*.112
            y=s*(.338-.108*x)
            m.spindle('Tin',x,y,[(.493,.011),(.51,.011)],6)
        for x in (-.989,.989):
            m.box('Brass',x,.192*s,.244,.065,.028,.318)
    # A laurel tied to the casket.
    for j in range(7):
        x=.012+.045*j
        m.beam('Briar',(x,-.099,.636),(x+.064,-.126,.636),.02)
    m.beam('Briar',(-.14,-.132,.631),(.608,.076,.631),.017)
    for j in range(10):
        s=(-1,1)[j%2]
        x=.338-j*.036
        y=-.04+.24*x
        m.beam(('Fern','Laurel')[j%2],(x,y,.636),(x-.12,y+s*.086,.643),.047,.012)
    for i in range(5):
        x=-.08+.073*cos(i*tau/5)
        y=-.124+.072*sin(i*tau/5)
        m.spindle('Petal',x,y,[(.64,.018),(.711,.046),(.744,.053),
                                  (.747,.042),(.728,.019)],7)
        m.spindle('Gold',x,y,[(.721,.012),(.747,.008)],6)
    m.box('Velvet',.49,0,.634,.061,.326,.014,.289)


def sconce(m):
    # Origin is the wall anchor. Bulb extends toward +X.
    radial(m,'Oxide',.061,0,0,.196,.12,14)
    m.arch('Gold',.134,0,0,.15,.15,.028,.028,16,0,tau)
    for s in (-1,1):
        decal(m,'Tarnish',.059,0,.276*s,.094,.182)
        radial(m,'Brass',.065,.0,.239*s,.047,.121,9)
    m.path('Iron',[(.053,0,0),(.226,0,.103),(.473,0,.098),(.634,0,-.058),
                   (.697,0,-.271)],.061)
    m.path('Patina',[(.043,0,-.318),(.226,0,-.231),(.407,0,.069),(.446,0,.219),
                     (.391,0,.297),(.317,0,.273),(.291,0,.203)],.039)
    # Bracket rosette
    for i in range(8):
        t=i*tau/8
        m.beam('Tarnish',(.143,.024*cos(t),.024*sin(t)),
               (.143,.148*cos(t),.148*sin(t)),.018)
    m.path('Brass',[(.043,0,-.166),(.304,0,-.337),(.554,0,-.365),
                    (.616,0,-.444),(.532,0,-.493)],.031)
    m.spindle('Brass',.697,0,[(-.442,.068),(-.359,.047),(-.205,.032)])
    lantern(m,.697,0,-.96)


def debris(m):
    # A shallow puddle with a broken, collapsed umbrella and the remains of a shopfront.
    for shift,scale in ((-.33,1.),(.211,.841),(.63,.46)):
        m.loft('Fog', [[(.918*scale*cos(i*tau/14)+shift,
                          .737*scale*sin(i*tau/14)+.18,z) for i in range(14)]
                        for z in (.0,.008+.003*shift)])
    for j in range(25):
        a=rng.uniform(0,tau)
        x,y=cos(a)*rng.uniform(.7,1.55),sin(a)*rng.uniform(.66,1.55)
        if x<.29 and y>.14:
            continue
        b=rng.choice((.5,.65,.95,1.1))
        m.box(rng.choice(('Brick','Soot','Clay','Ashlar','Kiln')),x,y,.071*b,
              .288*b,.144*b,.144*b,rng.uniform(0,tau))
    for i in range(7):
        x,y=rng.uniform(-.661,.61),rng.uniform(-1.167,-.51)
        a=rng.uniform(-.7,.74)
        v,w=cos(a),sin(a)
        h1,h2=rng.uniform(.026,.052),rng.uniform(.09,.216)
        m.beam(rng.choice(('Oak','Varnish','Burl')),(x-.675*v,y-.675*w,h1),
               (x+.625*v,y+.625*w,h2),.13,.068)
    # Thin reflective streaks on the puddle and the wet masonry's chalk flecks.
    for i in range(13):
        x=rng.uniform(-.146,.418)
        y=rng.uniform(-.274,.553)
        m.box('Rain',x,y,.013,rng.uniform(.061,.214),.011,.003,.061)
    for i in range(29):
        t=rng.uniform(-pi,pi)
        r=rng.uniform(.737,1.462)
        m.box(rng.choice(('Clay','Stone','Tarnish')),r*cos(t),r*sin(t),.018,
              rng.uniform(.04,.091),rng.uniform(.03,.073),.035,t)
    # Crumpled umbrella fabric around bent ribs.
    def rib(i):
        a=tau*i/9
        f=.305 if i in (6,7,8) else .556
        return Vector((-.434+f*.79*cos(a),.414+f*sin(a),
                       .046+(.146 if i in (4,5) else .017*i)))
    top=Vector((-.643,.551,.554))
    for i in range(9):
        a,b=rib(i),rib((i+1)%9)
        q=(a+b)*.5+Vector((0,0,.048))
        if i!=7:
            for edge in ((a,q),(q,b)):
                m.face('Fold',top,*edge)
                m.face('Pall',top,*edge[::-1])
        m.beam('Lead',a,top,.012)
        m.spindle('Tarnish',a.x,a.y,[(a.z-.017,.016),(a.z+.02,.016)],6)
    m.beam('Varnish',(-.671,.572,.588),(.573,.06,.088),.033)
    m.path('Burl',[(.573,.06,.088),(.712,.035,.054),(.766,.102,.064),
                   (.701,.182,.093),(.636,.16,.096)],.034)


def written_lines(m,x,y,z,w,d,rows,mat='Soot'):
    # Fragmented lines read as ledger entries at a distance.
    for i in range(rows):
        used=0
        while used<w*.72:
            length=min(w-used,rng.uniform(.116,.36)*w)
            m.box(mat,x+i*d/rows,y+w*.5-used-length*.5,z,d*.016,length,.001)
            used += length+.055*w


def book(m):
    m.taper('Walnut',[(0,0,0,.577,.72),(0,0,.067,.577,.72),(0,0,.129,.438,.597)])
    m.taper('Brass',[(0,0,.12,.46,.623),(0,0,.149,.458,.62)])
    m.spindle('Varnish',0,0,[(.143,.217),(.267,.154),(.329,.181),(.447,.112),
                            (.719,.116),(.782,.179),(.815,.183),(.955,.248)],12)
    for z,r in ((.323,.194),(.762,.193)):
        m.spindle('Gold',0,0,[(z,r),(z+.026,r)],12)
    m.box('Oak',0,0,.923,.55,.948,.092)
    m.box('Tarnish',0,0,.946,.574,.963,.027)
    start=len(m.verts)
    m.box('Walnut',0,0,1.034,.57,.784,.071)
    m.box('Brass',.251,0,1.078,.047,.802,.046)
    m.box('Wine',-.033,0,1.075,.488,.722,.067)
    m.box('Velvet',-.033,0,1.078,.463,.728,.03)
    # Open book, with gutter, signed folios, index tabs and ribbon.
    for side in (-1,1):
        begin=len(m.verts)
        y=side*.177
        m.box('Salt',-.033,y,1.119,.447,.339,.063)
        m.box('Lace',-.033,y,1.142,.434,.328,.038)
        for i in range(3):
            m.box('Sapwood',.192,y,1.099+i*.014,.005,.333,.003)
        for dy in (-.156,.156):
            m.box('Burl',-.033,y+dy,1.162,.397,.003,.003)
        for dx in (-.195,.195):
            m.box('Burl',-.033+dx,y,1.162,.004,.312,.002)
        m.box('Velvet',-.197,y,1.162,.017,.211,.003)
        written_lines(m,-.151,y,1.163,.26,.241,9)
        if side<0:
            m.spindle('Velvet',.091,y,[(1.163,.03),(1.168,.036),(1.172,.033)],12)
            m.spindle('Gold',.091,y,[(1.17,.018),(1.174,.01)],5)
        else:
            m.box('Maroon',-.028,.269,1.166,.434,.019,.004)
        for idx in range(begin,len(m.verts)):
            x,y,z=m.verts[idx]
            m.verts[idx]=(x,y,z+abs(y)*.128)
    m.box('Maroon',.215,.269,1.155,.084,.019,.009)
    m.box('Maroon',.283,.269,1.029,.012,.019,.244)
    for idx in range(start,len(m.verts)):
        x,y,z=m.verts[idx]
        a=.351
        m.verts[idx]=(x*cos(a)+(z-1)*sin(a),y,1+(z-1)*cos(a)-x*sin(a))
    for y in (-.439,.439):
        m.spindle('Tarnish',-.102,y,[(.944,.031),(1.134,.011),(1.201,.064)])
        candle(m,-.102,y,1.192,.181)


def piano(m):
    # Upright in rosewood with a three-panel case and relief below the keybed.
    m.box('Walnut',-.122,0,.641,.46,1.539,1.259)
    m.box('Varnish',-.115,0,.122,.512,1.602,.171)
    m.box('Burl',-.115,0,1.273,.501,1.612,.064)
    m.box('Tarnish',-.114,0,1.253,.54,1.618,.016)
    m.box('Oak',-.114,0,1.316,.538,1.639,.033)
    m.box('Ebony',.103,0,.422,.071,1.41,.426)
    m.box('Varnish',.126,0,.42,.058,1.308,.336)
    m.box('Brass',.167,0,.429,.015,1.169,.008)
    for s in (-1,1):
        m.box('Burl',.088,.736*s,.701,.093,.057,1.15)
        m.spindle('Varnish',.278,s*.708,[(.033,.051),(.19,.05),(.282,.032),
                                       (.451,.064),(.517,.057),(.639,.072)],10)
        m.spindle('Brass',.278,s*.708,[(.011,.053),(.081,.054)])
        m.box('Walnut',.041,s*.722,.12,.621,.101,.082)
        m.box('Varnish',.193,s*.71,.741,.336,.128,.155)
        m.box('Gold',.335,s*.71,.812,.039,.124,.018)
        decal(m,'Gold',.167,s*.589,.429,.019,.053)
    for i in (0,-1,1):
        y=i*.108
        m.box('Tarnish',.178,y,.082,.173,.051,.039)
        m.box('Gold',.251,y,.066,.123,.069,.034)
    for i in (0,-1,1):
        y=i*.477
        m.box('Oak',.119,y,1.044,.056,.457,.363)
        m.box('Walnut',.145,y,1.044,.03,.42,.312)
        m.box('Varnish',.159,y,1.044,.024,.381,.272)
        if i:
            radial(m,'Tarnish',.186,y,1.053,.086,.027,16)
            radial(m,'Walnut',.205,y,1.053,.066,.017,16)
            for j in range(5):
                a=j*tau/5
                m.beam('Brass',(.223,y,1.053),(.223,y+.061*sin(a),1.053+.061*cos(a)),.008)
    # Concert keyboard, A0 to C8. Y increases toward the bass when seen from +X.
    m.box('Varnish',.218,0,.661,.341,1.537,.108)
    m.box('Brass',.391,0,.676,.012,1.533,.014)
    m.box('Ink',.232,0,.729,.256,1.247,.048)
    for j in range(52):
        y=.02365*(25.5-j)
        m.box('Lace' if j%7 else 'Petal',.253,y,.756,.189,.02255,.027)
        if j<51 and j%7 in (0,2,3,5,6):
            m.box('Ink',.212,y-.01184,.782,.126,.014,.034)
    m.box('Brass',.193,0,.822,.131,.652,.021)
    # Open score, flyleaf curling forward.
    for s in (-1,1):
        y=s*.136
        m.box('Lace',.195,y,1.013,.018,.268,.36)
        m.box('Velvet',.211,y,1.155,.009,.138,.017)
        for row in range(3):
            z=1.101-row*.089
            for i in range(5):
                m.box('Oak',.207,y,z-i*.009,.004,.23,.0017)
            for i in range(8):
                notez=z-rng.randrange(10)*.0045
                notey=y-.099+i*.029
                radial(m,'Tar',.209,notey,notez,.005,.005,5)
                m.box('Tar',.211,notey-.004,notez+.009,.004,.002,.023)
    candle(m,.041,-.598,1.33,.219)
    candle(m,.046,-.464,1.33,.126)


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    props=(winch,shelter,plaque,coffin,sconce,debris,piano,book)
    for i,create in enumerate(props):
        m=Stock()
        create(m)
        if create is sconce:
            # Center the sconce on its light source's wall height.
            m.verts=[(x,y,z+.96) for x,y,z in m.verts]
        m.finish(create.__name__,(-3.5*(i//4),-4.5+3*(i%4),0.0))
    bpy.context.view_layer.update()
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                view=area.spaces.active
                view.shading.color_type='MATERIAL'
                view.shading.show_cavity=True
                view.overlay.show_overlays=False
                view.region_3d.view_location=(-1.7,0,1.1)
                view.region_3d.view_distance=9
    export_meshes('relics')
    bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'relics.blend'),compress=True)


if __name__=='__main__':
    build()

