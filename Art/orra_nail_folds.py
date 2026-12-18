"""Keratin and split cuticles for the Last Applause Blender source.
All dimensions are in the local hand before suspension. A nail, its folds
and any free piece of skin share one evaluation of the displaced fingertip.
"""
from math import exp, sin, cos, pi
import numpy as np
from mathutils import Vector


def bell(x, width):
    return exp(-(x/width)**2)


def mix(a, b, t):
    return a+(np.asarray(b)-a)*max(0., min(1., t))


def closed_grid(points, colors, underside, rows, columns):
    """Connect the two sampled faces and turn the entire outer edge."""
    count=rows*columns
    faces=[]
    for v in range(rows-1):
        for u in range(columns-1):
            a=v*columns+u
            ids=(a,a+1,a+columns+1,a+columns)
            faces.extend((ids,tuple(j+count for j in reversed(ids))))
    perimeter=list(range(columns))
    perimeter += [v*columns+columns-1 for v in range(1,rows)]
    perimeter += [count-i-1 for i in range(1,columns)]
    perimeter += [v*columns for v in range(rows-2,0,-1)]
    for j,a in enumerate(perimeter):
        b=perimeter[j-1]
        faces.append((b,a,a+count,b+count))
    return points+underside,faces,colors+[(c*np.array((.64,.41,.37))) for c in colors]


class NailBed:
    def __init__(self,shell,ray,axis,across,out,length,width):
        self.shell=shell
        self.end=ray[3]
        self.axis,self.across,self.out=axis,across,out
        self.length,self.width=length,width

    def skin(self,u,t,edge=0.):
        z=-self.length*(1.-t)-.27+1.86*u*u*(1.-t)-2.23*u**4*t+edge
        w=u*self.width*(.863+.137*sin(pi*t))
        ray=self.out*5.43+self.across*w
        ray/=np.linalg.norm(ray)
        start=self.end+self.axis*z+ray*13.4
        hit=self.shell.ray_cast(Vector(start),-Vector(ray),25.)
        if hit[0] is None:
            raise ValueError(f"No cuticle support at {u:.3f}, {t:.3f}")
        return np.asarray(hit[0])

    def fold(self,seed):
        """A dry proximal seal continuous with both lateral folds.

        Lower strands of the skin turn into the bed. Fissures carry
        across the dry edge in addition to changing its colour.
        """
        points,under,colors=[],[],[]
        # Uneven spacing and depth, shorter splits in the lateral folds.
        flaws=[(.124+.019*sin(seed),.34),(.277+.024*cos(seed),.38),
               (.37+.021*sin(2*seed),.69),(.487+.048*cos(1.32*seed),.88),
               (.572+.043*sin(3.8*seed),.53),(.689+.031*cos(2.38*seed),.59),
               (.805+.044*sin(1.64*seed),.36)]
        path=[*np.linspace(0.,1.,41),*(q+b for q,_ in flaws for b in (-.0081,0.,.0074))]
        path=sorted(set(path))
        for f in path:
            s=2*f-1
            a=abs(s)
            tip=max(0.,(a-.815)/.185)
            # Bend round the proximal corners. Along the sides the
            # width runs across the plate. At the root it runs down it.
            u0=1.002*np.tanh(2.39*s)/np.tanh(2.39)
            t0=.795*a**3.04
            side=min(1.,a*1.8)
            irregular=.51*sin(121*f+seed)+.25*sin(192*f-2.8*seed)+.24*cos(57*f)
            for j in range(6):
                v=j/5.
                crack=max(k*bell(f-p+.0063*v*sin(seed+41*p),.0048+.003*v) for p,k in flaws)
                crack*=bell(v-.39,.46)*(.78+.21*sin(41*f+2*seed))
                cut=1.-.287*crack
                u=u0+(v-.42)*.223*side*np.sign(s)*cut+.013*irregular*side
                t=t0+(.54-v)*.22*(1.-side*.791)*cut+.012*irregular
                site=self.skin(u,t)
                crest=bell(v-.328,.306)
                lift=-.326+.918*crest+.136*irregular-.42*crack-.64*tip*tip
                dry=bell(v-.269,.243)*(.75+.23*irregular-.29*crack)
                pale=np.array((.638,.524,.411))
                living=np.array((.315,.185,.181))
                color=mix(living,pale,dry)
                color=mix(color,(.091,.018,.017),crack*1.21)
                points.append(site+self.out*lift)
                under.append(site-self.out*(.66+.63*tip*tip+.42*crack))
                colors.append(color*(.903+.211*irregular+.083*cos(57.*v+seed)))
        return closed_grid(points,colors,under,len(path),6)

    def peel(self,side,start,extent,seed):
        """One pulled sliver attached under the folded edge of the nail."""
        points,under,colors=[],[],[]
        for k in range(17):
            v=k/16.
            arch=sin(pi*.84*v)
            width=(.113+.033*sin(12*v+seed))*(1.-.91*v*v)
            for j in range(7):
                s=j/3.-1.
                # Tips curl toward the plate. No rigid triangular paper fin.
                u=side*(1.-.145*arch+.015*sin(11*v)+width*s)
                t=start-extent*(v-.051*s*sin(4*v+seed))+.021*sin(19*s+seed)*v**5
                site=self.skin(u,t)
                lift=-.57+1.35*v+1.16*arch-.371*s*s+.327*v*s
                lift+=.079*sin(9*s+1.39*v+seed)*v
                pale=mix(np.array((.32,.064,.043)),(.624,.512,.392),1.4*v)
                color=pale*(.85+.112*sin(13*s+v)+.074*cos(9*s-.17*v+seed))
                p=site+self.out*lift
                points.append(p)
                under.append(p-self.out*(.232-.157*v+.05*(1.-s*s)))
                colors.append(color)
        return closed_grid(points,colors,under,17,7)


