"""Read-only pilot export. Never saves the .blend. Dumps the source data of Nell's
performance skeleton and the meshes it deforms, three evaluated poses, and a USD copy."""
import bpy, json, sys, time
import numpy as np
from pathlib import Path
argv = sys.argv[sys.argv.index('--')+1:]
OUT = Path(argv[0]); OUT.mkdir(parents=True, exist_ok=True)
t0 = time.time()
scene = bpy.context.scene
ARM = scene.objects['Nell · Performance']
FACE_CHAIN = ('head · Complexion', 'head · Vermilion', 'head · Skin', 'head · Cornea', 'head · Chestnut', 'head · Chestnut.001', 'Nell · Tongue')
pilot = [o for o in scene.objects if o.type == 'MESH' and o.name not in FACE_CHAIN
         and any(m.type == 'ARMATURE' and m.object == ARM for m in o.modifiers)]
print('PILOT', len(pilot), [o.name for o in pilot], flush=True)
# Do not evaluate the groom or other heavy objects that the pilot does not read.
for o in scene.objects:
    if o.type in ('CURVES', 'CURVE') or o.name in FACE_CHAIN[:6] or o.name.startswith('Shelter') or o.name.startswith('Nell · Brows') or o.name.startswith('Nell · Crown'):
        o.hide_viewport = True

def arr(coll, key, n, dt='f4'):
    a = np.empty(len(coll)*n, dt); coll.foreach_get(key, a); return a.reshape(len(coll), n) if n > 1 else a

def drv(fc):
    d = fc.driver
    return {'path': fc.data_path, 'index': fc.array_index, 'type': d.type, 'expr': d.expression,
            'vars': [{'name': v.name, 'type': v.type, 'targets': [{'id': t.id.name if t.id else None, 'bone': t.bone_target,
                     'ttype': t.transform_type, 'space': t.transform_space, 'rmode': t.rotation_mode, 'path': t.data_path} for t in v.targets]} for v in d.variables],
            'modifiers': [m.type for m in fc.modifiers], 'keys': len(fc.keyframe_points)}

meta = {'file': bpy.data.filepath, 'frame': scene.frame_current, 'arm': ARM.name, 'arm_world': [list(r) for r in ARM.matrix_world],
        'bones': [], 'meshes': [], 'arm_drivers': [drv(f) for f in (ARM.animation_data.drivers if ARM.animation_data else [])],
        'arm_props': {k: repr(ARM[k])[:200] for k in ARM.keys()}, 'pose_props': {}, 'constraints': {}}
for b in ARM.data.bones:
    meta['bones'].append({'name': b.name, 'parent': b.parent.name if b.parent else None, 'deform': b.use_deform,
        'matrix_local': [list(r) for r in b.matrix_local], 'head': list(b.head_local), 'tail': list(b.tail_local),
        'length': b.length, 'inherit_scale': b.inherit_scale, 'use_inherit_rotation': b.use_inherit_rotation, 'connect': b.use_connect,
        'local_location': b.use_local_location, 'bbone_segments': b.bbone_segments})
for pb in ARM.pose.bones:
    keys = [k for k in pb.keys() if not k.startswith('_')]
    if keys: meta['pose_props'][pb.name] = {k: repr(pb[k])[:120] for k in keys}
    if pb.constraints: meta['constraints'][pb.name] = [(c.type, c.name, getattr(getattr(c, 'target', None), 'name', None), getattr(c, 'subtarget', None), c.influence, c.mute) for c in pb.constraints]
    meta.setdefault('rotation_mode', {})[pb.name] = pb.rotation_mode
