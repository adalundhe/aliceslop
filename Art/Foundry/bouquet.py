"""The vigil. Original cut flowers for the projecting case at Vale's.

Centimetres, foot centred on the sill, street toward +Y. Each piece is a closed
shell. All surfaces, undersides, trim and fabric folds are actual mesh geometry.

Design sources and departures

* Flora of China 24, Lilium no. 50, p. 148. The horizontal flowers have
  13–18 × 2.5–4 cm tepals, broader inside, with 5–8 mm anthers. The model
  enlarges the anthers and folded leaves for street visibility. The madder
  colour is a second florist's variety. The cited plants are white.
  https://www.iplant.cn/foc/pdf/Lilium.pdf#page=14
* The NGV c.1861 enamel and pearl mourning brooch is 5 × 6.2 × 1.5 cm.
  Its face dimensions guide the clasp. The lily device is original.
  https://www.ngv.vic.gov.au/explore/collection/work/15707/
* The preserved 1901 locomotive wreath carried pale flowers with purple
  ribbon and a black bow. This is evidence for contrast and fabric only.
  Here a wine-dark silk knot cinches a much smaller shop arrangement.
  https://collection.sciencemuseumgroup.org.uk/objects/co207571/headboard-wreath-for-locomotive-hauling-queen-victorias-funeral-train
* Beau Nash's attributed c.1880–1900 copper jardiniere measures 35 × 32
  × 24.5 cm. Keep the throat, raised body and brass lip, shorten it to
  27 cm, omit the handles and turn the base to stand flat on the sill.
  https://www.beaunashbath.com/products/victorian-copper-brass-jardiniere-circa-1880/
* The RHS posy guide describes separate cut stems and trimming lower
  leaves. Here a spent side stem can be pulled as one unit. The central
  stem and clasp stay in place even if every optional piece is removed.
  https://www.rhs.org.uk/education-learning/children-young-people/family-activities/do-it/make-a-flower-posy
"""
from math import cos, sin, pi, tau

import bpy
from mathutils import Vector

from foundry import material


X, Y, Z = (Vector(v) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1)))


def frame(direction):
    axis = direction.normalized()
    u = axis.cross(Z if abs(axis.z) < .92 else Y).normalized()
    return u, axis.cross(u)


class Piece:
    def __init__(self, name, palette, part=0):
        self.name, self.palette, self.part = name, palette, part
        self.xyz, self.tris, self.paints = [], [], []

    def point(self, p):
        self.xyz.append(tuple(p))
        return len(self.xyz) - 1

    def skin(self, rings, color, start=None, end=None, smooth=True, part=None):
        """CCW loops as seen from the growing end. Caps stay flat on turned work."""
        loops = [[self.point(p) for p in ring] for ring in rings]
        n = len(loops[0])

        def face(a, b, c, row, k, rounded):
            self.tris.append((a, b, c))
            self.paints.append((color(row, k) if callable(color) else color, rounded,
                                self.part if part is None else part))

        for j, (a, b) in enumerate(zip(loops, loops[1:]), 1):
            for i in range(n):
                t = (i + 1) % n
                face(a[i], a[t], b[t], j, i, smooth)
                face(a[i], b[t], b[i], j, i, smooth)
        for cap, loop, row in ((start, loops[0], 0), (end, loops[-1], len(loops))):
            if cap is None:
                for k in range(1, n - 1):
                    a, b = loop[k], loop[k + 1]
                    face(loop[0], b if row == 0 else a, a if row == 0 else b, row, k, False)
            else:
                p = self.point(cap)
                for i, a in enumerate(loop):
                    b = loop[(i + 1) % n]
                    face(p, b if row == 0 else a, a if row == 0 else b, row, i, smooth)

    def stalk(self, line, radii, color, sides=4):
        line = list(map(Vector, line))
        u, _ = frame(line[-1] - line[0])
        rings = []
        for i, (p, r) in enumerate(zip(line, radii)):
            tangent = (line[min(i + 1, len(line)-1)] - line[max(i - 1, 0)]).normalized()
            v = tangent.cross(u).normalized()
            u = v.cross(tangent)
            rings.append([p + r * (u * cos(tau*j/sides) + v * sin(tau*j/sides))
                          for j in range(sides)])
        self.skin(rings, color)

    def seed(self, a, b, width, paint, flat=False, part=None):
        u, v = frame(b - a)
        m = (a + b) * .5
        self.skin([[m + width*u, m + width*v, m - width*u, m - width*v]], paint, a, b, not flat, part)

    def finish_for(self, name, part):
        # Tagged copies leave the same pigment on the permanent pieces intact.
        # Reuse each copy across the stem, anthers and all petals in its group.
        base = self.palette[name]
        if not part:
            return base
        if not (1 <= part <= 8 and base["orra.finish"] == 40 and base["orra.emission"] == 0):
            raise ValueError((self.name, name, part))
        key = name, part
        if key not in self.palette:
            coat = base.copy()
            coat.name = f"{base.name} | cutting {part}"
            coat["orra.part"] = part
            self.palette[key] = coat
        return self.palette[key]

    def finish(self):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.xyz, [], self.tris)
        slots = {}
        for poly, (name, smooth, part) in zip(mesh.polygons, self.paints, strict=True):
            key = name, part
            if key not in slots:
                slots[key] = len(slots)
                mesh.materials.append(self.finish_for(name, part))
            poly.material_index = slots[key]
            poly.use_smooth = smooth
        mesh.update()
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)


