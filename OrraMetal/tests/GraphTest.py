"""CPU checks for native graphs, isolated preview, resources and publication."""
import copy
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from Graph import compile as graphs
from Graph.studio import Conflict, Studio
from Resources import compile as assets


def read(name):
    return graphs.parse((ROOT / "Graph" / (name + ".json")).read_text())


def sample():
    return {"version": 1, "name": "Duet", "domain": "animation",
            "inputs": {"load": "float", "tone": "float3", "pressed": "bool", "total": "uint"},
            "states": [{"id": "raiseArm", "enter": .2, "exit": .30},
                       {"id": "incline", "enter": .1, "exit": .5}],
            "nodes": [{"id": "muscle", "op": "mul", "args": ["raiseArm", "load"]},
                      {"id": "spectrum", "op": "mul", "args": ["tone", "incline"]},
                      {"id": "support", "op": "mul", "args": ["incline", "muscle"]},
                      {"id": "hinge", "op": "select", "args": ["pressed", "support", "muscle"]},
                      {"id": "count", "op": "add", "args": ["total", {"uint": 2}]}],
            "outputs": {"strength": "hinge", "colour": "spectrum", "sum": "count"}}


def reject(fn, hint):
    try:
        fn()
    except (ValueError, TypeError) as error:
        if hint.lower() not in str(error).lower():
            raise AssertionError(f"{hint} expected, got {error}") from error
    else:
        raise AssertionError("accepted " + hint)


