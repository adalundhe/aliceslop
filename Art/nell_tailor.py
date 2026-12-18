"""Nell's fitted jacket, lawn blouse, gloves, hand-wound reel and buckler.

Rest coordinates are metres, +X front, +Y left. Each fabric layer follows
the same dress form. Allowances and hems turn under at the cut edge.
"""
from math import cos, sin, exp, pi, tau
from mathutils import Vector as V
from nell import curve, axis_profile, shade, WAIST_RING

sides=(-1,1)
night, storm, ink = '171722', '38374A', '100F18'
wine, cherry, plum = '5B202B', '862F40', '371620'
brass, light, bronze, soot = 'B5783F', 'D5A66D', '72492F', '392B27'
chestnut, worn, cord = '332226', '5C4135', '87614A'
linen, floss = 'C1A184', 'E0C4A0'
X,Y,Z=(V(p) for p in ((1,0,0),(0,1,0),(0,0,1)))

def bell(x):
    return exp(-x*x)

def run(color,fn,n=16,r=.0012,sides=5):
    m.tube(color,[fn(i/n) for i in range(n+1)],r,sides)

def turned(fn,levels,dye,n=48,caps=False):
    m.shell([[fn(j*tau/n,t) for j in range(n)] for t in levels],dye,caps=caps)

def clasp(pos):
    """A rock crystal over green foil in a tarnished collet."""
    m.finish('metal')
    m.ball(soot,pos,(.007,.014,.021),18,8)
    for dx,r,w,c in ((.002,.014,.0016,bronze),(.004,.012,.00145,brass),(.005,.010,.0008,light)):
        m.hoop(c,pos+dx*X,r,r*1.29,w,'X',30,6)
    for j in range(14):
        a=tau*j/14
        m.ball(light,pos+X*.004+Y*(.013*cos(a))+Z*(.017*sin(a)),.00112,6,4)
    m.finish('gem')
    m.ball('477475',pos+.005*X,(.006,.0104,.0131),20,10)
    m.ball('ABCEBD',pos+.0104*X+.002*Y+.003*Z,(.0012,.0031,.0042),9,5)

