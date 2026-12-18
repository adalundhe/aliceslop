"""Blender -b Art/Nell-Night-Listening.blend -P Art/nell_microrelief.py

Supplementary linear Rest fields. RG encode signed tangent slopes, B local
colour response, A local roughness variation. Water and scene lighting are
never baked. Only this file's output is written. No scene or device change.
"""
from pathlib import Path
import sys
import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
NAME = 'NellMicrorelief'
ZERO = np.float32(128./255.)


def require(condition, why):
    if not condition:
        raise ValueError(why)


def attribute(mesh, key, size=1, domain='POINT', dtype='f'):
    a = mesh.attributes.get(key)
    require(a is not None and a.domain == domain, f'{mesh.name} missing {domain} {key}')
    count = len(mesh.vertices) if domain == 'POINT' else len(mesh.loops)
    field = np.empty((count, size), dtype=dtype)
    a.data.foreach_get('vector' if size > 1 else 'value', field.ravel())
    require(np.isfinite(field).all(), f'{mesh.name} invalid {key}')
    return field if size > 1 else field[:, 0]


def project(target, coordinates, values):
    """Rasterize a triangulated UV chart at texel centres. All attributes
    follow the same nearest sheet, including shared edges and folds."""
    height, width = target.shape[:2]
    require(len(coordinates) and len(coordinates) == len(values),
            'empty or unmatched rest triangles')
    require(np.isfinite(coordinates).all() and np.isfinite(values).all(),
            'nonfinite source field')

    def det(u, v):
        return u[:, 0]*v[:, 1]-v[:, 0]*u[:, 1]

    # Face the camera-independent anterior half of the Rest projection.
    # The first point field must be anterior depth in bind millimetres.
    for start in range(0, len(coordinates), 1024):
        chart = coordinates[start:start+1024].astype('d')*(width, height)-.5
        fields = values[start:start+1024]
        low = np.maximum(0, np.ceil(chart.min(1)).astype(int))
        high = np.minimum((width-1, height-1), np.floor(chart.max(1)).astype(int))
        u, v = np.maximum(0, high-low+1).T
        n = u*v
        require(n.sum() < 4000000, 'chart crossing or unexpected UV scale')
        i = np.repeat(np.arange(len(chart)), n)
        offset = np.arange(len(i))-(n.cumsum()-n)[i]
        x = low[i, 0]+offset%u[i]
        y = low[i, 1]+offset//u[i]
        ab, ac = (chart[:, 1:]-chart[:, :1]).transpose(1, 0, 2)
        denom = det(ab, ac)[i]
        ok = abs(denom) > 1.e-10
        i, x, y, denom = i[ok], x[ok], y[ok], denom[ok]
        q = np.column_stack((x, y))-chart[i, 0]
        b, c = det(q, ac[i])/denom, det(ab[i], q)/denom
        weights = np.column_stack((1.-b-c, b, c))
        hit = weights.min(1) >= -1.e-7
        p = np.einsum('ij,ijk->ik', weights[hit], fields[i[hit]]).astype('f')
        row, col = height-1-y[hit], x[hit]
        np.maximum.at(target[:, :, 0], (row, col), p[:, 0])
        near = p[:, 0] == target[row, col, 0]
        target[row[near], col[near]] = p[near]


