"""Closed, fluted forms for rigid garment ornaments in reflected bind cm.

The scuffs are sampled once from the studio metal plate in rest coordinates.
The live setting material handles spot width and light direction in every pose.
"""
from math import pi
import numpy as np

AXES = np.array([100., -100., 100.])


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unit(v):
    length = np.linalg.norm(v, axis=-1, keepdims=True)
    require(np.min(length) > 1.e-9, 'Collapsed ornament basis')
    return v / length


def project(v, axis):
    return v - np.sum(v * axis, axis=-1, keepdims=True) * axis


def cubic(t, a, b, c, d):
    s = t[:, None]
    return (1-s)**3*a + 3*(1-s)**2*s*b + 3*(1-s)*s**2*c + s**3*d


def linear(rgb):
    c = np.array(tuple(bytes.fromhex(rgb)), dtype=float) / 255.
    return np.where(c > .04045, ((c+.055)/1.055)**2.4, c/12.92)


def grain(metal, p):
    # Prefilter the same Metal_diff.jpg used by the atelier. Read only
    # wavelengths a sculpted vertex can resolve. No rotation in world space.
    require(metal.shape == (1024, 1024, 3) and np.isfinite(metal).all(), 'Bad metal plate')
    m = metal.reshape(64, 16, 64, 16, 3).mean((1, 3)) @ [.2126, .7152, .0722]
    mean = m.mean()
    require(.004 < mean < .75 and m.std() > .0005, 'Missing or flat metal plate')
    # Two different burnish directions avoid a single cylindrical repeat.
    uv = p @ np.array([[7.37, -2.57], [.91, 8.24], [5.13, 3.66]])
    i, j = np.floor(uv).astype(int).T
    u, v = (uv - np.floor(uv)).T
    lookup = lambda di, dj: m[(j+dj) % 64, (i+di) % 64]
    luminance = ((1-v)*((1-u)*lookup(0, 0)+u*lookup(1, 0)) +
                 v*((1-u)*lookup(0, 1)+u*lookup(1, 1)))
    return (.58+.42*luminance/mean).clip(.70, 1.21)


class Chasing:
    """Triangulated closed lofts. Profile and polish belong to each ornament."""
    def __init__(self):
        self.points, self.colours, self.triangles = [], [], []
        self.names = []

    def loft(self, name, path, across, widths, heights, finish, sides=12, fluting=0.):
        # The first and last rows are single tips, never zero-area rings.
        tangent = unit(np.gradient(path, axis=0))
        u = unit(project(across, tangent))
        v = np.cross(tangent, u)
        t = np.linspace(0., 1., len(path))[:, None]
        theta = np.arange(sides)[None, :] * (2*pi/sides)
        turn = theta + fluting*(.29*t-.13)
        raised = 1. + fluting*(.091*np.cos(4*turn)-.053*np.cos(6*turn))
        wear = (1. - .026*np.cos(5*turn+13*t+len(self.names)) *
                (.5+.5*np.sin(3*turn-21*t)))
        w, h = widths[:, None]*np.cos(theta), heights[:, None]*np.sin(theta)
        p = (path[:, None, :] + (raised*wear)[..., None] *
             (w[..., None]*u[:, None, :] + h[..., None]*v[:, None, :]))
        tint = np.broadcast_to(finish(t, theta), p.shape)
        roots = sum(map(len, self.points))
        flatten = lambda q: np.vstack([q[0].mean(0), q[1:-1].reshape(-1, 3), q[-1].mean(0)])
        self.points.append(flatten(p))
        self.colours.append(flatten(tint))
        self.names.append(name)
        rings = roots + 1 + np.arange((len(path)-2)*sides).reshape(-1, sides)
        following = np.roll(rings, -1, axis=1)
        # Clockwise in game coordinates, positive in Blender after reflection.
        for j in range(sides):
            self.triangles.append((roots, rings[0, j], following[0, j]))
            self.triangles.append((roots+len(self.points[-1])-1, following[-1, j], rings[-1, j]))
        for a, b, c, d in zip(rings[:-1], following[:-1], rings[1:], following[1:]):
            self.triangles.extend(zip(a, c, b))
            self.triangles.extend(zip(b, c, d))

    def button(self, name, centre, axis, up, radius, depth, finish, sides=12, fluting=0.):
        s = np.linspace(0., pi, 9)
        path = centre - depth*np.cos(s)[:, None]*unit(axis)
        self.loft(name, path, up, radius[0]*np.sin(s), radius[1]*np.sin(s),
                  finish, sides, fluting)

    def surfaces(self, metal):
        p = np.vstack(self.points)
        colour = np.vstack(self.colours)*grain(metal, p)[:, None]
        require(np.isfinite(colour).all() and np.min(colour) > 0 and np.max(colour) <= 1.,
                'Invalid metal pigment')
        return p, colour, np.asarray(self.triangles, dtype='<u4')


def check_faces(p, tri, normal):
    require(len(tri) and tri.min() == 0 and tri.max() < len(p), 'Ornament index range')
    a, b, c = p[tri].transpose(1, 0, 2)
    area = np.cross(c-a, b-a)
    length = np.linalg.norm(area, axis=-1)
    require(np.min(length) > 1.e-7, 'Degenerate or collapsed ornament face')
    require(np.max(np.abs(np.linalg.norm(normal, axis=-1) - 1.)) < .0005, 'Invalid ornament normal')
    require(np.min(np.sum(unit(area)*normal[tri].mean(axis=1), axis=-1)) > .1, 'Inverted face')
    edges = np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
    un, counts = np.unique(np.sort(edges, axis=1), axis=0, return_counts=True)
    require(np.all(counts == 2) and len(np.unique(un)) == len(p), 'Open or unbound ornament')
    require(len(np.unique(edges, axis=0)) == len(edges), 'Mismatched edge winding')