def bodice():
    m.part('body')
    # Shape the coat panels on a narrower rib cage. Keep the armhole
    # anchored to the original shoulder and let the stays turn in gradually.
    profile=list(map(V,[(.947,.104,.141,-.006),(.983,.099,.129,-.004),WAIST_RING,
       (1.052,.087,.109,.000), (1.085,.082,.106,.003), (1.124,.084,.109,.004),
       (1.158,.088,.116,.004),(1.198,.094,.126,.003),(1.224,.098,.132,.003),
       (1.252,.101,.139,.003),(1.278,.101,.142,.002),
       (1.306,.097,.145,.000),(1.332,.092,.148,-.002),
       (1.359,.087,.148,-.005),(1.376,.08,.135,-.006),(1.39,.069,.104,-.004),
       (1.403,.06,.072,-.004),(1.42,.052,.054,-.004)]))
    def form(a,z,d=0):
        _,x,y,b=axis_profile(profile,z)
        a=(a+pi)%tau-pi
        # The front of the stays bridges the sternum. Broader, shallower
        # curves spread the load into the side panels. Ease over the ribs.
        apex=1.255+.003*sin(a*2.65)
        rise=(z-apex)/(.073 if z>apex else .054)
        breast=bell(rise)
        x+=.026*breast*bell((abs(a)-.548)/.455)+.009*bell((z-1.259)/.092)*bell(a/.403)
        y+=.006*breast*bell((abs(a)-.905)/.411)
        b-=.004*bell((z-1.326)/.055)*bell((pi-abs(a))/.91)
        # Diagonal tension follows the side seams to the tightly boned waist.
        side=bell((abs(a)-1.56)/.69)
        tuck=sin(163*z-10*abs(a)+1.2*sin(a*4)+sin(z*24+a))
        ripple=.0031*tuck*side*bell((z-1.105)/.068)
        # Small pockets of slack between bones, wrapping up the ribs
        # from the belt and downward from the back of the armhole.
        for j,(origin,slope,span) in enumerate(((1.052,.031,.007),(1.071,.044,.010),
                                              (1.113,-.024,.007),(1.212,.062,.012))):
            u=z-origin-slope*(abs(a)-1.42)-.005*sin(a*3+j)
            taper=bell((abs(a)-1.55-.27*sin(2*j+a))/.71)
            ripple+=taper*(.0042*bell(u/span)-.0029*bell((u+.012)/(span*.65)))
        ripple+=.0022*cos(99*z+12*abs(a))*side*bell((z-1.3)/.056)
        ripple+=.00145*cos(25*a+.82*sin(24*z))*bell((z-1.23)/.179)
        # A few millimetres of bias in the centre seam from years of wear.
        twist=bell((z-1.196)/.104)*.023-.011*bell((z-1.304)/.05)
        return V((b+(x+ripple+d)*cos(a+twist),(y+ripple+d)*sin(a+twist),z))
    def width(z):
        return .249+.087*bell((z-1.27)/.079)+.143*bell((z-1.397)/.05)
    m.finish('wool')
    def wool(z):
        return lambda j:shade(night,storm,.44+.147*cos(j*.44+z*2)+.055*cos(j*1.28+z*91))
    levels=[.947+i*.473/83 for i in range(84)]
    turned(form,levels,[wool(z) for z in levels],112,True)
    # Pintucks are raised folds of the lawn itself. Keep the button stand
    # flat. Pinched pleats fan out where the fabric crosses the upper chest.
    def lawn(u,z):
        gain=.32+.68*bell((z-1.334)/.085)
        phase=8*pi*u+.42*sin(31*z+2*u)+.23*cos(74*z+4*u)
        fold=(.5+.5*cos(phase))**5
        puckering=.0017*bell((abs(u)-.61)/.36)*sin(146*z+9*abs(u)+.31*sin(17*u))
        return form(width(z)*u,z,.004+.0043*fold*gain+.00073*sin(123*z+6*u)+puckering)
    m.finish('cotton')
    zs=[1.000+i*.401/60 for i in range(61)]
    m.shell([[lawn(j/36-1,z) for j in range(73)] for z in zs],
            lambda j:shade('9E806A','E0C7A6',.68+.14*cos((j+.5)*pi/4.5)),False,False)
    run('966951',lambda t:lawn(.02,1.003+t*.392),48,.00092)
    for s in sides:
        m.finish('cotton')
        for u in (.26,.51,.76):
            run(floss,lambda t:lawn(s*u,1.025+t*.369)+.00067*X,49,.00086)
        # Stretched filaments bridge the two narrow openwork bands.
        for j in range(21):
            z=1.222+.0081*j
            def tape(u,v):
                return lawn(s*(.571+u*.126),z+v*.0081)+.0011*X
            run('BF9974',lambda t:tape(t,t),3,.00058,4)
            run('E1BF97',lambda t:tape(t,1-t),3,.00063,4)
        for j in range(10):
            p=lawn(s*(.201+.013*sin(j*1.7)),1.043+.0292*j+.00095*sin(j*4+s))
            # Small, cloth-covered fastenings continue above the last
            # two rows of brass. The uppermost closes just under the jewel.
            if j>=8:
                m.finish('cotton')
                m.ball('AD805F',p+.0017*X,(.0028,.0037,.0037),10,5)
                m.rod(floss,p+.004*X-.002*Z,p+.004*X+.002*Z,.00077,5)
                continue
            m.finish('silk')
            m.hoop('8F654F',p+.001*X,.0059,.0058,.001,'X',12,4)
            m.finish('metal')
            m.ball(soot,p+.003*X,(.0049,.0061,.0061),12,7)
            m.hoop(bronze,p+.006*X,.0043,.0043,.00078,'X',12,4)
            m.ball(brass,p+.0076*X,(.0014,.0024,.0024),7,4)
        # The velvet facing continues onto the shoulder. An actual folded
        # return is visible along the outer edge from the side.
        def facing(t,u,offset=0):
            z=1.091+.045*u+t*(.309-.052*u)+.007*t**6*sin(pi*u)
            a=width(z)+u*(.052+.284*sin(pi*t)**1.42+.85*t**3)
            a+=.095*u*bell((t-.755)/.115)
            depth=.0075+.0054*sin(pi*u)*sin(pi*t)+.001*cos(9*u-4*t)
            depth+=sin(pi*u)*(.0013*sin(63*t-7*u)+.00088*cos(38*t+10*u+1.7*s))
            return form(a*s,z,depth+offset)
        m.finish('silk')
        hem=[(.0,-.006),(.0,-.001),(.014,.0)]+[(j/18,0) for j in range(1,18)]+[(.984,0),(1,-.001),(1,-.004),(1,-.009)]
        if s<0:hem.reverse()
        def facing_dye(j):
            a=hem[j][0]
            if a<.016 or a>.978:return plum
            return shade('491722','8F3043',.68-.3*cos(6*a))
        rows=[[facing(i/42,u,d) for u,d in hem] for i in range(43)]
        # Roll the shoulder end into the coat instead of leaving a cut
        # edge hanging in the air above the clavicle.
        rows.append([facing(1,u,d-.0025)+Z*.0017 for u,d in hem])
        rows.append([facing(1,u,d-.013)+Z*.0017 for u,d in hem])
        m.shell(rows,facing_dye,False,False)
        run('9D4650',lambda t:facing(t,.97),40,.0014)
        run('311B20',lambda t:facing(t,.019),40,.0021)
        run('BD936A',lambda t:facing(t,.05,.001),40,.00114)
        # A narrow strip of worn herringbone braid. The direction of
        # the raised loops alternates across the two plies of the ribbon.
        for j in range(39):
            q=.257+.0185*j
            if (j+7*s)%19==0:continue
            for direction in sides:
                tone=('B57961' if direction>0 else '622836') if (j+s)%7 else '925247'
                run(tone,lambda t:facing(q+.0167*t,.818+.081*direction*t,.00088),3,.00069,4)
        for j in range(9):
            a=.41+j*.061+.016*s
            run('723141',lambda t:facing(a-.049*t,.147+t*.47,.00062),7,.00047,4)
            run('873644',lambda t:facing(a-.048*t+.004,.147+t*.47,.00068),7,.00036,4)
        # This facing was repaired. Long pale stitches bridge two missing ones.
        for j in range(35):
            if s<0 and j in (9,14):continue
            repair=s<0 and 9<j<15
            a=(j+.5)/36
            m.rod('E3AA76' if repair else 'BE806B',facing(a,.108,.0007),
                  facing(a+(.021 if repair else .014),.125,.0008),.0009 if repair else .00064,4)
        # Goldwork sprig. The leaves are hollow rather than painted shapes.
        run(bronze,lambda t:facing(.29+.624*t,.764+.051*cos(t*7),.0017),31,.00113)
        for j in range(6):
            b=.33+j*.092
            run('AB7141',lambda t:facing(b+.038*t,.738-.355*t+.026*sin(6*t),.002),9,.00116)
            for sign in sides:
                run(light if sign==1 else brass,
                    lambda t:facing(b+.038+.032*t+sign*.014*sin(pi*t),.39-.214*t,.002),
                    7,.00092)
        m.finish('silk')
        for k,a in enumerate((.84,1.46,2.29,2.836)):
            def seam(t):
                return form(s*(a+.115*sin(t*3.97)),1.036+.296*t,.0019)
            run((bronze,'423A3B','594844',wine)[k],seam,34,.0016)
        m.finish('hide')
        for i in range(7):
            z=1.066+.033*i
            a=form(s*(pi-.237),z,.0045)
            m.finish('metal')
            m.hoop(brass,a,.0046,.0046,.0016,'X',10,4)
            if i<6:
                m.finish('silk')
                run('A36555' if s>0 else '76413C',
                    lambda t:form(pi+s*(.237-.474*t),z+.033*t,.004+.002*(1+s)*sin(pi*t)),9,.0028)
    # Narrow belt, polished through where it meets the brass keeper.
    def sash(a,t):
        z=1.011+.022*t-.027*max(0,cos(a))**6+.0027*sin(a+.7)
        return form(a,z,.009+.0016*sin(pi*t)+.004*(1-t)**2)
    m.finish('hide')
    def edge(a,i):
        t,d=[(0,-.014),(0,-.002),(0,0),(.06,.0002),(.14,0),(.33,0),(.75,0),(.88,0),(.96,0),(1,0),(1,-.014)][i]
        return sash(a,t)+V((cos(a)*d,sin(a)*d,0))
    turned(edge,range(11),[soot,worn,soot,cord,worn,chestnut,worn,cord,soot,chestnut],88)
    # Two keeper loops and a double-bar buckle set just off the centre line.
    for s in sides:
        turned_loop=[(-.039,-.001),(-.039,.0019),(-.032,.0026),
                     (.034,.0026),(.04,.0019),(.04,-.001)]
        def loop(t,row):
            a=.74*s+row[0]
            return sash(a,t)+V((cos(a),sin(a),0))*row[1]
        m.shell([[loop(t,row) for row in turned_loop] for t in (0,.15,.45,.65,.91,1)],
                [soot,worn,worn,cord,chestnut],False,False)
    for k in range(3):
        m.ball('241F1B',sash(.31+k*.121,.44)+.00071*X,(.0007,.0016,.00154),6,4)
    m.finish('metal')
    for u in (.06,.93):
        run(bronze,lambda t:sash(-.39+.183*t,u)+.001*X,8,.00144)
    for a in (-.39,-.331,-.207):
        run(brass,lambda t:sash(a,t)+.001*X,6,.0015)
    run(light,lambda t:sash(-.331+.159*t,.48)+.0025*X,7,.00124)
    m.finish('silk')
    # Cut the collar on the bias directly over the clavicles. Its lower
    # return folds inwards instead of extending a disc over the shoulders.
    def stand(a,t,d=0):
        nadir=1.398+.005*(1-cos(a))-.003*cos(2*a)
        crest=1.452-.005*cos(a)+.0019*sin(3*a)
        z=nadir+t*(crest-nadir)
        tension=.00112*sin(15*t+2.4*sin(a)+.36*cos(5*a))*sin(t*pi)
        tension+=.00079*sin(8*a-5*t)*sin(t*pi)
        # Extra ease over the linen tucks and velvet lapels keeps the
        # facing tucked beneath the band instead of peeking through.
        allowance=(.0008+.0087*max(0,cos(a))**2)*bell(t/.219)
        p=form(a,min(1.42,z),.005+d+tension+allowance)
        # Narrow the collar above the throat, and flare just at the lip.
        if z>1.42:
            k=(z-1.42)/.032
            p.x-=(.0048*sin(k*2.24)-.002*k*k)*cos(a)
            p.y-=(.0061*sin(k*2.08)-.0011*k*k)*sin(a)
        p.z=z
        return p
    levels=[(0,-.016),(0,.0004),(.04,.0007),(.09,.0001),(.143,0),(.213,0),
            (.306,0),(.4,0),(.5,0),(.6,0),(.7,0),(.8,0),(.892,0),(.94,.0006),
            (.983,.0007),(1,0),(1,-.004)]
    turned(lambda a,row:stand(a,*row),levels,
        [plum,wine,'863645','52202A',wine,'572129',wine,'60232F',wine,
         '562027','5F2128',wine,'431821','74323E','511726',plum],96)
    # One end is folded across the other and held with two small fastenings.
    run('2B141C',lambda t:stand(.205-.13*t,t,.0011),15,.00125)
    for h in (.113,.894):
        run('381A23',lambda t:stand(tau*t,h,.0008),72,.00114)
        for j in range(43):
            m.rod('99634F',stand(tau*j/43,h+.029,.0011),
                  stand(tau*(j+.53)/43,h+.029,.0011),.00064,4)
    m.finish('metal')
    for t in (.32,.648):
        q=stand(-.048,t,.0011)
        m.ball(soot,q,(.0041,.0044,.0044),10,6)
        m.ball(brass,q+X*.0028,(.0016,.0028,.0028),8,5)
    # Two gathered runs of cotton. Open Venetian picots and crossed
    # threads let the viewer see the inner pleats through the lace.
    m.finish('cotton')
    def flounce(a,t,inner=0):
        phase=21*a+.42*sin(5*a)+.53*t+.36*sin(3*a+2*t)+2.1*inner
        angle=a+.023*t*sin(3*a+.87)+.017*sin(phase)*t
        fold=.0057*cos(phase)+.0014*sin(phase*2+.2)
        base=stand(a,.968,-.002)
        spread=.0086+.0024*sin(7*a)+.00169*sin(3*a)
        r=.0543+t*(spread+fold)-inner*(.003+.0031*t)
        rise=.0201-.005*cos(a)+.0018*sin(4*a+1.89)+.0026*cos(phase)
        return V((-.004+r*cos(angle),(.962*r)*sin(angle),base.z+t*rise+.0031*inner))
    for inner in (1,0):
        dyes=['977358','BD9C7D','D2AF8B','AE8B6D','E5C6A1','C9A27F','A67C5E']
        if inner:dyes=[shade(c,'7D523F',.49) for c in dyes]
        turned(lambda a,t:flounce(a,t,inner),[0,.17,.31,.47,.59,.696,.761,.817],dyes,189)
        for i in range(21):
            def scallop(u,h,offset=0):
                return flounce(tau*(i+u+offset)/21,h,inner)
            run('B7997A' if inner else 'EBCFAA',
                lambda t:scallop(t,.78+.44*sin(pi*t)**.84),12,.00096,5)
            if inner:continue
            run('A68167',lambda t:scallop(t,.712+.341*sin(pi*t)),11,.00068,4)
            for j in range(3):
                a=j/3
                run('E2C6A3',lambda t:scallop(a+t/3,.728+.267*sin(pi*(a+t/3))+.17*sin(pi*t)),7,.00068,4)
            run('D4B18B',lambda t:scallop(.095+.38*t,.565+.574*t),7,.00058,4)
            run('EACCA7',lambda t:scallop(.905-.38*t,.565+.574*t),7,.00061,4)
            run('F0D8B8',lambda t:scallop(.5+.094*sin(t*tau),1.204+.071*(1-cos(t*tau))),
                8,.00068,4)
    # Each link has its own opposing loop plane. The drape hugs the lapel.
    for s in sides:
        def fall(t):
            return form(s*(.068+.994*t),1.368-.017*t-.028*sin(pi*t),.021)
        m.finish('metal')
        m.ball(brass,fall(1),.0046,8,5)
        m.finish('metal:chain')
        # Space links by distance so a steep fall from the clasp doesn't
        # leave gaps in the chain near the first eyelet.
        path=[fall(j/90) for j in range(91)]
        lengths=[0.]
        for a,b in zip(path,path[1:]):
            lengths.append(lengths[-1]+(b-a).length)
        count=round(lengths[-1]/.0062)
        k=1
        for j in range(count):
            length=lengths[-1]*(j+.5)/count
            while lengths[k]<length:
                k+=1
            t=(k-1+(length-lengths[k-1])/(lengths[k]-lengths[k-1]))/90
            p=fall(t)
            tangent=(path[k]-path[k-1]).normalized()
            outward=V((cos(t),s*sin(t),0))
            across=tangent.cross(Z if j%2 else outward).normalized()
            run(light if j%2 else brass,lambda u:p+.0043*cos(tau*u)*tangent+.00185*sin(tau*u)*across,10,.00081,4)
    clasp(form(0,1.369,.019))


