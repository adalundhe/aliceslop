"""Material coordinates on joined courses of cloth in bind centimetres."""
import numpy as np

from seam_profile import dot, norm, require, unit


def balance(field, along, across, weight_s, weight_t):
    """Minimise directional edge errors on a periodic strip.

    The tangential term respects the prescribed number of woven repeats.
    The transverse term carries the shape's bias into the cloth. Scale each
    residual by the original edge length, and close the entire course.
    """
    weight = weight_s + np.roll(weight_s, 1, 1)
    weight[:-1] += weight_t
    weight[1:] += weight_t
    for _ in range(16):
        s = weight_s * (np.roll(field, -1, 1) - field - along)
        t = weight_t * (np.diff(field, axis=0) - across)
        residual = s - np.roll(s, 1, 1)
        residual[:-1] += t
        residual[1:] -= t
        field += .84 * residual / weight
    return field


def courses(x, span, repeats):
    """Return each station once, followed by a copy at the closing turn."""
    width = repeats * span
    along = np.roll(x, -1, 1) - x
    across = np.diff(x, axis=0)
    a, b = norm(along), norm(across)
    require(np.isfinite(x).all() and min(a.min(), b.min()) > 1.e-6,
            'Invalid course edge')
    axis = unit(along + np.roll(along, 1, 1))
    lean = dot(unit(axis[:-1] + axis[1:]), across)
    # Keep each course's depth measured along the actual draped cloth.
    s = a * (width / a.sum(1, keepdims=True))
    s[:, -1] -= width
    zero = np.zeros((len(s), 1))
    u = np.concatenate([zero, s[:, :-1].cumsum(1)], 1)
    # Give the narrow folds near an open edge a common grain first.
    step = .94 * b.mean(1, keepdims=True) + .06 * b
    v = np.concatenate([np.zeros_like(step[:1]), step.cumsum(0)], 0)
    ideal_v = np.r_[0., b.mean(1).cumsum()]
    seed = np.stack((u, np.broadcast_to(ideal_v[:, None], v.shape)), -1)
    # Cap the conditioning of tiny stitches, in centimetres.
    wa, wb = (1. / np.maximum(.025, d)**2 for d in (a, b))
    balance(u, s, .9 * lean, wa, 2.0 * wb)
    balance(v, 0., b, wa, .65 * wb)
    def closed(plane):
        return np.concatenate([plane, plane[:, :1] + [width, 0.]], 1) / span

    def area(y):
        a, b, c, d = y[:-1, :-1], y[:-1, 1:], y[1:, 1:], y[1:, :-1]
        def det(s, t):
            return s[..., 0]*t[..., 1] - s[..., 1]*t[..., 0]
        return np.stack((det(b-a,c-a), det(c-a,d-a), det(b-a,d-a), det(c-b,d-b)), -1)

    seed = closed(seed)
    limit = .16 * area(seed)
    result = closed(np.stack((u, v), -1))
    for _ in range(8):
        invalid = (area(result) < limit).any(-1)
        if not invalid.any():
            return result
        # Move shared stations together, including both sides of the seam.
        paired = invalid | np.roll(invalid, 1, axis=1)
        dirty = np.pad(paired, ((0,1),(0,0))) | np.pad(paired, ((1,0),(0,0)))
        dirty = np.concatenate([dirty, dirty[:, :1]], 1)
        result[dirty] = .5 * (result[dirty] + seed[dirty])
    raise ValueError('Could not preserve the order of cloth stations')


def panel(p, rest, sides, rows, span):
    """Validate either diagonal without merging cuts or chart copies."""
    require(sides >= 3 and rows >= 1 and span > 0 and
            p.shape == (2 * rows * sides, 3, 3) and rest.shape == p.shape[:2] + (2,),
            'Incorrect pattern section')
    cut = p.astype('d').reshape(rows, sides, 6, 3)
    r = rest.astype('d').reshape(rows, sides, 6, 2)
    x = np.concatenate([cut[:, :, 0], cut[-1:, :, 5]], 0)
    # Blender can choose either diagonal. The outside corners remain
    # ordered on both choices. Broken copies are never welded here.
    right = np.roll(x, -1, 1)
    lo, hi = x[:-1], x[1:]
    diag = (cut[:, :, 0] == cut[:, :, 3]).all(-1, keepdims=True)
    require(np.array_equal(cut[:, :, 1], right[:-1]) and
            np.array_equal(cut[:, :, 4], right[1:]) and np.array_equal(cut[:, :, 5], hi) and
            np.array_equal(cut[:, :, 2], np.where(diag, right[1:], hi)) and
            np.array_equal(cut[:, :, 3], np.where(diag, lo, right[:-1])),
            'Open pattern or changed split')

    direction = np.sign([np.median(r[:, :, 1, 0] - r[:, :, 0, 0]),
                         np.median(r[:, :, 5, 1] - r[:, :, 0, 1])])
    require(np.all(direction != 0.) and np.isfinite(r).all(), 'Lost authored grain')
    return x, diag, direction, r


