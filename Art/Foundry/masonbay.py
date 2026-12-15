"""Canted first-floor oriel. Local cm, wall at Y=0, street +Y, sill Z=0.

mayapy masonbay.py SCRATCH_DIRECTORY writes the two editable Maya cages.
The foundry can also import make(lod) in Blender without loading Maya.

NPS, Preservation Matters: Stained Glass, "Came deterioration"
https://www.nps.gov/articles/000/stained-glass.htm
Metal can tear beside a solder joint. The optional local detail represents
loss of the raised lead face from one half-diamond to the next joint. The
backing pane and all holding bars remain. Length and layout are authored.
"""

from math import cos, sin, pi, hypot, sqrt


# Runtime finish, linear albedo, roughness, emission.
FINISH = {
    "Bathstone": (43, (.354, .293, .230), .74, 0.0),
    "Drip": (43, (.440, .379, .303), .65, 0.0),
    "Soot": (43, (.162, .141, .123), .84, 0.0),
    "Oxblood": (42, (.209, .066, .039), .72, 0.0),
    "Flashing": (44, (.093, .134, .135), .48, 0.0),
    "Came": (44, (.066, .064, .062), .51, 0.0),
    "Bottle": (45, (.036, .077, .082), .22, 0.0),
    "Ambre": (45, (.302, .136, .035), .29, 0.0),
    "Slate": (46, (.079, .096, .114), .72, 0.0),
    "Fracture": (43, (.271, .230, .182), .90, 0.0),
    "Washed": (43, (.256, .259, .204), .83, 0.0),
    "Oxide": (44, (.132, .241, .201), .70, 0.0),
    "Bloom": (42, (.275, .129, .087), .88, 0.0),
}

# IDs run from the left return towards the right, bottom then top in
# each light. They belong to the glass design, independent of draw order.
RUNS = tuple("CameRun%02d" % i for i in range(1, 9))
PART = {key: i for i, key in enumerate(RUNS, 1)}
FINISH.update({key: FINISH["Came"] for key in RUNS})