def digit(s,index,points,r,normal):
    """Proximal glove, knuckle folds, fingertip pad and curved nail bed.

    Each finger is its own bent loft, carrying its nail and glove edge with it.
    Rotate the ellipse along the curl so the pad stays inside the hand.
    """
    pts=[V((x,s*y,z))*.001 for x,y,z in points]
    out=V((normal[0],normal[1]*s,normal[2])).normalized()
    thumb=index==0
    tag=':digit'+str(index)
    def frame(t):
        p=curve(pts,t)
        forward=(curve(pts,t+.0005)-curve(pts,t-.0005)).normalized()
        across=forward.cross(out).normalized()
        return p,across.cross(forward),across
    def section(a,t,depth=0):
        p,dorsal,across=frame(t)
        w=curve([1.12,1.084,1.,.943,.925,.86,.818,.782,.805,.755,.656],t)
        # A rounded distal pad above the shortened nail, rather than
        # a cone drawn into the last row of the loft.
        if t>.917:w*=max(.008,1-((t-.917)/.083)**2)**.5
        knuckle=bell((t-.391)/.055)+.78*bell((t-.662)/.042)
        pad=bell((t-.827)/.114)*max(-cos(a),0)
        crease=bell((t-.388)/.017)+.76*bell((t-.671)/.014)
        radius=(w+.124*knuckle+.128*pad-.048*crease)*r+depth
        return p+dorsal*(cos(a)*radius*.938)+across*(sin(a)*radius)
    m.finish('skin'+tag)
    skin=[.175,.22,.275,.31,.346,.372,.397,.416,.44,.472,.51,.555,.60,.638,
          .659,.678,.702,.723,.746,.776,.814,.863,.903,.937,.958,.976,.992,1]
    def hue(t):
        return shade('945349','DA9F86',.68-.41*bell((t-.402)/.073)-.23*bell((t-.686)/.045)-.07*index/4)
    turned(section,skin,[hue(t) for t in skin],14,True)
    m.finish('hide'+tag)
    end=.363 if thumb else (.301,.313,.332,.356)[index-1]
    cuts=[(-.05,.0004),(.012,.0022),(.064,.0026),(.116,.0019),
          (.146,.0027),(.176,.0015),(end-.022,.0013),(end,.0018),
          (end+.012,.0013),(end+.016,-.00075)]
    def guard(a,h):
        t,d=cuts[h]
        t=max(0,t+.016*sin(a*2+.5*index)+.018*cos(a))
        return section(a,t,d+.0013*bell((t-.066)/.084)*cos(4*a+t*14))
    turned(guard,range(len(cuts)),[chestnut,'3C2C2B',chestnut,'261D1E','422E28',chestnut,'654D3C',worn,soot],15)
    run(cord,lambda t:guard(tau*t,6),18,.00054,4)
    for j in range(7):
        u=-1.16+j*.36
        run('976249' if (index+j)%4 else '532E2A',lambda t:guard(u+t*.198,7),3,.00038,4)
    run('724B3C',lambda t:section(-.9+.1*sin(pi*t),.02+t*(end-.04),.0022),9,.00059,4)
    # Interrupted skin creases just past the glove edge.
    m.finish('skin'+tag)
    for t in ((.685,.704) if thumb else (.417,.446,.684)):
        run('A96B5F',lambda u:section((u-.5)*1.26,t+.011*sin(pi*u),.00002),7,.000137,4)
    # Oval shell follows the distal joint instead of a rigid flattened bead.
    m.finish('nail'+tag)
    def nail(u,v):
        t=.715+.227*v+.032*u*u*(1-1.82*v)
        return section(u*(.761+.093*sin(pi*v)),t,.00049+.00038*(1-u*u))
    m.shell([[nail(k/5-1,v) for k in range(11)] for v in (0,.05,.13,.29,.51,.73,.88,.923,1)],
            ['81423A','CE9187','B57A70','B6786D','C47E73','A0695E','B78479','CAAEA1'],False,False)
    run('975D4E',lambda t:nail(2*t-1,0),9,.00031,4)
    for side in sides:
        run('8F5349',lambda t:nail(side,t),8,.00023,4)

