"""Saint Orra, the Sexton's Lantern. Head only, in centimetres, Z up.

Call make(0) for the castings and service door, make(1) for street distance.
The gas origin is (0, 0, 0). The socket reaches -39 and the pendant stud +49.
The heart stays clear of iron so the street, rail and pendant share a source.

Scale reference, Science Museum Group, Windsor c.1900, 900 x 460 x 460 mm
https://collection.sciencemuseumgroup.org.uk/objects/co8407882/windsor-gas-street-lamp
Hexagonal head and scalloped vent, Essex Historic Environment Record 28727
https://historicengland.org.uk/listing/heritage-gateway/results/record/47e876d1-227a-40b9-af73-135787c45ed2/MEX1004107
Copper and struck corner ornaments, modern maker's historical notes, p. 1
https://www.williamsugg.co.uk/wp-content/uploads/2021/05/Windsor_gas_WEB.pdf
Leaf corners and a cap finial, Historic England 1495955, catalogue description
https://historicengland.org.uk/listing/the-list/list-entry/1495955
Hinge-tip profiles, Old House Journal, August 2015, indexed p. 88
https://www.usmodernist.org/OHJ/OHJ-2015-08.pdf#page=88
The removable caps are an adaptation of door hardware for this service hatch.
The proportions, cusp, harp, acorn, colours and emission here are authored.
"""
from math import cos, sin, pi, tau

import bpy
from mathutils import Vector


Z = Vector((0.0, 0.0, 1.0))
# The cardinal axes look through clear glass instead of a corner bar.
PHASE = -pi / 12


def radial(a):
    return Vector((cos(a), sin(a), 0.0))


class Casting:
    def __init__(self):
        self.verts = []
        self.faces = []
        self.slots = []
        self.palette = []

    def finish(self, name, color, roughness, glow=0.0):
        from foundry import material
        self.palette.append(material("Sexton " + name, 45 if glow else 44, color,
                                     emission=glow, roughness=roughness))
        return len(self.palette) - 1

    def ornament(self, number, *coats):
        """Keep every face of a removable casting on its own metal slots."""
        if not 1 <= number <= 8:
            raise ValueError("Unknown lantern ornament")
        slots = []
        for coat in coats:
            source = self.palette[coat]
            if source["orra.finish"] != 44 or source["orra.emission"] != 0:
                raise ValueError("An illuminated surface cannot be removed")
            finish = source.copy()
            finish.name = f"{source.name} trim {number}"
            finish["orra.part"] = number
            slots.append(len(self.palette))
            self.palette.append(finish)
        return slots

    def point(self, p):
        self.verts.append(tuple(p))
        return len(self.verts) - 1

    def face(self, finish, *indices):
        self.faces.append(indices)
        self.slots.append(finish)

    def join(self, a, b, finish, stripe=None):
        for i in range(len(a)):
            j = (i + 1) % len(a)
            self.face(stripe if stripe is not None and i == 0 else finish,
                      a[i], a[j], b[j], b[i])

    def turn(self, profile, coats, sides, base=False, lid=False, centre=None):
        """An ordered section. Each entry after the foot finishes one course."""
        if len(coats) + 1 != len(profile):
            raise ValueError("Each turned course needs a finish")
        centre = Vector((0, 0, 0)) if centre is None else centre
        spokes = [radial(PHASE + tau * k / sides) for k in range(sides)]
        rings = [[self.point(centre + r * d + z * Z) for d in spokes] for r, z in profile]
        if base:
            self.face(coats[0], *reversed(rings[0]))
        for a, b, coat in zip(rings, rings[1:], coats):
            self.join(a, b, coat)
        if lid:
            self.face(coats[-1], *rings[-1])
        return rings[0], rings[-1]

    def chase(self, path, across, finish, stripe=None, cap=False):
        """Square-section bent iron. The broad and edge faces turn with the bend."""
        side = across.normalized()
        prev = None
        for i, (p, radius) in enumerate(path):
            tangent = Vector((0, 0, 0))
            if i:
                tangent += (p - path[i - 1][0]).normalized()
            if i + 1 < len(path):
                tangent += (path[i + 1][0] - p).normalized()
            edge = side.cross(tangent).normalized()
            ring = [self.point(p + radius * v) for v in (edge, side, -edge, -side)]
            if prev is not None:
                self.join(prev, ring, finish, stripe)
            elif cap:
                self.face(finish, *reversed(ring))
            prev = ring
        if cap:
            self.face(finish, *prev)

    def publish(self, lod):
        name = "Sexton Lantern " + ("Street" if lod else "Foundry")
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts, [], self.faces)
        for finish in self.palette:
            mesh.materials.append(finish)
        for poly, slot in zip(mesh.polygons, self.slots):
            poly.material_index = slot
            poly.use_smooth = False
        mesh.update()
        mesh.calc_loop_triangles()
        # The packed ranges must include the two ends as well as the
        # sides and stripes. Street distance omits this entire trim set.
        pieces = [0] * 8
        for tri in mesh.loop_triangles:
            part = self.palette[tri.material_index].get("orra.part", 0)
            if part:
                pieces[part - 1] += 1
        if pieces != ([0] * 8 if lod else [36] * 6 + [56] * 2):
            raise ValueError(f"Incomplete lantern trim {pieces}")
        low, high = (300, 550) if lod else (1600, 3000)
        if not low <= len(mesh.loop_triangles) <= high:
            raise ValueError(f"{name} has {len(mesh.loop_triangles)} triangles")
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(obj)
        return obj


