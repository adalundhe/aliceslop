"""Optional Blender sidebar for Station-Live. No handlers are needed to play a bake.

The animator keeps every authored key on the posture object. A separate Empty
holds eleven generated channels. A small set of native drivers mixes them with
the live response before it reaches the skeleton and the sleeve correctives.
"""
from pathlib import Path
import sys
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nell_controls import BODY, FACE, POSTURE, path
from nell_detail import slider
from nell_girdle import CONTROLS, bake, linear_map
from nell_spine import SIDES, pose_tracks, var

OUTPUT = 'Nell · Arm response'
MIXER = 'Nell · Arm mixer'
BLEND = 'Arm dynamics'
AUTO = ('Inhale', 'Face turn', 'Side bend')
TRIMS = ('Sternum',) + tuple(k+side for _, side in SIDES for k in CONTROLS)
PATHS = {path(k) for k in TRIMS}


def supported(scene):
    objects = scene.objects
    carrier = objects.get('Follow · clavicle.R')
    if not carrier or not carrier.animation_data or not all(k in objects for k in (BODY, FACE, POSTURE)):
        return False
    # Filmed takes already have their response baked directly into posture.
    # Only a live rig has the three instantaneous inputs at the clavicle.
    sources = {v.targets[0].data_path for fc in carrier.animation_data.drivers
               for v in fc.driver.variables}
    return all(path(k) in sources for k in AUTO)


def routes(scene, posture):
    """Collect the original input sockets. Leave all FK and other drivers alone."""
    keys = {ob.data.shape_keys for ob in scene.objects
            if ob.type == 'MESH' and ob.data.shape_keys}
    inputs = PATHS | {path(k) for k in AUTO}
    for ob in scene.objects:
        if ob.name.startswith('Follow · ') and ob.animation_data:
            for fc in ob.animation_data.drivers:
                for v in fc.driver.variables:
                    t = v.targets[0]
                    if t.id == posture and t.data_path in inputs:
                        yield t
    for datablock in keys:
        if not datablock.animation_data:
            continue
        for fc in datablock.animation_data.drivers:
            v = fc.driver.variables.get('swing')
            if v and v.targets[0].id == posture and v.targets[0].data_path in PATHS:
                yield v.targets[0]


def helper(scene, name):
    ob = bpy.data.objects.new(name, None)
    scene.collection.objects.link(ob)
    ob.hide_render = ob.hide_select = True
    ob.empty_display_size = .003
    ob.hide_set(True)
    ob['_nell_arm_response'] = 1
    return ob


def install(scene):
    """Keep original driver expressions intact. Only change their source IDs."""
    if not supported(scene):
        raise ValueError('Open the Station live rig or a copy of it')
    out, mixer = (scene.objects.get(k) for k in (OUTPUT, MIXER))
    if out and mixer and all(o.get('_nell_arm_response') == 1 for o in (out, mixer)):
        return out
    if OUTPUT in bpy.data.objects or MIXER in bpy.data.objects:
        raise ValueError('An existing arm helper has a conflicting name')
    p = scene.objects[POSTURE]
    sockets = list(routes(scene, p))
    if not PATHS.issubset({t.data_path for t in sockets}):
        raise ValueError('Incomplete shoulder controls on this rig')
    out, mixer = helper(scene, OUTPUT), helper(scene, MIXER)
    slider(out, BLEND, 1., 'Zero restores live posing. One uses the timed response. Both keep hand edits.')
    # Gate the bake while measuring it, even if the animator keyed the blend.
    out['_play'] = 0.
    for k in TRIMS:
        out[k] = 0.
    for k in TRIMS + AUTO:
        mixer[k] = 0.
        curve = mixer.driver_add(path(k))
        linear_map(curve)
        d = curve.driver
        d.type = 'SCRIPTED'
        var(d, 'base', p, k)
        var(d, 'blend', out, BLEND)
        var(d, 'play', out, '_play')
        if k in TRIMS:
            var(d, 'response', out, k)
            d.expression = 'base+play*blend*response'
        else:
            d.expression = 'base*(1-play*blend)'
        assert d.is_simple_expression
    for target in sockets:
        target.id = mixer
    mixer.update_tag()
    return out


def generate(scene):
    if scene.frame_end <= scene.frame_start:
        raise ValueError('Set a range of at least two frames')
    frame, sub = scene.frame_current, scene.frame_subframe
    out = install(scene)
    # Never clear animation_data. The animator may have keyed the mixer.
    out['_play'] = 0.
    out.update_tag()
    try:
        if out.animation_data and out.animation_data.action:
            curves = pose_tracks(out)
            for fc in list(curves):
                if fc.data_path in PATHS:
                    curves.remove(fc)
        bake(scene, output=out)
        out['_play'] = 1.
    finally:
        out.update_tag()
        scene.frame_set(frame, subframe=sub)
    return out


class NELL_OT_arm_response(bpy.types.Operator):
    """Update the eleven generated chest and arm tracks over the scene range. Keep hand edits and the mixer"""
    bl_idname = 'nell.arm_response'
    bl_label = 'Bake arm response'
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.mode in {'OBJECT', 'POSE'} and supported(context.scene)

    def execute(self, context):
        try:
            generate(context.scene)
        except ValueError as exc:
            self.report({'ERROR'}, str(exc))
            return {'CANCELLED'}
        self.report({'INFO'}, 'Updated chest and arm motion. Original posture keys retained.')
        return {'FINISHED'}


class NELL_PT_arm_response(bpy.types.Panel):
    bl_label = 'Chest and arm timing'
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = 'Nell'

    @classmethod
    def poll(cls, context):
        return supported(context.scene)

    def draw(self, context):
        scene = context.scene
        out = scene.objects.get(OUTPUT)
        layout = self.layout
        if out and BLEND in out:
            layout.prop(out, path(BLEND), slider=True, text='Arm dynamics')
        layout.operator('nell.arm_response', icon='ACTION')
        layout.label(text=f'Frames {scene.frame_start}–{scene.frame_end} · keeps posture keys')
        layout.label(text='Bake follow-through afterwards for hair.')


def register():
    bpy.utils.register_class(NELL_OT_arm_response)
    bpy.utils.register_class(NELL_PT_arm_response)


def unregister():
    bpy.utils.unregister_class(NELL_PT_arm_response)
    bpy.utils.unregister_class(NELL_OT_arm_response)


if __name__ == '__main__':
    register()
