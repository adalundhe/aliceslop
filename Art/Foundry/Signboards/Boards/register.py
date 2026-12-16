"""Facing details for the sign works, in the local registration frame."""
from math import cos, sin, pi, ceil
from smith import Z, X, rect, skin


def mould(b,name,finish,line,section):
    # Profile inset measured on each axis. Profiles run from outer to inner
    # across the visible face, then back to the outside below the return.
    rows = [[(x*(1-2*dx/b.w),y*(1-2*dy/b.h),z) for x,y in line] for dx,dy,z in section]
    b.part(name,finish,skin(rows,True),'moulding')


def screw(b,key,x,y,r,finish='Forged',seat=0.):
    # A pair of raised flats separated by a real open driver slot.
    # Keep slots off the reading field, even at minimum plate size.
    b.axle(key+'Rim',finish,(x,y,seat),Z,[(-r*.26,r*.72),(.01,r),(.34*r,.95*r)],8)
    a = b.rng(key+'angle').uniform(0.,pi)
    for j in range(2):
        points = [(x+.95*r*cos(a+pi*(.061+t*.878+j)),y+.95*r*sin(a+pi*(.061+t*.878+j)))
                  for t in (0.,.25,.5,.75,1.)]
        b.profile(key+'Flat'+str(j),finish,points,seat+.21*r,seat+.53*r)


def flat(b,layout,fixings,back=None):
    z = -b.d if back is None else back
    return dict(kind=layout,sites=[layout],anchor=(0.,0.,z),normal=Z,
                supports=[(x,y,z) for x,y in fixings],eyes=[])


def arc(w,h,k=24):
    return [(w*.5*cos(2*pi*i/k),h*.5*sin(2*pi*i/k)) for i in range(k)]


def contours(w,h,cut):
    x,y = w*.5,h*.5
    c = min(w,h)
    if cut=='oval':
        return arc(w,h,24),.758*x,.572*y
    if cut=='crown':
        # Circular-looking segment over a rectangular light. The top quarter
        # of the sheet is kept clear of type to follow the rising head.
        chain = [(x*cos(i*pi/16.),y*(.68+.32*sin(i*pi/16.))) for i in range(17)]
        return [(-x,-y),(x,-y)]+chain,.943*x,.58*y
    if cut=='capsule':
        radius = .248*c
        head = [(x-radius+radius*cos(a*pi/8.),y-radius+radius*sin(a*pi/8.))
                for a in range(5)]
        foot = [(u,-v) for u,v in reversed(head)]
        return foot+head+[(-u,-v) for u,v in foot+head],.742*x,.795*y
    if cut=='shield':
        # Scalloped shoulders and a small pendant toe.
        side = [(x*.37,-y*.88),(x*.8,-y*.88),(x,-y*.58),(x,y*.61),
                (x*.86,y*.64),(x*.77,y*.95),(x*.42,y*.95),(x*.35,y)]
        path = [(0.,-y)]+side+[(-px,py) for px,py in reversed(side)]
        return path,.766*x,.73*y
    if cut=='lugs':
        return [(x*u,y*v) for u,v in ((-.91,-1),(.91,-1),(.91,-.24),(1,-.19),
                 (1,.19),(.91,.24),(.91,1),(-.91,1),(-.91,.24),(-1,.19),(-1,-.19),(-.91,-.24))],.847*x,.864*y
    if cut=='snip':
        return [(-x,-y),(.86*x,-y),(x,-.71*y),(x,y),(-x,y)],.818*x,.808*y
    width = {'lozenge':.148,'round':.078,'chamfer':.024,'pillow':.052,
             'hem':.041,'step':.062,'fold':.026}.get(cut,0.)
    dx = .154 if cut in ('lozenge','round') else .09
    return rect(-x,-y,x,y,width*c),(1.-dx)*x,(1.-dx)*y


