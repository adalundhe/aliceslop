import bpy, json, sys
from pathlib import Path
out = sys.argv[sys.argv.index('--')+1]
res = {'file': bpy.data.filepath, 'scenes': [s.name for s in bpy.data.scenes],
       'frame': [bpy.context.scene.frame_start, bpy.context.scene.frame_end, bpy.context.scene.render.fps],
       'unit_scale': bpy.context.scene.unit_settings.scale_length, 'objects': [], 'node_groups': len(bpy.data.node_groups),
       'materials': sorted(m.name for m in bpy.data.materials if m.users), 'texts': [t.name for t in bpy.data.texts],
       'actions': len(bpy.data.actions), 'images': len(bpy.data.images)}
for ob in bpy.context.scene.objects:
    d = {'name': ob.name, 'type': ob.type, 'parent': ob.parent.name if ob.parent else None,
         'parent_bone': ob.parent_bone or None, 'hidden_render': ob.hide_render, 'visible': ob.visible_get(),
         'mods': [(m.type, m.name, getattr(getattr(m, 'object', None), 'name', None), m.show_viewport, m.show_render) for m in ob.modifiers],
         'props': [k for k in ob.keys() if not k.startswith('_')][:40],
         'drivers': len(ob.animation_data.drivers) if ob.animation_data else 0,
         'action': ob.animation_data.action.name if ob.animation_data and ob.animation_data.action else None,
         'collections': [c.name for c in ob.users_collection]}
    data = ob.data
    if ob.type == 'MESH':
        d.update(verts=len(data.vertices), polys=len(data.polygons), loops=len(data.loops), uv=[u.name for u in data.uv_layers],
                 vgroups=len(ob.vertex_groups), mats=[m.name if m else None for m in data.materials],
                 attrs=[a.name for a in data.attributes if not a.name.startswith('.')][:30],
                 keys=len(data.shape_keys.key_blocks) if data.shape_keys else 0,
                 key_drivers=len(data.shape_keys.animation_data.drivers) if data.shape_keys and data.shape_keys.animation_data else 0,
                 key_action=bool(data.shape_keys and data.shape_keys.animation_data and data.shape_keys.animation_data.action),
                 data_name=data.name, data_users=data.users)
    elif ob.type == 'ARMATURE':
        d.update(bones=len(data.bones), deform=sum(b.use_deform for b in data.bones),
                 constraints=sum(len(p.constraints) for p in ob.pose.bones), data_name=data.name)
    elif ob.type in ('CURVES',):
        d.update(curves=len(data.curves), points=len(data.points), attrs=[a.name for a in data.attributes][:30])
    elif ob.type == 'CURVE':
        d.update(splines=len(data.splines))
    res['objects'].append(d)
Path(out).write_text(json.dumps(res, indent=1))
print('LISTED', len(res['objects']))
