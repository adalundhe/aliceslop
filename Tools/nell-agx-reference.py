"""Build and verify the Blender and Yard AgX views. Run in factory-startup Blender.

Optional --blender-exr and --yard-exr must contain straight scene-linear Rec.709
RGB, with no view transform or display encoding. Exposure is applied once.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import bpy
import numpy as np
import OpenImageIO as oiio
import PyOpenColorIO as ocio


ROOT = Path(__file__).resolve().parents[1]
BLENDER = Path(bpy.utils.system_resource('DATAFILES')) / 'colormanagement'
BUNDLE = ROOT / 'AliceSlop/Color/NellAgX'
OUTPUT = ROOT / 'AliceSlop/Saved/NellAgX'
SPACE, DISPLAY = 'Linear Rec.709', 'sRGB'
VIEW, LOOK = 'Nell AgX', 'AgX - Medium High Contrast'
CUBES = ('AgX_Base_sRGB.cube', 'luminance_compensation_bt2020.cube')
FLAGS = ocio.OptimizationFlags(ocio.OPTIMIZATION_DEFAULT | ocio.OPTIMIZATION_NO_DYNAMIC_PROPERTIES)


def write_changed(path, data):
    if not path.is_file() or path.read_bytes() != data:
        path.write_bytes(data)


def make_bundle(source):
    """Subset Blender's native config, retaining Standard for reference-space conversion."""
    config = ocio.Config()
    config.setVersion(2, 5)
    config.setSearchPath('.')
    for space in (SPACE, 'ACES2065-1', 'Linear CIE-XYZ D65', 'Linear Rec.2020',
                  'Linear FilmLight E-Gamut', 'Luminance Compensation Rec.2020',
                  'AgX Log', 'Rec.1886', DISPLAY):
        config.addColorSpace(source.getColorSpace(space))
    for role, space in source.getRoles():
        if config.getColorSpace(space):
            config.setRole(role, space)
    standard = source.getDefaultViewTransformName()
    view = source.getDisplayViewTransformName(DISPLAY, 'AgX')
    config.addViewTransform(source.getViewTransform(standard))
    config.setDefaultViewTransformName(standard)
    config.addViewTransform(source.getViewTransform(view))
    # The native log grading primary emits "if (gamma != float3(...))"
    # even for identity gamma. UE's Metal path rejects that vector test.
    # For this static contrast-only look the exact operation in AgX Log is
    # (c - .4) * 1.2 + .4. Keep both 3D LUTs and the full view unmodified.
    # Build a new Look so validation still compares to Blender's original.
    original = source.getLook(LOOK)
    if original.getProcessSpace() != 'AgX Log':
        raise ValueError('Unexpected Blender look process space')
    look = ocio.Look()
    look.setName(LOOK)
    look.setProcessSpace(original.getProcessSpace())
    contrast, pivot = 1.2, .4
    matrix = np.diag([contrast]*3+[1.]).ravel().tolist()
    offset = [pivot*(1.-contrast)]*3+[0.]
    look.setTransform(ocio.MatrixTransform(matrix=matrix,offset=offset))
    config.addLook(look)
    config.addDisplayView(DISPLAY, VIEW, view, DISPLAY, LOOK)
    config.validate()
    BUNDLE.mkdir(parents=True, exist_ok=True)
    for name in CUBES:
        write_changed(BUNDLE / name, (BLENDER / 'luts' / name).read_bytes())
    # Retain the artist credits and original attribution on this generated subset.
    header = (BLENDER / 'config.ocio').read_text().split('ocio_profile_version:', 1)[0]
    write_changed(BUNDLE / 'config.ocio', (header + config.serialize()).encode())
    saved = ocio.Config.CreateFromFile(str(BUNDLE / 'config.ocio'))
    saved.validate()
    return saved


def blender_view(source):
    pipeline = ocio.LegacyViewingPipeline()
    pipeline.setDisplayViewTransform(ocio.DisplayViewTransform(src=SPACE, display=DISPLAY, view='AgX'))
    pipeline.setLooksOverrideEnabled(True)
    pipeline.setLooksOverride(LOOK)
    return pipeline.getProcessor(source)


def transform(cpu, image):
    result = np.array(image, dtype=np.float32, order='C', copy=True)
    cpu.applyRGB(result)
    if not np.isfinite(result).all():
        raise ValueError('Nonfinite display value')
    return result


