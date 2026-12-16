"""Editable geometric signwriter. Source profiles in alphabet.py, no font engine."""
from functools import lru_cache
from math import cos,sin,hypot,pi,sqrt,isfinite
from hashlib import blake2s
from signwork import Face
from alphabet import SKELETON,ALIASES

FAMILIES=('roman','egyptian','tuscan','brush','facet')
EMBLEMS=('mortar','key','boot','fish','sheaf','reel','watch','quill','teapot','hat','book',
         'candle','horseshoe','bell','anchor','scissors','spectacles','rose','bottle','wheel',
         'hammer','loaf','pearl','urn','crown','camera','scales','brush','star','carriage','shell',
         'lyre','spool','saw','rope','cow')
SCROLLS=('vine','fan','volute','ribbon','chain','wings')
# Half-thickness of vertical and horizontal strokes, and natural width ratio.
NIB={'roman':(7.75,3.85,1.),'egyptian':(8.55,7.3,1.04),'tuscan':(7.6,5.7,.88),
     'brush':(7.15,6.4,.93),'facet':(8.3,7.5,.825)}
KERN={'AV':-.052,'VA':-.045,'WA':-.03,'Ta':-.048,'Te':-.05,'To':-.05,'Ty':-.035,
      'LT':-.037,'Yo':-.046,'Fa':-.033,'Wo':-.031,'Vi':-.022,'PA':-.044,'AT':-.043,
      'LA':-.011,'ff':.019,'fi':.014,'ft':.017,'ry':-.012,'TC':-.016}

def _jitter(seed,tag):
    return int.from_bytes(blake2s((str(seed)+'/'+str(tag)).encode(),digest_size=4).digest(),'little')/2147483648.-1.

def _uv(s):
    x,y=s.replace(':',',').split(',')
    return float(x),float(y)

def _unit(x,y):
    length=hypot(x,y)
    if length<1.e-9:raise ValueError('Coincident points')
    return x/length,y/length

def _knots(tokens,family):
    pts=[_uv(tokens[0])]
    i=1
    while i<len(tokens):
        knot=tokens[i];i+=1
        if ':' not in knot:
            pts.append(_uv(knot))
            continue
        a,b=pts[-1];x,y=_uv(knot)
        u,v=_uv(tokens[i]);i+=1
        if family=='facet':
            # Cut back the square corner on two edges. The cutter leaves
            # the middle straight, even on a bowl with a short shoulder.
            pts.extend([(.43*a+.57*x,.43*b+.57*y),(.43*u+.57*x,.43*v+.57*y),(u,v)])
        else:
            n=6 if max(hypot(a-x,b-y),hypot(u-x,v-y))>18 else 4
            for k in range(1,n+1):
                t=k/n
                h=2*(1-t)*t
                if family=='egyptian':h*=1.13
                den=(1-t)**2+h+t*t
                pts.append(((a*(1-t)**2+h*x+u*t*t)/den,(b*(1-t)**2+h*y+v*t*t)/den))
    return pts

def _poly(f,pts):
    out=[]
    for u,v in pts:
        if not out or hypot(u-out[-1][0],v-out[-1][1])>1.e-7:out.append((u,v))
    if len(out)>2:f.paths.append((False,out))

