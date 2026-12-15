"""Night porter’s fire basket. Local centimetres, +X toward the ash pull, Z up.

Both levels are explicit closed castings and fuel, with no modifiers, lights,
particles or scene setup. The receiver owns the outlet above the rim.
"""
from math import cos, sin, pi, tau
from random import Random

import bpy
from mathutils import Vector

from foundry import material


UP = Vector((0, 0, 1))


def spoke(angle):
    return Vector((cos(angle), sin(angle), 0))


def radial(angle, radius, z, tangent=0):
    return Vector((radius*cos(angle) - tangent*sin(angle),
                   radius*sin(angle) + tangent*cos(angle), z))


def finishes():
    # Keep hot fracture faces above the glass/lamp split. Dull heat stays
    # on dark, opaque coke and fire scale. All colour triples are linear.
    def m(name, kind, rgb, roughness, emission=0):
        return material("Porter " + name, kind, rgb, emission=emission, roughness=roughness)
    return {
        "cast": m("blue iron", 44, (.064, .074, .082), .53),
        "scale": m("oxide", 44, (.113, .058, .034), .67),
        "worn": m("filed arris", 44, (.226, .205, .175), .32),
        "black": m("stove black", 44, (.030, .031, .036), .56),
        "brass": m("peened brass", 44, (.42, .19, .052), .36),
        "green": m("aged ferrule", 44, (.080, .124, .109), .61),
        "coke": m("coked rind", 40, (.018, .015, .016), .82),
        "slag": m("vitreous clinker", 40, (.045, .033, .030), .39),
        "ash": m("fire ash", 40, (.226, .187, .147), .91),
        "dust": m("powder", 40, (.102, .083, .078), .88),
        "crust": m("banked", 40, (.206, .021, .005), .69, .62),
        "red": m("exposed heart", 40, (.65, .054, .006), .63, 1.18),
        "amber": m("split", 45, (1., .137, .014), .52, 2.61),
        "gold": m("white centre", 45, (1., .351, .047), .39, 4.64),
    }


class Casting:
    def __init__(self):
        self.xyz, self.faces, self.surfaces = [], [], []
        self.keys = {}

    def point(self, p):
        # Adjacent window panels share the actual seam all around the cone.
        key = tuple(round(v, 5) for v in p)
        if key not in self.keys:
            self.keys[key] = len(self.xyz)
            self.xyz.append(key)
        return self.keys[key]

    def face(self, mat, *points):
        ids = [self.point(p) for p in points]
        for i in range(1, len(ids)-1):
            self.faces.append((ids[0], ids[i], ids[i+1]))
            self.surfaces.append(mat)

    def join(self, a, b, mat):
        for i in range(len(a)):
            j = (i + 1) % len(a)
            self.face(mat if isinstance(mat, str) else mat[i], a[i], a[j], b[j], b[i])

    def loft(self, sections, mats, hollow=False):
        for a, b, mat in zip(sections, sections[1:], mats):
            self.join(a, b, mat)
        if hollow:
            self.join(sections[-1], sections[0], mats[-1])
        else:
            self.face(mats[0], *reversed(sections[0]))
            self.face(mats[-1], *sections[-1])

    def turn(self, n, section, mats, hollow=False):
        self.loft([[radial(i*tau/n, r, z) for i in range(n)] for r, z in section], mats, hollow)

    def finish(self, lod):
        mesh = bpy.data.meshes.new("Porter brazier iron and coke")
        mesh.from_pydata(self.xyz, [], self.faces)
        slots = {}
        materials = finishes()
        if not lod:
            for number in range(1,9):
                for stock in ("brass","scale"):
                    name = stock + str(number)
                    part = materials[stock].copy()
                    part.name = "Porter cap %d %s" % (number,stock)
                    part["orra.part"] = number
                    materials[name] = part
        for name, surface in materials.items():
            if name in self.surfaces:
                slots[name] = len(mesh.materials)
                mesh.materials.append(surface)
        for poly, surface in zip(mesh.polygons, self.surfaces):
            poly.material_index = slots[surface]
        mesh.update()
        ob = bpy.data.objects.new("Porter brazier L%d" % lod, mesh)
        bpy.context.collection.objects.link(ob)
        return ob


