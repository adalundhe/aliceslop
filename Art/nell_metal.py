"""Cycles render preflight for Nell's Night scenes and material proofs."""
import bpy
from nell_shader_math import reject_osl


def require_native_shaders():
    # Include hidden alternates and geometry-node materials. They may become
    # visible after the first frame or through a view-layer override.
    for collection in (bpy.data.materials, bpy.data.worlds, bpy.data.lights):
        for owner in collection:
            tree = getattr(owner, 'node_tree', None)
            if tree is not None:
                reject_osl(tree)
    for tree in bpy.data.node_groups:
        if tree.bl_idname == 'ShaderNodeTree':
            reject_osl(tree)


def metal(scene):
    require_native_shaders()
    settings = bpy.context.preferences.addons['cycles'].preferences
    settings.compute_device_type = 'METAL'
    settings.refresh_devices()
    for device in settings.devices:
        device.use = device.type == 'METAL'
    names = [d.name for d in settings.devices if d.use and d.type == 'METAL']
    if not names or any(d.use and d.type != 'METAL' for d in settings.devices):
        raise RuntimeError('Nell Night requires a Metal device. Check Cycles preferences.')
    scene.render.engine = 'CYCLES'
    scene.cycles.shading_system = False
    scene.cycles.device = 'GPU'
    if scene.cycles.device != 'GPU' or scene.cycles.shading_system:
        raise RuntimeError('Nell Night requires native Cycles shading on Metal.')
    print('NELL_METAL_NATIVE', names, 'OSL disabled', flush=True)