def source(mesh, lip):
    index = np.empty(len(mesh.loops), 'i')
    require(len(index) == 3*len(mesh.polygons), f'untriangulated {mesh.name}')
    mesh.loops.foreach_get('vertex_index', index)
    ids = index.reshape(-1, 3)
    uv = attribute(mesh, 'Rest', 2, 'CORNER').reshape(-1, 3, 2)
    mm = attribute(mesh, 'Dermal coordinates', 3)
    zones = attribute(mesh, 'Dermal zones', 3)
    compliance = attribute(mesh, 'Tissue compliance')
    # Only Complexion owns the Expression chart. Use that generator’s
    # anatomical depth interval on the separate Vermilion surface.
    gate = ramp(34., 60., mm[:, 0]) if lip else attribute(mesh, 'Facial surface')
    zero = np.zeros(len(mm), 'f')
    if lip:
        furrow = attribute(mesh, 'Red lip relief')*1000.
        wet = attribute(mesh, 'Wet margin')
        paired = attribute(mesh, 'Shared lip edge', dtype='i')
        require(np.count_nonzero(paired >= 0) > 1000, 'missing paired lip boundary')
        require(wet.max() > .45 and np.abs(furrow).max() > .01, 'missing lip folds')
        oil = zero
    else:
        oil = attribute(mesh, 'Sebum')
        wet = furrow = zero
        require(oil.max() > .3, 'missing surface oil')
    require(np.ptp(zones, axis=0).max() > .01 and compliance.max() > .02,
            'lost mapped tissue response')
    # Rear corners can be parked at the atlas centre. Reject only the
    # degenerate projections, using the same metric as nell_orbit.
    def edges(v):
        return np.linalg.norm(v - np.roll(v, 1, axis=1), axis=2)
    crosses = (uv == .5).all(2).any(1) & (180.*edges(uv) >
               8.*np.maximum(.1, edges(mm[ids]))).any(1)
    front = (gate[ids].max(1) >= .05) & (mm[ids, 0].max(1) > 28.) & ~crosses
    field = np.column_stack((mm, zones, compliance, oil, wet, furrow, gate, zero+float(lip)))
    print(mesh.name, 'projected', int(front.sum()), 'crossings', int(crosses.sum()), flush=True)
    return uv[front], field[ids[front]]


def ramp(lo, hi, x):
    t = np.clip((x-lo)/(hi-lo), 0., 1.)
    return t*t*(3.-2.*t)


def average(x, radius=1):
    y = np.pad(x, radius, mode='edge')
    return sum(y[j:j+len(x), i:i+x.shape[1]] for i in (0, radius, radius*2)
               for j in (0, radius, radius*2))/9.


def linear_input(values, floating):
    # Byte images expose their encoded values through Image.pixels.
    # Floating colour buffers are already scene linear.
    if floating:
        return values
    return np.where(values <= .04045, values / 12.92, ((values + .055)/1.055)**2.4)


def combine(field, grain, pigment, detail, pitch):
    """All dimensions in millimetres. Additional signals are estimated
    material responses, not measured physiological values."""
    x, y, z, flush, relief, dry, mobile, oil, wet, furrow, gate, red = np.moveaxis(field, 2, 0)
    active = (x > 28.).astype('f')
    # Prevent one material's rim being recovered from a hidden sheet.
    safe = ramp(.76, 1., average(active))*ramp(.65, 1., average(active, 3))
    support = safe*ramp(.1, .8, gate)
    vermilion = average(average(red))
    # Original Rest normal is GL (+V). Rows in the PNG run downward.
    u, v = 2.*grain[:, :, 0]-1., 1.-2.*grain[:, :, 1]
    lap = -(np.gradient(u, axis=1)+np.gradient(v, axis=0))/(2.*pitch)
    core = ramp(.18, 1.15, lap)
    shoulder = np.maximum(0., average(core)-core)
    # Small returns around the authored hollows vary with tissue
    # mobility and oil without imposing a second pore lattice.
    # The original pore field determines every seed. Freckle pigment
    # never receives a rim or a corresponding relief displacement.
    shell = np.clip(1.-red, 0., 1.)
    size = relief*(.59+.65*oil+.34*mobile)
    wells = size*(.0105*shoulder-.0071*core)
    # The geometry modifier already carries the broad pad relief.
    # Preserve only the unresolved shoulder of each physical branch.
    ridge = (furrow-average(furrow, 2))*mobile
    h = support*(wells*(1.-vermilion)+.24*ridge*vermilion)
    dv, du = np.gradient(h, pitch)
    # A stretched chart must not sharpen a line on the cheek or nose.
    # Estimate local scale from the actual outer sheet in each direction.
    metric = lambda axis: np.sqrt(sum(np.gradient(c, pitch, axis=axis)**2 for c in (x,y,z)))
    sx = -du/np.clip(metric(1), 1., 5.)
    sy = -dv/np.clip(metric(0), 1., 5.)
    # Use the pre-freckle, linear Night pigment. The fine red variation
    # is independent of albedo lightness and is strongest along perfused
    # tissue. Subtract neighbourhood means to avoid changing the grade.
    blood = pigment[:, :, 0] - .64*pigment[:, :, 1]
    tone = (blood-average(blood, 3))+.53*(average(blood, 2)-average(blood, 8))
    flow = detail[:, :, 1]
    islands = np.clip((flow-average(flow, 8))*4.6, -1., 1.)
    split = np.tanh(17.*tone+islands)
    warmth = support*((.25+.82*flush)*split-.12*core*relief +
                      vermilion*(.16*wet-.24*np.tanh(13.*ridge)))
    # Keep the moisture return separate on the lip. Dry and oily sites
    # use the groom-independent Sebum and Dermal zones fields.
    matte = shell*((.48*dry-.56*oil)+.28*(core-shoulder)+.23*split)
    gloss = red*(-.45*wet+.46*np.tanh(18.*ridge)+.19*split)
    width = support*(matte+gloss)
    rgba = np.stack((sx/.105, sy/.105, warmth, width), axis=-1)
    require(np.isfinite(rgba).all(), 'nonfinite tissue response')
    return ZERO+.485*np.tanh(rgba)