def turned_work(m, near):
    if not near:
        m.turn(12, [(22.1, 65.1), (25.5, 68.6), (24.9, 70), (21.75, 69.9)],
               ["cast", "worn", "scale", "black"], True)
        m.turn(8, [(18, 37.7), (20.3, 41), (17.9, 43)], ["cast", "brass", "black"], True)
        m.turn(12, [(19.5, 17.2), (22.6, 21.5)], ["cast"])
        m.turn(8, [(12.6, 20.8), (16.6, 39.5)], ["scale"])
        return
    # Rolled edge, inset black quirk, two unequal lips and a heated return.
    m.turn(24, [(21.65, 65), (23.75, 65.6), (24.35, 66.2), (24.3, 66.89),
                (23.8, 67.13), (23.81, 67.96), (25.5, 68.68), (25.21, 69.65),
                (24.78, 70), (22.54, 70), (22.01, 69.23), (20.87, 65.12)],
           ["black", "worn", "scale", "brass", "black", "cast",
            "worn", "worn", "cast", "scale", "black", "black"], True)
    # Two beads capture the fret at its narrow end.
    m.turn(24, [(15.5, 37.5), (19.4, 38.25), (20.16, 39.15), (20.12, 40.12),
                (18.93, 40.66), (18.98, 42.17), (16.2, 42.41)],
           ["black", "green", "brass", "scale", "cast", "worn", "black"], True)
    # Dished catch pan stands outside the removable ash bucket.
    m.turn(20, [(19.7, 17.2), (22.76, 20.64), (22.84, 21.74), (21.91, 21.81),
                (21.36, 20.61), (18.92, 19.22)],
           ["cast", "worn", "green", "scale", "dust"])
    m.turn(16, [(12.3, 19.13), (13.48, 19.55), (13.8, 20.68), (13.31, 21.08),
                (15.53, 35.27), (16.42, 35.48), (16.6, 36.59), (15.79, 37.09), (15.86, 39.1)],
           ["black", "worn", "scale", "scale", "black", "green", "worn", "cast"])


def fret(m, near):
    # Sector coordinates are azimuth in half-bays, height in cm. The
    # punched openings have inward cusps under a narrow lancet head.
    if near:
        outside = [(-1, 41), (0, 41), (1, 41), (1, 48), (1, 54), (1, 59),
                   (1, 66), (0, 66), (-1, 66), (-1, 59), (-1, 54), (-1, 48)]
        hole = [(-.47, 44.9), (0, 43.2), (.47, 44.9), (.66, 49), (.45, 53.9), (.73, 56.7),
                (.47, 60.01), (0, 63.89), (-.47, 60.01), (-.73, 56.7), (-.45, 53.9), (-.66, 49)]
    else:
        outside = [(0, 41), (1, 41), (1, 66), (0, 66), (-1, 66), (-1, 41)]
        hole = [(0, 43.1), (.56, 45), (.57, 57.5), (0, 63.9), (-.57, 57.5), (-.56, 45)]
    for bay in range(8):
        a = (bay+.5)*pi/4

        def loop(points, depth, factor=1.):
            ring = []
            for t, z in points:
                h = 53 + (z-53)*factor
                ring.append(radial(a+t*factor*pi/8, 17.8+.18*(h-41)+depth, h))
            return ring
        front, back = loop(outside, 0), loop(outside, -1.16)
        entry = loop(hole, 0)
        reveal = loop(hole, -.27, .933) if near else entry
        exit_ring = loop(hole, -1.16, .933 if near else 1.)
        m.join(front, entry, "cast")
        if near:
            m.join(entry, reveal, ["scale", "worn", "cast", "worn", "scale", "worn",
                                   "worn", "cast", "scale", "cast", "scale", "cast"])
        m.join(reveal, exit_ring, "scale")
        m.join(exit_ring, back, "black")
        for i, (_, z) in enumerate(outside):
            j = (i+1) % len(outside)
            if z == outside[j][1]:
                m.face("black", back[i], back[j], front[j], front[i])


def boss(m, a, r, z, w, h, lift, mat, part=""):
    # Peened lozenge head on a buried shank.
    ring = [radial(a, r, z-h), radial(a, r, z, w),
            radial(a, r, z+h), radial(a, r, z, -w)]
    tip = radial(a, r+lift, z)
    if part:
        # Dark countersink remains if the raised head has sheared away.
        m.face("black", *ring)
    else:
        m.face("black", *reversed(ring))
    for i in range(4):
        m.face((mat if i != 3 else "scale")+part, ring[i-1], ring[i], tip)


