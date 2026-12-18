"""Blender -b Art/Nell-Night-Listening.blend -P Art/nell_window_maps.py

Transfer the Window complexion to the game's existing Rest UV chart.
Reads the packed images and painted fields without posing or saving the rig.
"""
from pathlib import Path
import os
import json
import struct
import sys
import zlib

import bpy
import numpy as np


OUT = Path(__file__).resolve().parent / 'Surfaces'
SIZE = 2048
PITCH = 180. / SIZE


def pixels(image):
    assert tuple(image.size) == (SIZE, SIZE)
    rgba = np.empty(SIZE * SIZE * 4, 'f')
    image.pixels.foreach_get(rgba)
    return rgba.reshape(SIZE, SIZE, 4)[::-1, :, :3]


def write(name, rgb):
    height, width, channels = rgb.shape
    assert (width, height) == ((1024, 256) if name == 'NellWindowIris' else (SIZE, SIZE))
    assert np.isfinite(rgb).all()
    raw = np.rint(np.clip(rgb, 0., 1.) * 255.).astype('u1').reshape(height, -1)
    data = np.pad(raw, ((0, 0), (1, 0))).tobytes()
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    header = struct.pack('>IIBBBBB', width, height, 8, {3: 2, 4: 6}[channels], 0, 0, 0)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(data, 4)) + chunk(b'IEND', b'')
    (OUT / (name + '.png')).write_bytes(png)
    print(name, 'channel means', rgb.mean((0, 1), dtype='d'))


def iris_plate():
    # Bake nell_reflection's clean return sample into the original Rest
    # chart. The source contains unrelated facial pigment close
    # to the iris. Extend the limbus into an isolated, mip-safe border.
    sys.path.insert(0, str(OUT.parent))
    from nell_fixation import PUPILS
    source = bpy.data.images['NellComplexion.png']
    assert tuple(source.size) == (1254, 1254) and source.colorspace_settings.name == 'sRGB'
    rgba = np.empty(1254 * 1254 * 4, 'f')
    source.pixels.foreach_get(rgba)
    rgb = rgba.reshape(1254, 1254, 4)[::-1, :, :3]
    linear = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
    plate = np.empty((256, 1024, 3), 'f')

    def fade(t):
        t = np.clip(t, 0., 1.)
        return (t * t * (3. - 2. * t))[:, :, None]

    def sample(x, y):
        i = np.floor(x - .5).astype('i')
        j = np.floor(y - .5).astype('i')
        u = (x - .5 - i)[:, :, None]
        v = (y - .5 - j)[:, :, None]
        a = linear[j, i] * (1 - u) + linear[j, i + 1] * u
        b = linear[j + 1, i] * (1 - u) + linear[j + 1, i + 1] * u
        return (1 - v) * a + v * b

    for side, start in (('.R', 0), ('.L', 512)):
        cx, cy = PUPILS[side]
        # Crop (115,245) ... (1139,501) at 1:1. Tools/materials.py applies
        # this affine change to the lookup only. Gaze and mesh UVs stay put.
        j, i = np.mgrid[0:256, start:start + 512]
        x, y = i + 115.5 - cx, j + 245.5 - cy
        r = np.hypot(x, y)
        scale = np.minimum(1., 60. / np.maximum(.001, r))
        # The source photograph carries an upper lash, a lid shadow and
        # part of the cheek inside the 6.2 mm disc. These move with gaze
        # if sampled in place. Reconstruct only contaminated sectors from
        # open stroma in this eye at the corresponding radius. Keep the
        # unobstructed lower meridian, crypts and individual colour.
        phase = .37 if side == '.L' else -.63
        theta = np.arctan2(abs(y),x)
        # Small azimuthal shear prevents a reflected row of identical
        # fibres at the equator. The inner pupil is a distinct aperture.
        bank = .21 + .86*theta + .064*np.sin(6*theta+phase) + .042*np.sin(11*theta+phase+.033*r)
        safe = np.minimum(r,31.) + 10.8*np.tanh(np.maximum(0.,r-31.)/10.8)
        clean = sample(cx+safe*np.cos(bank),cy+safe*np.sin(bank))
        base = sample(cx+x*scale,cy+y*scale)
        # Remove the studio catchlight in the upper-central sector and
        # complete the lid-side fibres before filtering the limbic ring.
        glint = fade((19.-abs(x))/8.)*fade((8.-y)/6.)
        covered = np.maximum(glint,fade((-y-4.)/13.))
        covered = np.maximum(covered,fade((r-34.)/8.))
        pigment = base + covered*(clean-base)
        edge = fade((r-38.)/12.)
        # The true iris edge is at 52.08 pixels. Carry the dark, slightly
        # uneven limbus into the gutter without sampling skin or lashes.
        pigment *= 1.-.65*edge
        hole = fade((9.82-r)/2.16)
        pigment = pigment*(1.-hole) + (.0024,.0018,.002)*hole
        plate[:,start:start+512] = pigment
    return np.where(plate <= .0031308, plate * 12.92, 1.055 * plate ** (1. / 2.4) - .055)


