"""Editable Night ornament, independent of the body, rig and listening take.

Blender -t 1 -b --factory-startup --disable-autoexec --python-exit-code 1 -P Art/nell_sash.py
Append -- --check to open the saved object and compare its evaluation with NS01.
"""
from hashlib import sha256
from pathlib import Path
import struct
import sys
import uuid
import zlib
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from filigree import AXES, Chasing, check_faces, cubic, linear, project, require, unit

ID = uuid.UUID('5cc3e952-7c3e-4bc2-9b93-5d36f06b5f2e')
NAME = 'Nell | Clove and thorn'
BLEND = ART / 'Nell-Sash.blend'
ASSET = ART.parent / 'AliceSlop/Content/Orra/nell_sash.orra'
# Two local sites on the gathered silk in cast.orra. Their authored
# normals differ sharply across the seam. The two beds follow each one.
ROOTS = np.array([[-6.836404, 13.528646, 101.404312], [-7.507155, 11.746895, 102.200439]])
NORMALS = np.array([[-.576872, .479416, .661347], [-.754426, -.652342, -.072732]])
C = np.array([-9.01, 14.19, 102.47])
N = unit(np.array([.26, .96, .07]))
T = unit(project(np.array([-.96, -.13, .48]), N))
U = np.cross(N, T)


def shape(palette):
    gold, light, russet, black = [linear(h) for h in palette]
    q = Chasing()
    at = lambda x, y, z: C + x*T + y*U + z*N

    def bed(t, a):
        return black + (russet-black)*(.22+.48*t[..., None])

    def lip(t, a):
        band = .39+.54*np.sin(np.pi*t)**2+.06*np.sin(7*a+2*t)
        return russet + (light-russet)*band[..., None]

    def chased(t, a):
        # A thin sunken vein between brighter turned edges. The wear
        # falls off toward each buried end, with one patch rubbed lower.
        cut = np.abs(np.cos(2*a))**2
        stain = .46*np.exp(-((t-.61)/.14)**2)*(.5+.5*np.cos(a-.37))
        amount = np.clip((.88-.78*cut-stain)*np.sin(np.pi*t)**.43, 0., 1.)
        return russet + (gold-russet)*amount[..., None]

    a, b = ROOTS
    for i, (p, axis) in enumerate(zip(ROOTS, NORMALS)):
        # The first long axis follows the facing. The second follows
        # the actual ridge between the two 771 triangles at the fold.
        ridge = np.cross(N, axis) if i == 0 else np.array([.36966, -.50241, .78163])
        depth = .064 if i == 0 else .074
        width = .121 if i == 0 else .075
        q.button('Fluted foot '+str(i), p+depth*axis, axis, ridge, (.242, width),
                 .087, bed, 14, .78)
        q.button('Rolled rim '+str(i), p+(depth+.066)*axis, axis, ridge, (.195, .78*width),
                 .079, lip, 14, .35)
    # Two unequal leaves with a real, open centre. The second emerges
    # along the high relief of the pleat before turning back to the bud.
    t = np.linspace(0., 1., 23)
    shell = np.sin(np.pi*t)**.44
    for i, (root, ctrl1, ctrl2, tip) in enumerate([
            (a, at(-1.82, .31, -.21), at(-1.36, -.44, -.27), at(.01, -.04, -.132)),
            (b, at(-1.54, .85, -2.22), at(-.91, .45, -.53), at(.025, .006, -.119))]):
        spine = cubic(t, root, ctrl1, ctrl2, tip)
        width = shell*(.107+.124*np.sin((1.55*t+.09*i)*np.pi)**4)
        depth = (.072+.019*np.cos(7.*t))*shell
        q.loft('Clove leaf '+str(i), spine, U, width, depth, chased, 14, .92)
        # A burnished roll on one edge of each folded leaf. It crosses
        # the centreline only inside the tip. It is not a drawn stripe.
        along = unit(np.gradient(spine, axis=0))
        u = unit(project(U, along))
        rise = u*(.62*width[:, None]) + np.cross(along, u)*(.52*depth[:, None])
        radius = (.026+.019*np.cos(4*t)**2)*shell
        q.loft('Bright return '+str(i), spine+rise, u, radius, .92*radius, lip, 7)

    # An off-axis dark seat and split clove. A small bright boss bridges
    # the petals, so the negative spaces survive rotation in silhouette.
    q.button('Recess', at(-.036, .006, -.163), N, T, (.472, .192), .101, bed, 16, .38)
    for j, (x, w, y) in enumerate([(-.266, .289, .016), (.22, .253, .021)]):
        q.button('Petal '+str(j), at(x, y, -.116), N, T, (w, .149), .087, chased, 14, .75)
    q.button('Pollen', at(-.018, -.012, -.078), N, U, (.129, .149), .093, lip, 14, .46)
    return q