def hand(s):
    """Kid leather over a cupped palm. Stitches trace the extensor tendons."""
    top=[(.750,.114,.274,.024,.009),(.756,.115,.274,.037,.013),
         (.765,.115,.275,.041,.016),(.775,.113,.274,.041,.017),
         (.791,.108,.271,.038,.019),(.806,.101,.272,.036,.021),
         (.818,.095,.276,.031,.021),(.831,.088,.278,.029,.022),
         (.843,.083,.278,.033,.026),(.853,.078,.275,.034,.029)]
    def palm(a,t,d=0):
        z,x,y,rx,ry=[curve(col,t) for col in zip(*top)]
        width=cos(a)
        wrist=bell((t-.806)/.174)
        crease=.0021*wrist*cos(65*t+2.6*width)
        crease+=.00176*bell((t-.528)/.18)*sin(23*t-3.2*width+s*.61)
        crease+=.00128*bell((t-.507)/.182)*sin(37*t+3*a+4*width+s*.87)
        ridge=.0021*bell((t-.237)/.231)*cos(12*width+.37)
        hand=z+.006*width*width*bell((t-.179)/.18)
        return V((x+(rx+crease+d)*width,
                  s*(y+(ry+crease+ridge+d)*sin(a)-.004*width**2),hand))
    m.finish('hide')
    turned(lambda a,t:palm(s*a,t),[i/40 for i in range(41)],
         lambda j:shade('281C20','513934',.37+.14*sin(j*.67)),40,True)
    # A gusset covers the thumb web. Fold the seam over the thenar pad.
    run(chestnut,lambda t:curve([V((.111,.269*s,.793)),V((.127,.26*s,.789)),
        V((.137,.253*s,.786)),V((.152,.25*s,.779))],t),12,
        [.014,.016,.017,.018,.018,.018,.018,.017,.016,.015,.013,.012,.010],14)
    run(worn,lambda t:curve([palm(.59,.57,.0016),V((.146,.268*s,.789)),
        V((.147,.259*s,.775)),V((.133,.243*s,.776)),
        V((.113,.249*s,.79))],t),23,.00082)
    for j in (0,1,2):
        a=.87+.68*j
        def welt(t):
            return palm(a+(.48-.48*j)*t,.189+.53*t,.00091)
        run(worn,welt,16,.00088)
        for k in range(8):
            m.rod(cord,welt(k/8),welt((k+.6)/8),.00058,4)
    for j in range(4):
        def crease(u):
            return palm(.57+1.97*u,.665+.04*j+.048*sin(3.7*u+.78*j),.00079)
        run('614031' if j%2 else '362026',crease,22,.00067,4)
    # Rubbed leather over each knuckle with small, uneven creases where
    # the lining bunches between two fingers.
    for j in range(4):
        a=.762+.561*j
        for k in range(3):
            def wrinkle(t):
                return palm(a-.164+.33*t,.221+.041*k+.038*sin(pi*t)+.025*sin(j),.00044)
            run(('835342','3D2D2F','5E3B35')[k],wrinkle,9,.00043,4)
    run(worn,lambda t:palm(.52+2.23*t,.604+.044*sin(pi*t),.00155),26,.00142)
    m.finish('metal')
    for j in range(3):
        a=.81+.746*j
        m.ball(brass,palm(a,.635,.0027),.00235,7,4)
    # Thumb splays off the palm. Fingers curl at staggered depths and
    # increasingly adduct from forefinger through little finger.
    thumb=[(121,269,805),(136,258,793),(151,250,778)]
    thumb+=([(165,246,769),(176,241,763),(181,239,759)] if s>0 else
            [(160,237,772),(151,228,765),(136,228,755)])
    digit(s,0,thumb,.0105,(.74,.57,.08))
    # The free hand hangs loosely, flexion increasing progressively from
    # the index. Allow the hand on the skirt to open across the velvet.
    for k,(x,z,r,length) in enumerate(((145,759,8.8,72),(125,756,9.,80),
                                       (105,759,8.26,74),(86,765,7.27,63))):
        root=276-2.48*(k-1.27)**2
        spread=((24,13,6,-5) if s>0 else (21,14,8,-2))[k]
        # Each segment follows its own flexion arc from the previous joint.
        angles=((.03,.14,.26,.33),(.16,.22,.35,.46),(.19,.27,.49,.58),(.25,.31,.54,.64)) if s>0 else (
               (.044,.16,.57,.98),(.085,.27,.73,1.16),(.14,.39,.92,1.36),(.24,.51,1.16,1.55))
        p=[(x-3,root-.7,z+7),(x,root,z)]
        for i,(piece,sideways) in enumerate(((.22,.30),(.21,.28),(.31,.26),(.225,.16))):
            bend=angles[k][i]
            h=length*piece
            x+=spread*sideways
            root-=h*sin(bend)
            z-=h*cos(bend)
            p.append((x,root,z))
        if s<0:
            # The right glove closes around the portrait's carried prop.
            # Keep the individual joint profiles and the pads on the far side.
            x,root,z=p[1]
            arc=1-.052*max(0,k-1)
            p=p[:2]+[(x+spread*.14,267,751-16*arc),(x+spread*.24,253,751-22*arc),
                     (x+spread*.26,237,751-18*arc),(x+spread*.21,230,749),
                     (x+spread*.14,232,755+7*arc)]
        digit(s,k+1,p,r*.001,(.12-.058*k,1,-.28))