def vessel(palette, near):
    urn = Piece("Vale | lobed copper jardiniere", palette)
    # Radius, height, depression of the hollow between lobes, finish above the row.
    profile = [
        (9.8, 0, 0, "brass"), (10.45, .68, 0, "copper"), (10.45, 1.55, 0, "brass"),
        (8.6, 2.4, 0, "shade"), (8.3, 3.7, 0, "gold"), (9.1, 4.3, 0, "green"),
        (12.2, 7.4, 1.18, "green"), (13.6, 12.9, 1.34, "green"),
        (12.4, 16.65, .4, "brass"), (12.4, 17.15, 0, "shade"),
        (11.8, 19.4, 0, "shade"), (12.2, 21.35, 0, "gold"),
        (12.38, 21.8, 0, "copper"), (12.4, 23, 0, "green"),
        (14.1, 25.35, 0, "brass"), (14.9, 25.85, 0, "copper"),
        (14.9, 26.6, 0, "gold"), (14.35, 27, 0, "brass"),
        (13.64, 26.81, 0, "shade"), (11.3, 21.7, 0, "shade"),
        (7.55, 1.5, 0, "shade")
    ] if near else [
        (9.8, 0, 0, "green"), (13.5, 13, 0, "shade"), (11.8, 21, 0, "green"),
        (14.9, 25.4, 0, "gold"), (14.3, 27, 0, "shade"),
        (10.6, 21, 0, "shade"), (7.55, 1.5, 0, "shade")
    ]
    n = 20 if near else 7
    angles = [tau * (i/n + .25) for i in range(n)]
    rings = [[((r - groove*(i % 2))*cos(a), (r - groove*(i % 2))*sin(a), z)
              for i, a in enumerate(angles)] for r, z, groove, _ in profile]

    def metal(row, k):
        if row == 0 or row == len(profile):
            return "shade"
        if near and row in (6, 7, 8) and k % 2:
            return "malachite"
        return profile[row - 1][3]

    urn.skin(rings, metal, smooth=False)
    urn.finish()


