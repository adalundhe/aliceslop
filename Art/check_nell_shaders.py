"""Read-only inventory of the current saved Night frame, with optional Yard comparison.

Fast source check, run at repo root:
blender -b Art/Nell-Night-Listening.blend --disable-autoexec --python-exit-code 1 \
    -P Art/check_nell_shaders.py -- --strict

Append --log AliceSlop/Saved/NellYardListening.log to verify Yard routes too.

--json writes one NELL_SHADERS_JSON line to stdout. --strict rejects broken
source bindings and, with --log, generic fallbacks or missing routes. The
evaluated viewport graph supplies slot counts, including
masks and geometry nodes. Render visibility is inspected separately. Shader
reachability follows sockets from the Cycles surface, including nested groups.
It cannot resolve a mix branch's contribution at a particular pixel.

YARD_MATERIAL describes submitted sections, not their shading. A matching
triangle total cannot attest to UVs, scene lighting or visual equivalence.
"""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import sys

import bpy
import numpy as np


PARTS = {'head', 'body', 'skirt', 'armL', 'armR', 'legL', 'legR', 'sword'}
ROUTES = {
    'Jacquard': 'Wool', 'Wine silk': 'Silk', 'Cotton lawn': 'Cotton Lace',
    'Patinated brass': 'NellBrass Metal', 'Moonstone': 'NellStone Cabochon',
    'Kid leather': 'NellLeather Hide', 'Skin': 'NellMouth Skin',
    'Complexion': 'NellFace', 'Vermilion': 'Lip', 'Cornea': 'Eye',
    'Tongue · wet surface': 'Tongue', 'Nell · Hand complexion': 'HandSkin',
    'Nail': 'Nail', 'Nell · Glove seams': 'Glove',
}


def part_of(ob):
    part = next((c.name for c in ob.users_collection if c.name in PARTS), None)
    if part:
        return part
    # The tongue and the converted crown, brow and fine fibre layers are
    # linked directly to the scene in Listening.
    if ob.name.startswith('Nell · '):
        return 'head'


def surface_nodes(mat, errors):
    """Walk each used output pin. Enter and exit groups at matching socket IDs."""
    tree = mat.node_tree
    output = tree.get_output_node('CYCLES') if tree else None
    if not output or not output.inputs['Surface'].is_linked:
        errors.append(f'{mat.name}: no Cycles surface')
        return {}
    seen, nodes = set(), {}

    def follow(pin, stack):
        for link in pin.links:
            if link.is_muted:
                continue
            node, out = link.from_node, link.from_socket
            path = '/'.join(n.name for n in (*stack, node))
            key = path, out.identifier
            if key in seen:
                continue
            seen.add(key)
            if node.mute:
                for wire in node.internal_links:
                    if wire.to_socket == out:
                        follow(wire.from_socket, stack)
                continue
            nodes[path] = node
            if node.type == 'GROUP':
                child = node.node_tree
                end = child and next((n for n in child.nodes if n.type == 'GROUP_OUTPUT'
                                      and n.is_active_output), None)
                if not end:
                    errors.append(f'{mat.name}: unresolved group {path}')
                    continue
                inputs, context = end.inputs, (*stack, node)
            elif node.type == 'GROUP_INPUT':
                inputs, context = stack[-1].inputs, stack[:-1]
            else:
                for s in node.inputs:
                    if s.enabled and s.is_linked:
                        follow(s, stack)
                continue
            socket = next((s for s in inputs if s.identifier == out.identifier), None)
            if socket is None:
                errors.append(f'{mat.name}: unresolved socket {key}')
            else:
                follow(socket, context)

    follow(output.inputs['Surface'], ())
    return nodes


