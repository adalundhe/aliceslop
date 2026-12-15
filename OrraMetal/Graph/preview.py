"""Native graph inspection for Studio. Python supplies samples and reads columns.

The executable calls the generated inspect() and evaluate() functions. It has
no node walker. Values enter over stdin, and graphical edits never become
source fragments. Every run starts from the declared resting state.
"""
from collections import OrderedDict
import hashlib
import math
from pathlib import Path
import shutil
import subprocess
import tempfile
from threading import Lock

from .compile import Graph, Invalid, ROOT, number, require

ENGINE = ROOT.parent
SAMPLES = 121
HZ = 60


def scalar(t, value, label):
    if t == "bool":
        require(type(value) is bool, f"{label} needs a true or false value")
        return int(value)
    if t == "uint":
        require(type(value) is int and 0 <= value < 2**32, f"{label} needs an unsigned integer")
        return value
    number(value)
    return float(value)


def components(t, value, label):
    if t == "float3":
        require(isinstance(value, list) and len(value) == 3, f"{label} needs three numbers")
        return [scalar("float", x, label) for x in value]
    return [scalar(t, value, label)]


def samples(g, values, keys):
    require(isinstance(values, dict) and isinstance(keys, list) and len(keys) <= 4096,
            "expected input values and a list of keys")
    defaults = {"float": 0., "float3": [0., 0., 0.], "uint": 0, "bool": False}
    types = {**g.inputs, **dict.fromkeys(g.state_ids, "float")}
    current = {k: defaults[t] for k, t in g.inputs.items()}
    current.update({s["id"]: float(s.get("initial", False)) for s in g.states})
    require(values.keys() <= current.keys(), "unknown preview input")
    current.update(values)
    changes = {}
    for key in keys:
        require(isinstance(key, dict) and key.keys() == {"frame", "port", "value"} and
                type(key["frame"]) is int and 0 <= key["frame"] < SAMPLES and
                isinstance(key["port"], str) and key["port"] in current,
                "invalid event frame, input name or value")
        events = changes.setdefault(key["frame"], {})
        require(key["port"] not in events, "ambiguous input at the same frame")
        events[key["port"]] = key["value"]
    rows = []
    for frame in range(SAMPLES):
        current.update(changes.get(frame, {}))
        row = []
        for port, kind in types.items():
            value = components(kind, current[port], port)
            if port in g.state_ids:
                require(0 <= value[0] <= 1, f"{port} weight must be between zero and one")
            row += value
        rows.append(" ".join(map(str, row)))
    return "\n".join(rows) + "\n"


def columns(g):
    return [(k, t, "in." + k) for k, t in g.inputs.items()] + [
        (k, "float", f"state.levels.weight({i})") for i, k in enumerate(g.state_ids)
    ] + [(k, g.types[k], "trace." + k) for k in g.order] + [
        ("@" + k, t, "out." + k) for k, t in g.output_types.items()]


def runner(g):
    rows = ['#include "Draft.hpp"', '#include <iostream>', '#include <iomanip>',
            'int main() {', 'std::ios::sync_with_stdio(false);', 'std::cin.tie(nullptr);',
            f'using namespace orra::graph::{g.name};',
            'std::cout << std::setprecision(9);']
    state = ""
    if g.states:
        rows += ["State state;"]
        state = ",state"
    rows += [f"for(int sample=0;sample<{SAMPLES};++sample) {{", "Inputs in{};"]
    for k, t in g.inputs.items():
        if t == "float3":
            rows += [f"{{float x,y,z; if(!(std::cin>>x>>y>>z))return 1; in.{k}={{x,y,z}};}}"]
        else:
            rows += [f"if(!(std::cin>>in.{k})) return 1;"]
    if g.states:
        # The stateful blend is advanced by the same local quantum as play.
        rows += ["if(sample&&state.moving()) {state.advance(1.f/120); state.advance(1.f/120);}"]
        for k in g.state_ids:
            rows += [f"{{float v;if(!(std::cin>>v))return 1;state.set(Event::{k},v);}}"]
    rows += ["Trace trace{};", f"auto out=inspect(in{state},trace);",
             f"auto live=evaluate(in{state});"]
    for k, t in g.output_types.items():
        for lane in (".x", ".y", ".z") if t == "float3" else ("",):
            name = k + lane
            rows += [f"if(!(out.{name}==live.{name}||(std::isnan(double(out.{name}))&&"
                     f"std::isnan(double(live.{name})))))return 2;"]
    for _, t, value in columns(g):
        for lane in (".x", ".y", ".z") if t == "float3" else ("",):
            rows += [f"std::cout << {value}{lane} << ' ';"]
    rows += ["std::cout << '\\n';", "}", "return 0;", "}"]
    return "\n".join(rows) + "\n"