def _stroke(f,shape,family,weight,expand,hand,seed,cut,letter):
    flag=''
    if shape[0] in '|<>^+/*':flag=shape[0];shape=shape[1:]
    items=shape.split()
    if flag=='*':
        x,y=_uv(items[0]);a,b=_uv(items[1])
        pts={'tuscan':4,'egyptian':8,'facet':8}.get(family,20)
        f.circle(x,y,a*weight+expand,b*weight+expand,facets=pts)
        return
    a,b,_=NIB[family]
    if flag=='+':b*=.93
    if flag=='/':
        a*=.58 if family=='roman' else .83
        b*=.84
    points=_knots(items,family)
    # A wet nib may wander slightly on a long pull. The pressure pattern
    # is continuous across every facet of a curve and locked at each join.
    if hand:
        subdiv=[points[0]]
        for j,((x,y),(u,v)) in enumerate(zip(points,points[1:])):
            if hypot(x-u,y-v)>37:
                h=_jitter(seed,130+j)*hand
                subdiv.append((.62*x+.38*u+h,.62*y+.38*v-h*.53))
                h=_jitter(seed,156+j)*hand
                subdiv.append((.25*x+.75*u-h*.57,.25*y+.75*v+h*.38))
            subdiv.append((u,v))
        points=subdiv
    closed=points[0]==points[-1]
    if closed:points.pop()
    dirs=[_unit(c-x,d-y)for (x,y),(c,d) in zip(points,points[1:]+([points[0]] if closed else []))]
    left=[];right=[]
    grain=_jitter(seed,0)*hand if hand else 0
    sweep=_jitter(seed,1)*hand if hand else 0
    for i,(x,y) in enumerate(points):
        t=i/(len(points)-1)
        p=dirs[i-1] if i or closed else dirs[0]
        q=dirs[i] if i<len(dirs) else dirs[-1]
        z=p[0]+q[0];w=p[1]+q[1]
        u,v=_unit(z,w) if abs(z)+abs(w)>1.e-8 else q
        m=min(1.49,1./max(.25,u*p[0]+v*p[1]))
        # Broad-edge contrast and pressure along the length. A shallow
        # bowl may share a stroke with an almost upright downstroke.
        half=hypot(v*a,u*b)
        if family=='tuscan':half*=.86+.14*cos(t*2*pi)**2
        if family=='brush':half*=.86+.23*sin(pi*t)
        if family=='roman':half*=1.+.17*u*v
        if hand:
            half*=1.+.085*grain+.091*sweep*(2*t-1)
            if closed:half-=.091*sweep*(2*t-1)*half
        radius=half*weight+expand
        if family=='facet' and not closed and i in (0,len(points)-1):
            radius*=.88
        ox=-v*m*radius;oy=u*m*radius
        if not closed and (not i or i==len(points)-1):
            d=-1 if not i else 1
            extension=expand+(.1 if flag in ('|','>','<') else .36)*half*weight
            x+=u*d*extension;y+=v*d*extension
            if family=='brush' and not cut:
                ox+=u*radius*.24;oy+=v*radius*.24
                f.circle(x,y,radius*.88,radius*.83,facets=12)
        left.append((x+ox,y+oy));right.append((x-ox,y-oy))
    # Split closed paths at two opposite stations. The resulting strips
    # preserve an empty counter even in positive-only union consumers.
    if closed:
        split=len(points)//2
        _poly(f,left[:split+1]+right[:split+1][::-1])
        _poly(f,left[split:]+left[:1]+right[:1]+right[split:][::-1])
    else:_poly(f,left+right[::-1])
    if family in ('roman','tuscan','egyptian'):
        for index in (0,-1):
            x,y=points[index]
            u,v=dirs[index]
            if index:u=-u;v=-v
            s=weight**.55
            if flag and flag in ('|','<','>','/'):
                if flag=='<' and index:continue
                if flag=='>' and not index:continue
                if flag=='/':
                    if letter not in 'AXVYWxyvw':continue
                    if letter=='A' and index:continue
                    if letter in 'VYWvw' and not index:continue
                    if letter in 'Ww' and x<65:continue
                    if letter=='y' and index:continue
                def place(path):
                    _poly(f,[(x+dx*s+(expand if dx>0 else -expand if dx<0 else 0),
                              y+(1 if v>0 else -1)*(dy*s+(-expand if dy<0 else expand))) for dx,dy in path])
                if family=='tuscan':
                    place([(-14,-4),(0,1),(14,-4),(13,1),(8,8),(-8,8),(-13,1)])
                elif family=='egyptian':
                    place([(-13,-3),(13,-3),(13,6),(-13,6)])
                else:
                    place([(-14,-3),(14,-3),(14,.6),(9,2),(6,7),(-6,7),(-9,2),(-14,.6)])
            if flag=='^' and (index or x<10 or abs(v)>.28):
                direction=1 if y>=40 else -1
                if abs(v)<.23:
                    wing=6 if family=='egyptian' else 3
                    _poly(f,[(x-wing*s-expand,y+direction*(b+expand)),(x+wing*s+expand,y+direction*(b+expand)),
                             (x+wing*s+expand,y-direction*10*s),(x-wing*s-expand,y-direction*10*s)])
                else:
                    f.poly(x-a,y,x+a,y,x+a*.83,y+direction*16,x-a*.55,y+direction*5)
        if letter not in 'MN' and family=='tuscan' and flag in ('|','<','>') and not closed:
            x,y=points[0];u,v=points[-1]
            if abs(x-u)<2 and abs(y-v)>55:
                h=(v+y)*.5
                f.poly(x-11*weight-expand,h,x,h+8+expand,x+11*weight+expand,h,x,h-8-expand)