# Metres, in the same rest basis as Nell's rig. Keep the sewn glove intact
# and translate rigid trim as a unit. Only fabric takes up the extra length.
def arm_landmarks(s):
    shoulder=V((-.010,.1575*s,1.356))
    elbow=V((-.042,.226*s,1.046))
    wrist=V((.088,.278*s,.838))
    fitted_elbow=shoulder+(elbow-shoulder)*.90
    fitted_wrist=fitted_elbow+(wrist-elbow)*.915
    return shoulder, fitted_elbow, fitted_wrist, fitted_elbow-elbow, fitted_wrist-wrist

def fit_arm(s,geo):
    _,_,_,upper,lower=arm_landmarks(s)
    for i,p in enumerate(geo.v):
        if i>=geo.trim_start:
            p+=upper.lerp(lower,.54)
        elif i>=geo.glove_start or p.z<=.838:
            p+=lower
        elif p.z<1.046:
            p+=upper.lerp(lower,(1.046-p.z)/.208)
        elif p.z<1.320:
            t=(1.320-p.z)/.274
            p+=upper*(t*t*(3-2*t))

def arm(s):
    m.part(m.armkey('arm',s))
    # Z, front centre, lateral centre, front radius and width at rest.
    # The gloved arm and sleeve meet under the upper turn of the bracer.
    profile=[(.817,.097,.276,.032,.025),(.838,.088,.278,.033,.026),
          (.856,.075,.275,.034,.028),(.884,.060,.267,.037,.032),
          (.914,.035,.256,.042,.035),(.955,.007,.247,.05,.041),
          (1.003,-.027,.236,.046,.04),(1.026,-.036,.229,.044,.039),
          (1.046,-.042,.226,.043,.038),(1.067,-.043,.224,.039,.037),
          (1.086,-.039,.22,.041,.038),(1.124,-.031,.214,.042,.039),
          (1.171,-.023,.208,.048,.041),(1.203,-.017,.202,.044,.039),
          (1.221,-.014,.198,.046,.041),(1.241,-.009,.196,.059,.053),
          (1.288,-.007,.19,.068,.061),(1.327,-.008,.177,.065,.057),
          (1.354,-.009,.162,.058,.052),(1.37,-.01,.152,.045,.045),
          (1.386,-.007,.143,.03,.037),(1.392,-.008,.131,.01,.018)]
    cols=list(zip(*profile))
    def sleeve(a,t,d=0):
        z,x,y,l,w=[curve(col,t) for col in cols]
        # Short compressed folds on the inside of the elbow, wider
        # uninterrupted folds on its back, pinched by a velvet band.
        elbow=bell((z-1.052)/.062)
        kink=sin(3*a+.6*s)+1.22*sin(a+21*z)
        pinch=.0043*elbow*sin(z*154+1.35*kink+1.1*s)*(.8+.19*cos(a))
        pinch+=.0021*elbow*sin(z*240+2.4*cos(a+s)+.73*sin(5*a+1.37*s))
        pinch+=.0034*bell((z-1.176)/.048)*cos(z*119+2.7*cos(a)+.27*s)
        # Asymmetric elbow folds buckle upward where the sleeve rests on the bracer.
        for j,(h,size) in enumerate(((1.033,.009),(1.067,.007),(1.112,.005))):
            u=z-h+.011*cos(a+1.74*j+.28*s)-.006*sin(2*a+j)
            pinch+=size*(bell(u/.011)-.53*bell((u+.013)/.007))*(.78+.22*cos(2*a+j))
        # Pleats open at the deltoid and pinch together again at the
        # armhole. Sharper valleys alternate with broad, softer ridges.
        phase=11*a+4.4*t+.66*cos(3*a+.21*s)+.52*sin(5*a+8*t)
        phase+=1.31*cos(a-1.3)*sin(11*t+.53*s)+1.13*sin(6*t+.3*s)
        pleat=.68*cos(phase)-.29*cos(2*phase)+.17*cos(18*a-.8*s+4*t)
        puff=.0104*pleat*bell((z-1.306)/.079)
        # Compression gathers at the lower band radiate into long soft folds.
        puff+=.0067*bell((z-1.244)/.031)*cos(18*a+s*.83-21*z)
        puff+=.0038*bell((z-1.354)/.033)*sin(19*a+s*.67+27*z)
        puff+=.0031*bell((z-1.329)/.061)*sin(6*a-67*z)
        puff+=.0035*cos(129*z+3.5*cos(a)+.31*s)*bell((z-1.259)/.035)
        puff+=.0026*sin(164*z+1.45*sin(5*a))*bell((z-1.362)/.023)
        wrinkle=.0016*sin(225*z+3.6*cos(a-.3*s))*bell((z-.863)/.028)
        r=pinch+puff+wrinkle
        armhole=.006*sin(a+.86)*bell((z-1.291)/.069)
        slant=.009*sin(a-.18)*bell((z-1.214)/.058)
        return V((x+(l+r+d)*cos(a),s*(y+(w+r+d)*sin(a)),
                  z+.004*cos(a)*sin(pi*t)+.0036*cos(2*a)*elbow+armhole+slant))
    m.finish('wool:sleeve')
    def tone(t):
        return lambda j:shade('171624','403A4D',.437+.14*cos(12*tau*j/80+4.4*t)+.06*cos(46*t))
    samples=[.278+.722*i/91 for i in range(92)]
    turned(lambda a,t:sleeve(s*a,t),samples,[tone(t) for t in samples],80,True)
    for j in range(10):
        a=tau*j/10+.33*s
        def ridge(t):
            return sleeve(a+.181*cos(2.8*t)+.07*sin(t*4+j),.639+.34*t,.001)
        run('4A4050' if j%3 else '5A4651',ridge,36,.0011)
        if j%2:
            for k in range(7):
                m.rod('685862',ridge(.05+.12*k),ridge(.079+.12*k),.0007,4)
    # The bracer flares at the elbow and tapers over the wrist. The
    # graduated straps run past longitudinal seam lines to a turned edge.
    m.finish('hide:cuff')
    turned(lambda a,t:sleeve(s*a,t,.0024),[.025+.302*i/28 for i in range(29)],
           lambda j:shade('291B20','553B32',.4+.2*cos(j*.63)),36,True)
    for i in range(5):
        a=.33+tau*i/5
        run(worn,lambda t:sleeve(a+.074*sin(t*2),.039+t*.282,.0038),21,.0016)
        for j in range(12):
            m.rod(cord,sleeve(a+.088,.044+.023*j,.0031),
                  sleeve(a+.089,.053+.023*j,.0031),.00059,4)
    for j,(t,h) in enumerate(((.035,.037),(.105,.021),(.187,.013),(.253,.029),(.3,.04),(.605,.044))):
        velvet=j in (0,3,5)
        high=j==5
        motion=':sleeve' if high else ':cuff'
        m.finish(('silk' if velvet else 'hide')+motion)
        def band(a,u,k=0):
            b=.0019 if high else .0043
            return sleeve(a,t+u*h+.004*sin(a*2+.8*j),b+.0017*sin(pi*u)+k)
        levels=[(0,-.0034),(0,.0003),(.068,.0007),(.127,.0002),(.5,0),(.86,0),(.956,.00084),(1,0),(1,-.004)]
        edge,face,bright=(plum,wine,cherry) if velvet else (soot,chestnut,worn)
        turned(lambda a,i:band(s*a,*levels[i]),range(len(levels)),[edge,bright,edge,face,face,edge,bright,edge],36)
        for u in (.052,.939):
            run('A36D56' if velvet else cord,lambda f:band(tau*f,u,.00091),37,.00081)
        if j in (1,2,4):
            m.finish('metal:cuff')
            for a in (.32,2.91):
                m.ball(brass,band(a,.5,.0017),.003,8,4)
    geo=m.parts[m.armkey('arm',s)]
    geo.glove_start=len(geo.v)
    hand(s)
    geo.trim_start=len(geo.v)
    if s>0:buckler()
    else:reel()


