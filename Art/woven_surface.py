"""Periodic woven height fields with a mip-safe border. No light or wetness here."""
from dataclasses import dataclass
import numpy as np

# The derivative path uses an explicit footprint, at most 16 source texels
# wide. One spare bilinear tap per side is included in the guard band.
CORE = 960
GUARD = 32
ZERO = np.float32(128. / 255.)


@dataclass(frozen=True)
class Cut:
    name: str
    ends: int
    picks: int
    pattern: str
    per_cm: tuple
    slope: float


def require(condition, message):
    if not condition:
        raise ValueError(message)


def tile_sample(a, x, y):
    height, width = a.shape
    u = x * width - .5
    v = y * height - .5
    i = np.floor(u).astype('i')
    j = np.floor(v).astype('i')
    du = u - i.astype('f')
    dv = v - j.astype('f')
    p = a[j % height, i % width] * (1. - du) + a[j % height, (i+1) % width] * du
    q = a[(j+1) % height, i % width] * (1. - du) + a[(j+1) % height, (i+1) % width] * du
    return p * (1. - dv) + q * dv


def crossing(cut):
    j, i = np.indices((cut.picks, cut.ends))
    if cut.pattern == 'twill':
        rule, repeat = (i-j) % 4 < 2, 4
    elif cut.pattern in ('plain', 'warp_rib'):
        rule, repeat = (i+j) % 2 == 0, 2
    elif cut.pattern == 'paired':
        rule, repeat = (i//2+j) % 2 == 0, 4
    else:
        raise ValueError(f'Unknown interlacing {cut.pattern}')
    require(cut.ends % repeat == 0 and cut.picks % repeat == 0, 'Incomplete weave repeat')
    return rule.astype('f')


def residuals(source, cut):
    """Filter the real plate to one nonrepeating width offset per crossing."""
    require(np.isfinite(source).all() and source.ndim == 2, 'Invalid plate')
    y, x = np.indices((cut.picks, cut.ends), dtype='f')
    q = np.zeros_like(x)
    for j in (.125, .375, .625, .875):
        for i in (.125, .375, .625, .875):
            q += tile_sample(source, (x+i)/cut.ends, (y+j)/cut.picks) / 16.
    q -= q.mean(dtype='d')
    width = q.std(dtype='d')
    require(width > 1.e-6, f'{cut.name} lost source variation')
    return np.tanh(q / np.float32(1.75 * width))


def terrain(cut, brocade, dye, extent=CORE):
    """Cross two continuous yarn envelopes, then take metric derivatives.

    Floats are higher than buried yarns, with smooth handoffs between
    intersections. A shallow groove follows the winding of each ply.
    """
    require(min(cut.per_cm) > 0 and 0 < cut.slope < .4, 'Bad yarn scale')
    warp = crossing(cut)
    width = residuals(brocade, cut)
    nap = residuals(dye, cut)
    index = (np.arange(extent, dtype='f') + .5) / extent
    x, y = index[None, :], index[:, None]
    shift = tile_sample(width, x, y)
    fuzz = tile_sample(nap, x, y)
    u = x * cut.ends + .047 * shift
    v = y * cut.picks + .037 * fuzz
    # Smoothsteps through crossings prevent abrupt changes in slope.
    def station(a, period):
        p = np.floor(a - .5)
        t = (a - .5) - p
        return (p + .5 + t*t*(3. - 2.*t)) / period
    top = tile_sample(warp, station(u, cut.ends), station(v, cut.picks))
    along = (2. * top - 1.) * (.53 + .054 * shift)
    # A rounded cross-section, compressed at the interlacing. Use a
    # periodic groove in each yarn's own coordinates, never world space.
    def arc(across, length, sign):
        profile = .5 - .5 * np.cos((2.*np.pi)*across)
        rim = np.sqrt(.085 + profile) - .62
        angle = (2.*np.pi) * (2.*across + sign*length + .13*fuzz)
        return rim + profile * (.048 + .012 * shift) * np.cos(angle)
    a = along + arc(u, v, 1.)
    b = -along + arc(v, u, -1.)
    if cut.pattern == 'warp_rib':
        # Fine, densely set ends bend over a wider filling. The same
        # transverse crest passes under successive alternating threads.
        # Rib strength is an art estimate from the spacing ratio.
        rib = np.clip(1. - cut.per_cm[1]/cut.per_cm[0], .0, .65)
        cross = (.27 * rib) * (1. - np.cos((2.*np.pi)*v))
        a = a * (1. - .46*rib) + .35*rib + cross
        b = b * (1. - .28*rib) + cross
    clearance = a - b
    length = np.sqrt(clearance*clearance + .035)
    z = .5*(a + b + length)
    exposed = .5 + .5*clearance/length
    # Differentiate on the torus. The chart is top-left, matching Metal.
    steps = np.array([cut.ends, cut.picks], 'f') / (extent*np.array(cut.per_cm, 'f'))
    slopes = np.stack([(.5/steps[j]) * (np.roll(z,-1,k)-np.roll(z,1,k))
                       for j,k in enumerate((1,0))], axis=2)
    scale = np.sqrt(np.mean(np.sum(slopes*slopes, axis=2), dtype='d'))
    require(scale > 0, 'Zero relief')
    height_um = z.std(dtype='d') * cut.slope / scale * 10000.
    return slopes / np.float32(scale), exposed, height_um


def encode(cut, brocade, dye, extent=CORE, guard=GUARD):
    slopes, warp, height = terrain(cut, brocade, dye, extent)
    energy = np.sum(slopes * slopes, axis=2)
    # Per material, E[RG] = zero, E[B] = zero, E[A] = 1/16.
    # Thus every profile tends to the same *normalised* distant mean.
    fields = np.empty((extent, extent, 4), 'f')
    fields[:, :, :2] = ZERO + slopes/8.
    fields[:, :, 2] = ZERO + .5 * (warp - warp.mean(dtype='d'))
    fields[:, :, 3] = energy/16.
    require(np.isfinite(fields).all() and np.mean(fields > 1.) < .0008 and
            np.mean(fields < 0.) < .0008, f'{cut.name} clipping')
    padded = np.pad(fields.clip(0.,1.), ((guard,guard),(guard,guard),(0,0)), mode='wrap')
    return padded, height