class Native(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.TemporaryDirectory(prefix="graph-test-")
        self.root = Path(self.d.name) / "Engine/Graph"
        self.root.mkdir(parents=True)
        self.api = Studio(self.root)

    def tearDown(self):
        self.api.close()
        self.d.cleanup()

    def test_dependencies(self):
        d = sample()
        d["nodes"].reverse()
        g = graphs.Graph(d)
        self.assertLess(g.order.index("muscle"), g.order.index("support"))
        self.assertLess(g.order.index("support"), g.order.index("hinge"))
        d["nodes"][-1]["args"][0] = "hinge"
        reject(lambda: graphs.Graph(d), "cycle")
        d["nodes"][-1]["args"][0] = "missing"
        reject(lambda: graphs.Graph(d), "missing source")
        d["nodes"][-1]["args"][0] = "pressed"
        reject(lambda: graphs.Graph(d), "needs floats")
        d = sample()
        d["nodes"].append({"id": "detached", "op": "abs", "args": ["load"]})
        reject(lambda: graphs.Graph(d), "unconnected")
        d["nodes"][-1]["args"].pop()
        reject(lambda: graphs.Graph(d), "needs 1")
        d["nodes"][-1]["id"] = "float"
        reject(lambda: graphs.Graph(d), "reserved")
        d = sample()
        d["states"][0]["enter"] = -1
        reject(lambda: graphs.Graph(d), "transition")
        d["domain"] = "shader"
        reject(lambda: graphs.Graph(d), "explicit weights")
        reject(lambda: graphs.parse('{"field":1,"field":0}'), "duplicate")
        reject(lambda: graphs.number(1.e-100), "underflow")
        reject(lambda: graphs.number(float("inf")), "finite")
        d = sample()
        d["uuid"] = "00000000-0000-0000-0000-000000000000"
        reject(lambda: graphs.Graph(d), "UUID")

    def test_native_state_and_types(self):
        d = sample()
        values = {"raiseArm": 1, "load": .75, "tone": [.5, .125, .875],
                  "total": 2**32-1, "pressed": True}
        keys = [{"frame": 6, "port": "incline", "value": 1},
                {"frame": 30, "port": "raiseArm", "value": 0},
                {"frame": 35, "port": "raiseArm", "value": 1}]
        trace = self.api.preview.trace(d, values, keys)
        self.assertFalse(trace["cached"])
        r = trace["rows"]
        self.assertEqual(len(r), 121)
        self.assertEqual(r[0]["@sum"], 1)
        self.assertEqual(r[6]["@strength"], 0)
        self.assertAlmostEqual(r[6]["raiseArm"], .5, places=5)
        self.assertAlmostEqual(r[15]["@strength"], .75)
        self.assertEqual(r[15]["@colour"], [.5, .125, .875])
        self.assertGreater(r[35]["raiseArm"], .5)
        self.assertLess(r[35]["raiseArm"], 1)
        self.assertGreater(r[37]["raiseArm"], r[35]["raiseArm"])
        self.assertEqual(self.api.preview.trace(d, values, keys)["rows"], r)
        d["nodes"][0]["xy"] = [-2, 6]
        d["nodes"][0]["note"] = "Presentation only"
        self.assertTrue(self.api.preview.trace(d, {}, [])["cached"])
        self.assertEqual(self.api.preview.builds, 1)
        reject(lambda: self.api.preview.trace(d, {"load": True}, []), "finite")
        reject(lambda: self.api.preview.trace(d, {"raiseArm": -1}, []), "weight")
        reject(lambda: self.api.preview.trace(d, {"tone": [1]}, []), "three")
        reject(lambda: self.api.preview.trace(d, {}, keys+keys), "ambiguous")
        reject(lambda: self.api.preview.trace(d, {"total": -1}, []), "unsigned")
        reject(lambda: self.api.preview.trace(d, {"extra": 0}, []), "unknown")

    def test_save_and_conflict(self):
        d = sample()
        result = self.api.post("/api/save", {"graph": d})
        self.assertEqual(self.api.load("Duet"), result)
        self.assertEqual(len(self.api.catalogue()["graphs"]), 1)
        self.assertEqual(graphs.produce(root=self.root, check=True), 1)
        old = self.api.load("Duet")
        d["nodes"][0]["args"][1] = .64
        new = self.api.post("/api/save", {"graph": d, "revision": result["revision"]})
        self.assertNotEqual(result["revision"], new["revision"])
        with self.assertRaises(Conflict):
            self.api.post("/api/save", old)
        self.assertEqual(self.api.load("Duet"), new)
        dup = copy.deepcopy(d)
        dup.update(name="Duplicate", uuid=str(graphs.Graph(d).uuid))
        reject(lambda: self.api.publish(graphs.Graph(dup), None), "duplicate UUID")
        self.assertFalse(self.api.path("Duplicate").exists())
        generated = self.root / "Generated/Duet.hpp"
        generated.write_text("damaged")
        reject(lambda: graphs.produce(root=self.root, check=True), "stale")
        (self.root / "Generated/Retired.hpp").write_text("unused")
        reject(lambda: graphs.produce(root=self.root), "orphaned")
        self.assertEqual(generated.read_text(), "damaged")
        reject(lambda: self.api.path("/tmp/bad"), "invalid")
        shader = self.api.post("/api/code", {"graph": read("DirectSky")})
        self.assertIn("metal_stdlib", shader["metal"])
        self.assertIn("inspect(", shader["cpp"])
        self.assertNotIn("Trace", shader["metal"])

    def test_working_assets(self):
        seen = {}
        for src in sorted((ROOT / "Graph").glob("*.json")):
            data = read(src.stem)
            graph = graphs.Graph(data)
            self.assertNotIn(graph.uuid.bytes, seen)
            seen[graph.uuid.bytes] = src.stem
            for case in data.get("examples", []):
                trace = self.api.preview.trace(data, case["values"], case["keys"])
                self.assertEqual(len(trace["rows"]), 121)
                if src.stem == "EffortExpression":
                    self.assertGreater(trace["rows"][28]["resist"], .9)
                    self.assertGreater(trace["rows"][28]["carry"], .8)
                    self.assertEqual(trace["rows"][120]["carry"], 0)
        for f in (ROOT / "Resources").glob("*.json"):
            assets.Collection(json.loads(f.read_text()), seen)

    def test_packed_resources(self):
        fixture = self.root.parent / "Resources"
        common = self.root.parent / "Common"
        fixture.mkdir()
        src = ROOT / "Resources/Follow.json"
        shutil.copy(src, fixture)
        d = json.loads(src.read_text())
        used = {}
        original = assets.Collection(d, used)
        self.assertEqual(original.binary[:4], b"ORR1")
        reject(lambda: assets.Collection(d, used), "UUID")
        rx = d["resources"][0]["values"]
        rx["eyeOffsetCm"] = [0, 1]
        with self.assertRaises(ValueError):
            assets.Collection(d, {})
        rx["eyeOffsetCm"] = [0, 1, 2]
        rx["ascent"] = float("nan")
        with self.assertRaises(ValueError):
            assets.Collection(d, {})
        assets.produce(root=fixture, common=common)
        blob = fixture / "Generated/Follow.orr"
        self.assertEqual(blob.read_bytes(), original.binary)
        blob.write_bytes(original.binary[:-1])
        reject(lambda: assets.produce(root=fixture, common=common, check=True), "stale")
        original.binary = original.binary[:-1]
        reject(original.native, "broken")


if __name__ == "__main__":
    unittest.main()