def joined(p, rest, sides, rows, span, repeats):
    """Keep the original winding, cuts, phase anchor and warp directions."""
    require(repeats > 0, 'Missing course repeats')
    x, diag, direction, r = panel(p, rest, sides, rows, span)
    uv = courses(x, span, repeats) * direction
    # Pin the centre of the first column of this cut to the saved source.
    uv += r[rows//2, 0, 0] - uv[rows//2, 0]
    a, b = uv[:-1, :-1], uv[:-1, 1:]
    c, d = uv[1:, 1:], uv[1:, :-1]
    fitted = np.stack([a, b, np.where(diag, c, d),
                       np.where(diag, a, b), c, d], 2)
    # Restore whole turns in the authored angular chart, including the
    # back seam. No split can change a fractional tile or stretch a face.
    jump = r[:, 1:, 0, 0] - r[:, :-1, 0, 0]
    crossing = np.argmax(abs(jump), axis=1)
    required = abs(jump[np.arange(rows), crossing])
    cut_at_zero = required < .5
    crossing = np.where(cut_at_zero, sides, crossing + 1)
    sign = np.sign((r[:, 0, 0, 0] - r[:, -1, 0, 0]) * direction[0])
    require(np.all((sign > 0) | cut_at_zero), 'Wrong pattern winding')
    changed = np.arange(sides)[None, :] >= crossing[:, None]
    fitted[:, :, :, 0] -= direction[0] * changed[:, :, None] * repeats
    return fitted.reshape(rest.shape).astype(rest.dtype)

def metrics(p, chart):
    """Area-weighted quantiles of the two material lengths per tile and their skew."""
    a, b, c = p.astype('d').transpose(1, 0, 2)
    s, t, u = chart.astype('d').transpose(1, 0, 2)
    across, down = b-a, c-a
    d, e = t-s, u-s
    det = d[:, 0]*e[:, 1] - d[:, 1]*e[:, 0]
    require(np.isfinite(det).all() and abs(det).min() > 1.e-12, 'Zero pattern area')
    x = (across*e[:, 1:2] - down*d[:, 1:2]) / det[:, None]
    y = (down*d[:, :1] - across*e[:, :1]) / det[:, None]
    area = norm(np.cross(across, down))
    skew = np.rad2deg(np.arcsin(np.clip(abs(dot(unit(x), unit(y))), 0., 1.)))

    def quantile(v):
        order = np.argsort(v, kind='stable')
        cum = area[order].cumsum()
        return np.interp(np.array([.1, .5, .9])*cum[-1], cum, v[order])

    return np.stack([quantile(k) for k in (norm(x), norm(y), skew)]), det


def closed(uv, columns, rows):
    """All copies on a sewn edge agree in both directions modulo the tile."""
    chart = uv.reshape(rows, columns, 6, 2).astype('d')
    a, b, c, d = (chart[:, :, i] for i in (0, 1, 4, 5))
    for delta in (a - np.roll(b, 1, 1), d - np.roll(c, 1, 1),
                  a[1:] - d[:-1], b[1:] - c[:-1]):
        if delta.size:
            require(abs(delta-np.rint(delta)).max() < 1.5e-6, 'Broken grain across a join')

def swatch():
    """An unrelated four-sided cuff and deliberately broken controls."""
    shape = np.array([[1.,0.], [0.,1.], [-1.,0.], [0.,-1.]])
    points = []
    coords = []
    for j in range(4):
        for side, height in ((0,0), (1,0), (1,1), (0,0), (1,1), (0,1)):
            vec = shape[(j+side)%4]
            points.append([*vec, float(height)])
            coords.append([.25*(j+side), float(height)])
    p = np.array(points).reshape((-1,3,3))
    uv = np.array(coords).reshape((-1,3,2))
    fitted = joined(p, uv, 4, 1, 6., 1)
    closed(fitted, 4, 1)
    require(np.array_equal(fitted, joined(p+[1.,7.,3.], uv, 4, 1, 6., 1)), 'Sliding pattern')
    bad = p.copy()
    bad[0, 0, 0] = -1.
    drift = fitted.copy()
    drift[0, 0, 0] += .01
    for check in (lambda: joined(bad, uv, 4, 1, 6., 1),
                  lambda: joined(p, uv[:-1], 4, 1, 6., 1),
                  lambda: joined(p, 0.*uv, 4, 1, 6., 1),
                  lambda: closed(drift, 4, 1), lambda: metrics(p, 0.*uv)):
        try:
            check()
        except ValueError:
            continue
        raise ValueError('Accepted omitted or corrupt pattern')
