"""Saint Orra graph authoring. Run with python3 -B OrraMetal/Graph/studio.py."""
import argparse
import fcntl
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import webbrowser

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from Graph import compile as code
from Graph.preview import Preview
from Resources import compile as assets


class Conflict(code.Invalid):
    pass


def revision(path):
    if not path.exists():
        return None
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Studio:
    def __init__(self, root=code.ROOT):
        self.root = root
        self.preview = Preview()

    def close(self):
        self.preview.close()

    def path(self, name):
        code.identifier(name)
        path = self.root / (name + ".json")
        code.require(not path.is_symlink(), "invalid graph")
        return path

    def load(self, name):
        path = self.path(name)
        code.require(path.is_file(), "unknown graph")
        source = path.read_bytes()
        data = code.parse(source.decode())
        code.require(data["name"] == name, "file name and graph name differ")
        return {"graph": data, "revision": hashlib.sha256(source).hexdigest()}

    def catalogue(self):
        graphs = []
        for path in sorted(self.root.glob("*.json")):
            try:
                item = self.load(path.stem)
                graph = code.Graph(item["graph"])
                graphs.append({"name": graph.name, "domain": graph.domain, "uuid": str(graph.uuid),
                               "nodes": len(graph.nodes), "revision": item["revision"]})
            except (ValueError, OSError, KeyError, TypeError) as error:
                graphs.append({"name": path.stem, "domain": "invalid", "issue": str(error)})
        return {"graphs": graphs, "domains": code.DOMAINS, "operators": code.OPS, "types": code.TYPES}

    def publish(self, graph, previous):
        path = self.path(graph.name)
        # Use the project build lock for changes to live inputs. Preview uses
        # its own private translation unit and never rewrites a build file.
        gate = self.root.parents[1] / "AliceSlop/Saved/UnrealJob.lock"
        gate.parent.mkdir(parents=True, exist_ok=True)
        with gate.open("a") as lock:
            fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
            if revision(path) != previous:
                raise Conflict("This graph changed on disk. Reload it or save a copy.")
            used = {graph.uuid.bytes: graph.name}
            if path.exists():
                existing = code.Graph(self.load(graph.name)["graph"])
                code.require(graph.uuid == existing.uuid,
                             "an existing graph must retain its UUID")
                code.require((graph.domain in code.GPU) == (existing.domain in code.GPU),
                             "save a copy to change the shader target")
            for other in self.root.glob("*.json"):
                if other != path:
                    peer = code.Graph(self.load(other.stem)["graph"])
                    code.require(peer.uuid != graph.uuid, "duplicate UUID in " + peer.name)
                    code.require(peer.name.casefold() != graph.name.casefold(), "conflicting graph name")
            for other in (self.root.parent / "Resources").glob("*.json"):
                assets.Collection(json.loads(other.read_text(), object_pairs_hook=assets.unique), used)
            generated = self.root / "Generated"
            code.require(not generated.is_symlink(), "invalid generated directory")
            generated.mkdir(exist_ok=True)
            changes = {generated / name: src for name, src in code.files_for(graph.data).items()}
            changes[path] = json.dumps(graph.data, indent=2, ensure_ascii=False, allow_nan=False) + "\n"
            for item in changes:
                code.require(not item.is_symlink() and (not item.exists() or item.is_file()),
                             "invalid graph destination")
            before = {p: p.read_text() if p.exists() else None for p in changes}
            written = []
            try:
                for item, text in changes.items():
                    if code.put(item, text):
                        written.append(item)
            except Exception:
                # Restore this save only. Do not touch any other graph.
                for item in reversed(written):
                    if before[item] is None:
                        item.unlink()
                    else:
                        code.put(item, before[item])
                raise
            return self.load(graph.name)

    def post(self, endpoint, payload):
        code.require(isinstance(payload, dict), "request object required")
        if endpoint == "/api/open":
            return self.load(payload.get("name"))
        graph = code.Graph(payload.get("graph"))
        if endpoint == "/api/code":
            return {"cpp": graph.native(),
                    "metal": graph.native(True) if graph.domain in code.GPU else None}
        code.require(endpoint in ("/api/trace", "/api/save"), "unknown command")
        trace = self.preview.trace(graph.data, payload.get("values", {}), payload.get("keys", []))
        if endpoint == "/api/trace":
            return trace
        if graph.domain in code.GPU:
            with tempfile.TemporaryDirectory(prefix="orra-shader-") as folder:
                src = Path(folder) / "Draft.metal"
                src.write_text(graph.native(True))
                result = subprocess.run(["xcrun", "-sdk", "macosx", "metal", "-Werror",
                                         "-fmodules-cache-path=" + folder + "/Cache",
                                         "-c", "Draft.metal", "-o", "Draft.air"],
                                        cwd=folder, capture_output=True, text=True, timeout=35)
                code.require(result.returncode == 0, "Metal compile failed\n" + result.stderr[:1200])
        return self.publish(graph, payload.get("revision"))


PAGES = {"/": ("index.html", "text/html"),
         "/studio.css": ("studio.css", "text/css"),
         "/studio.js": ("studio.js", "text/javascript"),
         "/mark.svg": ("mark.svg", "image/svg+xml")}


class Local(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def answer(self, data, kind="application/json", status=200):
        if not isinstance(data, bytes):
            data = json.dumps(data, separators=(",", ":"), allow_nan=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", kind + "; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; style-src 'self' 'unsafe-inline'; "
                         "frame-ancestors 'none'; object-src 'none'; base-uri 'none'")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def local(self):
        return self.headers.get("Host") == self.server.address

    def do_GET(self):
        if not self.local():
            return self.answer({"error": "local requests only"}, status=403)
        if self.path == "/api/catalogue":
            return self.answer(self.server.studio.catalogue())
        if self.path not in PAGES:
            return self.answer({"error": "unknown page"}, status=404)
        file, mime = PAGES[self.path]
        self.answer((code.ROOT / "editor" / file).read_bytes(), mime)

    def do_POST(self):
        if not (self.local() and self.headers.get("Origin") == "http://" + self.server.address
                and self.headers.get_content_type() == "application/json"):
            return self.answer({"error": "use the local editor"}, status=403)
        try:
            length = int(self.headers.get("Content-Length", -1))
            code.require(0 < length <= 1 << 20, "request size out of range")
            data = code.parse(self.rfile.read(length).decode())
            result = self.server.studio.post(self.path, data)
            self.answer(result)
        except Conflict as error:
            self.answer({"error": str(error)}, status=409)
        except (ValueError, TypeError, KeyError, OverflowError, RecursionError,
                OSError, subprocess.SubprocessError) as error:
            self.answer({"error": str(error)[:1600]}, status=422)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--no-open", action="store_true")
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), Local) as server:
        server.studio = Studio()
        server.address = "127.0.0.1:" + str(server.server_port)
        print("Saint Orra Graphs   http://" + server.address + "/", flush=True)
        print("Press Control-C here to close the editor.", flush=True)
        try:
            if not args.no_open:
                webbrowser.open("http://" + server.address + "/")
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            server.studio.close()


if __name__ == "__main__":
    main()