def describe(mat, errors):
    nodes = surface_nodes(mat, errors)
    attrs, images, groups, shaders, texture_nodes = set(), [], set(), {}, {}
    for path, node in nodes.items():
        kind = node.type
        if kind == 'GROUP' and node.node_tree:
            groups.add(node.node_tree.name)
        if kind == 'ATTRIBUTE' and node.attribute_type == 'GEOMETRY':
            attrs.add(node.attribute_name)
        if kind == 'VERTEX_COLOR':
            attrs.add(node.layer_name or '<active color>')
        if kind == 'UVMAP' or (kind == 'TANGENT' and node.direction_type == 'UV_MAP'):
            attrs.add(node.uv_map or '<active UV>')
        if kind == 'TEX_IMAGE':
            pin = node.inputs['Vector']
            source = pin.links[0].from_node.name if pin.is_linked else '<active UV>'
            if not pin.is_linked:
                attrs.add(source)
            image = node.image
            if not image:
                errors.append(f'{mat.name}: empty texture {path}')
                continue
            packed = bool(image.packed_file)
            if image.source == 'FILE' and not packed and not Path(
                    bpy.path.abspath(image.filepath, library=image.library)).is_file():
                errors.append(f'{mat.name}: missing external file {image.filepath}')
            if min(image.size) <= 0:
                errors.append(f'{mat.name}: empty image {image.name}')
            color = image.colorspace_settings.name
            if image.name in ('NellDetail.png', 'NellResponse.png', 'Nell · Rest grain and pores',
                              'Nell · Brow mark', 'Cloth_arm.jpg') and color != 'Non-Color':
                errors.append(f'{mat.name}: data texture {image.name} is {color}')
            if (image.name.endswith('_diff.jpg') or image.name in ('NellPigment.png', 'NellComplexion.png')) and color != 'sRGB':
                errors.append(f'{mat.name}: colour texture {image.name} is {color}')
            images.append(dict(node=path, name=image.name, coordinates=source, packed=packed,
                               size=list(image.size), colorspace=image.colorspace_settings.name))
        if kind.startswith('BSDF_') or kind.startswith('TEX_') or kind in ('BUMP', 'NORMAL_MAP'):
            inputs = {}
            for s in node.inputs:
                if not s.enabled:
                    continue
                if s.is_linked:
                    link = s.links[0]
                    inputs[s.name] = link.from_node.name+'.'+link.from_socket.name
                elif s.type == 'VALUE':
                    inputs[s.name] = round(s.default_value, 8)
            (shaders if kind.startswith('BSDF_') else texture_nodes)[path] = inputs
            if kind == 'BUMP' and not node.inputs['Height'].is_linked:
                errors.append(f'{mat.name}: disconnected height {path}')
    if not shaders:
        errors.append(f'{mat.name}: no connected BSDF')
    unused = [n.name for n in mat.node_tree.nodes if n.type == 'TEX_IMAGE'
              and n.name not in nodes] if mat.node_tree else []
    return dict(attributes=sorted(attrs), groups=sorted(groups), images=images,
                unused_image_nodes=unused, shaders=shaders, textures=texture_nodes)


def counts(ob):
    data = ob.data
    if ob.type == 'MESH':
        indices = np.empty(len(data.polygons), 'i')
        sides = np.empty_like(indices)
        data.polygons.foreach_get('material_index', indices)
        data.polygons.foreach_get('loop_total', sides)
        return np.bincount(indices), np.bincount(indices, weights=sides-2)
    if ob.type == 'CURVES':
        indices = np.zeros(len(data.curves), 'i')
        if 'material_index' in data.attributes:
            data.attributes['material_index'].data.foreach_get('value', indices)
    else:
        indices = [s.material_index for s in data.splines]
    return np.bincount(indices), None


def inventory():
    scene = bpy.context.scene
    graph = bpy.context.evaluated_depsgraph_get()
    materials, slots, hidden, errors, notes = {}, [], [], [], []
    visible = set()
    def visit(collection):
        if not collection.hide_render:
            visible.update(collection.objects)
            for child in collection.children:
                visit(child)
    visit(scene.collection)
    for ob in sorted(scene.objects, key=lambda o: o.name):
        part = part_of(ob)
        if not part or ob.type not in ('MESH', 'CURVE', 'CURVES'):
            continue
        if ob not in visible or ob.hide_render or not ob.visible_camera:
            hidden.append(ob.name)
            continue
        for modifier in ob.modifiers:
            if modifier.show_viewport != modifier.show_render:
                notes.append(f'{ob.name}: viewport/render differ for {modifier.name}')
        obj = ob.evaluated_get(graph)
        used, triangles = counts(obj)
        active_uv = next((layer.name for layer in getattr(obj.data, 'uv_layers', ()) if layer.active_render), None)
        for i in range(max(len(used), len(obj.material_slots))):
            mat = obj.material_slots[i].material if i < len(obj.material_slots) else None
            count = int(used[i]) if i < len(used) else 0
            slots.append(dict(part=part, object=ob.name, slot=i, material=mat.name if mat else None, active_uv=active_uv,
                              primitives=count, triangles=int(triangles[i]) if count and triangles is not None else None))
            if not count:
                notes.append(f'{ob.name}: unused slot {i}')
                continue
            if not mat:
                errors.append(f'{ob.name}: empty slot {i} on {count} primitives')
                continue
            if mat.name not in materials:
                materials[mat.name] = describe(mat, errors)
            data = obj.data
            for key in materials[mat.name]['attributes']:
                if key == '<active UV>':
                    present = bool(active_uv)
                elif key == '<active color>':
                    present = bool(getattr(data, 'color_attributes', None))
                else:
                    present = key in getattr(data, 'attributes', ())
                if not present:
                    # The lace selector defaults to zero on plain cloth.
                    optional = key == 'Standing lace' and part != 'body'
                    (notes if optional else errors).append(f'{ob.name}: absent {key}')
    if not slots:
        errors.append('no Nell slots in this scene')
    return dict(source=Path(bpy.data.filepath).name, frame=scene.frame_current,
                materials=materials, slots=slots, hidden=hidden, errors=errors, notes=notes)