def read_rgb(path, linear=False):
    reader = oiio.ImageInput.open(str(path))
    if not reader:
        raise ValueError(f'Unreadable input {path}')
    try:
        spec = reader.spec()
        if linear and (reader.format_name() != 'openexr' or spec.deep or
                       spec.format.basetype not in (oiio.FLOAT, oiio.HALF)):
            raise ValueError(f'Expected a flat float or half linear EXR at {path}')
        if tuple(spec.channelnames[:3]) != ('R', 'G', 'B'):
            raise ValueError(f'Expected a single RGB or RGBA layer at {path}')
        rgb = reader.read_image(0, 0, 0, 3, oiio.FLOAT)
        if rgb is None or not np.isfinite(rgb).all():
            raise ValueError(f'Invalid or nonfinite RGB input at {path}')
        return rgb
    finally:
        reader.close()


def save_png(path, image):
    height, width = image.shape[:2]
    writer = oiio.ImageOutput.create(str(path))
    spec = oiio.ImageSpec(width, height, 3, oiio.UINT16)
    spec.attribute('oiio:ColorSpace', 'sRGB')
    if not writer.open(str(path), spec):
        raise OSError(writer.geterror())
    written = writer.write_image(np.clip(image, 0, 1))
    if not writer.close() or not written:
        raise OSError(writer.geterror())


def native_blender(image, ev, path):
    """Exercise Blender's real scene view, using the float buffer as a render result."""
    scene = bpy.context.scene
    scene.display_settings.display_device = DISPLAY
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = LOOK
    scene.view_settings.exposure = ev
    scene.view_settings.gamma = 1
    scene.render.dither_intensity = 0
    settings = scene.render.image_settings
    settings.file_format, settings.color_mode, settings.color_depth = 'PNG', 'RGB', '16'
    h, w = image.shape[:2]
    buffer = bpy.data.images.new('Nell AgX validation', width=w, height=h, float_buffer=True)
    try:
        rgba = np.ones((h, w, 4), np.float32)
        rgba[:, :, :3] = image[::-1]
        buffer.pixels.foreach_set(rgba.ravel())
        buffer.save_render(str(path), scene=scene)
    finally:
        bpy.data.images.remove(buffer)
    return read_rgb(path)


def probes():
    # One neutral ramp and the complete 17^3 RGB lattice at six exposure levels.
    gray = .18 * np.exp2(np.linspace(-12, 10, 17**3))
    cube = np.stack(np.meshgrid(*([np.linspace(0, 1, 17)] * 3)), axis=-1).reshape(-1, 3)
    return np.stack([np.repeat(gray[:, None], 3, axis=1)] +
                    [cube * exposure for exposure in (.001, .01, .18, 1, 4, 32)]).astype(np.float32)


def errors(actual, expected):
    # Quantities are continuous sRGB code-value units on a scale of 255.
    diff = np.abs(np.clip(actual, 0, 1) - np.clip(expected, 0, 1)) * 255
    if actual.shape != expected.shape or not np.isfinite(diff).all():
        raise ValueError('Incompatible output')
    return dict(mean=float(diff.mean()), p95=float(np.percentile(diff, 95)), max=float(diff.max()))


def neutral_lut(ramp, target):
    # Neutral slice of TonemapCommon.ush and the LDR lookup in PostProcessCombineLUTs.usf.
    # Colour-dependent AP0 glow, hue, gamut and post-grading operations are excluded.
    table = read_rgb(ROOT / 'Art/Surfaces/NellAgX.png')
    if table.shape != (16, 256, 3):
        raise ValueError('Expected the live 16^3 NellAgX cube')
    slope, toe, shoulder = .88, .45, .78
    a = np.log10(.18) - np.arctanh(.18 / toe - 1) * toe / slope
    d = toe / slope - a
    b = .26 / slope - d
    x = np.log10(ramp[:, 0].astype(np.float64))
    line = slope * (x + d)
    dark = np.where(x < a, toe * (1 + np.tanh(slope * (x - a) / toe)), line)
    light = np.where(x > b, 1.04 - shoulder * (1 - np.tanh(slope * (x - b) / shoulder)), line)
    t = np.clip((x - a) / (b - a), 0, 1)
    if b < a:
        t = 1 - t
    y = np.clip(dark + (light - dark) * t * t * (3 - 2 * t), 0, 1)
    srgb = np.where(y <= .0031308, 12.92 * y, 1.055 * y ** (1 / 2.4) - .055)
    lo = np.minimum(14, (srgb * 15).astype(int))
    weights = (1 - (srgb * 15 - lo), srgb * 15 - lo)
    value = np.zeros_like(target)
    for r, g, b in np.ndindex(2, 2, 2):
        node = table[lo + g, 16 * (lo + b) + lo + r]
        value += (weights[r] * weights[g] * weights[b])[:, None] * node
    return {str(w): errors((1 - w) * srgb[:, None] + w * value, target)
            for w in (.31, .60, .70, .73, .89, 1.)}