def encode(p, normals, colours, faces):
    require((len(p), len(faces)) == (1704, 3360), 'Unexpected NS01 topology')
    check_faces(p, faces, normals)
    require(np.isfinite(colours).all() and colours.min() > 0. and colours.max() < 1.,
            'Invalid evaluated dye')
    require(np.max((p-C) @ N) <= .02 and np.min(np.linalg.norm(p-C, axis=-1)) < .04,
            'Displaced clove')
    for root in ROOTS:
        require(np.min(np.linalg.norm(p-root, axis=-1)) < .001, 'Missing sash attachment')
    vertices = np.column_stack([p, normals, colours]).astype('<f4')
    payload = vertices.tobytes() + faces.astype('<u2').tobytes()
    return struct.pack('<4s16sIII', b'NS01', ID.bytes, len(p), len(faces),
                       zlib.crc32(payload)) + payload


def source():
    import bpy
    from nell_tailor import brass, light, bronze, soot
    from nell_microrelief import linear_input
    plate = ART / 'Surfaces/Metal_diff.jpg'
    print('NS01_PLATE', plate.name, sha256(plate.read_bytes()).hexdigest())
    image = bpy.data.images.load(str(plate), check_existing=False)
    require(tuple(image.size) == (1024, 1024) and image.colorspace_settings.name == 'sRGB',
            'Original studio metal plate required')
    values = np.empty(1024*1024*4, 'f')
    image.pixels.foreach_get(values)
    # Image.pixels on byte-backed sRGB plates supplies encoded values
    # with bottom row first. Use the same conversion as the Night cloth.
    metal = linear_input(values.reshape(1024, 1024, 4)[::-1, :, :3], image.is_float)
    bpy.data.images.remove(image)
    forms = shape((brass, light, bronze, soot))
    p, dye, faces = forms.surfaces(metal)
    return forms, p, dye.astype('f'), faces


def build(forms, p, dye, faces):
    import bpy
    from nell_shader_math import reject_osl
    mesh = bpy.data.meshes.new(NAME)
    mesh.from_pydata((p/AXES).tolist(), [], faces.tolist())
    require(not mesh.validate(verbose=True), 'Invalid brass loft')
    mesh.polygons.foreach_set('use_smooth', np.ones(len(faces), dtype=bool))
    colour = mesh.color_attributes.new(name='Pigment', type='FLOAT_COLOR', domain='POINT')
    colour.data.foreach_set('color', np.column_stack([dye, np.ones(len(p), 'f')]).ravel())
    mesh.update()
    obj = bpy.data.objects.new(NAME, mesh)
    obj['OrraResource'] = str(ID)
    bpy.context.scene.collection.objects.link(obj)
    start = 0
    for name, points in zip(forms.names, forms.points):
        obj.vertex_groups.new(name=name).add(list(range(start, start+len(points))), 1., 'REPLACE')
        start += len(points)
    # The studio and live setting use the same dry brass transfer.
    # Differential spot broadening stays with the runtime light model.
    material = bpy.data.materials.new('Night | Chased brass')
    material.use_nodes = True
    mesh.materials.append(material)
    tree = material.node_tree
    bsdf = tree.nodes['Principled BSDF']
    pigment = tree.nodes.new('ShaderNodeVertexColor')
    pigment.layer_name = 'Pigment'
    pigment.location = -925, 80
    broken = tree.nodes.new('ShaderNodeSeparateColor')
    broken.location = -720, -20
    link = tree.links.new
    link(pigment.outputs['Color'], bsdf.inputs['Base Color'])
    link(pigment.outputs['Color'], broken.inputs[0])
    for i, (name, floor, crown) in enumerate([('Metallic', .76, .97), ('Roughness', .403, .224)]):
        transfer = tree.nodes.new('ShaderNodeMapRange')
        transfer.name = 'Wear '+name
        transfer.location = -460, 175-290*i
        transfer.interpolation_type = 'SMOOTHSTEP'
        transfer.clamp = True
        for label, value in zip(('From Min', 'From Max', 'To Min', 'To Max'), (.08, .74, floor, crown)):
            transfer.inputs[label].default_value = value
        link(broken.outputs[0], transfer.inputs['Value'])
        link(transfer.outputs[0], bsdf.inputs[name])
    reject_osl(material)
    return obj


