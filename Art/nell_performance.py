"""Build an editable close-up from the live OrraFace head samples.

blender -b --factory-startup --python-exit-code 1 -P Art/nell_performance.py -- --still 77

Source frame numbers are retained at 30 fps. Use the timeline markers for
measured samples. The frames between them are Blender interpolations.
"""
import argparse
from math import cos, radians, sin
from pathlib import Path
from struct import unpack, unpack_from
import sys
import zlib

import bpy
from mathutils import Matrix, Vector
import numpy as np


ART = Path(__file__).resolve().parent
TAKE = ART.parent / 'AliceSlop' / 'Saved' / 'OrraFace'
OUTPUT = ART / 'Nell-Expression.blend'
STILL = ART.parent / 'Previews' / 'Nell-Expression.png'
PAINTS = {8: 'Patinated brass', 9: 'Skin', 14: 'Complexion', 15: 'Vermilion',
          16: 'Chestnut', 17: 'Cornea', 18: 'Moonstone'}
STUDIO = ['Slate sweep', 'Street lamp', 'Softbox', 'Sky', 'Fanlight', 'Window', 'Bounce']
ORIGIN = np.array((0., 0., 1550.))
LID_STATIONS = np.linspace(-1., 1., 7)


def read_pose(path):
    """Keep both hair sections. Each has its own topology and motion."""
    sections = {}
    with path.open('rb') as f:
        if unpack('<I', f.read(4)) != (1,):
            raise ValueError(f'Unsupported pose version in {path}')
        while header := f.read(28):
            label, paint, n, k = unpack('<16sIII', header)
            if label.rstrip(b'\0') != b'head':
                f.seek(48*n + 4*k, 1)
                continue
            p = np.fromfile(f, '<f4', count=12*n).reshape(n, 12)
            indices = np.fromfile(f, '<i4', count=k)
            if (len(indices) != k or not k or k % 3 or indices.min() < 0 or
                    indices.max() >= n or not np.isfinite(p).all()):
                raise ValueError(f'Invalid section {paint} in {path}')
            key = (paint, n, k)
            if key in sections:
                raise ValueError(f'Ambiguous section {key} in {path}')
            sections[key] = (p, indices)
    return sections