def verify(source, bundle):
    direct = blender_view(source).getDefaultCPUProcessor()
    processor = bundle.getProcessor(SPACE, DISPLAY, VIEW, ocio.TRANSFORM_DIR_FORWARD)
    yard = processor.getOptimizedCPUProcessor(FLAGS)
    # Match the installed UE wrapper's shader description. This extracts HLSL
    # only. Compiling and drawing that shader requires a separate in-game test.
    shader = ocio.GpuShaderDesc.CreateShaderDesc()
    shader.setLanguage(ocio.GPU_LANGUAGE_HLSL_DX11)
    shader.setResourcePrefix('Ocio')
    shader.setAllowTexture1D(False)
    processor.getOptimizedGPUProcessor(FLAGS).extractGpuShaderInfo(shader)
    if 'gamma != float3' in shader.getShaderText():
        raise ValueError('OCIO emitted a vector condition unsupported on Metal')
    edges = sorted(t.edgeLen for t in shader.get3DTextures())
    if not shader.getShaderText() or edges != [37, 57] or len(shader.getUniforms()):
        raise RuntimeError('Unexpected AgX GPU resources')
    sample = probes()
    target = transform(direct, sample)
    result = transform(yard, sample)
    without_look = source.getProcessor(SPACE, DISPLAY, 'AgX', ocio.TRANSFORM_DIR_FORWARD)
    negative = errors(transform(without_look.getDefaultCPUProcessor(), sample), target)
    # Isolate 16-bit texture storage error on CPU with all other steps unchanged.
    group = processor.createGroupTransform()
    for step in group:
        if isinstance(step, ocio.Lut3DTransform):
            step.setData(step.getData().astype(np.float16).astype(np.float32))
    half = bundle.getProcessor(group).getOptimizedCPUProcessor(FLAGS)
    check = dict(blender=bpy.app.version_string, ocio=ocio.__version__, samples=int(sample.size // 3),
                 shader_cube_edges=edges, srgb_codes_per_unit=255, omitted_look=negative,
                 half_texture_estimate=errors(transform(half, sample), target),
                 config_cpu=errors(result, target), native_png={}, neutral_lut=neutral_lut(sample[0], target[0]))
    for ev in (0, -.4, .6):
        native = native_blender(sample, ev, OUTPUT / f'Blender_{ev:+.1f}.png')
        yard_png = OUTPUT / f'YardOCIO_{ev:+.1f}.png'
        save_png(yard_png, transform(yard, sample * (2 ** ev)))
        check['native_png'][str(ev)] = errors(read_rgb(yard_png), native)
    if (check['config_cpu']['max'] > .01 or negative['max'] < 2 or
            max(row['max'] for row in check['native_png'].values()) > .1):
        raise RuntimeError(f'AgX comparison failed {check}')
    check['bundle_sha256'] = {name: sha256((BUNDLE / name).read_bytes()).hexdigest()
                              for name in ('config.ocio', *CUBES)}
    return check, yard


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--blender-exr', type=Path)
    parser.add_argument('--yard-exr', type=Path)
    parser.add_argument('--ev', type=float, default=0, help='Shared EV applied once to both raw EXR inputs')
    args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])
    oiio.attribute('threads', 1)
    oiio.attribute('exr_threads', 1)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    source = ocio.Config.CreateFromFile(str(BLENDER / 'config.ocio'))
    check, yard = verify(source, make_bundle(source))
    (OUTPUT / 'verification.json').write_text(json.dumps(check, indent=2) + '\n')
    print('NELL_OCIO_VERIFIED', check, flush=True)
    if args.blender_exr:
        native_blender(read_rgb(args.blender_exr, True), args.ev, OUTPUT / 'Blender.png')
    if args.yard_exr:
        raw = read_rgb(args.yard_exr, True)
        save_png(OUTPUT / 'YardOCIO.png', transform(yard, raw * (2 ** args.ev)))
    if args.blender_exr and args.yard_exr:
        print('NELL_OCIO_EXR_DISPLAY_ERROR', errors(read_rgb(OUTPUT / 'YardOCIO.png'),
                                                    read_rgb(OUTPUT / 'Blender.png')))


if __name__ == '__main__':
    main()