def plate(b,layout,cut):
    w,h,d = b.w,b.h,b.d
    x,y,s = w*.5,h*.5,min(w,h)
    line,cx,cy = contours(w,h,cut)
    card = b.chart('Face',(-x,-y,x,y),'laid' if cut in ('paste','snip') else 'solid')
    # Bevels include a return on the back, so neither transparent edges nor
    # the cast apron depend on reverse-facing polygons.
    depth = min(.24*d,.27,.021*s)
    reduction = 1.-2*depth/s
    layers = [(reduction,-d),(1.,-d+depth),(1.,-depth),(reduction,0.)]
    b.part('Face',b.face,skin([[(u*r,v*r,z) for u,v in line] for r,z in layers]),'blank')
    if cut in ('paste','snip'):
        # Paste beds the entire rear rather than inventing metal pegs.
        return line,[-cx,-cy,cx,cy],flat(b,layout,[(0.,0.)])
    rim = min(.022*s,.91)
    accents = {'shield':'Bronze','lozenge':'Slate','chamfer':'Freestone','fold':'BlueEnamel',
               'pillow':'BlackCasting','step':'Slate','round':'Bronze','lugs':'BlackCasting',
               'capsule':'Porcelain','oval':'Porcelain','hem':'BlueEnamel'}
    if cut in accents:
        f = accents[cut]
        foot = min(rim*.38,.49*d)
        mould(b,'Quirk',f,line,[(0.,0.,-depth*.82),(rim*.43,rim*.43,foot*.97),
                 (rim*.92,rim*.92,foot),(rim*1.36,rim*1.36,foot*.22),
                 (rim*1.46,rim*1.46,-depth*.74)])
        if cut in ('shield','round','step','pillow'):
            mould(b,'Margin',f,line,[(rim*1.51,rim*1.51,-depth*.2),
                      (rim*1.91,rim*1.91,foot*.33),(rim*2.23,rim*2.23,-depth*.21)])
            cy = min(cy,y-rim*2.5)
    if layout=='window':
        # Real pane with perimeter putty or glass clips. This replaces a pane
        # occupying the aperture. Do not laminate over an opaque wall.
        metal = 'Bronze' if cut=='crown' else 'Lampblack'
        seat = min(s*.046,2.1)
        if cut!='clip':
            mould(b,'Rebate','GreenOil',line,[(-seat,-seat,-d-.31),
                       (-seat,-seat,.81),(.16,.16,.71),(.16,.16,-d-.31)])
            mould(b,'Putty','Putty',line,[(.11,.11,-.07),(.11,.11,.56),
                        (.66*seat,.66*seat,.07),(.71*seat,.71*seat,-.08)])
        else:
            for idx,k in enumerate((-1.,1.)):
                b.box('Jamb'+str(idx),metal,(k*x-.09-(seat if k<0 else 0.),-y,-d-.31),
                      (k*x+.09+(seat if k>0 else 0.),y,.19),'bracket')
        fixings = []
        for a in (-1,1):
            for j in (-1,1):
                px,py = a*(x+.52*seat),j*y*(.46 if cut=='crown' else .738)
                if cut=='clip':
                    # A toe on the face, a tail secured to the jamb.
                    b.box('Ear'+str(len(fixings)),metal,
                          (a*(x-.1)-seat*.86,py-seat*.5,-.019),
                          (a*(x-.1)+seat*.86,py+seat*.5,.29))
                    screw(b,'Stud'+str(len(fixings)),px,py,seat*.21,metal,.29)
                fixings.append((px,py))
        cx = min(cx,x-1.11*seat-.14)
        return line,[-cx,-cy,cx,cy],flat(b,layout,fixings,-d-.31)
    if cut in ('chamfer','lozenge','step'):
        # Bed on lime or plaster. No screw head raised through incised slate.
        b.box('Bed','Lime',(-.788*x,-.81*y,-d-.34),(.788*x,.81*y,-d+.05),'bedding')
        points = [(-x*.69,0.),(x*.69,0.)]
        return line,[-cx,-cy,cx,cy],flat(b,layout,points,-d-.34)
    r = min(s*.032,.63)
    if cut in ('lugs','shield','oval','capsule','round'):
        a = {'shield':.875,'lugs':.952,'oval':.865,'round':.881,'capsule':.87}[cut]*x
        points = [(-a,0.),(a,0.)]
        r = min(r,x*(.037 if cut=='lugs' else .072))
        cx = min(cx,a-1.23*r)
    else:
        ypin = y-max(1.5*r+rim*2.32,.11*y)
        points = [(a*(x-rim*2.5-r*1.74),j*ypin) for a in (-1,1) for j in (-1,1)]
        cx = min(cx,points[-1][0]-1.2*r)
    for i,(u,v) in enumerate(points):
        card['pegs'].append((u,v,r))
        if cut=='lugs':
            b.axle('Bolt'+str(i),'Forged',(u,v,0.),Z,
                   [(-d,.61*r),(.08*r,.62*r),(.11*r,1.1*r),(.8*r,r)],6)
        else:
            screw(b,'Screw'+str(i),u,v,r,'Bronze' if cut in ('shield','capsule') else 'Forged')
    return line,[-cx,-cy,cx,cy],flat(b,layout,points)