def buckler():
    """Embossed blued steel, hide inside, rolled brass rim with oval rivets."""
    u=V((cos(.147),sin(.147),0))
    n=V((-sin(.147),cos(.147),0))
    p=V((.044,.337,.937))
    def dish(a,r,d=0):
        dent=.0021*bell((r-.126)/.013)*bell((cos(a)-.34)/.08)
        hammered=.0005*sin(7*a+.4)*sin(93*r)
        return p+(u*cos(a)+Z*sin(a))*r+n*(.032*(1-(r/.143)**2)+d+hammered-dent)
    # A hidden return lip keeps the rim solid when viewed edge on.
    m.finish('hide:cuff')
    for x,z in [(.057,.882),(-.009,.978)]:
        m.rod(chestnut,(x,.258,z),(x,.339,z),.016,16)
        m.rod(worn,(x,.303,z),(x,.321,z),.025,16)
    rows=[(.001,-.021),(.052,-.022),(.061,-.019),(.107,-.018),(.125,-.015),(.132,-.012)]
    turned(lambda a,row:dish(-a,*row),rows,[worn,chestnut,'45302C',soot,cord],60)
    m.finish('metal:cuff')
    rows=[(.126,-.014),(.136,-.012),(.141,-.009),(.144,-.006),(.145,-.003),(.144,.002),
          (.142,.004),(.135,.005),(.133,.004),(.131,.001),(.128,.001),(.126,.003),
          (.124,.003),(.122,.001),(.115,.001),(.101,.001),(.085,.001),
          (.071,.001),(.056,.0002),(.051,.003),(.049,.004),(.047,.003),
          (.044,.002),(.041,.003),(.038,.008),(.035,.016),(.027,.022),
          (.018,.026),(.009,.028),(.001,.028)]
    colors=[bronze,brass,light,bronze,brass,light,brass,bronze,soot,'332F32',
            '7D5939',bronze,'24222B','20212B','282932','272731','25252E','272733',
            '473936',bronze,brass,soot,'302D32','302C2F','343037','413734','53423B',bronze,soot]
    turned(lambda a,row:dish(-a,*row),rows,colors,80)
    # Ground-darkened chasing and a second fine highlight on each leaf.
    for j in range(20):
        a=j*tau/20
        m.ball(light,dish(a,.138,.0053),(.00245,.0022,.00245),7,4)
        if j%2:continue
        for s in sides:
            def leaf(t):
                return dish(a+s*(.213*sin(t*pi)+.048*sin(t*tau)),.053+.069*t,.002)
            run('4F4340',leaf,14,.0017)
            run('746052',lambda t:leaf(t)+.0012*n+.001*Z,13,.00053,4)
            run('514443',lambda t:dish(a+s*.094*sin(pi*t),.071+.038*t,.0024),11,.00101,4)
        m.ball(bronze,dish(a,.069,.002),.0031,7,4)
    # Scratches interrupt the outer lip well above the player's viewpoint.
    for k in range(17):
        a=k*2.4
        run('473734',lambda t:dish(a+t*.021,.135+.004*t,.0052),3,.00053,4)

