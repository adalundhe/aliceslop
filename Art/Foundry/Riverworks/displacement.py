"""Conservative pore space of a loaded, closed lamina. All lengths in cm."""
from itertools import product
from math import fsum, isfinite
from struct import Struct
from measure import dot, cross

VERTEX = Struct("<3f")


def controls(left, right, topology):
    """Control volumes of a cubic between successive Maya mesh keys.

    Each triangle contributes det(a,b,c)/6. Expanding the determinant
    with vertices linear in load gives a cubic in the Bernstein basis.
    Group the eight ordered mixed determinants by number of right keys.
    Signed terms must be summed across the shell before taking a bound.
    """
    if len(left) != len(right):
        raise ValueError("Tissue changed topology between pose samples")
    fields = left, right
    moments = [[], [], [], []]
    for i, j, k in product(range(2), repeat=3):
        a, b, c = fields[i], fields[j], fields[k]
        moments[i + j + k].append(fsum(
            dot(a[u], cross(b[v], c[w])) for u, v, w in topology
        ) / 6.0)
    return tuple(fsum(group) / len(group) for group in moments)


def closed_domain(states, faces):
    # These rounded positions are the ones consumed by the native loader.
    keys = [[VERTEX.unpack(VERTEX.pack(*p)) for p in points] for points, _ in states]
    topology = [tuple(ids) for _, ids, _ in faces]
    coeffs = [controls(left, right, topology) for left, right in zip(keys, keys[1:])]
    if not coeffs or not all(isfinite(v) and v > 0 for quad in coeffs for v in quad):
        raise ValueError("Tissue fold lacks a positive closed-volume bound")
    return coeffs