def brow_pigment():
    """Resample only the small healed mark from Expression chart into Rest."""
    mesh = bpy.data.objects['head · Complexion'].data
    def chart(key):
        a = np.empty((len(mesh.loops), 2),'f')
        mesh.attributes[key].data.foreach_get('vector',a.ravel())
        return a.reshape(-1,3,2)
    src=chart('Expression chart')
    dst=chart('Rest')
    img=bpy.data.images['Nell · Brow mark']
    w,h=img.size
    rgba=np.empty((h,w,4),'f')
    img.pixels.foreach_get(rgba.ravel())
    mark=np.zeros((SIZE,SIZE),'f')
    near=(src[:,:,0].max(1)>.58)&(src[:,:,0].min(1)<.67)&(src[:,:,1].min(1)<.90)&(src[:,:,1].max(1)>.65)
    for xy,ab in zip(dst[near],src[near]):
        p=xy*SIZE-.5
        lo=np.maximum(0,np.ceil(p.min(0)).astype('i'))
        hi=np.minimum(SIZE,np.floor(p.max(0)).astype('i')+1)
        if (hi<=lo).any() or (hi-lo).max()>64:continue
        mat=(p[1:]-p[0]).T
        if abs(np.linalg.det(mat))<.0001:continue
        y,x=np.mgrid[lo[1]:hi[1],lo[0]:hi[0]]
        uv=(np.stack((x,y),-1)-p[0])@np.linalg.inv(mat).T
        valid=(uv.min(-1)>=-1.e-5)&(uv.sum(-1)<=1.00001)
        if not np.any(valid):continue
        q=(uv[valid]@(ab[1:]-ab[0])+ab[0])*[w,h]-.5
        i,j=np.floor(q).astype('i').T
        u,v=(q-np.floor(q)).T
        i=np.clip(i,0,w-2)
        j=np.clip(j,0,h-2)
        a=rgba[j,i,0]*(1-u)+rgba[j,i+1,0]*u
        b=rgba[j+1,i,0]*(1-u)+rgba[j+1,i+1,0]*u
        np.maximum.at(mark,(SIZE-1-y[valid],x[valid]),a*(1-v)+b*v)
    print('Healed brow mark texels',int((mark>.1).sum()),'peak',mark.max(),flush=True)
    assert .5 < mark.max() <= 1.001
    return mark