def compare(report, log, frame):
    submitted = defaultdict(Counter)
    for line in log.read_text(errors='replace').splitlines():
        if 'YARD_MATERIAL ' not in line:
            continue
        f, part, slot, mat, vertices, indices, key = line.split('YARD_MATERIAL ')[1].split()
        if int(f) == frame and part in PARTS:
            submitted[part][mat.removeprefix('M_')] += int(indices)//3
    if not submitted:
        raise ValueError(f'no YARD_MATERIAL for frame {frame} of {log.name}')
    source = Counter()
    variants = defaultdict(Counter)
    for row in report['slots']:
        name = row['material']
        if not name or not row['primitives']:
            continue
        if name.startswith(('Chestnut', 'Nell · Chestnut', 'Unpinned auburn')):
            name = 'Hair layers'
            # Do not multiply Yard counts by the number of authored shaders.
            # Blender geometry can consist of curves or triangulated strips.
            unit = 'curves' if row['triangles'] is None else 'triangles'
            variants[row['part'], name][row['material']+' '+unit] += row['triangles'] or row['primitives']
        source[row['part'], name] += row['triangles'] or 0
    matches = []
    for (part, name), count in sorted(source.items()):
        candidates = ROUTES.get(name, 'YardHair' if name == 'Hair layers' else '').split()
        actual = {k: submitted[part][k] for k in candidates if k in submitted[part]}
        if not actual:
            status = 'unmatched'
        elif actual.keys() & {'Metal', 'Cabochon', 'Hide', 'Skin'}:
            status = 'generic route'
        elif name in ('Hair layers', 'Nell · Hand complexion'):
            status = 'retessellated'
        elif count != sum(actual.values()):
            status = 'count differs'
        else:
            status = 'count matches'
        matches.append(dict(part=part, source=name, source_triangles=count,
                            variants=variants[part, name], submitted=actual, status=status))
    report.update(log=log.name, yard_frame=frame, submitted=submitted, comparison=matches)
    report['yard_errors'] = [f"{m['part']} {m['source']}: {m['status']}" for m in matches
                             if m['status'] not in ('count matches', 'retessellated')]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--log', type=Path)
    parser.add_argument('--frame', type=int, default=0, help='Yard snapshot index only')
    parser.add_argument('--json', action='store_true')
    parser.add_argument('--strict', action='store_true')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    report = inventory()
    if args.log:
        compare(report, args.log, args.frame)
    if args.json:
        print('NELL_SHADERS_JSON', json.dumps(report, ensure_ascii=False, sort_keys=True), flush=True)
    else:
        print(report['source'], 'frame', report['frame'], len(report['materials']), 'used materials')
        for row in report['slots']:
            print('SLOT', row['object'], row['slot'], row['material'], row['primitives'],
                  'curves' if row['triangles'] is None else f"faces / {row['triangles']} triangles",
                  'UV', row['active_uv'])
        for name, mat in sorted(report['materials'].items()):
            print('SHADER', name, list(mat['shaders']), 'groups', mat['groups'], 'attrs', mat['attributes'])
            for image in mat['images']:
                print('  IMAGE', image['name'], image['colorspace'], image['coordinates'],
                      'packed' if image['packed'] else 'unpacked')
            for unused in mat['unused_image_nodes']:
                print('  UNUSED IMAGE NODE', unused)
        for row in report.get('comparison', ()):
            print('YARD', row['part'], row['source'], row['source_triangles'], row['submitted'], row['status'])
            if row['variants']:
                print('  SOURCE LAYERS', dict(row['variants']))
        print('HIDDEN', report['hidden'])
        for key in ('notes', 'errors'):
            for item in report[key]:
                print(key.upper(), item)
        print('Source binding issues', len(report['errors']))
    if args.strict and report['errors']:
        raise ValueError('Broken source shader bindings')
    if args.strict and report.get('yard_errors'):
        raise ValueError('Yard route issues: '+', '.join(report['yard_errors']))


if __name__ == '__main__':
    main()