def make(lod):
    if lod not in (0, 1):
        raise ValueError("Lantern detail must be 0 or 1")
    near = lod == 0
    m = Casting()
    iron = m.finish("stove black", (.043, .050, .057), .51)
    blue = m.finish("blued edges", (.108, .138, .164), .32)
    brass = m.finish("polished lip", (.52, .259, .078), .26)
    brown = m.finish("red brass", (.254, .094, .041), .38)
    green = m.finish("weathered copper", (.057, .136, .125), .46)
    char = m.finish("smoked vent", (.019, .014, .012), .68)
    tea = m.finish("umber glass", (.87, .348, .091), .26, 2.36)
    honey = m.finish("honey glass", (.996, .532, .154), .23, 3.18)
    opal = m.finish("opal glass", (1.0, .704, .303), .18, 3.86)

    # The mounting boss is deep enough to accept the thinnest cast bracket.
    if near:
        m.turn([(7.5, -39), (8.3, -38.5), (8.3, -37), (6.2, -36.3),
                (5.5, -34.8), (5.5, -32.4), (6.4, -31.8), (6.4, -30.7),
                (3.4, -29.2), (3.4, -26.6), (5.6, -24), (7.5, -22.8)],
               [blue, iron, brass, brown, iron, green, brass, iron, blue, brown, iron],
               12, base=True, lid=True)
        _, foot = m.turn([(8.8, -24.5), (13.8, -24), (15.1, -23.3), (15.1, -22.35),
                          (14.7, -21.6), (13.7, -21)],
                         [iron, green, brown, brass, iron], 6, base=True)
        hood, _ = m.turn([(20.5, 19), (23.5, 19.3), (25.4, 19.7), (25.4, 21),
                          (24.6, 21.4), (23.8, 21.8), (22.2, 22.5), (15.2, 25),
                          (11.4, 28.4), (10.2, 31.2), (11.8, 31.8), (11.8, 32.8),
                          (10.4, 33.4)],
                         [iron, brown, brass, blue, iron, green, green, green, brown,
                          iron, brass, green], 6, lid=True)
        m.turn([(7.7, 32.7), (7.7, 37.1), (11, 37.3), (12.1, 37.8), (12.1, 38.7),
                (9.2, 39.2), (6, 40.7), (3.25, 41.1), (3.1, 42), (3.9, 43),
                (3.9, 44.2), (3.1, 45.55), (2, 46.1), (.95, 49)],
               [char, iron, brown, brass, green, blue, iron, brass, brown, brass,
                brown, brass, blue], 12, lid=True)
    else:
        m.turn([(7.5, -39), (8.3, -37), (5.5, -34), (3.4, -28), (6.5, -22.8)],
               [iron, brass, iron, brown], 6, base=True, lid=True)
        _, foot = m.turn([(8.8, -24.5), (15.1, -23.3), (15.1, -21.8), (13.7, -21)],
                         [iron, brass, blue], 6, base=True)
        hood, _ = m.turn([(20.5, 19), (25.4, 19.7), (25.4, 21.5), (15.2, 25),
                          (10.2, 31.2), (11.8, 32.8)],
                         [iron, brass, green, green, brown], 6, lid=True)
        m.turn([(7.7, 32), (7.7, 37.3), (12, 37.6), (12, 39), (3.3, 41.8),
                (4, 44.1), (2.4, 46.3), (.95, 49)],
               [char, iron, brass, green, brown, brass, blue], 6, lid=True)

    # The vent has a dark throat behind real stanchions. The six wider
    # uprights at street distance keep the same band of negative space.
    count = 12 if near else 6
    for k in range(count):
        out = radial(PHASE + k * tau / count)
        m.chase([(10.17 * out + 32.1 * Z, 1.02), (10.17 * out + 37.9 * Z, .85)],
                Z.cross(out), brown, brass)

    for k in range(6):
        corner = radial(PHASE + k * pi / 3)
        tangent = Z.cross(corner)
        out = radial(PHASE + (k + .5) * pi / 3)
        right = Z.cross(out)
        glass = (out - Z * (.17 * cos(pi / 6))).normalized()

        def pane(u, z, relief=0.0):
            radius = 13.7 + .17 * (z + 21)
            return radius * (cos(pi / 6) * out + .50 * u * right) + z * Z + relief * out

        def radial_rib(profile, coat, edge=None, cap=False):
            m.chase([(r * corner + z * Z, w) for r, z, w in profile], tangent, coat, edge, cap)

        # Cut glass. Three distinct nested surfaces give the luminous heart
        # a narrow point above the waist and a deep amber border.
        j = (k + 1) % 6
        if near:
            rim = [foot[k], m.point(pane(0, -21)), foot[j], m.point(pane(1, -1)),
                   hood[j], m.point(pane(0, 19)), hood[k], m.point(pane(-1, -1))]
            outer = [(-.58, -15), (0, -19), (.58, -15), (.78, -1), (.54, 8.5),
                     (0, 13.2), (-.54, 8.5), (-.78, -1)]
            inner = [(-.22, -7), (0, -10), (.22, -7), (.40, -1), (.23, 4.3),
                     (0, 7.1), (-.23, 4.3), (-.40, -1)]
            halo = [m.point(pane(u, z, .11)) for u, z in outer]
            heart = [m.point(pane(u, z, .28)) for u, z in inner]
            m.join(rim, halo, tea)
            m.join(halo, heart, honey)
            apex = m.point(pane(0, -1, .43))
            for i in range(8):
                m.face(opal, heart[i - 1], heart[i], apex)
        else:
            m.face(honey, foot[k], foot[j], hood[j], hood[k])

        # The bent iron crosses its neighbours only at the six stiles.
        # Two smaller scallops turn back before the point of each arch.
        if near:
            radial_rib([(13.35, -22.55, 1.25), (14.65, -18, 1.24), (15.0, -16, .93),
                        (19.85, 12.5, 1.09), (21.1, 20.2, 1.54)], iron, blue)
            crest = [(-1, 5.6), (-.76, 7.2), (-.60, 10.8), (-.33, 10.05),
                     (0, 14), (.33, 10.05), (.60, 10.8), (.76, 7.2), (1, 5.6)]
        else:
            radial_rib([(13.35, -22.55, 1.24), (21, 20.2, 1.35)], iron)
            crest = [(-1, 5.6), (0, 14), (1, 5.6)]
        m.chase([(pane(u, z, .52), .82 if near else .95) for u, z in crest],
                glass, iron, brown)

        # A flaring lower basket instead of a solid cone.
        if not near:
            radial_rib([(5, -34, 1.12), (14.6, -30, 1.25), (12, -23.5, 1.05)], iron)
            continue
        radial_rib([(4.9, -34.5, 1.0), (9.4, -33.2, .92), (14.3, -30.6, 1.18),
                    (14.8, -27.8, 1.12), (12.2, -23.3, .87)], iron, blue)
        radial_rib([(14.4, -29.2, .66), (12.3, -31, .66), (9.2, -30.4, .64),
                    (8.6, -27.6, .55), (10.6, -26.8, .47), (11.1, -28.2, .34)],
                   brown, brass, True)
        # Raised bonnet seams and a folded leaf rising out of each corner.
        radial_rib([(24, 21.6, .65), (22.3, 22.6, .69), (15.5, 25.3, .75),
                    (11.65, 28.65, .6), (10.3, 31.7, .52)], brown, brass)
        # Only the folded leaf can go missing. Its raised seam survives.
        leaf, arris = m.ornament(k + 1, green, brass)
        radial_rib([(23.3, 20.8, .83), (24.6, 23.2, 1.02), (25.35, 25.3, 1.42),
                    (25.45, 27.2, .96), (24.2, 30.2, .11)], leaf, arris, True)
        # A suspended lozenge sits in the open cusp under the rolled eave.
        gem = [m.point(pane(u, z, .59)) for u, z in
               ((0, 13.2), (.23, 16.4), (0, 19.6), (-.23, 16.4))]
        front = m.point(pane(0, 16.5, 1.68))
        back = m.point(pane(0, 16.5, -.12))
        for i in range(4):
            m.face(brass if i % 2 else brown, gem[i - 1], gem[i], front)
            m.face(iron, gem[i], gem[i - 1], back)

        # One hinged service panel. Leave the optical centre unobstructed.
        if k == 0:
            for z in (-14, 8):
                hinge = pane(-.94, z, 1.38)
                m.turn([(.75, -2.8), (1.12, -2.52), (1.12, 2.52), (.75, 2.8)],
                       [brass, brown, brass], 6, base=True, lid=True, centre=hinge)
                # Closed pin barrels remain intact. These two smaller
                # finials seat over their outer ends, clear of the glass
                # centre. The lower return collects verdigris.
                lower = z < 0
                skirt, band, tip = m.ornament(7 if lower else 8,
                                              green if lower else brown, brass, blue)
                cap = [(.54, 2.60), (1.02, 2.94), (1.02, 3.18),
                       (.72, 3.61), (.23, 3.96)]
                finish = [skirt, band, skirt, tip]
                if lower:
                    cap = [(r, -h) for r, h in reversed(cap)]
                    finish.reverse()
                m.turn(cap, finish, 6, base=True, lid=True, centre=hinge)
            m.chase([(pane(.97, -8, .66), .56), (pane(.87, -8, 2.25), .56),
                     (pane(.64, -8, 2.34), .57), (pane(.60, -8, .05), .43)],
                    Z, brass, brown, True)

    return m.publish(lod)
