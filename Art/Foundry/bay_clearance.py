"""Independent arithmetic test for Masonbay cages and the proposed nominal wall slots.

This proves bounds in the stated design family. It does not read City records,
test the renderer, or establish that these attachment rules were integrated.
"""
from itertools import product
from math import hypot, isfinite
import masonbay


def check(test, *reason):
    if not test:
        raise ValueError(reason)


def cages(level):
    data = masonbay.casting(level)
    tris = 0
    for key, (verts, faces) in data.items():
        check(key in masonbay.FINISH, key)
        check(masonbay.FINISH[key][3] == 0, "unlit replacement expected", key)
        for x, y, z in verts:
            check(all(map(isfinite, (x, y, z))), "finite", key)
            check(-126 <= x <= 126 and -6 <= y <= 86 and -80 <= z <= 298,
                  "range", key, x, y, z)
        for f in faces:
            points = [verts[i] for i in f]
            # Newell's polygon normal also works for the uncut glass n-gons.
            x, y, z = (sum((a[i]-b[i])*(a[j]+b[j])
                           for a, b in zip(points, points[1:]+points[:1]))
                       for i, j in ((1, 2), (2, 0), (0, 1)))
            check(hypot(x, y, z) > .0001, "zero-area face", key, f)
            if key in ("Bottle", "Came", "Washed", "Bloom"):
                check(y > 0, "inward window or stain", key, f)
            if key == "Slate":
                check(z > 0, "inverted roof")
            # Lower window tips can rise to z=403, but above z=380 their
            # curved ribs are inside +/-57. Only corbels enter that band.
            if min(p[2] for p in points) <= 403 - 460:
                check(all(p[0] > 57 for p in points) or all(p[0] < -57 for p in points),
                      "lower arch", key, f)
            tris += len(f)-2
    check(tris <= (350 if level else 1400), "budget", tris)
    check(len(data["Bottle"][1]) == 4, "four canted lights")
    check(("Fracture" in data) == (level == 0), "sill carving")
    check(set(data["Slate"][0]) ==
          {(-126,-5,298), (126,-5,298), (-71,76,286), (71,76,286)}, "roof footprint")
    return tris


def eligible(*, i=2, j=1, side=-1, slot=2, selected=-1, lit=False,
             west=False, arcade=False, level=0):
    return (level in (0, 1) and not west and not arcade and not lit and
            side == selected and j == 1 and i == slot and i in (2, 4))


def sweep():
    # Floor counts and wall ends vary independently. Enumerate their full
    # residue product, even combinations excluded by a particular hash.
    gaps, tested = {}, 0

    def allow(tag, distance):
        check(distance > 0, "clearance", tag, distance)
        gaps[tag] = min(distance, gaps.get(tag, distance))

    for level in (0, 1):
        print("LOD", level, "estimated triangles", cages(level))
        for side, floors, start, end, crossing, opening, flank in product(
                (-1, 1), range(3, 7), range(4), range(4), range(3), range(5), (-1, 1)):
            a, b = 1080 + 41*start, 4280 - 22*end
            y, half = 2620 + 60*crossing, 465 + 30*opening
            u = 700 if side < 0 else 4280
            mount = u - side*(4280-700)/3
            allow("inside return to next wing", half-abs(316*flank)-126)
            allow("inside return to rib", abs(316*flank)-126-170)
            allow("opposite return", abs(2490-mount)-86)
            allow("bay cap to fascia", 144 + floors*327 - 19 - 758)
            allow("lower court crown to corbel", 380-(126+121+78+18))
            allow("next carved sill", 787 - 8.5 - 758)
            for i in (2, 4):
                pitch = (b-a)/7
                v = a + (i+.5)*pitch
                allow("street rib", abs(v-y)-126-170)
                allow("adjacent lancet", pitch-126-(71+12+8.5))
                allow("outside parcel", min(u, 5000-u)-86)
                allow("front and rear return", min(v-a,b-v)-126)
                check(eligible(side=side, selected=side, i=i, slot=i, level=level), "selection")
                tested += 1
        for height, side in product(range(813, 1140), (-1, 1)):
            u = 825 if side < 0 else 4175
            allow("quay roof", height-24.5-758)
            allow("quay returns", 813/2-126)
            allow("quay edge", min(u,5000-u)-86)
            tested += 1
    for case in (dict(lit=True), dict(arcade=True), dict(west=True), dict(j=0),
                 dict(j=2), dict(level=2), dict(level=3), dict(i=4),
                 dict(i=3,slot=3), dict(selected=1)):
        check(not eligible(**case), "unchanged", case)
    try:
        masonbay.casting(2)
    except ValueError:
        pass
    else:
        raise ValueError("unrequested LOD accepted")
    print(tested, "hypothetical wall configurations. Minimum clearances in cm")
    for tag, value in sorted(gaps.items()):
        print(tag, round(value, 3))


if __name__ == "__main__":
    sweep()