def mourning(palette, near):
    silk = Piece("Vale | knotted faille and enamel", palette)
    centre = Vector((0, 12.15, 19.35))
    if not near:
        for s in (-1, 1):
            silk.seed(centre, Vector((8*s, 12.2, 5.8)), 2.65, "claret", True, part=7 if s < 0 else 8)
        silk.seed(centre - X*3, centre + X*3, 2.32, "gold", True)
        silk.finish()
        return

    # Loops twist from an upright to a foreshortened fold. Both return behind the clasp.
    for s in (-1, 1):
        loop, tail = [], []
        for x, y, z, width, rise in (
            (1.2, 12.2, 19, 1.0, .1), (6.6, 11, 20.45, 2.55, .45),
            (10.6, 8.35, 21.06, 2.98, .56), (11.8, 9.78, 20.72, 3, .4),
            (10.9, 12.65, 19.83, 2.69, .13), (7.27, 14, 19.25, 2.55, -.1),
            (1.31, 13.22, 19.15, 1, 0),
        ):
            p = Vector((x*s, y, z + s*.15*x))
            w = width * Vector((.06*s, rise*.53, 1))
            # Broad fabric wraps around the outer turn. Cross direction is derived below.
            loop.append((p, w))
        folded = []
        for i, (p, w) in enumerate(loop):
            forward = loop[min(i+1, len(loop)-1)][0] - loop[max(i-1, 0)][0]
            fold = forward.cross(w).normalized() * .34
            folded.append([p + w, p + fold, p - w, p - fold])
        silk.skin(folded, lambda j, k: ("wine", "claret", "velvet", "wine")[k], smooth=False)
        for x, y, z, width, twist in (
            (1, 12.32, 19.23, 1.4, 0), (3.66, 13.42, 16.7, 2.34, .12),
            (5.92, 13.97, 13.4, 2.62, -.18), (6.7, 12.76, 9.5, 2.79, -.42),
            (8.22, 12.46, 6.43, 2.78, -.11), (9.95, 13.19, 4.1, 2.71, .31),
        ):
            p = Vector((s*x, y, z + (s+1)*.096*x))
            w = width * Vector((1, s*twist, s*.38))
            pleat = Vector((0, -.52, 0))
            notch = .99 if x > 9 else 0
            tail.append([p + w, p + pleat + Z*notch, p - w, p - pleat + Z*notch])
        silk.skin(tail, lambda j, k: ("velvet", "wine", "claret", "wine")[k],
                  smooth=False, part=7 if s < 0 else 8)

    # The jewel lies on the Y-facing plane. Its rolled border turns to dark enamel.
    frame_rows = []
    for dy, w, h in ((-.9, 2.75, 2.2), (.79, 3.1, 2.5), (1.41, 2.83, 2.21), (1.57, 2.26, 1.8)):
        frame_rows.append([centre + Y*dy + X*(w*cos(k*pi/6)) - Z*(h*sin(k*pi/6)) for k in range(12)])
    silk.skin(frame_rows, lambda j, k: ("brass", "brass", "gold", "brass", "onyx")[j], smooth=False)
    pin = centre + Y*1.66
    for k in range(6):
        d = X*cos(k*pi/3) + Z*sin(k*pi/3)
        silk.seed(pin + .27*d, pin + 1.76*d, .36, "pearl")
    silk.seed(pin - Y*.38, pin + Y*.56, .48, "gold")
    silk.finish()


