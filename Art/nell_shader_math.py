"""A small scalar graph shared by Blender look development and Unreal shaders.

Build operations once, emit Blender Math nodes and one HLSL function. The
numerical checker executes the actual saved node operations in Blender.
"""
import math
import operator
import re


def reject_osl(tree_or_material):
    """Reject OSL anywhere in a Blender shading tree, even if currently muted."""
    root = getattr(tree_or_material, 'node_tree', tree_or_material)
    if root is None:
        return
    visited = set()

    def walk(tree, trail):
        if tree.as_pointer() in visited:
            return
        visited.add(tree.as_pointer())
        for node in tree.nodes:
            if node.bl_idname == 'ShaderNodeScript' or node.type == 'SCRIPT':
                raise ValueError(f'OSL ShaderNodeScript is unsupported in {trail} / {node.name}')
            if node.type == 'GROUP':
                if node.node_tree is None:
                    raise ValueError(f'Cannot verify empty group in {trail} / {node.name}')
                walk(node.node_tree, f'{trail} / {node.node_tree.name}')
    walk(root, root.name)


OPS = {
    "ADD": ("+", operator.add), "SUBTRACT": ("-", operator.sub),
    "MULTIPLY": ("*", operator.mul), "DIVIDE": ("/", operator.truediv),
    "MINIMUM": ("min", min), "MAXIMUM": ("max", max), "POWER": ("pow", math.pow),
    "ABSOLUTE": ("abs", abs), "SQRT": ("sqrt", math.sqrt),
    "EXPONENT": ("exp", math.exp), "SINE": ("sin", math.sin),
    "COSINE": ("cos", math.cos),
}


class _Value:
    def __init__(self, graph, index):
        self.graph, self.index = graph, index

    def __add__(self, b): return self.graph.op('ADD', self, b)
    def __sub__(self, b): return self.graph.op('SUBTRACT', self, b)
    def __mul__(self, b): return self.graph.op('MULTIPLY', self, b)
    def __truediv__(self, b): return self.graph.op('DIVIDE', self, b)
    def __radd__(self, a): return self + a
    def __rsub__(self, a): return self.graph.op('SUBTRACT', a, self)
    def __rmul__(self, a): return self * a
    def __rtruediv__(self, a): return self.graph.op('DIVIDE', a, self)
    def __neg__(self): return -1. * self
    def __pow__(self, b): return self.graph.pow(self, b)
    def __abs__(self): return self.graph.abs(self)


def literal(value):
    if not math.isfinite(value):
        raise ValueError('nonfinite shader constant')
    return repr(float(value))+'f'


