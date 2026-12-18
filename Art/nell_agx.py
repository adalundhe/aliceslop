"""Generate the Yard's display-referred UE colour cube from Listening's Blender view."""
from pathlib import Path

import bpy
import numpy as np


def film(log_luminance):
    # TonemapCommon.ush FilmToneMap with default UE film settings.
    # Invert only the neutral response. UE's gamut compression is not invertible.
    slope, toe, shoulder = .88, .45, .78
    a = np.log10(.18) - np.arctanh(.18 / toe - 1) * toe / slope
    d = toe / slope - a
    b = .26 / slope - d
    linear = slope * (log_luminance + d)
    dark = np.where(log_luminance < a, toe * (1 + np.tanh(slope * (log_luminance - a) / toe)), linear)
    light = np.where(log_luminance > b, 1.04 - shoulder * (1 - np.tanh(slope * (log_luminance - b) / shoulder)), linear)
    t = np.clip((log_luminance - a) / (b - a), 0, 1)
    if b < a:
        t = 1 - t
    return dark + (light - dark) * t * t * (3 - 2 * t)


def make_cube(scene):
    view = scene.view_settings
    assert view.view_transform == 'AgX' and scene.display_settings.display_device == 'sRGB', view.view_transform
    assert 'Medium High Contrast' in view.look, view.look
    view.exposure = 0  # The camera sets EV before the lookup.
    y, x = np.indices((16, 256))
    srgb = np.stack((x % 16, 15 - y, x // 16), axis=-1) / 15
    linear = np.where(srgb <= .04045, srgb / 12.92, ((srgb + .055) / 1.055) ** 2.4)
    lo, hi = np.full_like(linear, -8), np.full_like(linear, 2)
    for _ in range(32):
        mid = (lo + hi) * .5
        below = film(mid) < linear
        lo, hi = np.where(below, mid, lo), np.where(below, hi, mid)
    assert np.max(np.abs(film(mid) - linear)) < 1e-5
    buffer = np.ones((16, 256, 4), dtype=np.float32)
    buffer[:, :, :3] = 10 ** mid
    image = bpy.data.images.new("Nell AgX", width=256, height=16, float_buffer=True)
    image.pixels.foreach_set(buffer.ravel())
    settings = scene.render.image_settings
    settings.file_format, settings.color_mode, settings.color_depth = 'PNG', 'RGB', '8'
    scene.render.dither_intensity = 0
    image.save_render(str(Path(__file__).resolve().parent / 'Surfaces' / 'NellAgX.png'), scene=scene)
    print('NELL_GRADE', view.view_transform, view.look)


make_cube(bpy.context.scene)