def lily(flower, base, aim, phase, scale, rose, near):
    axis = Vector(aim).normalized()
    u, v = frame(axis)
    axial = axis * scale
    sun = "blush" if rose else "ivory"
    back = "carmine" if rose else "linen"
    heart = "madder" if rose else "nectar"

    def radial(a):
        return (u * cos(a + phase) + v * sin(a + phase)) * scale

    if not near:
        # Use twelve corners at the mouth alone. The six re-entrant valleys
        # keep the star-shaped negative space and the throat visible from above.
        root = flower.point(base)
        throat = flower.point(base + axial*8.35)
        neck = [flower.point(base + 7*axial + radial(k*pi/3)*2.7) for k in range(6)]
        rim = [flower.point(base + axial*(10.9 if i % 2 == 0 else 11.1)
                            + radial(i*pi/6)*(8.45 if i % 2 == 0 else 3.78))
               for i in range(12)]
        for k in range(6):
            a, b, c = rim[2*k], rim[2*k+1], rim[(2*k+2) % 12]
            x, y = neck[k], neck[(k+1) % 6]
            for f, mat in (((root, y, x), heart), ((x, y, b), back),
                           ((x, b, a), sun), ((b, y, c), sun),
                           ((a, b, throat), sun), ((b, c, throat), back)):
                flower.tris.append(f)
                flower.paints.append((mat, False, flower.part))
        flower.seed(base + axial*8, base + axial*12.32, 1.44*scale, "ochre")
        return

    # Widths open into two alternating whorls. The axis turns through the
    # curved lip, carrying both the ridge and the underside around the hook.
    for k in range(6):
        angle = k*pi/3 + .046*sin(phase + k*1.65)
        out, side = radial(angle), radial(angle + pi/2)
        inner = k % 2
        broad = 1.07 if inner else .89
        trace = [(0, .13), (2.15, .85), (6.4, 1.99), (9.8, 3.65),
                 (11.7, 5.61), (11.89, 7.36), (10.82 + .62*inner, 8.6)]
        path = []
        for j, (length, radius) in enumerate(trace):
            wind = j*j/36.
            path.append(base + axial * (length + wind*(.42*cos(k*3.73) + .42*inner))
                        + out * (radius*(1.05 - inner*.12) + wind*.44*sin(1.78*k + phase))
                        + side * (wind*.84*sin(k*2.47 + phase)))
        rings = []
        for i, radius in enumerate((.7, 1.47, 2.17, 2.03, 1.24), 1):
            forward = (path[i+1] - path[i-1]).normalized()
            inward = forward.cross(side).normalized() * scale
            wave = .085*i*sin(angle*3.51 + i*.76)
            across = (side + wave*inward).normalized()*radius*broad*scale
            centre = path[i]
            rings.append([centre + across*w + inward*h for w, h in (
                (1., .04), (.51, .097), (0., .15), (-1., .045), (-.41, -.118), (.15, -.165)
            )])

        def tepal(row, i):
            if row == 0:
                return "lime"
            if row <= 2:
                return heart if i < 3 else back
            if i == 4 and row < 5:
                return "madder" if rose else "lime"
            if i == 1 and row < 4:
                return "claret" if rose else "nectar"
            return sun if i < 3 or row == 5 else back

        flower.skin(rings, tepal, path[0], path[-1])

    # One style and six pale filaments, each terminating in a distinct transverse
    # anther. Filaments disappear inside the narrow tube at their roots.
    tip = base + 13.28*axial + .33*Z
    flower.stalk([base, base + 7.8*axial, tip], [.29, .17, .11], "lime", 3)
    flower.seed(tip - .38*axial, tip + .45*axial, .31, "honey")
    for k in range(6):
        a = (k + .52)*pi/3
        d = radial(a)
        head = base + axial*(11.56 + .89*cos(1.89*k + phase)) + d*(1.71 + .56*(k % 2)) - .42*Z
        flower.stalk([base + d*.09, head], [.18, .095], "filament", 3)
        bar = radial(a + pi*.5)*.69 + axial*(.21*sin(k*1.4))
        flower.seed(head - bar, head + bar, .235, "ochre" if k % 2 else "pollen", True)


def leaf(greens, start, offset, width, arc, tilt, count=3, pale=False, part=None):
    # A thin folded solid. The diagonal twist and falling tip break mirror symmetry.
    d = Vector(offset)
    side = d.cross(Vector((.06, -.64, 1))).normalized()
    curved = Vector(arc)
    rows = []
    for i in range(1, count + 1):
        t = i/(count + 1)
        p = start + d*t + curved*(4*t*(1-t))
        forward = (d + curved*(4 - 8*t)).normalized()
        rib = forward.cross(side).normalized()
        span = (rib.cross(forward) + rib*tilt*(t - .3)).normalized()
        rise = forward.cross(span) * width
        blade = span * width * sin(pi*t) * (1.14 - t*.36)
        rows.append([p + blade, p + rise*.19, p - blade, p - rise*.09])
    faces = ("celadon", "leaf", "holly", "leaf") if pale else ("leaf", "holly", "bottle", "holly")
    greens.skin(rows, lambda j, k: faces[k], start, start + d, smooth=False, part=part)