def transfer():
    shader = bpy.data.materials['Complexion'].node_tree.nodes['Nell · Skin response']
    warmth, flush, relief, film, scatter = (shader.inputs[k].default_value for k in
        ('Warmth', 'Flush', 'Surface relief', 'Film', 'Scatter'))
    from nell_dermal_bake import bake
    ((mottling, islands, ridge), (blood, grain, dry),
     (mist, grains, patch), (oil, rain, soot)) = bake(SIZE)
    masks = pixels(bpy.data.images['NellDetail.png'])
    lip = masks[:, :, 2]
    # Vermilion has a separate chart field for the inner wet line.
    ob = bpy.data.objects['head · Vermilion'].data
    ids = np.empty(len(ob.loops), 'i')
    ob.loops.foreach_get('vertex_index', ids)
    uv = np.empty((len(ids),2),'f')
    ob.attributes['Rest'].data.foreach_get('vector',uv.ravel())
    wet = np.empty(len(ob.vertices),'f')
    ob.attributes['Wet margin'].data.foreach_get('value',wet)
    margin = np.zeros((SIZE,SIZE),'f')
    for xy,values in zip(uv.reshape(-1,3,2),wet[ids].reshape(-1,3)):
        if values.max()<=0:continue
        q=xy*SIZE-.5
        a,b=np.ceil(q.min(0)).astype('i'),np.floor(q.max(0)).astype('i')+1
        mat=(q[1:]-q[0]).T
        if (b<=a).any() or abs(np.linalg.det(mat))<1.e-7:continue
        y,x=np.mgrid[a[1]:b[1],a[0]:b[0]]
        t=(np.stack((x,y),-1)-q[0])@np.linalg.inv(mat).T
        valid=(t.min(-1)>=-1.e-5)&(t.sum(-1)<=1.00001)
        np.maximum.at(margin,(SIZE-1-y[valid],x[valid]),values[0]+t[valid]@(values[1:]-values[0]))
    def saved(label,pin):
        return next(n for n in bpy.data.materials['Complexion'].node_tree.nodes if n.label==label).inputs[pin].default_value
    scar=np.asarray(saved('Local pigmentation',2)[:3])
    defaults={key:round(saved(label,1),6) for key,label in [
        ('BlushStrength','Flush'),('FreckleStrength','Freckles'),
        ('LipStrength','Lip pigment'),('ReliefStrength','Skin relief')]}
    defaults.update({key:[round(v,6) for v in saved(label,2)[:3]] for key,label in [
        ('Soot','Soot'),('Water','Water darkening'),('Scar','Local pigmentation')]})
    for node in bpy.data.materials['Complexion'].node_tree.nodes:
        if node.bl_idname!='ShaderNodeMixRGB' or not node.inputs[0].is_linked:continue
        key={'Flush':'BlushTint','Lip pigment':'LipTint'}.get(node.inputs[0].links[0].from_node.label)
        if key:defaults[key]=[round(v,6) for v in node.inputs[2].default_value[:3]]
    assert 'BlushTint' in defaults and 'LipTint' in defaults, defaults
    print('Saved response',defaults,flush=True)
    warm = (.68 * mottling + .29) * warmth
    flow = blood * (1.24 * islands + .31) * flush
    tint = np.empty((SIZE, SIZE, 4), 'f')
    for i, (u, v) in enumerate(zip((.175, .058, -.058), (.205, -.171, -.22))):
        tint[:, :, i] = .5 * (1 + warm * u) * (1 + flow * v)
    tint[:, :, :3] *= 1.-brow_pigment()[:,:,None]*(1.-scar)
    # Keep coverage independent of the live rain and oil controls. Applying
    # the artist's Film gain in the graph preserves gains greater than one
    # without clipping the 8-bit alpha channel.
    cover = np.clip(3.63 * islands - 1.40, 0., 1.)
    tint[:, :, 3] = .09 + .87 * cover
    defaults['Film'] = round(film,6)
    write('NellWindowTone', tint)

    response = pixels(bpy.data.images['NellResponse.png']).copy()
    rough, sss, spec = response.transpose(2, 0, 1)
    spread = .112 * dry - .036 + .28 * islands - .14
    rough[:] = (.89 * rough + .085 + spread) * (1 - lip) + (.95 * rough + .037) * lip
    spec *= .90 * (1.18 - .25 * dry) * (1 - lip) + .93 * lip
    spec += .027 * oil
    # Cycles random walk and UE Burley weighting differ. Retain regional
    # scatter contrast while bounding its strength on the thin eye margins.
    sss[:] = np.clip(scatter * (1.28 * sss + .16) * .60, .15, .52)
    # Preserve the independent physical fields. These are scalar material
    # parameters in the Rest chart, never diffuse colour or baked lighting.
    ash = np.clip((patch-.431)*6.2,0.,1.) * np.clip((grains-.401)*4.2,0.,1.)
    broken = .29+.71*np.clip((mist-.236)*2.07,0.,1.)
    write('NellWindowFilm', np.stack((oil,rain*broken,soot*ash,margin),axis=-1))
    # Pack the actual Listening film separately from the paint, microsurface
    # and the two live weather inputs. Square-root encoding retains small
    # deposits in the shadowed part of the face after BC7 compression.
    stage = bpy.data.objects['Nell · Exposure']
    water, sebum = (float(stage[k]) for k in ('Rain','Surface oil'))
    assert 0. < water <= 1. and 0. < sebum <= 1.
    defaults.update(NightRain=round(water,6), NightOil=round(sebum,6))
    finish = np.clip(.54*sebum*oil+.72*water*rain*broken,0.,1.)
    print('Listening wet film',water,sebum,np.percentile(finish,[50,90,99,100]),flush=True)
    write('NellWindowResponse',np.dstack((response,np.sqrt(finish))))

    # The Night rest field deliberately omits neutral forehead wrinkles.
    # Keep the authored lip furrows and convert Blender's +V to Unreal's -V.
    normal = pixels(bpy.data.images['Nell · Rest grain and pores']).copy() * 2 - 1
    normal[:, :, 1] *= -1
    dv, du = np.gradient(ridge, PITCH)
    # Both live surfaces use Rest grain. Vermilion carries its own
    # geometry-node furrows, with the extra cheek ridge confined to skin.
    grain *= 1.-np.clip(lip,0.,1.)
    normal[:, :, 0] -= du * grain * relief * .13965
    normal[:, :, 1] -= dv * grain * relief * .13965
    normal /= np.maximum(.001, np.linalg.norm(normal, axis=2, keepdims=True))
    write('NellWindowRelief', .5 + .5 * normal)
    (OUT/'NellWindow.json').write_text(json.dumps(defaults,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    sys.path.insert(0, str(OUT.parent))
    write('NellWindowIris', iris_plate())
    if not os.environ.get('ORRA_EYES_ONLY'):
        transfer()