np.save(OUT/'bone_rest.npy', np.array([b.matrix_local for b in ARM.data.bones], 'f8'))
bones = [b.name for b in ARM.data.bones]
for o in pilot:
    me = o.data
    mods = [{'type': m.type, 'name': m.name, 'show': m.show_viewport, 'object': getattr(getattr(m, 'object', None), 'name', None),
             'dq': getattr(m, 'use_deform_preserve_volume', None), 'vgroups': getattr(m, 'use_vertex_groups', None),
             'envelopes': getattr(m, 'use_bone_envelopes', None), 'mask_group': getattr(m, 'vertex_group', None),
             'invert': getattr(m, 'invert_vertex_group', None), 'multi': getattr(m, 'use_multi_modifier', None)} for m in o.modifiers]
    nv, nl, npoly = len(me.vertices), len(me.loops), len(me.polygons)
    d = {'co': arr(me.vertices, 'co', 3), 'loop_v': arr(me.loops, 'vertex_index', 1, 'i4'),
         'poly_start': arr(me.polygons, 'loop_start', 1, 'i4'), 'poly_n': arr(me.polygons, 'loop_total', 1, 'i4'),
         'poly_mat': arr(me.polygons, 'material_index', 1, 'i4'), 'poly_smooth': arr(me.polygons, 'use_smooth', 1, 'bool'),
         'world': np.array(o.matrix_world, 'f8')}
    d['corner_n'] = np.array([n.vector for n in me.corner_normals], 'f4')
    for i, uv in enumerate(me.uv_layers):
        d['uv%d' % i] = arr(uv.uv, 'vector', 2)
    W = np.zeros((nv, len(o.vertex_groups)), 'f4')
    for v in me.vertices:
        for g in v.groups:
            W[v.index, g.group] = g.weight
    d['weights'] = W
    keys = []
    if me.shape_keys:
        kb = me.shape_keys.key_blocks
        for i, k in enumerate(kb):
            d['key%d' % i] = arr(k.data, 'co', 3)
            keys.append({'name': k.name, 'relative': k.relative_key.name, 'min': k.slider_min, 'max': k.slider_max,
                         'value': k.value, 'vgroup': k.vertex_group, 'mute': k.mute})
        kd = [drv(f) for f in me.shape_keys.animation_data.drivers] if me.shape_keys.animation_data else []
        use_rel = me.shape_keys.use_relative
    else:
        kd, use_rel = [], True
    attrs = [{'name': a.name, 'domain': a.domain, 'type': a.data_type} for a in me.attributes if not a.name.startswith('.')]
    np.savez(OUT/('mesh_%s.npz' % o.name.replace(' · ', '_').replace(' ', '_')), **d)
    meta['meshes'].append({'name': o.name, 'parent': o.parent.name if o.parent else None, 'parent_type': o.parent_type,
        'verts': nv, 'loops': nl, 'polys': npoly, 'groups': [g.name for g in o.vertex_groups], 'uvs': [u.name for u in me.uv_layers],
        'mats': [m.name if m else None for m in me.materials], 'mods': mods, 'keys': keys, 'key_drivers': kd, 'use_relative': use_rel,
        'attrs': attrs, 'props': {k: repr(o[k])[:120] for k in o.keys() if not k.startswith('_')},
        'file': 'mesh_%s.npz' % o.name.replace(' · ', '_').replace(' ', '_')})
    print('dumped', o.name, nv, time.time()-t0, flush=True)
# Evaluated poses: armature and shape keys only (other modifiers off, in memory).
saved = {}
for o in pilot:
    for m in o.modifiers:
        if not (m.type == 'ARMATURE' and m.object == ARM):
            saved[(o.name, m.name)] = m.show_viewport; m.show_viewport = False
poses = {}
for f in (97, 190, 288):
    scene.frame_set(f)
    g = bpy.context.evaluated_depsgraph_get()
    P = {'pose': np.array([pb.matrix for pb in ARM.pose.bones], 'f8'), 'arm_world': np.array(ARM.matrix_world, 'f8')}
    order = [pb.name for pb in ARM.pose.bones]
    assert order == bones
    for o in pilot:
        e = o.evaluated_get(g)
        m = e.to_mesh()
        P['v_' + o.name] = arr(m.vertices, 'co', 3)
        P['w_' + o.name] = np.array(e.matrix_world, 'f8')
        e.to_mesh_clear()
        if o.data.shape_keys:
            P['k_' + o.name] = np.array([k.value for k in o.data.shape_keys.key_blocks], 'f8')
    np.savez(OUT/('pose_%d.npz' % f), **P)
    print('pose', f, time.time()-t0, flush=True)
for (n, mn), s in saved.items():
    scene.objects[n].modifiers[mn].show_viewport = s
scene.frame_set(97)
(OUT/'meta.json').write_text(json.dumps(meta, indent=1))
# USD copy for the lossiness study. Rest pose, selection only.
bpy.ops.object.select_all(action='DESELECT')
ARM.select_set(True)
for o in pilot: o.select_set(True)
bpy.context.view_layer.objects.active = ARM
props = {p.identifier for p in bpy.ops.wm.usd_export.get_rna_type().properties}
print('USD_PROPS', sorted(props), flush=True)
want = dict(filepath=str(OUT/'pilot.usdc'), selected_objects_only=True, export_animation=False, export_armatures=True,
            export_shapekeys=True, export_uvmaps=True, export_normals=True, export_materials=False, only_deform_bones=False,
            export_custom_properties=True, convert_orientation=True, export_global_forward_selection='Z', export_global_up_selection='Y',
            convert_scene_units='CENTIMETERS', export_hair=False, export_textures=False, generate_preview_surface=False,
            visible_objects_only=False, evaluation_mode='VIEWPORT')
kw = {k: v for k, v in want.items() if k in props}
print('USD_KW', kw, 'dropped', set(want)-set(kw), flush=True)
try:
    print('USD', bpy.ops.wm.usd_export(**kw), flush=True)
except Exception as ex:
    print('USD_FAIL', ex, flush=True)
print('DONE', time.time()-t0, flush=True)