def _bounds(face):
    x,y=zip(*(q for _,p in face.paths for q in p))
    return min(x),min(y),max(x),max(y)

@lru_cache(4096)
def _shape(c,family,weight,expand,hand,salt,cut):
    f=Face()
    if family=='roman' and not cut:
        import brackets
        if c in brackets.CAPS:
            brackets.draw(f,c,weight,expand,hand,salt,_jitter)
            return f,_bounds(f)
    for j,path in enumerate(SKELETON[c]):
        _stroke(f,path,family,weight,expand,hand,str(salt)+'/'+str(j),cut,c)
    return f,_bounds(f)

def _characters(text):
    result=[ALIASES.get(c,c) for c in text]
    unknown=set(result).difference(SKELETON).difference({' '})
    if unknown:raise ValueError('Undrawn glyphs '+repr(sorted(unknown)))
    return result

def _runs(text,family,height,tracking,smallcaps,weight,cut=False):
    if family not in NIB:raise ValueError(family)
    if not (.52<=weight<=1.42 and -.02<=tracking<=1 and height>0):raise ValueError('Invalid sign dimensions')
    x=0.;last=''
    runs=[]
    for c in _characters(text):
        if c==' ':
            x+=(.37+tracking)*height
            last=''
            continue
        scale=height*.01
        if smallcaps and c.islower():c=c.upper();scale*=.739
        if last:x+=max(.004,tracking+KERN.get(last+c,0.))*height
        master,bounds=_shape(c,family,weight,0.,0.,0,cut)
        left,low,right,high=bounds
        sx=scale*NIB[family][2]
        runs.append((c,x,scale,sx,bounds))
        x+=(right-left)*sx
        last=c
    return x,runs

def measure(text,family='roman',height=60.,tracking=.08,smallcaps=False,weight=1.):
    return _runs(text,family,height,tracking,smallcaps,weight)[0]

