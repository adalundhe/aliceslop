"""Bias and openwork geometry for a sewn garment, in model space."""
from math import cos, isfinite, pi, sin
from mathutils import Vector


def release(a,b,x):
    t = max(0.,min(1.,(x-a)/(b-a)))
    return t*t*(3.-2.*t)


def bias_fold(point, centre, angle, shear, amount):
    """Keep the radial folds. Let the bias advance with the physical drop.

    The same station of a lifted or turned edge can occur at very different
    heights. Using the nominal row as height makes an adjacent fold overtake
    it. Slide tangentially in the local vertical plane of the cloth grain.
    """
    across = Vector((-sin(angle),cos(angle),0.))
    change = shear*(point.z-centre.z) - across.dot(point-centre)
    return point+across*(amount*change)


def regular(v):
    if not isfinite(v.length_squared) or v.length_squared < 1.e-16:
        raise ValueError("Collapsed strand or reversing cord tangent")
    return v.normalized()


def reflect(v,n):
    return v-(2.*v.dot(n))*n


def cord_rows(points, radius, sides, clearance):
    """A swept thread. The clearance fraction leaves room inside a turn.

    Use a true angle bisector at changes of direction, even if the two spans
    have different lengths. The inner mitres consume radius * tan(turn/2)
    on the shared span. Compress only sections that would overrun that room.
    Carry the frame by double reflection (Wang et al., 2008, Table 1).
    """
    if not (len(points)>=2 and sides>=3 and 0.<clearance<1. and isfinite(radius) and radius>0.):
        raise ValueError("Invalid cord dimensions")
    spans = [q-p for p,q in zip(points,points[1:])]
    steps = [regular(v) for v in spans]
    axes = [steps[0]]+[regular(a+b) for a,b in zip(steps,steps[1:])]+[steps[-1]]
    widths = [radius]*len(points)
    for i,d in enumerate(steps):
        used = 0.
        for v in axes[i:i+2]:
            along = d.dot(v)
            if along <= 0.:
                raise ValueError("Inverted radial seam")
            used += d.cross(v).length/along
        limit = spans[i].length*clearance
        if radius*used>limit:
            widths[i] = min(widths[i],limit/used)
            widths[i+1] = min(widths[i+1],limit/used)
    u = regular(axes[0].orthogonal())
    ring = [(cos(2*pi*i/sides),sin(2*pi*i/sides)) for i in range(sides)]
    for i,(p,t,r) in enumerate(zip(points,axes,widths,strict=True)):
        if i:
            d = steps[i-1]
            n = regular(t-reflect(axes[i-1],d))
            u = regular(reflect(reflect(u,d),n))
        v = t.cross(u)
        yield [p+r*(c*u+s*v) for c,s in ring]
