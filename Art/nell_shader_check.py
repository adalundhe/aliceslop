"""Numerically exercise Blender's saved Math nodes and generated scalar HLSL."""
from pathlib import Path
import math
import subprocess
import tempfile

import bpy

from nell_shader_math import literal, reject_osl


def _blender(graph, rows):
    # Shader nodes cannot be sampled from Python. Copy the linked Math
    # operations into a field and let Blender itself evaluate every socket
    # at independent mesh points. No renderer or colour transform intervenes.
    saved = bpy.data.node_groups[graph.name]
    reject_osl(saved)
    tree = bpy.data.node_groups.new('Check '+graph.name, 'GeometryNodeTree')
    mesh = bpy.data.meshes.new('Scalar samples')
    mesh.from_pydata([(i,0,0) for i in range(len(rows))], [], [])
    obj = bpy.data.objects.new('Scalar samples', mesh)
    bpy.context.scene.collection.objects.link(obj)
    try:
        for kind in ('INPUT', 'OUTPUT'):
            tree.interface.new_socket(name='Geometry', in_out=kind, socket_type='NodeSocketGeometry')
        source = tree.nodes.new('NodeGroupInput').outputs['Geometry']
        values = {}
        for i, name in enumerate(graph.names):
            attr = mesh.attributes.new('in'+str(i), 'FLOAT', 'POINT')
            attr.data.foreach_set('value', [float(row[i]) for row in rows])
            node = tree.nodes.new('GeometryNodeInputNamedAttribute')
            node.data_type = 'FLOAT'
            node.inputs['Name'].default_value = attr.name
            values[name] = node.outputs['Attribute']
        copied = {}

        def connect(original, target):
            if not original.is_linked:
                target.default_value = original.default_value
                return
            link, = original.links
            old = link.from_node
            if old.mute:
                raise ValueError(f'muted operation in {graph.name}')
            if old.bl_idname == 'NodeGroupInput':
                result = values[link.from_socket.name]
            else:
                if old.bl_idname != 'ShaderNodeMath':
                    raise ValueError(f'unexpected operation {old.name} in {graph.name}')
                if old.name not in copied:
                    node = tree.nodes.new('ShaderNodeMath')
                    node.operation = old.operation
                    node.use_clamp = old.use_clamp
                    for n, socket in enumerate(old.inputs):
                        if socket.enabled:
                            connect(socket, node.inputs[n])
                    copied[old.name] = node.outputs[0]
                result = copied[old.name]
            tree.links.new(result, target)

        output, = [n for n in saved.nodes if n.bl_idname=='NodeGroupOutput' and n.is_active_output]
        for i, name in enumerate(graph.outputs):
            store = tree.nodes.new('GeometryNodeStoreNamedAttribute')
            store.data_type = 'FLOAT'
            store.domain = 'POINT'
            store.inputs['Name'].default_value = 'out'+str(i)
            tree.links.new(source, store.inputs['Geometry'])
            connect(output.inputs[name], store.inputs['Value'])
            source = store.outputs['Geometry']
        tree.links.new(source, tree.nodes.new('NodeGroupOutput').inputs['Geometry'])
        obj.modifiers.new('Check', 'NODES').node_group = tree
        deps = bpy.context.evaluated_depsgraph_get()
        deps.update()
        attrs = obj.evaluated_get(deps).data.attributes
        return list(zip(*([item.value for item in attrs['out'+str(i)].data] for i in range(len(graph.outputs)))))
    finally:
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(mesh)
        bpy.data.node_groups.remove(tree)


def _native(cases, shader):
    # Only the generated scalar subset is portable C++. Use the exact text
    # shipped to Unreal, with C++ adapters for float vector constructors.
    code = ['#include <cmath>', '#include <algorithm>', '#include <cstdio>', 'using namespace std;']
    for width in range(2, 5):
        args = ', '.join('float a'+str(i) for i in range(width))
        values = ', '.join('a'+str(i) for i in range(width))
        code.append(f'struct float{width} {{ float v[{width}]; float{width}({args}) : v{{{values}}} {{}} }};')
    for graph, _ in cases:
        text = graph.hlsl()
        if shader.count(text) != 1:
            raise ValueError(f'missing, stale or duplicated HLSL for {graph.name}')
        code.append(text)
    code.append('int main(){')
    for graph, rows in cases:
        for row in rows:
            args = ', '.join(map(literal, row))
            code.append(f'{{ auto sample={graph.name}({args});')
            for i in range(len(graph.outputs)):
                expr = 'sample' if len(graph.outputs)==1 else f'sample.v[{i}]'
                code.append('printf("%.9g ", '+expr+');')
            code.append('puts(""); }')
    code.append('}')
    with tempfile.TemporaryDirectory() as folder:
        exe = str(Path(folder)/'sample')
        subprocess.run(['clang++','-std=c++17','-ffp-contract=off','-x','c++','-','-o',exe],
                       text=True, input='\n'.join(code), check=True)
        return iter(tuple(map(float, s.split())) for s in subprocess.check_output([exe], text=True).splitlines())


def verify(cases, shader_path, tolerance=2.e-5):
    cases = [(g, list(rows)) for g, rows in cases]
    native = _native(cases, Path(shader_path).read_text())
    maximum = 0.
    for graph, rows in cases:
        if not rows:
            raise ValueError('no test data for '+graph.name)
        error = 0.
        for args, blender in zip(rows, _blender(graph, rows), strict=True):
            hlsl = next(native)
            reference = graph.evaluate(*args)
            for name, a, b, c in zip(graph.outputs, blender, hlsl, reference, strict=True):
                if not all(map(math.isfinite, (a,b,c))):
                    raise ValueError(f'nonfinite value at {graph.name}.{name} {args}')
                spread = max(a,b,c)-min(a,b,c)
                if spread > tolerance*max(1., abs(c)):
                    raise ValueError(f'{graph.name}.{name} {args}: Blender {a}, native {b}, reference {c}')
                error = max(error, spread)
        print(f'{graph.name} matched {len(rows)} rows, max absolute spread {error:.8g}')
        maximum = max(maximum, error)
    return maximum
