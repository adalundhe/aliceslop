"""Independent entrance pupil checks for the Blender / Metal / Unreal graph."""
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Art"))
from nell_eye_optics import graphs


def entrance(ray, scale):
    # Find the visual radius at which the iris maps to the anatomical stop.
    a, b = 0., 21.
    for _ in range(30):
        x = .5*(a+b)
        if ray.evaluate(x, 0., 0., 0., 1., scale)[0] < 9.24:
            a = x
        else:
            b = x
    return a/(9.24*scale)


def check(ray):
    for scale in (.72, 1., 1.10, 1.28):
        m = entrance(ray, scale)
        print(f"Pupil drive {scale:.2f}, entrance / stop {m:.5f}")
        if not 1.09 < m < 1.16:
            raise ValueError("Virtual entrance pupil magnification outside cap model")
    for dx, dy in [(0., 0.), (-.46, .15), (.23, -.34), (-.48, -.56)]:
        z = math.sqrt(1.-dx*dx-dy*dy)
        # At normal incidence on the cap apex the lateral slope is
        # tan(refracted angle). There is no lateral motion at the rim.
        x, y, depth = ray.evaluate(0., 0., dx, dy, z, 1.)
        d = -depth*8.4/math.sqrt(1.376**2-dx**2-dy**2)
        if abs(x-d*dx) + abs(y-d*dy) > .0001:
            raise ValueError("Wrong Snell offset or a clamped off-axis pupil")
        for u, v in [(52.08,0.), (0.,-52.08), (69.,18.)]:
            x, y, _ = ray.evaluate(u,v,dx,dy,z,1.)
            if abs(u-x) + abs(v-y) > .0001:
                raise ValueError("Moving scleral edge")


if __name__ == "__main__":
    check(graphs()[1])