class Graph:
    def __init__(self, name, inputs):
        self.name = name
        self.names = list(inputs)
        if not re.fullmatch(r'[A-Za-z_]\w*', name) or len(set(self.names)) != len(self.names):
            raise ValueError(name)
        self.inputs = tuple(_Value(self, i) for i in range(len(self.names)))
        self.steps, self.outputs, self.cache = [], {}, {}

    def op(self, kind, *args):
        for x in args:
            if isinstance(x, _Value) and x.graph is not self:
                raise ValueError("cannot mix graphs")
        key = (kind, args)
        if key not in self.cache:
            self.cache[key] = _Value(self, len(self.inputs)+len(self.steps))
            self.steps.append(key)
        return self.cache[key]

    def output(self, name, value):
        if name in self.outputs or len(self.outputs) == 4:
            raise ValueError(name)
        if isinstance(value, _Value) and value.graph is not self:
            raise ValueError("wrong graph output")
        self.outputs[name] = value

    def min(self, x, y): return self.op('MINIMUM', x, y)
    def max(self, x, y): return self.op('MAXIMUM', x, y)
    def abs(self, x): return self.op('ABSOLUTE', x)
    def exp(self, x): return self.op('EXPONENT', x)
    def sin(self, x): return self.op('SINE', x)
    def cos(self, x): return self.op('COSINE', x)
    def sqrt(self, x): return self.op('SQRT', x)
    def pow(self, x, y): return self.op('POWER', x, y)
    def clamp(self, x, lo=0., hi=1.): return self.min(self.max(x, lo), hi)
    def mix(self, a, b, t): return a + t*(b-a)

    def smooth(self, lo, hi, x):
        t = self.clamp((x-lo)/(hi-lo))
        return t*t*(3.-2.*t)

    def evaluate(self, *values):
        if len(values) != len(self.inputs):
            raise ValueError(self.name)
        work = list(values)
        def read(x): return work[x.index] if isinstance(x, _Value) else x
        for kind, args in self.steps:
            work.append(OPS[kind][1](*map(read, args)))
        return tuple(map(read, self.outputs.values()))

    def hlsl(self):
        if not self.outputs:
            raise ValueError('missing shader outputs')
        names = ['arg'+str(i) for i in range(len(self.names))]
        signature = ', '.join('float '+x for x in names)
        kind = 'float' + (str(len(self.outputs)) if len(self.outputs)>1 else '')
        lines = ['// '+', '.join(self.names)+' -> '+', '.join(self.outputs),
                 f'{kind} {self.name}({signature})', '{']
        def read(x): return names[x.index] if isinstance(x, _Value) else literal(x)
        for i, (operation, args) in enumerate(self.steps):
            symbol = OPS[operation][0]
            values = list(map(read, args))
            expr = (f' {symbol} '.join(values) if symbol in ('+', '-', '*', '/') else
                    symbol+'('+', '.join(values)+')')
            name = 'v'+str(i)
            lines.append(f'    float {name} = {expr};')
            names.append(name)
        result = ', '.join(map(read, self.outputs.values()))
        if kind != 'float':
            result = kind+'('+result+')'
        return '\n'.join(lines+['    return '+result+';', '}', ''])

    def blender(self):
        import bpy
        group = bpy.data.node_groups.get(self.name)
        if group:
            reject_osl(group)
            signatures = [(s.in_out, s.name) for s in group.interface.items_tree if s.item_type == 'SOCKET']
            if sorted(signatures) != sorted([('INPUT', s) for s in self.names]+[('OUTPUT', s) for s in self.outputs]):
                raise ValueError(f'incompatible sockets on {self.name}')
            group.nodes.clear()
        else:
            group = bpy.data.node_groups.new(self.name, 'ShaderNodeTree')
            for kind, names in [('INPUT', self.names), ('OUTPUT', self.outputs)]:
                for name in names:
                    group.interface.new_socket(name=name, in_out=kind, socket_type='NodeSocketFloat')
        inputs = group.nodes.new('NodeGroupInput')
        sockets = [inputs.outputs[n] for n in self.names]
        depths = [0]*len(self.names)
        rows = {}
        def assign(slot, value):
            if isinstance(value, _Value):
                group.links.new(sockets[value.index], slot)
            else:
                slot.default_value = float(value)
        for operation, args in self.steps:
            node = group.nodes.new('ShaderNodeMath')
            node.operation = operation
            depth = 1+max((depths[x.index] for x in args if isinstance(x, _Value)), default=0)
            node.location = (210*depth, -190*rows.get(depth, 0))
            rows[depth] = rows.get(depth, 0)+1
            for index, x in enumerate(args):
                assign(node.inputs[index], x)
            sockets.append(node.outputs[0])
            depths.append(depth)
        output = group.nodes.new('NodeGroupOutput')
        output.location = (210*(max(depths)+1), 0)
        for name, value in self.outputs.items():
            assign(output.inputs[name], value)
        reject_osl(group)
        return group


def verify_graphs(cases, shader_path, tolerance=2.e-5):
    from nell_shader_check import verify
    return verify(cases, shader_path, tolerance)

def native_scalar_graph(program):
    """Build editable Blender nodes from a checked, stateless shader program."""
    if (program.domain != 'shader' or program.states or
            any(t != 'float' for t in (*program.types.values(), *program.output_types.values()))):
        raise ValueError(f'{program.name} requires a scalar shader graph')
    g = Graph(program.name, program.inputs)
    slots = dict(zip(g.names, g.inputs, strict=True))

    def value(arg):
        return slots[arg] if isinstance(arg, str) else arg

    ops = {'add': 'ADD', 'sub': 'SUBTRACT', 'mul': 'MULTIPLY', 'div': 'DIVIDE',
           'min': 'MINIMUM', 'max': 'MAXIMUM'}
    for name in program.order:
        node = program.nodes[name]
        op, args = node['op'], [value(a) for a in node['args']]
        if op in ops:
            slots[name] = g.op(ops[op], *args)
        elif op == 'mix':
            slots[name] = g.mix(*args)
        elif op in ('sat', 'clamp'):
            slots[name] = g.clamp(*args)
        else:
            raise ValueError(f'No native scalar node for {program.name}.{name} ({op})')
    for label, port in program.outputs.items():
        g.output(label, value(port))
    return g