def plate_color(n,i,u,t):
    # Each crescent sits under the plate. Unequal distal stains, narrow
    # longitudinal flecks and cloudy separation at chipped free margins.
    seed=1.69*i+3.04*n
    amber=.48+.41*sin(seed+1.3)
    light=mix(np.array((.326,.269,.268)),(.283,.214,.146),amber)
    arc=.165-.131*u*u+.027*cos(4*u+seed)
    pigment=mix(light,(.549,.504,.436),.68*bell(t-arc,.138))
    pigment*=.964+.039*sin(43*u+.88*t+seed)+.042*cos(12*u-.28*t)
    # A sinking crescent, a marginal stain or a short central blot.
    # Keep a run of intact plate even between two broken margins.
    ux=((-.49,.26,.05,.37,-.49),(-.17,.59,.69,-.45,.32))[n][i]
    vy=((.224,.59,.58,.81,.49),(.157,.47,.72,.54,.76))[n][i]
    cross=((.55,.375,.25,.27,.38),(.73,.257,.347,.27,.51))[n][i]
    span=((.138,.239,.088,.163,.21),(.114,.13,.167,.211,.136))[n][i]
    mask=bell(u-ux+.12*cos(7*t+seed),cross)*bell(t-vy+.037*sin(5*u+seed),span)
    deep=((.59,.84,.046,.107,.42),(.75,.038,.71,.219,.87))[n][i]
    mask*=.92+.19*sin(12*u+4*t)+.14*cos(20*t+6*u)+.077*sin(41*t+9*u)
    pigment=mix(pigment,(.057,.013,.027),deep*mask*1.54)
    for j in range(3):
        x=.681*sin(seed*5.64+2.36*j)-.03*t
        streak=bell(u-x,.046)*bell(t-.68-.172*cos(j+seed),.112+.042*j)
        pigment=mix(pigment,(.103,.028,.036),streak*(.18+.61*deep))
    edge=.853-.087*u*u+.042*cos(13*u+seed)+.059*sin(4*u+seed)
    loss=max(0.,min(1.,(t-edge)*8.3))
    pigment=mix(pigment,(.52,.46,.339),loss*.72)
    pigment*=1.-.29*bell(t-edge,.041)
    return pigment