def bail(m, a, r, z, w, h, thick, segments, sides):
    # A gravity-hung oval with the thicker hand grip at the bottom.
    rings = []
    for i in range(segments):
        t = tau*i/segments
        at = radial(a, r+.38*(1-cos(t)), z+h*cos(t), w*sin(t))
        normal = spoke(a+pi/2)*sin(t) + UP*cos(t)
        size = thick*(1-.17*cos(t))
        rings.append([at + size*(spoke(a)*cos(tau*k/sides) + normal*sin(tau*k/sides))
                      for k in range(sides)])
    # radial x outward normal points opposite increasing oval parameter.
    for i in range(segments):
        m.join(rings[i], rings[i-1], "worn" if i in (1, segments//2) else "green")
    boss(m, a, r-2.42, z+h, 2.1, 2.49, 3.92, "brass")


def feet(m, near):
    for leg in range(4):
        a = pi/4 + leg*pi/2
        if near:
            profile = [(22, 0, 2.71, 2.96), (22, 1.1, 2.92, 3),
                       (21.56, 3.64, 2.32, 2.49), (20.71, 5.06, 1.45, 1.79),
                       (19.69, 10.25, 1.07, 1.28), (19.78, 16.53, 1.63, 2.06),
                       (19.95, 21.34, 1.41, 1.87), (17.16, 34.66, 1.25, 1.59),
                       (17.22, 39.61, 1.93, 2.42)]
            section = [(-1, -.7), (.34, -1), (1, -.49), (1, .49), (.34, 1), (-1, .7)]
            mats = ["black", "cast", "worn", "cast", "cast", "brass", "cast", "scale"]
        else:
            profile = [(21.59, 0, 3.15, 3.47), (19.74, 18.9, 1.76, 2.1), (17.2, 39.64, 2., 2.1)]
            section = [(-1, -1), (1, 0), (-1, 1)]
            mats = ["cast", "cast"]
        m.loft([[radial(a, r+dr*u, z, t*dv) for u, t in section]
                for r, z, dr, dv in profile], mats)
        if near:
            boss(m, a, 24.21, 1.71, .86, 1.44, 1.18, "worn")
            boss(m, a, 20.65, 17.23, 1.36, 1.85, 1.22, "brass")
    if near:
        # Crossed flat stretchers, one passing over the other, with a common pin.
        for a, z in ((pi/4, 8.42), (3*pi/4, 9.79)):
            m.loft([[radial(a, x, z+dz, t) for x, t in [(-20, -1), (20, -1), (20, 1), (-20, 1)]]
                    for dz in (-.69, .69)], ["cast"])
        m.turn(6, [(1.43, 7.32), (1.78, 10.69), (1.34, 11.38)], ["scale", "brass"])


def clinker(m, seed, near, centre, u, v, height, side=False):
    """Build a fractured lump with a closed heel buried in the hot mass."""
    rng = Random(seed)
    n = u.cross(v).normalized()
    steps = 5 if near else 4
    angles = [rng.uniform(-.19, .19) + i*tau/steps for i in range(steps)]
    pitch = rng.uniform(-.39, .39)
    heel, shoulder = [], []
    for angle in angles:
        lip = u*cos(angle+pitch) + v*sin(angle+pitch)
        heel.append(centre + lip*rng.uniform(.86, 1.08) - n*.79)
        shoulder.append(centre + lip*rng.uniform(.65, .99) + n*(height*rng.uniform(.42, .78)))
    tip = centre + n*height + u*rng.uniform(-.26, .26) + v*rng.uniform(-.25, .25)
    rind = rng.choice(("slag", "dust", "coke", "coke", "coke", "crust"))
    m.face("coke", *reversed(heel))
    if near:
        m.join(heel, shoulder, [rng.choice(("slag", "coke", "crust", "crust", "red", "red", "amber"))
                                for _ in range(steps)])
    else:
        shoulder = heel
    split = rng.randrange(steps)
    for i, p in enumerate(shoulder):
        q = shoulder[(i+1) % steps]
        face = rng.choice((rind, rind, "slag", "crust", "coke", "dust"))
        if near and i == split:
            # The fracture replaces part of this facet. Its hot edge shares
            # the actual top and shoulder vertices, with no coplanar overlay.
            crack = .63*p + .12*q + .25*tip - n*.20
            m.face("crust", p, q, crack)
            m.face(face, q, tip, crack)
            m.face("gold" if seed % 4 == 0 else "amber", tip, p, crack)
        else:
            if (i == split and not near) or (side and i == (split+2) % steps):
                face = "amber" if seed % 3 else "red"
            elif near and seed % 4 == 1 and i == (split+1) % steps:
                face = "ash"
            m.face(face, p, q, tip)


def fire(m, near):
    # Pack the inside of the perforated basket. Broken red and black surfaces
    # show between the cooler pieces against the grate and the upper crown.
    rng = Random(99831)
    n = 16 if near else 8
    courses = [(14.7, 41.64), (15.63, 48.21), (17.43, 55.97), (19.45, 63.63)] if near else [
        (14.7, 41.64), (19.45, 63.63)]
    last = None
    for radius, z in courses:
        row = [radial(i*tau/n, radius+rng.uniform(-.56, .36), z+rng.uniform(-.43, .33)) for i in range(n)]
        if last is None:
            m.face("coke", *reversed(row))
        else:
            hot = ("red", "crust", "amber", "crust", "red", "slag") if near else (
                "crust", "red", "amber", "red", "crust")
            m.join(last, row, [rng.choice(hot) for _ in row])
        last = row
    for i in range(n):
        m.face(rng.choice(("red", "crust", "amber" if near else "crust")), last[i-1], last[i], UP*64.17)
    if near:
        # Bank the fire in two irregular courses behind the pierced vents.
        for bay in range(8):
            for k, (r, z) in enumerate(((14.32, 48.1), (16.2, 57.5))):
                a = (bay+.5)*pi/4 + rng.uniform(-.077, .077)
                clinker(m, 905+bay*2+k, True, radial(a, r, z+rng.uniform(-.9, .8)),
                        spoke(a+pi/2)*4.85, UP*5.31, rng.uniform(3.24, 4.06), True)
    # Mixed sizes, off-axis centres and unequal cleavages break the crown.
    tiers = ((1, 0, 4.28, 4.24), (6, 6.3, 3.86, 4.33), (11, 12.1, 3.76, 4.05),
             (16, 17.83, 3.18, 3.88)) if near else ((1, 0, 7, 7), (4, 7.75, 6.2, 7.55), (8, 15, 5.23, 7.36))
    for j, (size, radius, dr, dt) in enumerate(tiers):
        for i in range(size):
            a = j*.87 + tau*i/size + rng.uniform(-.064, .064)
            c = radial(a, radius + rng.uniform(-.48, .44), 63.39 - .034*radius, rng.uniform(-.42, .42))
            clinker(m, 71*j+i+13, near, c, spoke(a)*dr, spoke(a+pi/2)*dt, rng.uniform(3.13, 5.94))


def make(lod):
    if lod not in (0, 1):
        raise ValueError("The porter brazier has near and street levels only")
    near = lod == 0
    m = Casting()
    turned_work(m, near)
    fret(m, near)
    feet(m, near)
    for a in (pi/2, -pi/2):
        bail(m, a, 22.93, 53.46, 4.76, 5.98, .81, 14 if near else 7, 5 if near else 3)
    if near:
        bail(m, 0, 16.88, 28.41, 3.21, 3.74, .56, 10, 4)
        for j in range(8):
            a = j*pi/4
            boss(m, a, 18.13, 44.6, 1.18, 1.66, .93, "brass")
            boss(m, a, 19.1, 51.36, 1.89, 4.57, 1.78, "green")
            boss(m, a, 23.56, 66.67, 1.1, .96, 1.21, "brass", str(j+1))
        rng = Random(7993)
        for k in range(18):
            a = (k+.34+rng.uniform(-.28, .28))*tau/18
            foot = radial(a, rng.uniform(14.6, 18.1), 19.12)
            radius = rng.uniform(.5, 1.51)
            chip = [foot+spoke(a+j*pi/2)*radius*rng.uniform(.54, 1) for j in range(4)]
            m.face("slag", *reversed(chip))
            for j in range(4):
                m.face("ash" if j == 1 else "dust", chip[j-1], chip[j], foot+UP*radius*.67)
    else:
        boss(m, 0, 14.17, 31.3, 2.41, 2.65, 2.41, "brass")
    fire(m, near)
    return m.finish(lod)