def parse_rows(g, text):
    fields = columns(g)
    rows = []
    for i, line in enumerate(text.splitlines()):
        data = iter(line.split())
        values = {}
        for name, kind, _ in fields:
            fields_read = [next(data, "") for _ in range(3 if kind == "float3" else 1)]
            require(all(fields_read), "short native reply")
            value = [float(x) for x in fields_read]
            require(all(map(math.isfinite, value)), f"{name} is not finite at frame {i}")
            values[name] = (value if kind == "float3" else bool(value[0]) if kind == "bool"
                            else int(value[0]) if kind == "uint" else value[0])
        require(not next(data, ""), "long native reply")
        rows.append(values)
    require(len(rows) == SAMPLES, "incomplete native preview")
    return rows


class Preview:
    def __init__(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="orra-graph-")
        self.cache = OrderedDict()
        self.lock = Lock()
        self.builds = 0

    def close(self):
        self.scratch.cleanup()

    def compiler(self, g):
        # Each driver lives in a private directory and is reused only while
        # its complete source (including shared templates) is unchanged.
        source, driver = g.native(), runner(g)
        key = hashlib.sha256((source + driver).encode())
        for p in (ROOT / "Blend.hpp", ROOT / "Program.hpp", ENGINE / "Resource.hpp",
                  ENGINE.parent / "AliceSlop/Source/AliceSlop/OrraResources/OrraResource.h"):
            key.update(p.read_bytes())
        key = key.hexdigest()
        if key in self.cache:
            self.cache.move_to_end(key)
            return self.cache[key]
        folder = Path(tempfile.mkdtemp(dir=self.scratch.name))
        program = folder / "preview"
        (folder / "Draft.hpp").write_text(source)
        (folder / "driver.cpp").write_text(driver)
        try:
            build = subprocess.run(["xcrun", "clang++", "-std=c++20", "-O1", "-Wall",
                                    "-Wextra", "-Werror", "-fno-fast-math", "-I", ENGINE,
                                    "-I", ENGINE.parent / "AliceSlop/Source/AliceSlop",
                                    "driver.cpp", "-o", "preview"], cwd=folder, capture_output=True,
                                   text=True, timeout=25)
            require(build.returncode == 0, "Native compile failed\n" + build.stderr[:1300])
        except Exception:
            shutil.rmtree(folder)
            raise
        self.cache[key] = program
        if len(self.cache) > 12:
            shutil.rmtree(self.cache.popitem(last=False)[1].parent)
        self.builds += 1
        return program

    def trace(self, data, values, keys):
        g = Graph(data)
        sample_input = samples(g, values, keys)
        with self.lock:
            before = self.builds
            program = self.compiler(g)
            result = subprocess.run([program], input=sample_input, timeout=5,
                                    text=True, capture_output=True)
            cached = self.builds == before
        if result.returncode == 2:
            raise Invalid("The live output differs from the instrumented graph")
        require(result.returncode == 0, "Native preview failed")
        return {"name": g.name, "uuid": str(g.uuid), "hash": g.digest,
                "types": {**g.types, **{"@" + k: t for k, t in g.output_types.items()}},
                "order": g.order, "rows": parse_rows(g, result.stdout),
                "hz": HZ, "cached": cached}