def casting(lod):
    """Return editable indexed polygon cages grouped by finish, 0 near or 1 street."""
    if lod not in (0, 1):
        raise ValueError("Masonbay expects LOD 0 or 1")
    near = lod == 0
    meshes, indices = {}, {}

    def face(key, *points):
        verts, polys = meshes.setdefault(key, ([], []))
        lookup = indices.setdefault(key, {})
        poly = []
        for point in points:
            p = tuple(round(float(c), 6) for c in point)
            if p not in lookup:
                lookup[p] = len(verts)
                verts.append(p)
            poly.append(lookup[p])
        if len(set(poly)) != len(poly):
            raise ValueError((key, "collapsed edge", poly))
        polys.append(poly)

    def stack(levels, foot, top, chip=False):
        # Plan rings go clockwise looking down. Each course owns its upper band.
        face(foot, *levels[0][1])
        for (key, a), (_, b) in zip(levels, levels[1:]):
            # A missing corner breaks the drip edge. Join the two sound
            # courses directly to its new facets without a coplanar overlay.
            if chip and (a[0][2] == 37 or b[0][2] == 37):
                upper = b[0][2] == 37
                scar = [(-76, 67, 37), (-71, 70.5, 37), (-67, 72, 37), (-57, 75, 37)]
                for j in range(3):
                    if upper:
                        face("Fracture", a[1], scar[j], scar[j+1])
                    else:
                        face("Soot", scar[j], b[1], scar[j+1])
                a1, a2 = (a[1], a[1]) if upper else (scar[0], scar[-1])
                b1, b2 = (scar[0], scar[-1]) if upper else (b[1], b[1])
                face(key, a[0], b[0], b1, a1)
                face(key, a2, b2, b[2], a[2])
                face(key, a[2], b[2], b[3], a[3])
                face(key, a[3], b[3], b[0], a[0])
                continue
            for i in range(len(a)):
                j = (i + 1) % len(a)
                face(key, a[i], b[i], b[j], a[j])
        face(top, *reversed(levels[-1][1]))

    def plan(pad, z, slope=0):
        x, r = 114 + pad, 65 + pad * .5
        return [(-x, -5, z+slope), (-r, 64+pad, z),
                (r, 64+pad, z), (x, -5, z+slope)]

    # The ogee breast rolls into the sill. The cap sheds water away from the wall.
    courses = [
        (-16, 0, "Soot"), (-12, 6, "Bathstone"), (-5, 9, "Drip"),
        (0, 9, "Soot"), (3, 1, "Oxblood"), (30, 1, "Soot"),
        (34, 6, "Bathstone"), (37, 11, "Drip"), (41, 11, "Bathstone"),
        (44, 0, "Bathstone"), (251, 0, "Soot"), (254, 4, "Drip"),
        (258, 4, "Oxblood"), (268, 2, "Soot"), (273, 8, "Bathstone"),
        (278, 12, "Drip"), (283, 12, "Flashing"), (286, 12, "Slate"),
    ] if near else [
        (-16, 0, "Bathstone"), (0, 9, "Oxblood"), (32, 1, "Drip"),
        (41, 11, "Bathstone"), (44, 0, "Bathstone"), (251, 0, "Soot"),
        (268, 2, "Bathstone"), (278, 12, "Flashing"), (286, 12, "Slate"),
    ]
    stack([(key, plan(p, z, 12 if z == 286 else 0)) for z, p, key in courses],
          "Soot", "Slate", chip=near)

    if near:
        # Copper lap over a slate hood. Its weathered fold turns down the
        # nose, above a pale green wash. Trace the same pitch as the flashing.
        fold = []
        for y, z in ((9, 295.92), (76, 286), (76, 281)):
            edge = y == 76
            fold.append([(-52 + x, y + (lift if edge else 0), z + (lift if z > 281 else 0))
                         for x, lift in ((-2.4,-.4), (-.8,1.9), (.8,1.9), (2.4,-.4))])
        for a, b in zip(fold, fold[1:]):
            for i in range(3):
                face("Oxide" if i == 1 else "Flashing", a[i], a[i+1], b[i+1], b[i])

        def stain(key, y, profile):
            for (x, z, w), (u, h, r) in zip(profile, profile[1:]):
                face(key, (x-w,y,z), (x+w,y,z), (u+r,y,h), (u-r,y,h))

        stain("Washed", 64.34, [(-52,251,5), (-52,246,4), (-53,240,2), (-52,226,.4)])
        stain("Washed", 64.34, [(-45,251,1.5), (-45,247,.9), (-45.5,237,.25)])
        stain("Bloom", 65.34, [(-59,30,4), (-60,24,2.5), (-60,12,.5)])
        stain("Bloom", 65.34, [(-52,30,1.5), (-52,26,1), (-53,19,.25)])

    # Corbels splay from the masonry towards the two corner shafts.
    profiles = [
        (-80, 94, 10, 11, "Drip"), (-73, 94, 12, 17, "Bathstone"),
        (-52, 85, 12, 25, "Bathstone"), (-39, 74, 14, 41, "Soot"),
        (-25, 64, 16, 50, "Drip"), (-12, 61, 16, 55, "Soot"),
    ] if near else [
        (-80, 94, 10, 11, "Bathstone"), (-52, 85, 12, 25, "Bathstone"),
        (-25, 64, 16, 50, "Drip"), (-12, 61, 16, 55, "Soot"),
    ]
    for sign in (-1, 1):
        bands = []
        for z, x, w, y, key in profiles:
            a, b = sign*x-w, sign*x+w
            bevel = [(a, y-5), (a+5, y), (b-5, y), (b, y-5)] if near else [(a,y), (b,y)]
            ring = [(a, -5.6)] + bevel + [(b, -5.6)]
            bands.append((key, [(u, v, z) for u, v in ring]))
        stack(bands, "Soot", "Soot")

    # A canted frame uses the same cutting pattern on all three faces.
    def plane(a, b):
        dx, dy = b[0]-a[0], b[1]-a[1]
        span = hypot(dx, dy)
        tx, ty = dx/span, dy/span

        def project(u, z, d):
            return (a[0]+tx*(span*.5+u)-ty*d, a[1]+ty*(span*.5+u)+tx*d, z)
        return project

    def light(at, radius, pane):
        # Two circular arcs with opposite springing centres meet at the point.
        steps = 4 if near else 2

        def arch(r, d):
            points = [at(-r, 42, d)]
            for k in range(-steps, steps+1):
                angle = (1-abs(k)/steps)*pi/3
                u = (-1 if k < 0 else 1)*r*(2*cos(angle)-1)
                points.append(at(u, 167 + 2*r*sin(angle), d))
            points.append(at(r, 42, d))
            return points

        inner = arch(radius, .45)
        face("Bottle", *inner)
        rebates = [(1, 4, "Soot"), (2.5, 5.5, "Bathstone"), (4, 5, "Soot"),
                   (5.7, 9, "Drip"), (7.5, -.5, "Bathstone")] if near else [
                       (4, 8, "Drip"), (7.5, -.5, "Soot")]
        for delta, d, key in rebates:
            outer = arch(radius+delta, d)
            for i in range(len(inner)-1):
                face(key, inner[i], outer[i], outer[i+1], inner[i+1])
            inner = outer

        def bar(u, z, v, h, width, d, key="Came"):
            f = .5*width/hypot(v-u, h-z)
            du, dz = (z-h)*f, (v-u)*f
            face(key, at(u-du,z-dz,d), at(u+du,z+dz,d),
                 at(v+du,h+dz,d), at(v-du,h-dz,d))

        bar(0, 43, 0, 166+radius*sqrt(3), 1.9, 2.2)
        bar(-radius, 106, radius, 106, 3.5, 2.7)
        bar(-radius, 166, radius, 166, 2.7, 2.5)
        if near:
            for i in range(5):
                z = 44 + i*24
                for side, depth in ((-1, 1.2), (1, 1.6)):
                    a = side*radius
                    if (i, side) in ((1, -1), (3, 1)):
                        # Split only beneath the central fixed bar. The
                        # opposite half remains seated even after a loss.
                        key = RUNS[2*pane + (i == 3)]
                        bar(a, z, 0, z+12, 1.04, depth, key)
                        bar(0, z+12, -a, z+24, 1.04, depth)
                    else:
                        bar(a, z, -a, z+24, 1.04, depth)

    def foil(at, z, r, n, main):
        # Each leaf has a recessed amber field and a raised stone arris.
        def leaf(size, d):
            ring = []
            for i in range(n):
                a = 2*pi*i/n
                b = size*r*(.815+.185*cos(4*a))
                ring.append(at(b*cos(a), z-b*sin(a), d))
            return ring

        outer = leaf(1, -.25)
        rims = [(.89, 6, "Bathstone"), (.73, 7, "Drip"), (.65, 2, "Soot")] if main else [
            (.8, 5, "Drip"), (.66, 1.8, "Soot")]
        if not near:
            rims = [(.7, 4, "Drip")]
        for size, d, key in rims:
            inner = leaf(size, d)
            for i in range(n):
                face(key, outer[i-1], outer[i], inner[i], inner[i-1])
            outer = inner
        for i in range(n):
            face("Ambre", at(0, z, 1), outer[i-1], outer[i])

    a, b, c, d = plan(0, 0)
    middle = (0, 64, 0)
    for pane, end, other in ((0, a, b), (3, c, d)):
        side = plane(end, other)
        light(side, 24, pane)
        if near:
            foil(side, 237, 12, 12, False)
    for pane, end, other in ((1, b, middle), (2, middle, c)):
        light(plane(end, other), 22.5, pane)
    foil(plane(b, c), 227, 21, 24 if near else 16, True)

    # Engaged shafts protect the joints. Align capitals with the impost.
    moulding = [
        (41, 8, "Drip"), (47, 8, "Bathstone"), (53, 5, "Soot"),
        (56, 5.5, "Bathstone"), (156, 5.5, "Soot"), (160, 7, "Drip"),
        (170, 8.5, "Bathstone"),
    ] if near else [(41, 7, "Bathstone"), (170, 7, "Bathstone")]
    sides = 6 if near else 4
    for x in (-65, 0, 65):
        rings = []
        for z, r, key in moulding:
            arc = [(x+r*cos(2*pi*i/sides), 66-r*sin(2*pi*i/sides), z) for i in range(sides)]
            rings.append((key, arc))
        stack(rings, "Soot", "Drip")

    for key in RUNS:
        if (key in meshes) != near:
            raise ValueError(("wrong lead detail level", key))
        if near:
            verts, polys = meshes[key]
            kind, _, _, emit = FINISH[key]
            if kind != 44 or emit or len(verts) != 4 or len(polys) != 1 or len(polys[0]) != 4:
                raise ValueError(("invalid removable lead strip", key))
    count = sum(len(poly)-2 for _, faces in meshes.values() for poly in faces)
    if count > (1400 if near else 350):
        raise ValueError(("over budget", count))
    for verts, _ in meshes.values():
        for x, y, z in verts:
            if not (abs(x) <= 126 and -6 <= y <= 86 and -80 <= z <= 298):
                raise ValueError(("outside attachment envelope", x, y, z))
    return meshes


def make(lod):
    from cast_metal import build
    build(lod, "Oriel", FINISH, PART, casting, 0)


def author(directory):
    from cast_metal import save
    save(directory, "Oriel", "Masonbay", FINISH, PART, casting, (1400, 350), 0)


if __name__ == "__main__":
    import sys
    from pathlib import Path
    if len(sys.argv) != 2:
        raise SystemExit("mayapy masonbay.py SCRATCH_DIRECTORY")
    author(Path(sys.argv[1]).resolve())
