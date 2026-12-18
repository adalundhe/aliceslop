"""Open gores from a single cyclic garment panel, in bind centimetres."""
import numpy as np
from seam_profile import dot, norm, unit, require


def settle(chart, along, down, lengths, heights, cross_weight):
    a = 1. / np.maximum(lengths, .025)**2
    b = cross_weight / np.maximum(heights, .025)**2
    total = np.zeros_like(chart)
    total[:,:-1] += a
    total[:,1:] += a
    total[:-1] += b
    total[1:] += b
    for _ in range(72):
        horizontal = (np.diff(chart, axis=1) - along) * a
        vertical = (np.diff(chart, axis=0) - down) * b
        step = np.zeros_like(chart)
        step[:,:-1] += horizontal
        step[:,1:] -= horizontal
        step[:-1] += vertical
        step[1:] -= vertical
        chart += .82 * step / total


def stations(x, rails):
    """Unfold each cut to the lengths along and across the woven material."""
    rows, columns = x.shape[:2]
    require(len(rails) >= 2 and min(rails) >= 0 and max(rails) < columns and
            min(np.diff(rails)) >= 2 and columns + rails[0] - rails[-1] >= 2,
            'Invalid gore layout')
    edge = np.roll(x, -1, axis=1) - x
    width = norm(edge)
    drop = np.diff(x, axis=0)
    high = norm(drop)
    require(min(high.min(), width.min()) > 1.e-6 and np.isfinite(x).all(),
            'Collapsed gore')
    vertical = unit(np.concatenate((drop[:1], drop[:-1]+drop[1:], drop[-1:]), axis=0))
    skew = dot(unit(vertical+np.roll(vertical,-1,axis=1)), edge)
    run = np.sqrt(np.maximum(width**2-skew**2, .16*width**2))
    left = np.empty((rows,columns,2))
    right = np.empty_like(left)
    for start,end in zip(rails, (*rails[1:], rails[0]+columns)):
        strip = np.arange(start,end) % columns
        nodes = np.arange(start,end+1) % columns
        length = run[:,strip]
        wall = high[:,nodes]
        u = np.pad(length.cumsum(1), ((0,0),(1,0)))
        u -= .5*u[:,-1:]
        v = .96*wall.mean(1,keepdims=True) + .04*wall
        v = np.pad(v.cumsum(0), ((1,0),(0,0)))
        settle(u, length, 0., width[:,strip], wall, 2.2)
        # Measure transverse motion normal to the warp. Deep gathers
        # retain the actual skew and resist a flattened direction.
        settle(v, skew[:,strip], wall, width[:,strip], high[:,nodes], .25)
        panel = np.stack((u,v), axis=-1)
        left[:,strip] = panel[:,:-1]
        right[:,strip] = panel[:,1:]
    return left, right

def corners(left, right, diag):
    a, b, c, d = left[:-1], right[:-1], right[1:], left[1:]
    return np.stack((a, b, np.where(diag,c,d), np.where(diag,a,b), c, d), axis=2)


def validate(chart, rails):
    """UV discontinuities are allowed only on the joined pattern boundaries."""
    a,b,c,d = (chart[:,:,i] for i in (0,1,4,5))
    inside = np.ones(a.shape[1], bool)
    inside[list(rails)] = False
    for delta in (a[:,inside]-np.roll(b,1,axis=1)[:,inside],
                  d[:,inside]-np.roll(c,1,axis=1)[:,inside],
                  a[1:]-d[:-1], b[1:]-c[:-1]):
        require(not delta.size or abs(delta).max() < 1.e-6,
                'Split inside one gore')