def studio():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.name = 'Nell | Expression study'
    scene.unit_settings.system = 'METRIC'
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 22
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = .024
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 3
    scene.cycles.sample_clamp_indirect = 3
    scene.world = bpy.data.worlds.new('Overcast')
    scene.world.color = (.013, .018, .03)
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.render.fps = 30
    scene.render.fps_base = 1
    scene.render.resolution_x = 1680
    scene.render.resolution_y = 1440
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = '//../Previews/Nell-Expression-Frames/frame'
    try:
        prefs = bpy.context.preferences.addons['cycles'].preferences
        prefs.compute_device_type = 'METAL'
        prefs.refresh_devices()
        if any(d.type == 'METAL' for d in prefs.devices):
            for device in prefs.devices:
                device.use = device.type == 'METAL'
            scene.cycles.device = 'GPU'
    except (TypeError, RuntimeError):
        pass

    # Append only the packed studio materials and lights. The new head
    # geometry, seam normals and UVs all come directly from this take.
    with bpy.data.libraries.load(str(ART/'Nell.blend'), link=False) as (_, library):
        library.objects = STUDIO.copy()
        library.materials = list(PAINTS.values())
    for ob in library.objects:
        scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    materials = {paint: bpy.data.materials[name] for paint, name in PAINTS.items()}
    angle = radians(54)
    turn = Matrix.Rotation(angle, 4, 'Z')
    for name in STUDIO:
        ob = bpy.data.objects[name]
        ob.matrix_world = turn @ ob.matrix_world
    # Fixed eye point from the Unreal shot, with tighter framing for
    # expression work. Unreal's negative Y is positive Y in the pose file.
    target = Vector((.080, .036, 1.519))
    camera = bpy.data.objects.new('Expression', bpy.data.cameras.new('Expression'))
    scene.collection.objects.link(camera)
    camera.location = target + Vector((.5*cos(angle), .5*sin(angle), .021))
    camera.rotation_euler = (target-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.lens = 77
    scene.camera = camera
    return scene, materials


def mesh_object(collection, controller, material, p, indices, xyz):
    mesh = bpy.data.meshes.new('Nell · ' + material.name)
    mesh.vertices.add(len(p))
    mesh.vertices.foreach_set('co', xyz.ravel())
    mesh.loops.add(len(indices))
    mesh.loops.foreach_set('vertex_index', indices)
    mesh.polygons.add(len(indices)//3)
    mesh.polygons.foreach_set('loop_start', np.arange(0, len(indices), 3, dtype=np.int32))
    mesh.polygons.foreach_set('use_smooth', np.ones(len(indices)//3, dtype=np.bool_))
    mesh.update(calc_edges=True)
    mesh.normals_split_custom_set_from_vertices(p[:, 3:6].tolist())
    mesh.uv_layers.new(name='Rest').data.foreach_set('uv', p[indices, 6:8].ravel())
    pigment = mesh.color_attributes.new(name='Pigment', type='FLOAT_COLOR', domain='POINT')
    pigment.data.foreach_set('color', p[:, 8:12].ravel())
    mesh.materials.append(material)
    ob = bpy.data.objects.new(mesh.name, mesh)
    collection.objects.link(ob)
    ob.parent = controller
    return ob


def rest_landmarks(first, *, tooth_ids=None):
    """Reconstruct the sculpt positions of the split vertices in this take.

    OrraSurface retains authored triangle order within each finish. Read the
    tag too so loose hair sharing the brow material never acquires brow weights.
    Coordinates here and in the weight fields follow nell_face.py, in mm.
    """
    raw = (ART.parent/'AliceSlop/Content/Orra/cast.orra').read_bytes()
    if raw[:4] == b'ORZ1':
        raw = zlib.decompress(raw[8:])
    if raw[:4] != b'ORR2':
        raise ValueError('Unsupported cast format')
    offset = 8
    for _ in range(unpack_from('<I', raw, 4)[0]):
        actor, part, n, flags = unpack_from('<32s16sII', raw, offset)
        offset += 56
        if actor.rstrip(b'\0') == b'nell' and part.rstrip(b'\0') == b'head':
            vertices = np.frombuffer(raw, '<f4', 10*n, offset).reshape(-1, 3, 10)
            tags = np.frombuffer(raw, '<u2', n//3, offset+40*n)
            break
        offset += 40*n + (2*n//3 if flags & 1 else 0) + (8*n if flags & 2 else 0)
    else:
        raise ValueError('Missing Nell head in cast.orra')
    kind = tags & 255
    masks = {14: kind == 11, 15: kind == 13, 9: kind == 5, 17: kind == 12,
             16: (kind == 14) | ((kind == 10) & (tags >> 8 != 1))}
    result = {}
    for key, (_, indices) in first.items():
        paint, n, k = key
        if paint not in masks:
            continue
        keep = masks[paint]
        if np.count_nonzero(keep)*3 != k:
            if paint == 16 and np.count_nonzero(tags == 266)*3 == k:
                continue  # pinned crown
            raise ValueError(f'Unmatched cast section {key}')
        corners = vertices[keep, :, :3].reshape(-1, 3) * [10., -10., 10.]
        rest = np.empty((n, 3))
        rest[indices] = corners
        if not np.array_equal(rest[indices], corners):
            raise ValueError('Pose and rest vertex ordering differ')
        rest[:, 2] += 32.  # undo the fitted head drop
        if paint == 9 and tooth_ids is not None:
            teeth = tags[keep] == 261  # skin:root in the head section
            tooth_ids.extend(np.unique(indices.reshape(-1, 3)[teeth]).tolist())
        if paint == 16:
            rest[indices.reshape(-1, 3)[kind[keep] != 14].ravel()] = 0.
        result[key] = rest
    return result


def lid_line(u, side):
    span = np.maximum(1.-u*u, 0.)**.84
    sill = 1579.65 + .15*side + 1.1*u - 4.5*span
    gap = (10.45+.13*side)*span
    return sill, gap, span


def weights(rest, paint):
    """Overlapping fields transfer through the lip, brow and lash seams."""
    x, y, z = rest.T
    w = np.abs(y)
    def ramp(lo, hi, v):
        t = np.clip((v-lo)/(hi-lo), 0., 1.)
        return t*t*(3.-2.*t)
    def bell(v):
        return np.maximum(0., 1.-v*v)**2
    if paint == 17:
        return {'Globe.L': (y > 0).astype(float), 'Globe.R': (y < 0).astype(float)}
    if paint == 9:
        # Rigid inserts include the upper dental arch. Spatial weights
        # would otherwise assign the incisors to the lips and mandible.
        return {'Face neutral': np.ones_like(x)}
    front = ramp(30., 51., x)
    lip = 1522.4-1.43*(y/22.)**2+.24*np.sin(.21*y)+.27*np.exp(-y*y/16.)
    lower = 1.-ramp(-3.5, 3.5, z-lip)
    seal = front*bell(w/23.)*bell((z-lip)/9.)
    result = {
        'Mandible': front*bell(w/49.)*lower*ramp(1460., 1490., z),
        'Lip upper': seal*(1.-lower),
        'Lip lower': seal*lower,
    }
    u = (w-30.45)/15.1
    for side, suffix in ((1, '.L'), (-1, '.R')):
        flank = front*ramp(-4., 4., side*y)
        sill, gap, span = lid_line(u, side)
        border = np.maximum(0., np.maximum(sill-z, z-sill-gap))
        lid = flank*ramp(0., .29, span)*bell(border/10.8)
        for i, station in enumerate(LID_STATIONS):
            result[f'Lid {i}'+suffix] = lid*np.maximum(0., 1.-abs(u-station)*3.)
        arch = 1592.+4.*ramp(12., 38., w)+.21*side
        brow = flank*ramp(1587., 1593., z)*bell((z-arch)/14.)
        result['Arch'+suffix] = brow*bell((w-34.)/31.)
        result['Knit'+suffix] = brow*bell((w-16.)/20.)
        result['Cheek'+suffix] = flank*(1.-ramp(1569., 1574., z))*bell((w-41.)/24.)*bell((z-1558.)/18.)
        result['Corner'+suffix] = flank*bell((w-21.)/15.)*bell((z-lip)/13.)
        result['Flare'+suffix] = flank*bell((w-11.)/8.)*bell((z-1544.)/9.)
    # Preserve partial influence at each falloff. The armature modifier
    # normalises summed weights, including this unmoving remainder.
    # Keep this name distinct from the Rest UV attribute. Cycles resolves
    # the same-named vertex group before the UV when reading a normal map.
    result['Face neutral'] = np.maximum(0., 1.-sum(result.values()))
    return result


def assign_weights(ob, fields, arm):
    for name, values in fields.items():
        # Batch the C API calls without iterating through each vertex in Python.
        levels = np.rint(512.*values).astype(np.int32)
        ids = np.flatnonzero(levels)
        if len(ids) == 0:
            continue
        ids = ids[np.argsort(levels[ids])]
        bins, start = np.unique(levels[ids], return_index=True)
        group = ob.vertex_groups.new(name=name)
        for level, batch in zip(bins, np.split(ids, start[1:])):
            group.add(batch.tolist(), float(level)/512., 'REPLACE')
    mod = ob.modifiers.new(name='Expression offsets', type='ARMATURE')
    mod.object = arm
    mod.use_vertex_groups = True
    mod.use_bone_envelopes = False


def face_controls(collection, root, objects, source, skin, basis, fitted=False):
    """Layer animator controls after the sampled absolute shape keys."""
    # Register the rig to the first sample using only the back of the skull.
    # It then rides the same quaternion parent as all eight material sections.
    mark = source[skin]
    rigid = (mark[:, 2] > 1607.) & (mark[:, 0] < 25.)
    a = (mark[rigid]-ORIGIN)*.001
    b = basis[skin][rigid].astype(float)
    u, _, vt = np.linalg.svd((a-a.mean(0)).T @ (b-b.mean(0)))
    R = u @ vt
    t = b.mean(0)-a.mean(0) @ R
    if np.linalg.det(R) < 0 or np.percentile(np.linalg.norm(a @ R + t-b, axis=1), 95) > 1.e-4:
        raise ValueError('Cranial registration failed')
    arm = bpy.data.objects.new('Nell | Face controls', bpy.data.armatures.new('Expression'))
    collection.objects.link(arm)
    arm.parent = root
    arm.location = t.tolist()
    arm.rotation_mode = 'QUATERNION'
    arm.rotation_quaternion = Matrix(R.T.tolist()).to_quaternion()
    arm.data.display_type = 'STICK'
    arm.show_in_front = True
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    def bone(name, xyz, length=6.):
        part = arm.data.edit_bones.new(name)
        part.head = Vector(((np.array(xyz)-ORIGIN)*.001).tolist())
        part.tail = part.head + Vector((0., length*.001, 0.))
    bone('Face neutral', (0., 0., 1570.))
    bone('Mandible', (12., -26., 1535.), 52.)
    bone('Lip upper', (86., -4., 1526.), 8.)
    bone('Lip lower', (86., -4., 1518.), 8.)
    for side, suffix in ((1, '.L'), (-1, '.R')):
        bone('Globe'+suffix, (61.5764, 30.4519*side, 1581.21+.15*side))
        for i, station in enumerate(LID_STATIONS):
            sill, gap, _ = lid_line(station, side)
            bone(f'Lid {i}'+suffix, (78., (30.45+15.1*station)*side, sill+.186*gap), 3.5)
        for name, x, w, z in [('Arch', 69., 34., 1596.), ('Knit', 73., 16., 1593.),
                              ('Cheek', 67., 41., 1558.), ('Corner', 78., 21., 1522.),
                              ('Flare', 92., 11., 1544.)]:
            bone(name+suffix, (x, w*side, z))
    bpy.ops.object.mode_set(mode='OBJECT')
    def control(name, description, minimum=-1.):
        arm[name] = 0.
        arm.id_properties_ui(name).update(min=minimum, max=1., default=0., precision=3,
                                          description=description)
    def drive(name, channel, axis, expr, **links):
        p = arm.pose.bones[name]
        p.rotation_mode = 'XYZ'
        driver = p.driver_add(channel, axis).driver
        driver.type = 'SCRIPTED'
        for symbol, prop in links.items():
            var = driver.variables.new()
            var.name = symbol
            var.type = 'SINGLE_PROP'
            var.targets[0].id = arm
            var.targets[0].data_path = f'["{prop}"]'
        driver.expression = expr
    def shift(bone_name, prop, xyz):
        for axis, mm in enumerate(xyz):
            if mm:
                drive(bone_name, 'location', axis, f'v*{mm*.001}', v=prop)
    control('Look across', 'Rotate both globes. Positive looks to Nell’s left.')
    control('Look up', 'Raise or lower the gaze.')
    control('Near focus', 'Converge the eyes for a close object.', 0.)
    control('Jaw open', 'Lower the chin and lower lip around the jaw hinge.', 0.)
    control('Lip pressure', 'Draw the lips together or let them part.')
    control('Nostrils', 'Flare or relax both nostrils.')
    drive('Mandible', 'rotation_euler', 1, 'v*0.095', v='Jaw open')
    shift('Lip upper', 'Lip pressure', (.18, 0., -.36))
    shift('Lip lower', 'Lip pressure', (.13, 0., .52))
    for side, suffix in ((1, '.L'), (-1, '.R')):
        blink = 'Blink'+suffix
        control(blink, 'Close this eye along its own curved lash margin.', 0.)
        control('Brow'+suffix, 'Raise or lower the arch.')
        control('Knit'+suffix, 'Pull the inner brow down and towards the nose.')
        control('Cheek'+suffix, 'Raise and bunch the cheek below the lower lid.')
        control('Corner'+suffix, 'Lift and draw the mouth corner out, or pull it down.')
        drive('Globe'+suffix, 'rotation_euler', 2, f'h*0.145-n*{side*.043}',
              h='Look across', n='Near focus')
        drive('Globe'+suffix, 'rotation_euler', 1, '-v*0.097+.035*b', v='Look up', b=blink)
        shift('Globe'+suffix, blink, (-.45, 0., 0.))
        for i, station in enumerate(() if fitted else LID_STATIONS):
            name = f'Lid {i}'+suffix
            # Squeeze the current aperture. An already blinking lid has
            # proportionally less travel left before the margins meet.
            drive(name, 'scale', 2, '1.0-0.979*v', v=blink)
            shift(name, blink, (1.22*lid_line(station, side)[2], 0., 0.))
        shift('Arch'+suffix, 'Brow'+suffix, (.18, .45*side, 0. if fitted else 3.85))
        shift('Knit'+suffix, 'Knit'+suffix, (.16, -1.62*side, -2.9))
        shift('Cheek'+suffix, 'Cheek'+suffix, (.96, -.38*side, 0. if fitted else 2.22))
        if fitted:
            drive('Arch'+suffix,'location',2,'.00385*v-.00076*b',v='Brow'+suffix,b='Blink support'+suffix)
            drive('Cheek'+suffix,'location',2,'.00222*v+.00055*b',v='Cheek'+suffix,b='Blink support'+suffix)
        shift('Corner'+suffix, 'Corner'+suffix, (-.9, 2.25*side, 3.15))
        shift('Flare'+suffix, 'Nostrils', (.15, .94*side, .42))
    for key, rest in source.items():
        assign_weights(objects[key], weights(rest, key[0]), arm)
    guide = bpy.data.texts.new('Nell | How to animate')
    guide.write('Select Nell | Face controls. In Object Properties open Custom Properties.\n'
                'Hover a slider for its action. Hover and press I to key the current value.\n'
                'L and R are Nell’s left and right. Zero restores the sampled performance.\n'
                'UE markers are the exported frames, with interpolation between them.\n'
                'Head turn controls the captured motion. The expression armature acts after\n'
                'the local shape keys, so it can be muted per mesh without losing the take.\n')


def animate(scene, materials, paths):
    collection = bpy.data.collections.new('Nell | Head')
    scene.collection.children.link(collection)
    root = bpy.data.objects.new('Head turn', None)
    root.empty_display_size = .045
    root.rotation_mode = 'QUATERNION'
    collection.objects.link(root)
    first = read_pose(paths[0])
    skin, = [key for key in first if key[0] == 14]
    # Recover the rigid transform from the upper cranium. Mixing the full
    # world-space vertices of two turns would shrink her face halfway through.
    skull = first[skin][0][:, :3]
    crown = skull[:, 2] >= np.percentile(skull[:, 2], 90)
    reference = skull[crown].astype(np.float64)
    pivot = reference.mean(axis=0)
    reference -= pivot
    objects = {}
    basis = {}
    for key, (p, indices) in first.items():
        basis[key] = (p[:, :3]-pivot).astype(np.float32)
        objects[key] = mesh_object(collection, root, materials[key[0]], p, indices, basis[key])

    previous, rotation = None, None
    for path in paths:
        frame = int(path.stem[4:])
        data = first if previous is None else read_pose(path)
        if data.keys() != first.keys():
            raise ValueError(f'Section mismatch in {path}')
        now = data[skin][0][crown, :3].astype(np.float64)
        centre = now.mean(axis=0)
        u, _, vt = np.linalg.svd(reference.T @ (now-centre))
        R = vt.T @ u.T
        if np.linalg.det(R) < 0:
            raise ValueError(f'Mirrored skull in {path}')
        q = Matrix(R.tolist()).to_quaternion()
        if rotation is not None and rotation.dot(q) < 0:
            q.negate()
        root.location = centre.tolist()
        root.rotation_quaternion = q
        root.keyframe_insert(data_path='location', frame=frame)
        root.keyframe_insert(data_path='rotation_quaternion', frame=frame)
        rotation = q
        scene.timeline_markers.new(f'UE {frame:04d}', frame=frame)

        if previous is not None:
            for key, (p, indices) in data.items():
                if not np.array_equal(first[key][1], indices):
                    raise ValueError(f'Changed topology for {key} in {path}')
                ob = objects[key]
                local = ((p[:, :3]-centre) @ R).astype(np.float32)
                keys = ob.data.shape_keys
                if keys is None:
                    # Sub-micron rigid residuals are export rounding noise.
                    # In particular the pinned hair has no independent keys.
                    if np.max(np.abs(local-basis[key])) < 1.e-6:
                        continue
                    initial = ob.shape_key_add(name='Basis', from_mix=False)
                    initial.interpolation = 'KEY_CATMULL_ROM'
                    keys = ob.data.shape_keys
                    keys.use_relative = False
                    keys.eval_time = initial.frame
                    keys.keyframe_insert(data_path='eval_time', frame=previous)
                shape = ob.shape_key_add(name=f'UE {frame:04d}', from_mix=False)
                shape.interpolation = 'KEY_CATMULL_ROM'
                shape.data.foreach_set('co', local.ravel())
                keys.eval_time = shape.frame
                keys.keyframe_insert(data_path='eval_time', frame=frame)
        previous = frame
        print(f'Imported {path.name} at 30 fps', flush=True)

    scene.frame_start = int(paths[0].stem[4:])
    scene.frame_end = previous
    for key, ob in objects.items():
        count = len(ob.data.shape_keys.key_blocks) if ob.data.shape_keys else 0
        print(f'{ob.name} | {key[1]} vertices | {count} local shape keys')
    face_controls(collection, root, objects, rest_landmarks(first), skin, basis)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--still', type=int, help='Also render one frame of this take.')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    paths = sorted(TAKE.glob('head[0-9][0-9][0-9][0-9].pose'))
    if len(paths) < 2:
        raise ValueError(f'Need at least two head samples in {TAKE}')
    scene, materials = studio()
    animate(scene, materials, paths)
    frame = scene.frame_start if args.still is None else args.still
    if not scene.frame_start <= frame <= scene.frame_end:
        raise ValueError(f'Frame outside this take: {frame}')
    scene.frame_set(frame)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.overlay.show_overlays = False
            view.shading.color_type = 'VERTEX'
            view.region_3d.view_perspective = 'CAMERA'
            view.region_3d.view_camera_zoom = 3
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT), compress=True)
    if args.still is not None:
        STILL.parent.mkdir(exist_ok=True)
        scene.render.filepath = str(STILL)
        bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    main()