def greenery(greens, near):
    # Lower than the three open flowers, a single unopened bud leans away.
    greens.part = 3
    root = Vector((-2.4, -2.8, 1.5))
    neck = Vector((-13.3, -6.2, 61.4))
    if near:
        greens.stalk([root, (-3.5, -3.2, 24), (-9, -5.9, 50), neck], [.48, .49, .38, .27], "stem")
        axis = Vector((-.59, .04, .83)).normalized()
        u, v = frame(axis)
        rings = [[neck + axis*t + r*(u*cos(k*pi/4)+v*sin(k*pi/4)) for k in range(8)]
                 for t, r in ((1.2, 1.28), (5.6, 2.12), (8.94, 1.49))]
        greens.skin(rings, lambda j, k: ("leaf", "lime", "linen", "ivory")[max(0, j - k % 2)],
                    neck, neck + 10.75*axis)
        leaf(greens, Vector((-9, -5.9, 50)), (-13, -4, 9), 1.42, (-.4, 0, 4), -.42)
    else:
        greens.stalk([(-3.5, -3.2, 24), neck], [.63, .35], "stem", 3)
        greens.seed(neck, neck + Vector((-6.3, .4, 8.9)), 2.22, "lime")

    # A separate cutting runs through the mouth, over the right shoulder and
    # down past the brooch. Both levels retain the same turning points.
    greens.part = 4
    line = list(map(Vector, [(3.4, 3.4, 1.5), (4.3, 5.3, 25), (10.1, 7, 32.7),
                             (16, 10.8, 31.2), (18.9, 12.5, 25.1),
                             (19.4, 12.92, 17.6), (22.8, 14.57, 10.85)]))
    if near:
        greens.stalk(line, [.39, .36, .34, .31, .26, .21, .12], "stem", 4)
    else:
        greens.stalk([line[1], line[2], line[4], line[6]], [.48, .46, .39, .2], "stem", 3)
    for j, delta, w in (
        (2, (3.62, 8, .4), 3.2), (3, (8.1, .1, -.9), 3.85),
        (4, (7.69, -1.9, -4.6), 3.7), (5, (-3.9, 4.9, -5.5), 3.0),
        (6, (3.4, 2.4, -6.45), 2.46), (2, (5, -4.6, 2.3), 2.9),
        (5, (6, -.1, -3.97), 2.76), (4, (-2.3, 4.4, -6), 3.27),
    ):
        if near or j in (4, 6) and delta[0] > 0:
            leaf(greens, line[j], delta, w, (.4, 1.12, 2.5), .86, 2 if near else 1, True)


