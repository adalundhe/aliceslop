"""Bake Nell's yarn field inside the saved Night Listening source, no render.

Use Blender -t 1 -b Art/Nell-Night-Listening.blend --disable-autoexec
--python-exit-code 1 -P Art/nell_weave.py. Append -- --check to verify
source, compiler, mip support, channel independence and the packed result.
"""
import hashlib
import json
from pathlib import Path
import sys
import zlib

import numpy as np

ART = Path(__file__).resolve().parent
sys.path[:0] = [str(ART), str(ART.parent)]
from nell_loom import ROOT as GRAPHS_ROOT, material
from woven_surface import CORE, GUARD, ZERO, Cut, encode, require

NAME = 'NellWeave'
PATH = ART / 'Surfaces' / (NAME + '.png')


def cuts():
    profile = material('WeaveProfile', ('wool', 'silk', 'raised'),
                       ('endsPerCm', 'picksPerCm', 'slopeRms', 'spanCm'))
    templates = (('Jacquard', 48, 32, 'twill', 28.),
                 ('Wine silk', 80, 40, 'warp_rib', 31.),
                 ('Cotton lawn', 48, 24, 'plain', 15.),
                 ('Standing lace', 40, 24, 'paired', 15.))
    for index, (name, ends, picks, weave, span) in enumerate(templates):
        x, y, slope, width = profile.evaluate(float(index==0), float(index==1), float(index==3))
        require(width == span, f'{name} lost its Rest spacing')
        yield Cut(name, ends, picks, weave, (x, y), slope)