def reel():
    """Openwork reel with continuous winding, grooved pulley and ratchet."""
    center=V((.032,-.318,.929))
    n=-Y
    def pos(a,r,h):
        return center+n*h+r*(X*cos(a)+Z*sin(a))
    def axle(c,h0,h1,r,offset=V((0,0,0)),sides=24):
        m.rod(c,center+offset+h0*n,center+offset+h1*n,r,sides)
    m.finish('hide:cuff')
    axle(chestnut,-.054,-.008,.037)
    m.finish('metal:cuff')
    axle(soot,-.016,-.003,.064,sides=44)
    axle(bronze,-.004,.002,.069,sides=48)
    axle('774231',.002,.058,.052,sides=40)
    axle(soot,.056,.063,.055,sides=42)
    run('B76846',lambda t:pos(t*tau*10.5,.054,.0025+.0535*t),354,.00284,7)
    run('D39368',lambda t:pos(t*tau*10.5,.0565,.0031+.0535*t),326,.00053,4)
    for r,h,w,c in [(.070,.0,.0023,light),(.069,.06,.003,bronze),
                    (.067,.064,.0028,light),(.062,.064,.0015,brass),
                    (.022,.063,.0022,brass),(.012,.069,.0019,light)]:
        m.hoop(c,center+n*h,r,r,w,'Y',44,6)
    for i in range(7):
        theta=tau*i/7+.14
        for sign in sides:
            def spoke(t):
                return pos(theta+sign*(.105*sin(pi*t)+.05*t),.018+.046*t,.062)
            run(brass,spoke,12,.003,6)
            run(light,lambda t:spoke(t)+.0028*n,11,.00084,4)
        m.ball(light,pos(theta,.063,.066),.0031,8,5)
        m.ball(soot,pos(theta,.063,.068),.00143,6,4)
    axle(soot,.06,.068,.020)
    axle(brass,.068,.073,.011,sides=8)
    axle(bronze,.073,.075,.006,sides=12)
    m.rod(soot,pos(.16,.004,.075),pos(.16+pi,.004,.075),.0011,5)
    # Enamel guide and brass bridge run to the wrist straps.
    for side in sides:
        end=center+V((-.037*side,.012*side,.071*side))
        m.rod(soot,end,end+.075*n,.0064,10)
        m.rod(brass,end+.007*n,end+.058*n,.0048,10)
        m.ball(light,end+.077*n,.0062,10,5)
        m.ball(bronze,end,.0096,12,6)
        m.rod(bronze,end+.012*n,center+.012*n+.056*Z*side,.0044,8)
        m.rod(bronze,end+.066*n,center+.065*n+side*(.052*Z-.027*X),.0047,8)
        for j in range(4):
            m.hoop(soot,end+(.016+j*.012)*n,.0062,.0062,.0013,'Y',14,4)
    m.hoop(brass,center+V((.067,-.042,.023)),.010,.012,.0025,'X',18,6)
    run('AA6143',lambda t:center+V((.053+.024*t,-.055+.02*t,.011+.016*t)),8,.0023)
    # Knurled key against the inside edge of the wheel.
    q=pos(2.51,.049,.066)
    m.rod(soot,q,q+.014*n,.0048,9)
    m.rod(bronze,q+.011*n,q+.024*n,.0071,12)
    for j in range(3):
        m.hoop(brass,q+(.011+j*.006)*n,.007,.007,.0015,'Y',13,5)

