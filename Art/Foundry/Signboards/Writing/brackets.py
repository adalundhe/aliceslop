"""Fascia hand. Original Roman profiles, 100 drawing units to the cap.
The board owns its joints and distress. The signwriter owns placement,
overall pressure, baseline, arch, italic lean and the three registrations.
"""
from math import hypot,sin,cos,pi,ceil
from boundaries import area

CAPS='AEFHILTV'

def _bend(start,a,b,end):
    """One cubic return including both ends, no duplicated joins."""
    return [tuple((1-t)**3*s+3*(1-t)**2*t*d+3*(1-t)*t*t*g+t**3*q
                  for s,d,g,q in zip(start,a,b,end)) for t in (0.,.14,.29,.46,.63,.8,.915,1.)]

def draw(face,char,w,e,hand,salt,jitter):
    def slip(tag):
        return hand*jitter(salt,'fascia/'+tag)
    size=w**.55
    heel=14.*size
    half=7.34*w*(1.+.018*slip('edge'))
    bar=7.*w*(1.+.024*slip('arm'))
    waist=52.55+.85*slip('waist')
    along=.43*slip('pull')
    rise=.28*slip('lift')
    crown=.19*slip('crown')

    def close(path,hole=False):
        # Long edges follow one slow pull all the way around the outline.
        # Shares the same field with the lining, including at every corner.
        points=[]
        for (x,y),(u,v) in zip(path,path[1:]+path[:1]):
            length=hypot(u-x,v-y)
            if length<1.e-8:continue
            steps=ceil(length/11.) if hand else 1
            for j in range(steps):
                a=x+(u-x)*j/steps
                b=y+(v-y)*j/steps
                points.append((a+along*sin(.01*pi*b),
                               b+rise*sin(.061*a)+crown*cos(.032*a+.019*b)))
        if (area(points)<0)!=hole:points.reverse()
        face.paths.append((hole,points))

    def foot(x,side,up=False,radius=half,slope=0.,fill=e):
        # Outermost foot to upright. A small square nip, then one smoothly
        # bracketed return tangent to the stem, also on a sloping stroke.
        height=3.2*size+.16*slip('heel')+e
        end=height+6.05*size
        edge=x+side*(heel+e)
        base=x+side*(radius+fill)
        ink=[(edge,-e)]+_bend((edge,height),
               (edge+.65*(base-edge),height+.3*size),
               (base+slope*(end-3.82*size),end-3.82*size),
               (base+slope*end,end))
        return [(u,100.-v)for u,v in ink] if up else ink

    def arm(x,side,bottom=False):
        # One end of a horizontal stroke. Wide triangular return from the
        # outside lip to a fine horizontal tangent. The whole outer arm,
        # including its terminal, is one edge independent of stroke order.
        x-=side*1.5
        def at(dx,dy):
            return x+side*dx,dy if bottom else 100.-dy
        lip=3.3*size
        run=(13.35 if bottom else 10.45)+1.7*size+.42*slip('run')
        depth=(6.9 if bottom else 3.2)*size+.30*slip('drop')
        drop=bar+depth
        return [at(e,-e),at(1.5+e,drop+e)]+_bend(
                at(1.5-lip-e,drop+e),at(-1.8-lip-e,bar+e+.13*depth),
                at(-.67*run-e,bar+e),at(-run-e,bar+e))

    def tongue():
        reach=50.+.36*slip('middle')
        span=11.62+.5*slip('tine')
        join=reach-10.9-e
        cap=reach-3.12*size-e
        upper=waist+.452*bar+e
        lower=waist-.452*bar-e
        top=waist+span+e
        low=waist-span-e
        return (_bend((join,upper),(cap-1.4,upper),(cap-.65,top-3.),(cap,top))
            +[(reach+e,top),(reach+e,low)]
            +_bend((cap,low),(cap-.65,low+3.),(cap-1.4,lower),(join,lower)))

    if char=='T':
        # The two terminals use the same pattern, mirrored on the stem.
        left=3.-3.*size
        right=69.+3.*size
        q=foot(36.,-1)
        q.extend([(36.-half-e,100.-bar-e)])
        q.extend(arm(left,-1)[::-1])
        q.extend(arm(right,1))
        q.extend([(36.+half+e,100.-bar-e)])
        close(q+foot(36.,1)[::-1])
    elif char in 'EFL':
        x=10.
        edge=x+half+e
        if char=='L':
            q=foot(x,-1)+foot(x,-1,True)[::-1]+foot(x,1,True)
        else:
            q=foot(x,-1)+foot(x,-1,True)[::-1]+arm((63. if char=='F' else 61.)+3.*size,1)
            upper=waist+.452*bar+e
            lower=waist-.452*bar-e
            q.extend([(edge,100.-bar-e),(edge,upper)])
            q.extend(tongue())
            q.append((edge,lower))
        if char=='F':
            q.extend(foot(x,1)[::-1])
        else:
            q.append((edge,bar+e))
            q.extend(arm((59. if char=='L' else 64.)+3.*size,1,True)[::-1])
        close(q)
    elif char=='I':
        close(foot(11.,-1)+foot(11.,-1,True)[::-1]+foot(11.,1,True)+foot(11.,1)[::-1])
    elif char=='H':
        def pair(x,side):
            return foot(x,side)+foot(x,side,True)[::-1]
        q=pair(10.,-1)+foot(10.,1,True)
        q.extend((x,waist+bar*.46+e)for x in (10.+half+e,67.-half-e))
        q.extend(foot(67.,-1,True)[::-1]+pair(67.,1)[::-1]+foot(67.,-1))
        q.extend((x,waist-bar*.46-e)for x in (67.-half-e,10.+half+e))
        close(q+foot(10.,1)[::-1])
    elif char in 'AV':
        # Parallel inner and outer branches join a SINGLE squared head.
        # Keep the outside apex tangent to each leg and place the two
        # feet around the centre of their own downstroke.
        a,b=(4.,67.) if char=='A' else (7.,68.)
        light=4.98*w*(1.+.019*slip('upstroke'))
        heavy=7.25*w
        crownX=.5*(a+b)+.42*slip('head')
        cap=2.99*size
        left=(crownX-cap-a+light)*.01
        right=(crownX+cap-b-heavy)*.01
        ul=e*hypot(1.,left)
        ur=e*hypot(1.,right)
        innerL=a+light+ul
        innerR=b-heavy-ur
        # The acute inside corner advances further than the outside lining.
        # Keep the registered counter open at heavy face weights.
        cross=35.15+.66*slip('bridge')
        upper=cross+.48*bar+e
        lower=cross-.48*bar-e
        joint=(innerR-innerL)/(left-right)
        outer=foot(a,-1,radius=light,slope=left,fill=ul)
        outer.extend([(a-light-ul+left*(100.+e),100.+e),
                      (b+heavy+ur+right*(100.+e),100.+e)])
        outer.extend(foot(b,1,radius=heavy,slope=right,fill=ur)[::-1])
        outer.extend(foot(b,-1,radius=heavy,slope=right,fill=ur))
        if char=='A':
            outer.extend([(innerR+right*lower,lower),(innerL+left*lower,lower)])
        else:
            outer.append((innerL+left*joint,joint))
        outer.extend(foot(a,1,radius=light,slope=left,fill=ul)[::-1])
        if char=='V':
            close([(a+b-x,100.-y)for x,y in outer])
        else:
            close(outer)
            if joint>upper+.05:
                close([(innerL+left*upper,upper),(innerL+left*joint,joint),
                       (innerR+right*upper,upper)],True)
    else:raise ValueError('Unknown bracketed cap '+char)