def make(lod):
    near = lod == 0
    palette = {}
    for name, rgb, rough in (
        ("green", (.17, .38, .34), .39), ("malachite", (.064, .208, .19), .47),
        ("copper", (.65, .24, .095), .32), ("brass", (.75, .441, .155), .31),
        ("gold", (.984, .677, .272), .23), ("shade", (.07, .047, .041), .52),
        ("onyx", (.021, .016, .039), .18),
    ):
        palette[name] = material("Vale " + name, 44, rgb, roughness=rough)
    for name, rgb, rough in (
        ("pearl", (.97, .86, .74), .23), ("wine", (.21, .018, .052), .57),
        ("claret", (.455, .033, .084), .45), ("velvet", (.059, .016, .044), .69),
        ("stem", (.145, .292, .084), .49), ("holly", (.054, .197, .102), .43),
        ("leaf", (.143, .385, .151), .39), ("bottle", (.026, .104, .072), .47),
        ("celadon", (.316, .55, .27), .42), ("lime", (.576, .69, .248), .4),
        ("ochre", (.83, .247, .022), .66), ("pollen", (.645, .123, .016), .63),
        ("honey", (.978, .54, .066), .53), ("filament", (.986, .873, .588), .47),
        ("nectar", (.95, .732, .25), .48), ("linen", (.864, .73, .627), .46),
        ("ivory", (.996, .934, .80), .37), ("madder", (.58, .032, .087), .43),
        ("blush", (.999, .347, .412), .36), ("carmine", (.811, .115, .178), .44),
    ):
        palette[name] = material("Vale " + name, 40, rgb, roughness=rough)
    vessel(palette, near)
    mourning(palette, near)
    greens = Piece("Vale | cut stems and trailing spray", palette)
    greenery(greens, near)
    # The two outer stems and their complete flower heads can be removed.
    # Only leaves 5 and 6 detach from the persistent central stem.
    for part, name, aim, offset, size, red, stem, fans in (
        (1, "Madder", (-.59, .83, .089), .13, 1.02, True,
         [(-3, .8, 1.5), (-5.2, 1.1, 24), (-8.1, 1.61, 32.7),
          (-12.2, 1.1, 41.8), (-14.5, 1.1, 46.3), (-18.3, 3.3, 49.8)],
         [(2, (-18.9, 5, -5), 2.31, 6.1), (3, (-15.1, -6, 4.65), 1.82, 3.9),
          (2, (-7, 13, 4.6), 2.86, 6.7), (3, (8.1, 5, 10), 1.36, 1.9)]),
        (0, "Vigil", (.11, .897, .749), -.43, 1.09, False,
         [(.3, -.1, 1.5), (.28, -.9, 24), (1.6, -2.5, 37),
          (2.7, -3.6, 51), (1.1, -2.4, 62), (1.51, 1.46, 67.6)],
         [(2, (-12.1, 9.5, -2.38), 2.28, 6.9), (3, (8.4, -6.6, 13), 1.55, 4.1),
          (2, (-12.1, -7, 6.8), 2.2, 5.7), (3, (-9.1, 6.5, 8.9), 1.61, 3.48),
          (4, (-7.43, -.9, 9.6), 1.22, 1.1)]),
        (2, "Bride", (.659, .774, -.135), .78, 1., False,
         [(3.2, -.6, 1.5), (4.8, .6, 24), (7.15, .7, 34.6),
          (10.69, -.83, 45), (13.43, .2, 51.96), (16.68, 3.19, 54.15)],
         [(2, (14.46, -5.15, 5.8), 2.21, 4.3), (3, (12.8, -4.68, 14.1), 1.99, 4.19),
          (2, (1.65, 13, 6), 2.26, 3.87), (4, (4.56, -4.88, 11.91), 1.43, 1.45)]),
    ):
        greens.part = part
        line = list(map(Vector, stem))
        if near:
            greens.stalk(line, [.57, .62, .51, .47, .43, .38], "stem", 5)
        else:
            greens.stalk([line[1], line[-1]], [.85, .49], "stem", 3)
        for i, (joint, delta, w, rise) in enumerate(fans):
            if near or i < 2:
                root = line[joint]
                if not near:
                    # Retain the leaf attachment on the coarser straight stem.
                    t = (root.z - line[1].z)/(line[-1].z - line[1].z)
                    root = line[1].lerp(line[-1], t)
                leaf(greens, root, delta, w, (.6, 1.33, rise), (-1)**i*.71,
                     3 if near else 1, pale=i == 1, part=5+i if not part and i < 2 else part)
        blossom = Piece("Vale | " + name, palette, part)
        lily(blossom, line[-1], aim, offset, size, red, near)
        blossom.finish()
    greens.finish()