def heirloom():
    """Nell's funeral sword. A divided silver reflection with black enamel
    and a mourning jewel that repeats the stone at her temple."""
    m.part('sword')
    # Author in the closed glove's rest frame. The game moves the whole
    # object with the hand and can put it away for a mantle.
    origin=V((.115,-.249,.751))+arm_landmarks(-1)[4]
    along=V((.985,0,-.173)).normalized()
    up=V((-along.z,0,along.x))
    def pt(x,y=0,z=0):
        return origin+x*along+y*Y+z*up
    m.finish('hide')
    m.rod('2B1721',pt(-.082),pt(.067),.013,20)
    m.finish('metal')
    for k in range(19):
        run('775036',lambda t:pt(-.079+.0074*(k+t),.013*cos(t*tau),.013*sin(t*tau)),22,.00079,5)
    for x,r in ((-.085,.018),(-.075,.015),(.055,.016),(.063,.022),(.087,.019),(.092,.016)):
        m.rod(brass,pt(x-.002),pt(x+.002),r,26)
    # Blackened silver planes split the cold and warm reflections.
    rings=[]
    for x,r,d in ((.083,.013,.006),(.103,.024,.007),(.128,.021,.006),
                  (.174,.016,.005),(.49,.012,.004),(.661,.01,.003),
                  (.737,.006,.002),(.785,.00024,.00019)):
        rings.append([pt(x,y*d,z*r) for y,z in ((0,1),(-.68,.68),(-1,.16),(-.82,0),
            (-1,-.16),(-.68,-.68),(0,-1),(.68,-.68),(1,-.16),(.82,0),(1,.16),(.68,.68))])
    shades=['E4DAC6','8298A0','243337','314748','88969A','D8C7AD']*2
    m.shell(rings,lambda j:shades[j],True,True,False)
    for s in sides:
        run('B28A51',lambda t:pt(.115+.43*t,.0064*s*(1-.54*t),0),28,.00085,5)
        for k in range(5):
            run(brass,lambda t:pt(.112+.016*k+.021*t,s*(.0064-.0027*sin(pi*t)),
                (.011-.0012*k)*sin(pi*t)*(1 if k%2 else -1)),14,.00072,5)
        def curl(t):
            return pt(.075+.017*sin(pi*2*t)+.015*t*t,.004*s*sin(t*pi),s*.087*t)
        run('855532',curl,36,[.009-.005*i/36 for i in range(37)],10)
        m.ball(light,curl(1),.007,14,9)
        run(brass,lambda t:pt(.079+.018*sin(2*pi*t),-.012,.028*s*sin(pi*t)),19,.002)
    for x,r in ((-.094,.019),(.074,.022)):
        m.finish('metal')
        m.ball(bronze,pt(x),r,18,12)
        for s in sides:
            m.finish('gem')
            m.ball('176263',pt(x,s*r*.83),r*.56,18,10)

def make(model):
    global m
    m=model
    bodice()
    for s in sides:
        arm(s)
    heirloom()
    m.finish('')
