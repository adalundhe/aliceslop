"""Validate a typed graph, sort dependencies and emit ordinary C++ and Metal.

Only values and connections occur in a graph. No fragments of host code, paths,
includes or function names supplied by a graph are emitted as operations.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import sys
import tempfile
import uuid

FAMILY = uuid.UUID('975993ee-f005-46fb-a4f0-60d1925e0bcb')

ROOT = Path(__file__).resolve().parent
DOMAINS = ("gameplay", "ai", "animation", "audio", "shader", "lighting", "vfx",
           "physics", "combat", "environment")
GPU = {"shader", "lighting", "vfx"}
TYPES = ("float", "float3", "uint", "bool")
OPS = {op: arity for arity, names in (
    (1, "sat abs neg sqrt exp log sin cos not x y z floor ceil round"),
    (2, "add sub mul div min max pow dot lt le gt ge eq ne and or"),
    (3, "mix clamp smoothstep select vec3"),
) for op in names.split()}
RESERVED = set("""alignas alignof and and_eq asm atomic_bool auto bitand bitor bool break case catch
char char8_t char16_t char32_t class compl concept const consteval constexpr constinit const_cast
continue co_await co_return co_yield decltype default delete do double dynamic_cast else enum
explicit export extern false float for friend goto if inline int long mutable namespace new noexcept
not not_eq nullptr operator or or_eq private protected public register reinterpret_cast requires return
short signed sizeof static static_assert static_cast struct switch template this thread_local throw
true try typedef typeid typename union unsigned using virtual void volatile wchar_t while xor xor_eq
constant device thread threadgroup kernel fragment vertex sampler metal packed_float3 half half2 half3
int2 int3 int4 uint2 uint3 uint4 uint float2 float3 float4 bool2 bool3 bool4 simd_float3
Inputs Outputs Trace Active State Transition graph orra evaluate inspect detail NAN INFINITY NULL YES NO EOF""".split())


class Invalid(ValueError):
    pass


def require(ok, message):
    if not ok:
        raise Invalid(message)


def identifier(name):
    require(isinstance(name, str) and re.fullmatch(r"[a-zA-Z][a-zA-Z0-9_]{0,62}", name)
            and "__" not in name and name not in RESERVED, f"invalid or reserved name {name!r}")
    return name


def unique(pairs):
    result = {}
    for k, v in pairs:
        require(k not in result, f"duplicate field {k}")
        result[k] = v
    return result


def parse(text):
    require(len(text) <= 1 << 20, "graph exceeds 1 MiB")
    return json.loads(text, object_pairs_hook=unique)


def number(v):
    require(type(v) in (int, float) and abs(v) <= 3.4028234663852886e38 and math.isfinite(v),
            f"expected finite float, got {v!r}")
    single = struct.unpack("f", struct.pack("f", v))[0]
    require(v == 0 or single != 0, "float underflow")
    s = format(single, ".9g")
    return (s if "." in s or "e" in s else s + ".0") + "f"


def literal(v):
    if type(v) == bool:
        return "bool", "true" if v else "false"
    if isinstance(v, dict):
        require(set(v) == {"uint"} and type(v["uint"]) == int and 0 <= v["uint"] < 2**32,
                f"invalid uint literal {v!r}")
        return "uint", str(v["uint"]) + "u"
    return "float", number(v)


def result_type(op, args, label):
    def check(cond, expected):
        require(cond, f"{label} ({op}) needs {expected}, got {', '.join(args)}")
    if op in ("and", "or", "not"):
        check(set(args) == {"bool"}, "booleans")
        return "bool"
    if op in ("lt", "le", "gt", "ge", "eq", "ne"):
        check(args[0] == args[1] and (args[0] in ("float", "uint") or
              (op in ("eq", "ne") and args[0] == "bool")), "matching scalars")
        return "bool"
    if op == "select":
        check(args[0] == "bool" and args[1] == args[2], "bool, T, T")
        return args[1]
    if op in ("dot", "x", "y", "z"):
        check(set(args) == {"float3"}, "vectors")
        return "float"
    if op == "vec3":
        check(set(args) == {"float"}, "three scalars")
        return "float3"
    if op in ("add", "sub", "mul", "min", "max", "clamp") and set(args) == {"uint"}:
        return "uint"
    check(set(args) <= {"float", "float3"}, "floats or float3")
    return "float3" if "float3" in args else "float"


class Graph:
    def __init__(self, data):
        require(isinstance(data, dict), "expected a graph object")
        required = {"name", "version", "domain", "inputs", "outputs", "nodes"}
        require(required <= data.keys() <= required | {"states", "about", "layout", "examples", "uuid"},
                "graph fields must include version, name, domain, inputs, nodes, outputs")
        require(type(data["version"]) == int and data["version"] == 1, "unsupported graph version")
        self.name = identifier(data["name"])
        require(self.name[0].isupper(), "graph name must begin with a capital")
        # An explicit ID lets a designer retain identity across a rename.
        # Original assets use a reproducible ID from their logical name.
        address = data.get("uuid", str(uuid.uuid5(FAMILY, self.name)))
        require(isinstance(address, str), "expected a graph UUID")
        try:
            self.uuid = uuid.UUID(address)
        except ValueError as error:
            raise Invalid("invalid graph UUID") from error
        require(address == str(self.uuid) and self.uuid.variant == uuid.RFC_4122, "invalid graph UUID")
        self.domain = data["domain"]
        require(self.domain in DOMAINS, f"unknown domain {self.domain!r}")
        self.inputs, nodes, self.outputs = data["inputs"], data["nodes"], data["outputs"]
        require(isinstance(self.inputs, dict) and len(self.inputs) <= 128 and
                isinstance(self.outputs, dict) and 1 <= len(self.outputs) <= 128 and
                isinstance(nodes, list) and len(nodes) <= 512, "invalid input, output or node list")
        self.types = {}
        for k, t in self.inputs.items():
            require(t in TYPES, f"unknown input type at {k}")
            self.types[identifier(k)] = t
        self.states = data.get("states", [])
        require(isinstance(self.states, list) and len(self.states) <= 64, "invalid state list")
        require(not self.states or self.domain not in GPU, "GPU graphs use explicit weights")
        self.state_ids = []
        for s in self.states:
            require(isinstance(s, dict) and {"id", "enter", "exit"} <= s.keys()
                    <= {"id", "enter", "exit", "initial", "xy"}, "invalid state")
            k = identifier(s["id"])
            require(k not in self.types, f"duplicate state {k}")
            for key in ("enter", "exit"):
                number(s[key])
                require(0 <= s[key] <= 60, f"{k} transition must be 0 to 60 seconds")
            require(type(s.get("initial", False)) == bool, f"{k} initial must be boolean")
            self.state_ids.append(k)
            self.types[k] = "float"
        self.nodes = {}
        for n in nodes:
            require(isinstance(n, dict) and {"id", "op", "args"} <= n.keys()
                    <= {"id", "op", "args", "xy", "note"}, "invalid node")
            k = identifier(n["id"])
            require(k not in self.nodes and k not in self.types, f"duplicate port {k}")
            op = n["op"]
            require(isinstance(op, str) and op in OPS, f"{k} unknown operator {op!r}")
            require(isinstance(n["args"], list) and len(n["args"]) == OPS[op],
                    f"{k} needs {OPS[op]} inputs")
            if "xy" in n:
                require(isinstance(n["xy"], list) and len(n["xy"]) == 2, f"{k} invalid position")
                for x in n["xy"]:
                    number(x)
            self.nodes[k] = n
        self.order = []
        self.depth = {}
        self.output_types = {identifier(k): self.resolve(v, []) for k, v in self.outputs.items()}
        unused = set(self.nodes) - set(self.order)
        require(not unused, "unconnected nodes " + ", ".join(sorted(unused)))
        self.data = data
        code = {k: v for k, v in data.items() if k not in ("layout", "examples", "about")}
        for group in ("nodes", "states"):
            if group in code:
                code[group] = [{k: v for k, v in node.items() if k not in ("xy", "note")}
                               for node in code[group]]
        self.digest = hashlib.sha256(json.dumps(code, ensure_ascii=True, allow_nan=False,
                                               separators=(",", ":")).encode()).hexdigest()

    def resolve(self, port, stack):
        if not isinstance(port, str):
            return literal(port)[0]
        if port in self.types:
            return self.types[port]
        require(port in self.nodes, f"missing source {port!r} for {stack[-1] if stack else 'output'}")
        require(port not in stack, "cycle " + " → ".join(stack + [port]))
        require(len(stack) < 128, f"dependency chain too long at {port}")
        node = self.nodes[port]
        args = [self.resolve(arg, stack + [port]) for arg in node["args"]]
        t = result_type(node["op"], args, port)
        if node["op"] in ("smoothstep", "clamp"):
            lower, upper = node["args"][:2] if node["op"] == "smoothstep" else node["args"][1:]
            if type(lower) in (float, int) and type(upper) in (float, int):
                require(lower < upper if node["op"] == "smoothstep" else lower <= upper,
                        f"{port} invalid range")
        if node["op"] == "div":
            require(node["args"][1] != 0, f"{port} zero divisor")
        self.types[port] = t
        self.depth[port] = 1 + max((self.depth.get(a, 0) if isinstance(a, str) else 0
                                    for a in node["args"]), default=0)
        self.order.append(port)
        return t

    def native(self, gpu=False):
        require(not gpu or self.domain in GPU, f"{self.name} has no shader target")
        types = {"float": "float", "float3": "float3" if gpu else "simd_float3",
                 "uint": "uint" if gpu else "uint32_t", "bool": "bool"}
        prefix = "metal::" if gpu else "std::"
        rows = [f"// Generated by Graph/compile.py from {self.name}.json  {self.digest}"]
        if gpu:
            rows += ["#include <metal_stdlib>", "using namespace metal;"]
        else:
            rows += ["#pragma once", "#include <cmath>", "#include <cstdint>", '#include "Graph/Program.hpp"']
            if "float3" in self.types.values():
                rows += ["#include <simd/simd.h>"]
            if self.states:
                rows += ['#include "Graph/Blend.hpp"']
        rows.append("namespace orra { namespace graph { namespace " + self.name + " {")
        if not gpu:
            descriptor = [f'"{self.name}"', f'"{self.domain}"', str(len(self.inputs)),
                          str(len(self.nodes)), str(len(self.outputs)), str(len(self.states))]
            key = ", ".join(f"0x{x:02x}" for x in self.uuid.bytes)
            rows += ["inline constexpr ::orra::Resource<::orra::graph::Program> resource{",
                     "    ::orra::Uuid{{" + key + "}},",
                     "    ::orra::graph::Program{" + ", ".join(descriptor) + "}};"]
        def fields(name, ports):
            rows.append("struct " + name + " {")
            for k, t in ports.items():
                rows.append(f"    {types[t]} {k};")
            rows.append("};")
        fields("Inputs", self.inputs)
        fields("Outputs", self.output_types)
        if not gpu:
            fields("Trace", {k: self.types[k] for k in self.order})
        if self.states:
            rows.append("enum class Event : uint8_t { " + ", ".join(self.state_ids) + " };")
            rows.append("struct State {")
            rows.append(f"    ::orra::graph::Blend<{len(self.states)}> levels{{{{{{")
            for s in self.states:
                flag = "true" if s.get("initial", False) else "false"
                rows.append("        {" + number(s["enter"]) + ", " + number(s["exit"]) + ", " + flag + "},")
            rows += ["    }}};", "    bool set(Event event, float weight) {return levels.set(uint8_t(event),weight);}",
                     "    bool advance(float dt) {return levels.advance(dt);}",
                     "    bool moving() const {return levels.moving();}", "};"]
        def ref(arg, lane=None):
            if not isinstance(arg, str):
                return literal(arg)[1]
            if arg in self.inputs:
                name = "source." + arg
            elif arg in self.state_ids:
                name = f"state.levels.weight({self.state_ids.index(arg)})"
            else:
                name = "v_" + arg
            if lane is not None and self.types[arg] == "float3":
                name += "." + lane
            return name

        def scalar(op, args, unsigned):
            signs = {"add": "+", "sub": "-", "mul": "*", "div": "/", "gt": ">", "lt": "<",
                     "le": "<=", "ge": ">=", "eq": "==", "ne": "!=", "and": "&&", "or": "||"}
            if op in signs:
                return f"({args[0]} {signs[op]} {args[1]})"
            if op in ("neg", "not"):
                return ("-" if op == "neg" else "!") + "(" + args[0] + ")"
            if op in ("min", "max", "clamp", "sat", "smoothstep"):
                def bound(f, a, b):
                    if unsigned:
                        return f"(({a}) {'<' if f == 'min' else '>'} ({b}) ? ({a}) : ({b}))"
                    return prefix + "f" + f + "(" + a + ", " + b + ")"
                def clamp(x, lo, hi):
                    return bound("min", bound("max", x, lo), hi)
                if op == "clamp":
                    return clamp(*args)
                if op == "sat":
                    return clamp(args[0], "0.0f", "1.0f")
                if op == "smoothstep":
                    l, h, x = args
                    return f"curve(({x} - ({l})) / ({h} - ({l})))"
                return bound(op, *args)
            if op == "mix":
                a, b, t = args
                return f"({a} + ({b} - ({a})) * ({t}))"
            if op == "select":
                return f"({args[0]} ? {args[1]} : {args[2]})"
            if op == "abs":
                op = "fabs"
            return prefix + op + "(" + ", ".join(args) + ")"

        def vector(parts):
            a, b = ("(", ")") if gpu else ("{", "}")
            return types["float3"] + a + ", ".join(parts) + b

        def lower(k):
            n = self.nodes[k]
            args, op = n["args"], n["op"]
            if op == "dot":
                return "(" + " + ".join(ref(args[0], c) + " * " + ref(args[1], c) for c in "xyz") + ")"
            if op in ("x", "y", "z"):
                return ref(args[0], op)
            if op == "vec3":
                return vector([ref(a) for a in args])
            if self.types[k] == "float3":
                return vector([scalar(op, [ref(a, c) for a in args], False) for c in "xyz"])
            return scalar(op, [ref(a) for a in args], self.types[k] == "uint")

        if any(n["op"] == "smoothstep" for n in self.nodes.values()):
            rows += ["inline float curve(float t) {",
                     f"    t = {prefix}fmin(1.0f, {prefix}fmax(0.0f, t));",
                     "    return t * t * (3.0f - 2.0f * t);", "}"]
        extra = ", const State& state" if self.states else ""
        names = ", state" if self.states else ""
        if gpu:
            rows.append("inline Outputs evaluate(Inputs source) {")
        else:
            rows.append("template<bool Inspect> inline Outputs compute(const Inputs& source" +
                        extra + ", Trace* trace) {")
            rows.append("    (void)trace;")
        rows.append("    (void)source;")
        if self.states:
            rows.append("    (void)state;")
        for k in self.order:
            rows.append(f"    const {types[self.types[k]]} v_{k} = {lower(k)};")
            if not gpu:
                rows.append(f"    if constexpr (Inspect) trace->{k} = v_{k};")
        rows += ["    return Outputs{" + ", ".join(ref(x) for x in self.outputs.values()) + "};", "}"]
        if not gpu:
            rows += ["inline Outputs evaluate(const Inputs& source" + extra + ") {",
                     "    return compute<false>(source" + names + ", nullptr);", "}",
                     "inline Outputs inspect(const Inputs& source" + extra + ", Trace& trace) {",
                     "    return compute<true>(source" + names + ", &trace);", "}"]
        rows += ["}}}"]
        return "\n".join(rows) + "\n"


def files_for(data):
    g = Graph(data)
    out = {g.name + ".hpp": g.native()}
    if g.domain in GPU:
        out[g.name + ".metal"] = g.native(True)
    return out


def put(path, value, check=False):
    require(not path.is_symlink(), f"redirected graph file {path}")
    if path.is_file() and path.read_text() == value:
        return False
    require(not check, f"stale generated graph {path}")
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False) as f:
        f.write(value)
        tmp = Path(f.name)
    os.replace(tmp, path)
    return True


def produce(names=(), check=False, root=ROOT, used=None):
    used = {} if used is None else used
    generated = root / "Generated"
    require(not generated.is_symlink(), "redirected graph directory")
    if not check:
        generated.mkdir(exist_ok=True)
    requested = set(map(identifier, names))
    sources = sorted(root.glob("*.json"))
    batch = {}
    for path in sources:
        require(path.is_file() and not path.is_symlink(), f"invalid graph file {path}")
        data = parse(path.read_text())
        try:
            graph = Graph(data)
            identity = graph.uuid.bytes
            require(identity not in used, f"duplicate graph UUID from {used.get(identity)}")
            used[identity] = "Graph." + graph.name
            if names and graph.name not in requested:
                continue
            requested.discard(graph.name)
            outputs = files_for(data)
            require(path.stem == data["name"], "file name and graph name differ")
        except Invalid as issue:
            raise Invalid(f"{path.name}  {issue}") from issue
        batch.update(outputs)
    require(not requested, f"missing graphs {requested}")
    # A failed graph never publishes half the batch. Refuse to compile stale
    # generated C++ after a graph is removed or its domain is changed.
    if not names:
        obsolete = [p.name for p in generated.glob("*") if p.suffix in (".hpp", ".metal")
                    and p.name not in batch]
        require(not obsolete, f"orphaned generated graph files {obsolete}")
    for name, source in batch.items():
        if put(generated / name, source, check):
            print("Compiled", name)
    return len(batch)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("graphs", nargs="*")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        produce(args.graphs, args.check)
    except (ValueError, TypeError, OverflowError, RecursionError, OSError) as problem:
        sys.exit("Node graph rejected  " + str(problem))