def witness(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        while block := source.read(1024 * 1024):
            digest.update(block)
    print('LOOM_INPUT', path.name, digest.hexdigest(), flush=True)


def sources():
    import bpy
    import export_yard_textiles as source
    from nell_microrelief import linear_input
    from nell_shader_math import reject_osl
    from nell_textiles import FABRICS, LACE
    night = Path(bpy.data.filepath).resolve()
    require(night == ART / 'Nell-Night-Listening.blend', 'Open the saved Night Listening')
    path = ART / 'Surfaces' / 'NellTextiles.json'
    for item in (night, path, ART / 'nell_weave.py', ART / 'woven_surface.py',
                 GRAPHS_ROOT / 'WeaveProfile.json'):
        witness(item)
    data = json.loads(path.read_text())
    records, tags = source.body()
    scene = bpy.context.scene
    for cut, mat in zip(tuple(cuts())[:3], (2,3,4), strict=True):
        garment = scene.objects['body · ' + cut.name]
        loom = garment.active_material
        reject_osl(loom)
        cloth = FABRICS[cut.name]
        require(source.sample(loom,cloth) == data['bumps'][cut.name], 'Stale yarn coefficients')
        require(source.chart(garment.data) == data['charts'][garment.name], 'Stale body chart')
        rest = source.values(garment.data.uv_layers['Rest'].data, 'uv', 2)
        source.check_body_chart(rest, records[(tags & 255) == mat], {2:28., 3:31., 4:15.}[mat], cut.name)
        if mat == 4:
            labels = source.mask(garment.data)
            checksum = zlib.crc32(labels.tobytes())
            require(LACE in garment.data.attributes and f'{checksum:08X}' == data['lace']['crc32'],
                    'Standing lace mask changed')
            require((ART.parent/'AliceSlop/Source/AliceSlop/OrraNightLace.h').read_text() ==
                    source.header(labels, checksum), 'Unbound standing lace')
        for tex in ('Cloth_arm.jpg', 'Cloth_diff.jpg'):
            uses = [n for n in loom.node_tree.nodes
                    if n.type == 'TEX_IMAGE' and n.image and n.image.name == tex and not n.mute]
            require(len(uses) == 1 and uses[0].outputs['Color'].is_linked,
                    f'{cut.name} missing {tex}')
            node, socket = source.source(uses[0], 'Vector')
            require(node.type == 'UVMAP' and node.uv_map == 'Rest' and socket == 'UV',
                    f'{cut.name} wrong mapping for {tex}')

    def field(name, space):
        image = bpy.data.images[name]
        original = ART / 'Surfaces' / name
        witness(original)
        require(image.packed_file and bytes(image.packed_file.data) == original.read_bytes() and
                image.colorspace_settings.name == space, f'Check original {name}')
        w, h = image.size
        require((w,h) == (1024,1037), f'{name} dimensions')
        rgba = np.empty((h,w,4), 'f')
        image.pixels.foreach_get(rgba.ravel())
        values = rgba[::-1,:,:3]
        return linear_input(values,image.is_float) if space == 'sRGB' else values

    arm = field('Cloth_arm.jpg','Non-Color')
    diffuse = field('Cloth_diff.jpg','sRGB')
    return arm[:,:,1], diffuse @ np.array([.2126,.7152,.0722], 'f')


def check_tile(tile, border=GUARD):
    require(tile.shape[0] == tile.shape[1] and tile.shape[2] == 4, 'Broken weave tile')
    raw = np.rint(255.*tile).astype('u1')
    for axis in (0,1):
        x = np.moveaxis(raw, axis, 0)
        require(np.array_equal(x[:border], x[-2*border:-border]) and
                np.array_equal(x[-border:], x[border:2*border]), 'Open yarn edge')
    centre = raw[border:-border,border:-border].astype('f') / 255.
    mean = centre.mean(axis=(0,1), dtype='d')
    require(np.max(abs(mean[:3]-ZERO)) < .002 and abs(mean[3] - .0625) < .002,
            'Biased filtered yarn field')
    require(centre[:,:,2].std() > .085 and centre[:,:,3].std() > .022,
            'No alternating floats or variance')
    slopes = 8. * (centre[:,:,:2] - ZERO)
    moment = 16. * centre[:,:,3]
    error = np.mean(abs(np.sum(slopes*slopes, axis=2) - moment))
    require(error < .047, 'Inconsistent slope and second moment')
    # The mean normal flattens in a footprint, its variance survives.
    block = 16
    h = len(slopes) // block
    avg = slopes[:h*block,:h*block].reshape(h,block,h,block,2).mean(axis=(1,3))
    require(np.mean(np.sum(avg*avg,axis=2)) < .52, 'Slope aliases on minification')
    return mean, error


def check_rib(cut, tile, border=GUARD):
    # Taffeta has no long floats. Check the encoded field rather than
    # relying on the pattern's name or the software that chose it.
    core = tile[border:-border, border:-border]
    row = ((np.arange(cut.picks) + .5)*len(core)/cut.picks).astype('i')
    col = ((np.arange(cut.ends) + .5)*len(core)/cut.ends).astype('i')
    warp = core[np.ix_(row, col)][:,:,2] > ZERO
    require((warp != np.roll(warp, 1, axis=0)).all() and
            (warp != np.roll(warp, 1, axis=1)).all(), 'Satin float on a plain silk ground')
    transverse = 8.*(core[:,:,1]-ZERO).mean(axis=1)
    require(.43 < transverse.std() < .61, 'Silk lost its rib')


def read_channels(path=PATH):
    """Unassociated PNG byte samples in the top-left Rest convention."""
    import OpenImageIO as oiio
    config = oiio.ImageSpec()
    config.attribute('oiio:UnassociatedAlpha', 1)
    loaded = oiio.ImageInput.open(str(path), config)
    require(loaded is not None, f'Missing {path}')
    try:
        field = loaded.read_image(format=oiio.UINT8)
    finally:
        loaded.close()
    require(field is not None and field.shape == (2048,2048,4), f'Wrong field layout in {path}')
    return field


def reject_damage(tile):
    for channel in range(5):
        changed = tile.copy()
        if channel < 4:
            changed[:,:,channel] = ZERO
        else:
            changed[:GUARD,:,:] = 0.
        try:
            check_tile(changed)
        except ValueError:
            continue
        raise ValueError(f'Invalid channel or edge {channel} accepted')


def bake():
    from nell_window_maps import write
    brocade, dye = sources()
    side = CORE + 2*GUARD
    atlas = np.empty((2*side, 2*side, 4), dtype='f')
    for index, cut in enumerate(cuts()):
        tile, height = encode(cut, brocade, dye)
        mean, error = check_tile(tile)
        if cut.pattern == 'warp_rib':
            check_rib(cut, tile)
        if '--check' in sys.argv:
            reject_damage(tile)
        y, x = divmod(index, 2)
        atlas[y*side:(y+1)*side,x*side:(x+1)*side] = tile
        print('WEAVE', index, cut, 'RMS micrometres', height, 'means', mean,
              'moment deviation', error, flush=True)
    if '--check' in sys.argv:
        actual = read_channels()
        mismatch = np.count_nonzero(actual != np.rint(255.*atlas).astype('u1'), axis=(0,1))
        print('LOOM_CHECK', mismatch, flush=True)
        require(not mismatch.any(), 'Stale or premultiplied yarn field')
    else:
        write(NAME,atlas)
    witness(PATH)


if __name__ == '__main__':
    bake()