def write(text,family='roman',height=60.,x=0.,y=0.,width=None,tracking=.08,slant=0.,arch=0.,
          smallcaps=False,weight=1.,outline=0.,shadow=(0.,0.),hand=0.,seed=0,cut=False):
    """Return (ink, lining, shade). Composite shade first, ink last.
    Height is the nominal cap height in local chart units. Width fits the
    horizontal extent of ink. Outlines and cast shade extend beyond it.
    Positive arch lifts the centreline above the ends of the baseline.
    """
    if not 0<=hand<=1 or outline<0:raise ValueError('Hand or outline')
    if cut:hand=0.
    natural,runs=_runs(text,family,height,tracking,smallcaps,weight,cut)
    if not runs:return Face(),Face(),Face()
    if width is None:width=natural
    if not all(map(isfinite,(height,width,x,y,tracking,slant,arch,weight,outline,*shadow))) or width<=0:raise ValueError('Extent')
    wr=width/natural
    ink=Face();lining=Face()
    rhythm=_jitter(seed,'rhythm')*hand
    for i,(c,start,scale,sx,box) in enumerate(runs):
        salt=str(seed)+':'+str(i)+':'+c if hand else 0
        motion=hand*height
        pressure=weight*(1.+.055*hand*_jitter(salt,0))
        drift=motion*(.012*_jitter(salt,1)+.008*rhythm*sin(i*1.22))
        rise=1.+hand*.026*_jitter(salt,2)
        lean=slant+hand*(.033*_jitter(salt,4)+.013*rhythm)
        side=motion*.008*_jitter(salt,3)
        for output,spread in ((ink,0.),(lining,outline)):
            if output is lining and not spread:continue
            expansion=spread/(sqrt(wr*sx*scale))
            f,_=_shape(c,family,pressure,round(expansion,6),hand,salt,cut)
            for hole,path in f.paths:
                pts=[]
                for u,v in path:
                    dy=v*scale*rise+drift
                    dx=wr*(start+(u-box[0])*sx+side)+lean*dy
                    pts.append((dx,dy))
                output.paths.append((hole,pts))
    left,_,right,_=_bounds(ink)
    ratio=width/(right-left)
    for face in (ink,lining):
        for _,points in face.paths:
            for i,(u,v) in enumerate(points):
                dx=(u-left)*ratio
                t=dx/width
                points[i]=(x+dx,y+v+4*arch*t*(1-t))
    shade=Face()
    if shadow[0] or shadow[1]:shade.mount(lining if outline else ink,*shadow)
    return ink,lining,shade

def emblem(kind,x,y,width,height,variant=0):
    from illustration import draw
    return draw('emblem',kind,x,y,width,height,variant)

def scroll(kind,x,y,width,height,variant=0):
    from illustration import draw
    return draw('scroll',kind,x,y,width,height,variant)

def contours(face):
    from boundaries import loops
    return loops(face)


def write_path(text,path,*,height=60.,**style):
    """Follow a cm polyline, using its local normal for letter height.
    For painted traces, provide a smooth sampled baseline. Keep inside
    curvature radius above cap height. Width defaults to the arc length.
    """
    from bisect import bisect_right
    from math import ceil
    knots=list(path)
    if len(knots)<2 or not all(isfinite(x+y) for x,y in knots):raise ValueError('Baseline')
    if any(s in style for s in ('x','y','arch')):raise ValueError('Choose a single baseline')
    distances=[0.];tangents=[]
    for (u,v),(x,y) in zip(knots,knots[1:]):
        tangents.append(_unit(x-u,y-v))
        distances.append(distances[-1]+hypot(x-u,y-v))
    normals=[]
    for (a,b),(c,d) in zip(tangents[:1]+tangents,tangents+tangents[-1:]):
        normals.append(_unit(-b-d,a+c))
    def plane(s,h):
        j=max(0,min(len(tangents)-1,bisect_right(distances,s)-1))
        t=(s-distances[j])/(distances[j+1]-distances[j])
        k=min(1.,max(0.,t))
        x,y=knots[j];u,v=knots[j+1]
        a,b=normals[j];c,d=normals[j+1]
        nx,ny=_unit(a+(c-a)*k,b+(d-b)*k)
        return (x+t*(u-x)+nx*h,y+t*(v-y)+ny*h)
    style.setdefault('width',distances[-1])
    output=write(text,height=height,**style)
    for face in output:
        for _,line in face.paths:
            back=[]
            for (a,b),(x,y) in zip(line,line[1:]+line[:1]):
                count=max(1,ceil(abs(x-a)/(height*.135)))
                for j in range(count):
                    back.append(plane(a+(x-a)*j/count,b+(y-b)*j/count))
            line[:]=back
    return output