def tiles(fields, normals, colour, detail, pitch, rows=112):
    out = np.empty(fields.shape[:2]+(4,), 'f')
    for low in range(0,len(out),rows):
        high = min(low+rows, len(out))
        a = max(low-12,0)
        region = np.s_[a:high+12]
        value = combine(fields[region], normals[region], colour[region], detail[region], pitch)
        out[low:high] = value[low-a:high-a]
    return out


def validate(field, rgba):
    covered = field[:, :, 10] > .7
    lips = covered & (field[:, :, 11] > .5)
    face = covered & ~lips
    require(np.isfinite(rgba).all() and rgba.min() >= 0. and rgba.max() <= 1., 'encoded range')
    for name, mask in [('face',face),('lip',lips)]:
        require(np.count_nonzero(mask) > 32, f'no {name} sites')
        pixels = np.rint(255.*rgba[mask]).astype('f')
        print(name, 'texels', len(pixels), 'P01/50/99, standard deviation, encoded',
              np.percentile(pixels, [1,50,99], axis=0).round(2), pixels.std(0).round(3), flush=True)
        require((pixels.std(0) > .2).all(), f'flat {name} response')
        require((abs(pixels[:, :2].mean(0)-128.) < 3.).all(), 'biased slope')
    return int(face.sum()), int(lips.sum())


def bake():
    import bpy
    from nell_shader_math import reject_osl
    from nell_window_maps import SIZE, PITCH, pixels, write
    require(Path(bpy.data.filepath).name == 'Nell-Night-Listening.blend', 'Open Night Listening')
    target = np.zeros((SIZE, SIZE, 12), 'f')
    for name in ('Complexion','Vermilion'):
        ob = bpy.data.objects['head · '+name]
        reject_osl(ob.active_material)
        chart, sampled = source(ob.data, name == 'Vermilion')
        project(target, chart, sampled)
        del chart, sampled

    def image(label, colour):
        data = bpy.data.images.get(label)
        require(data is not None and data.colorspace_settings.name == colour and data.packed_file,
                f'Expected packed {colour} {label}')
        values = pixels(data).copy()
        return linear_input(values, data.is_float) if colour == 'sRGB' else values
    grain = image('Nell · Rest grain and pores','Non-Color')
    detail = image('NellDetail.png','Non-Color')
    pigment = image('NellPigment.png','sRGB')
    require(np.std(grain[:,:,0]) > .0001 and np.std(detail[:,:,1]) > .01, 'missing Rest detail')
    rgba = tiles(target, grain, pigment, detail, PITCH)
    count, lipcount = validate(target, rgba)
    require(count > 150000 and lipcount > 1500, 'incomplete projection')
    require(np.count_nonzero(abs(target[:, :, 9]) > .001) > 200, 'no raised or recessed lip ridges')
    if '--check' in sys.argv:
        import OpenImageIO as oiio
        path = HERE/'Surfaces'/(NAME+'.png')
        # PNG alpha is the independent width field. The default OIIO
        # reader otherwise multiplies the slope and colour by that field.
        config = oiio.ImageSpec()
        config.attribute('oiio:UnassociatedAlpha', 1)
        loaded = oiio.ImageInput.open(str(path), config)
        require(loaded is not None, f'no exported map {path}')
        actual = loaded.read_image(format=oiio.UINT8)
        loaded.close()
        require(actual.shape == rgba.shape, 'wrong microrelief dimensions')
        expected = np.rint(rgba*255.).astype('u1')
        differing = np.count_nonzero(actual != expected, axis=(0, 1))
        print('independent channel byte differences', differing, flush=True)
        require(not differing.any(), 'stale microrelief')
    else:
        write(NAME, rgba)


if __name__ == '__main__':
    bake()