def fascia(b,layout,cut,ends):
    w,h,d = b.w,b.h,b.d
    x,y = w*.5,h*.5
    width = min(w*.052,5.4)
    cleat = min(d,.32*width+1.1)
    # Rear ledges at less than the 30-inch pitch in Work (1889). Tie every
    # separate plank to each ledge before fastening the assembly to the wall.
    reach = x-width*.73
    n = max(1,ceil(2*reach/74.))
    anchors = []
    for j in range(n+1):
        u = reach*(2*j/n-1)
        b.box('Ledge'+str(j),'Oak',(u-width*.5,-y+.64,-d-cleat),
              (u+width*.5,y-.64,-d+.02),'cleat')
        for k,(low,high) in enumerate(zip(ends,ends[1:])):
            b.axle('Auger'+str(j)+'x'+str(k),'Forged',(u,(low+high)*.5,-d-cleat),Z,
                  [(0.,.34),(.23,.26),(.24,.145),(cleat+d*.57,.15)],5)
        for v in (-y+.99,y-.99):
            anchors.append((u,v))
    moulded = cut in ('console','cove','cornice','returns','beaded')
    if moulded:
        # Three different section families with a stepped cornice, a bead
        # return or a rising hollow. Frame attached to the complete face.
        line = rect(-x,-y,x,y)
        a = min(1.,h/48.,w/94.)
        shape = {
            'cove':[(0.,-.04),(.14,1.6),(.93,1.6),(.97,1.31),(1.42,.61),(2.13,.24),(2.31,-.05)],
            'beaded':[(0.,-.04),(.03,.37),(.26,.38),(.46,.77),(.82,.93),
                      (1.24,.76),(1.43,.38),(1.66,.34),(1.68,-.04)],
        }.get(cut,[(0.,-.03),(.04,.92),(.56,.99),(.77,.64),
                   (.89,.23),(1.34,.15),(1.53,.51),(1.79,.53),(2.09,-.047)])
        mould(b,'StaffBead','RoyalOil',line,[(a*i,a*i,a*r) for i,r in shape])
        if cut in ('console','returns'):
            mould(b,'Gilt','Bronze',line,[(2.25*a,2.25*a,-.05),
                      (2.54*a,2.54*a,.24*a),(2.91*a,2.91*a,-.045)])
    if cut in ('console','cornice','cove','weather'):
        # A true inclined weather return projecting beyond the exposed edge.
        cap = 3.2 if cut=='weather' else 5.2
        over = 1.4 if cut=='weather' else 3.7
        points = [(y-.21,-d-cleat+.02),(y-.21,cap-.48),
                  (y-.94,cap-.28),(y-.97,cap),(y+.56,cap),
                  (y+1.49,-d-cleat+.02)]
        b.part('WaterTable','Lead',skin([[(u,v,z) for v,z in reversed(points)]
                          for u in (-x-over,x+over)]),'hood')
        if cut!='weather':
            b.box('Cornice','RoyalOil',(-x-1.,y-1.56,.24),(x+1.,y+.06,cap-.71),'rail')
    if cut in ('console','returns'):
        # Two moulded cheeks fill the corners without trespassing on the type.
        k = min(.17*h,.064*w,7.4)
        for j,direction in enumerate((-1,1)):
            u = direction*(x-k*.58)
            tongue = [(u+a*k,y*f) for a,f in ((-.46,-.92),(.46,-.92),(.42,-.66),(.31,-.53),
                      (.41,.51),(.56,.66),(.56,.88),(-.56,.88),(-.56,.66),(-.41,.51),
                      (-.31,-.53),(-.42,-.66))]
            b.profile('Cheek'+str(j),'WineOil',tongue,-.031,2.71,'console')
            for q,v in enumerate((-.74*y,.71*y)):
                b.axle('Patera'+str(j)+str(q),'Bronze',(u,v,2.69),Z,
                      [(0.,k*.39),(.23,k*.38),(.29,k*.21),(.5,k*.16)],10)
    if not moulded:
        for i,u in enumerate((-reach,reach)):
            if cut=='dogs':
                b.box('Cramps'+str(i),'Forged',(u-.72,-y+.37,-.01),(u+.72,y-.37,.29),'strap')
            for j,(a,c) in enumerate(zip(ends,ends[1:])):
                v = (a+c)*.5
                r = min(.41,width*.18)
                b.charts[j]['pegs'].append((u,v,r))
                screw(b,'FaceBolt'+str(i)+'y'+str(j),u,v,r,'Forged',.29 if cut=='dogs' else 0.)
    margin = max(min(3.4,h*.14),k*1.17) if cut in ('console','returns') else min(w*.13,5.3)
    return rect(-x,-y,x,y),[-x+margin,-y+min(4.,.13*h),x-margin,y-min(4.,.13*h)],flat(b,layout,anchors,-d-cleat)