def evaluate(obj, forms, p, dye, faces):
    import bpy
    from nell_shader_math import reject_osl
    require(obj.get('OrraResource') == str(ID), 'Incorrect ornament UUID')
    require(np.array_equal(np.array(obj.matrix_world), np.eye(4)), 'Unapplied transform')
    require([g.name for g in obj.vertex_groups] == forms.names, 'Missing ornament relief')
    require(len(obj.data.materials) == 1, 'Unexpected finish')
    mat = obj.data.materials[0]
    reject_osl(mat)
    nodes = mat.node_tree.nodes
    bsdf = nodes['Principled BSDF']
    def upstream(socket):
        require(len(socket.links) == 1, 'Missing brass graph connection')
        return socket.links[0].from_socket
    color = upstream(bsdf.inputs['Base Color'])
    require(color.node.layer_name == 'Pigment' and color.name == 'Color', 'Missing Pigment')
    require(upstream(nodes['Material Output'].inputs['Surface']).node == bsdf, 'Missing brass output')
    for name, lo, hi in [('Metallic', .76, .97), ('Roughness', .403, .224)]:
        r = upstream(bsdf.inputs[name]).node
        channel = upstream(r.inputs['Value'])
        require(r.interpolation_type == 'SMOOTHSTEP' and channel.node.outputs[0] == channel and
                upstream(channel.node.inputs[0]) == color and channel.node.mode == 'RGB',
                'Invalid polish transfer')
        params = [r.inputs[n].default_value for n in ('From Min', 'From Max', 'To Min', 'To Max')]
        require(np.allclose(params, [.08, .74, lo, hi], atol=1.e-7, rtol=0.), 'Stale brass width')
    bpy.context.view_layer.update()
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    try:
        mesh.calc_loop_triangles()
        positions = np.array([v.co for v in mesh.vertices]) * AXES
        n = np.array([v.normal for v in mesh.vertices]) * np.sign(AXES)
        triangle = np.array([tri.vertices[:] for tri in mesh.loop_triangles])
        colour = mesh.color_attributes['Pigment']
        rgb = np.array([row.color[:3] for row in colour.data])
        require(colour.domain == 'POINT' and colour.data_type == 'FLOAT_COLOR' and
                all(q.use_smooth and q.material_index == 0 for q in mesh.polygons),
                'Unbound ornament material or shading')
        require(np.array_equal(triangle, faces) and np.max(np.abs(positions-p)) < 1.e-5 and
                np.max(np.abs(rgb-dye)) < 1.e-6, 'Sculpt or metal plate drifted')
        return encode(positions, n, rgb, triangle)
    finally:
        evaluated.to_mesh_clear()


def main():
    import bpy
    check = '--check' in sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else False
    if check:
        bpy.ops.wm.open_mainfile(filepath=str(BLEND), load_ui=False, use_scripts=False)
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
    values = source()
    if not check:
        build(*values)
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(BLEND), check_existing=False, compress=True)
    data = evaluate(bpy.context.scene.objects[NAME], *values)
    if check:
        require(ASSET.read_bytes() == data, f'Stale accessory {ASSET}')
    else:
        ASSET.write_bytes(data)
    print('NS01', ID, 'sites', len(values[1]), 'faces', len(values[3]),
          'verified' if check else 'exported', sha256(data).hexdigest())


if __name__ == '__main__':
    main()
