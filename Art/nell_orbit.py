"""blender -b Art/Nell-Night-Listening.blend --python-exit-code 1 -P Art/nell_orbit.py

Linear Rest UV masks for the Complexion surface. R lower socket, G upper lid
and brow, B cheek, A one. Distances are millimetres in the face rig's bind
space. The mask contains no colour, occlusion or lighting.
"""
from pathlib import Path
import sys

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nell_window_maps import SIZE, write


def ramp(lo, hi, value):
    t = np.clip((value-lo)/(hi-lo), 0., 1.)
    return t*t*(3.-2.*t)


def rest_surface(mesh):
    """Resolve overlapping UV projections to the outermost skin, at texel centres."""
    idx = np.empty(len(mesh.loops), 'i')
    mesh.loops.foreach_get('vertex_index', idx)
    uv = np.empty((len(idx), 2), 'f')
    mesh.attributes['Rest'].data.foreach_get('vector', uv.ravel())
    mm = np.empty((len(mesh.vertices), 3), 'f')
    mesh.attributes['Dermal coordinates'].data.foreach_get('vector', mm.ravel())
    front = np.empty(len(mm), 'f')
    mesh.attributes['Facial surface'].data.foreach_get('value', front)
    xyz, uv = mm[idx].reshape(-1, 3, 3), uv.reshape(-1, 3, 2)
    # The cast parks unprojected corners at chart centre. Match the reject
    # rule from nell_dermal_bake before traversing the triangle bounds.
    def edges(v):
        return np.linalg.norm(v-np.roll(v, 1, axis=1), axis=2)
    crossed = (uv == .5).all(2).any(1) & (180.*edges(uv) > 8.*np.maximum(.1, edges(xyz))).any(1)
    keep = (front[idx].reshape(-1, 3).max(1) >= .05) & ~crossed
    keep &= (xyz[:, :, 0].max(1) > 32.) & (xyz[:, :, 2].max(1) > -35.) & (xyz[:, :, 2].min(1) < 58.)
    print('Rest triangles', int(keep.sum()), 'scalp crossings rejected', int(crossed.sum()))
    surface = np.zeros((SIZE, SIZE, 3), 'f')
    # Raster in blocks to avoid expanding 2048^2 grids per triangle.
    indices = np.flatnonzero(keep)
    for start in range(0, len(indices), 2048):
        ids = indices[start:start+2048]
        tri = uv[ids].astype('d')*SIZE-.5
        lo, hi = np.ceil(tri.min(1)).astype(int), np.floor(tri.max(1)).astype(int)
        width, height = (hi-lo+1).T
        count = width*height
        i = np.repeat(np.arange(len(ids)), count)
        offset = np.arange(len(i))-(count.cumsum()-count)[i]
        x = lo[i, 0]+offset%width[i]
        y = lo[i, 1]+offset//width[i]
        ab, ac = (tri[:, 1:]-tri[:, :1]).transpose(1, 0, 2)
        def cross(u, v):
            return u[:, 0]*v[:, 1]-u[:, 1]*v[:, 0]
        det = cross(ab, ac)[i]
        ok = (abs(det) > 1.e-9) & (x >= 0) & (x < SIZE) & (y >= 0) & (y < SIZE)
        i, x, y, det = i[ok], x[ok], y[ok], det[ok]
        q = np.column_stack((x, y))-tri[i, 0]
        b, c = cross(q, ac[i])/det, cross(ab[i], q)/det
        w = np.column_stack((1.-b-c, b, c))
        valid = w.min(1) >= -1.e-7
        pos = np.einsum('ij,ijk->ik', w[valid], xyz[ids[i[valid]]]).astype('f')
        row, col = SIZE-1-y[valid], x[valid]
        np.maximum.at(surface[:, :, 0], (row, col), pos[:, 0])
        top = surface[row, col, 0] == pos[:, 0]
        surface[row[top], col[top]] = pos[top]
    return surface


def fields(xyz, bones, suffix):
    def mark(name):
        return np.array(bones[name+suffix].head_local)*1000.
    _, centre, axis = mark('Globe')
    _, cheek, height = mark('Cheek')
    _, _, brow = mark('Arch')
    x, y, z = xyz.T
    side = np.sign(centre)
    w, dz = side*(y-centre), z-axis
    # Use the rig's inner and outer corners and the aperture measured on
    # the resting skin. Ease away from both rims before reaching the globe.
    inner, outer = mark('Lid 0'), mark('Lid 6')
    u = w/(.5*abs(outer[1]-inner[1]))
    line = .5*(inner[2]+outer[2])+u*.5*(outer[2]-inner[2])
    opening = np.clip(1.-u*u, 0., 1.)**.84
    sill, roof = line-4.5*opening, line+(5.95+.13*side)*opening
    duct = np.hypot(y-inner[1], z-inner[2])
    face = ramp(34., 60., x)*ramp(2.8, 6.2, duct)
    socket = face*ramp(-16., -7., w)*ramp(24., 9., w)
    arc = axis-8.65+1.05*u+1.7*u*u
    under = socket*np.exp(-((z-arc)/4.)**2)*ramp(.50, 2.45, sill-z)
    arch = brow+.45*u-5.1*u*u
    above = socket*ramp(.35, 2.8, z-roof)*ramp(arch+7.9, arch-3., z)
    above *= np.exp(-((z-arch+4.)/11.)**2-((u-.12)/1.1)**2)
    cheek_mask = np.exp(-((y-cheek)/20.)**2-((z-height-.24*side*(y-cheek))/16.)**2)
    flush = face*cheek_mask*ramp(-20., -3., w)*ramp(36., 24., w)*ramp(-29., -15., z)
    flush *= ramp(2.5, 10., sill-z)
    values = np.column_stack((under, above, flush))
    assert np.isfinite(values).all() and (values.max(0) > .96).all()
    assert not values[(duct < 2.8) | (z > brow+8.) | ((z >= sill) & (z <= roof))].any()
    peak = dz[under.argmax()]
    assert -9. < peak < -6.
    print(suffix, 'peak below axis (mm)', round(-peak, 3), 'texels > 0.5', (values > .5).sum(0))
    return values


def main():
    mesh = bpy.data.objects['head · Complexion'].data
    bones = bpy.data.objects['Nell | Face controls'].data.bones
    surface = rest_surface(mesh)
    rgba = np.zeros((SIZE, SIZE, 4), 'f')
    rgba[:, :, 3] = 1.
    for sign, suffix in ((1, '.L'), (-1, '.R')):
        where = (surface[:, :, 0] > 34.) & (sign*surface[:, :, 1] > 0.)
        rgba[where, :3] = fields(surface[where], bones, suffix)
    assert (rgba[:, :, :3].mean((0, 1)) < .15).all()
    write('NellOrbit', rgba)


if __name__ == '__main__':
    main()