def gored(p, rest, sides, rows, span, rails):
    from cloth_grain import panel
    x, diag, direction, r = panel(p, rest, sides, rows, span)
    left,right = stations(x, rails)
    left *= direction/span
    right *= direction/span
    # Keep each panel on its actual centre station in the Rest chart.
    for start,end in zip(rails, (*rails[1:], rails[0]+sides)):
        strip = np.arange(start,end) % sides
        middle = strip[len(strip)//2]
        shift = r[rows//2, middle, 0] - left[rows//2, middle]
        left[:,strip] += shift
        right[:,strip] += shift
    uv = corners(left, right, diag)
    validate(uv, rails)
    return uv.reshape(rest.shape).astype(rest.dtype), x, diag


def stitch(x, diag, rails, source, cord_mm):
    """Filter the narrow seam by the width of its two incident faces.

    The groove shares the source vertex. Equal positions on both cuts
    carry equal extra pressure, including the last column's open edge.
    """
    require(cord_mm > 0 and np.isfinite(cord_mm), 'Missing stitch dimension')
    pitch = norm(np.roll(x,-1,1)-x)
    spread = .5 * (pitch + np.roll(pitch,1,1))
    take = np.zeros_like(spread)
    take[:,rails] = np.minimum(1., .1*cord_mm / spread[:,rails])
    left = take[...,None]
    right = np.roll(left,-1,1)
    pressure = corners(left, right, diag).reshape(source.shape[:2])
    result = source.copy()
    seat = result[:,:,0].astype('d') / 255.
    # Integrate a triangular indentation with half the thread's width
    # per side and leave existing deeper cavities undisturbed.
    result[:,:,0] = np.rint(255.*(seat + (1.-seat)*.5*pressure))
    require(np.array_equal(source[:,:,1:],result[:,:,1:]) and
            np.array_equal(source[pressure==0], result[pressure==0]) and
            np.all(source[:,:,0] <= result[:,:,0]), 'Detached seam exposure')
    return result

def grain_error(points, uv, sides, rails):
    """Area-weighted 90th percentile against the rail actually on each triangle."""
    p = points.astype('d').reshape(-1,sides,6,3)
    first = p[:,:,5]-p[:,:,0]
    last = p[:,:,4]-p[:,:,1]
    diagonal = (p[:,:,0] == p[:,:,3]).all(-1,keepdims=True)
    one = np.where(diagonal,last,first)
    two = np.where(diagonal,first,last)
    target = unit(np.stack((one,two),axis=2).reshape(-1,3))
    a,b,c = p.reshape(-1,3,3).transpose(1,0,2)
    v = uv.astype('d').transpose(1,0,2)
    norm3 = np.cross(b-a,c-a)
    area = norm(norm3)
    def axis(i):
        return (b-a)*(v[2,:,i:i+1]-v[0,:,i:i+1]) - (c-a)*(v[1,:,i:i+1]-v[0,:,i:i+1])
    def angle(d):
        return np.rad2deg(np.arccos(np.clip(abs(dot(unit(d),target)),0.,1.)))
    def upper(angle, weight):
        idx = np.argsort(angle, kind='stable')
        count = weight[idx].cumsum()
        return np.interp(.9*count[-1], count, angle[idx])

    columns = np.arange(len(a))//2 % sides
    near = np.isin(columns,rails) | np.isin((columns+1)%sides,rails)
    broad = angle(np.cross(norm3,axis(1)))
    return upper(angle(axis(0)),area), upper(broad,area), upper(broad[near],area[near])


def swatch():
    # Two joined halves of a four-sided ring, a deliberately opened
    # panel, missing stitching and a duplicate rail.
    p = np.array([[1.,0.],[0.,1.],[-1.,0.],[0.,-1.]])
    x = np.stack([np.c_[p,np.repeat(float(z),4)] for z in (0,1)])
    rails = (0,2)
    left,right = stations(x, rails)
    diagonal = np.ones((1,4,1),bool)
    chart = corners(left,right,diagonal)
    validate(chart, rails)
    shift = chart.copy()
    shift[0,1,0,0] += .01
    blank = np.zeros((8,3,4), 'u1')
    fitted = stitch(x,diagonal,rails,blank,1.85)
    require(fitted.max() > 0, 'Missing stitch pressure')
    for test in (lambda: validate(shift,rails), lambda: stations(x,(0,0)),
                 lambda: stitch(x,diagonal,rails,blank,0.)):
        try:
            test()
        except ValueError:
            continue
        raise ValueError('Undetected missing gore seam')
