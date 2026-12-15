#!/usr/bin/env python3
"""Print thermal RGB and log luminance rows from the CIE 1 nm standard observer.

    python3 -B OrraMetal/Lighting/Research/ThermalTable.py CIE_xyz_1931_2deg.csv

Rows belong to Lighting/Incandescence.h, with the SHA-256 digest of this
output in the source. The live renderer does no spectral quadrature.
"""
import csv
import hashlib
import math
import sys
from pathlib import Path


def source(path):
    # CIE 2019, DOI 10.25039/CIE.DS.xvudnb9b. The site's MD5 identifies
    # the exact file. No online content is consumed on a game build.
    if hashlib.md5(path.read_bytes()).hexdigest() != "17cca777db64b17170f06f67ce9d3ab7":
        raise ValueError("Expected CIE_xyz_1931_2deg.csv, original 1 nm data")
    rows = [tuple(map(float, row)) for row in csv.reader(path.read_text().splitlines())]
    if len(rows) != 471 or any(nm != 360 + i for i, (nm, *_) in enumerate(rows)):
        raise ValueError("Expected the full visible wavelength sequence")
    return rows


def emitter(kelvin, samples):
    xyz = [0., 0., 0.]
    for nm, x, y, z in samples:
        a = nm * 1e-9
        power = (2 * 6.62607015e-34 * (299792458 ** 2)) / (a ** 5 * math.expm1(0.014387768775039337 / (a * kelvin)))
        for i, c in enumerate((x, y, z)):
            xyz[i] += c * power
    x, y, z = (683.e-9 * v for v in xyz)
    rgb = [3.2409699419 * x - 1.5373831776 * y - .4986107603 * z,
           -.9692436363 * x + 1.8759675015 * y + .0415550574 * z,
           .0556300797 * x - .2039769589 * y + 1.0569715142 * z]
    # Project out-of-gamut temperatures to the non-negative octant.
    # Preserve the original photometric Y separately from the RGB ratio.
    rgb = [max(0, v) for v in rgb]
    luminance = sum(a * b for a, b in zip(rgb, (.2126390059, .7151686788, .0721923154)))
    return (*[v / luminance for v in rgb], math.log2(y))


if __name__ == "__main__":
    observer = source(Path(sys.argv[1]))
    for k in (*range(800, 2600, 25), *range(2600, 8001, 100)):
        row = ", ".join("%.9ff" % v for v in emitter(k, observer))
        print("\t{ " + row + " },")
