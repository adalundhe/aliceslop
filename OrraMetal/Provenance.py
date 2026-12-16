"""Guard incremental makes and identify the built application before launch.

The local guard uses inode, size, mtime and ctime to detect edits and replaced
products, including outputs from a failed or partial build. It assumes ordinary
local files and serialized jobs. The portable record hashes content separately.
Runtime assets and film settings belong to the capture.
"""
import fcntl
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import stat
import subprocess
import sys
from tempfile import NamedTemporaryFile


OUT = Path("Saved/OrraMetal")
MAKE = Path("OrraMetal/Makefile")
GAME = OUT / "SaintOrra"
METAL = OUT / "Glass.metal"
LIBRARY = OUT / "Glass.metallib"
GUARD = OUT / "CompileInputs.json"
HEADER_SUFFIXES = {".h", ".hpp", ".inl", ".inc", ".metal", ".ush"}
SUFFIXES = HEADER_SUFFIXES | {".cpp", ".mm"}
INCLUDE_ROOTS = (Path("OrraMetal"), Path("OrraMetal/Compat"), Path("AliceSlop/Source/AliceSlop"),
                 Path("AliceSlop/Shaders/Private"))
TEST_ROOT = Path("OrraMetal/tests")
# These subtrees contain relative includes and generated dependency edges.
MODULES = tuple(Path("OrraMetal") / name for name in ("Generated", "Lighting", "Environment", "Visibility", "Physics", "Combat", "Graph", "Resources"))


MODULES += (Path("AliceSlop/Source/AliceSlop/OrraResources"),)


class InvalidBuild(Exception):
    pass


def require(ok, message):
    if not ok:
        raise InvalidBuild(message)


def source(name):
    path = Path(name)
    require(path.parts[:1] in (("OrraMetal",), ("AliceSlop",)) and ".." not in path.parts
            and path.suffix in SUFFIXES,
            "unexpected dependency outside the project source set")
    return path


def stamp(path):
    require(path.resolve() == path.absolute(), "unexpected redirected build input")
    require(path.is_file(), f"missing {path}")
    info = path.stat()
    require(info.st_size > 0, f"empty {path}")
    return [info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns]


def dependencies(obj, data):
    # clang -MMD -MP emits a continued rule followed by phony headers.
    dep = obj.with_suffix(".d")
    lines = data.decode().replace("\\\n", " ").splitlines()
    target, _, files = lines[0].partition(":")
    names = shlex.split(files)
    name = obj.stem
    if name.startswith("tests-"):
        # Resolve only the exact source matching this test. The Makefile
        # chooses a language. A stale object must never claim the other.
        choices = [TEST_ROOT / (name[6:] + suffix) for suffix in (".cpp", ".mm")]
        present = [candidate for candidate in choices if candidate.is_file()]
        require(len(present) == 1, f"missing or ambiguous test source in {dep}")
        unit = present[0]
        # Clang retains the literal ../ in the test suite's includes.
        inputs = [source(word.replace("OrraMetal/tests/../", "OrraMetal/", 1)
                         if word.startswith("OrraMetal/tests/../") else word) for word in names]
    else:
        unit = Path("OrraMetal") / (name + (".mm" if name == "Runtime" else ".cpp"))
        inputs = [source(word) for word in names]
    require(target == str(obj) and inputs and inputs[0] == unit, f"wrong target or unit in {dep}")
    phony = shlex.split(" ".join(lines[1:]))
    require(set(phony) == {word + ":" for word in names[1:]}, f"incomplete header list in {dep}")
    return inputs


def recipes(data):
    # Recognize just this Makefile's link and Metal recipes.
    rules = data.decode().replace("\\\n", " ")

    def field(pattern):
        matches = re.findall("^" + pattern + "$", rules, re.MULTILINE)
        require(len(matches) == 1, "unsupported OrraMetal/Makefile rule")
        return matches[0]

    field(r"OUT := Saved/OrraMetal")
    field(r"\$\(OUT\)/SaintOrra: \$\(OBJECTS\)")
    objects = field(r"OBJECTS := \$\(addprefix \$\(OUT\)/,([^)]+)\)").split()
    optics = field(r"OPTICS := (\S+)")
    parts = field(r"\$\(OUT\)/Glass\.metallib: (.+)").replace("$(OPTICS)", optics)
    expression = "$(wildcard OrraMetal/Graph/Generated/*.metal)"
    if expression in parts:
        compiled = sorted(map(str, Path("OrraMetal/Graph/Generated").glob("*.metal")))
        parts = parts.replace(expression, " ".join(compiled))
    metal = [source(name) for name in shlex.split(parts)]
    require(objects and len(objects) == len(set(objects)) and Path("OrraMetal/Glass.metal") in metal,
            "incomplete Makefile inputs")
    require(all(re.fullmatch(r"\w+\.o", name) for name in objects), "unsupported object name")
    return [OUT / name for name in objects], metal


def key(value):
    return sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def toolchain():
    # Keep absolute machine paths out of the published record.
    names = ("PATH", "SDKROOT", "DEVELOPER_DIR", "TOOLCHAINS", "MACOSX_DEPLOYMENT_TARGET",
             "CPATH", "CPLUS_INCLUDE_PATH", "OBJCPLUS_INCLUDE_PATH", "LIBRARY_PATH")
    tools = {name: os.getenv(name) for name in names}
    for name in ("clang++", "metal", "ld"):
        path = subprocess.check_output(["xcrun", "--sdk", "macosx", "--find", name], text=True).strip()
        info = Path(path).stat()
        tools[name] = [path, info.st_size, info.st_mtime_ns]
    tools["sdk"] = subprocess.check_output(["xcrun", "--sdk", "macosx", "--show-sdk-build-version"], text=True)
    return key(tools)


def project_paths(tests):
    paths = {p for root in INCLUDE_ROOTS for p in root.glob("*") if p.suffix.lower() in SUFFIXES}
    paths.update(p for root in MODULES for p in root.rglob("*") if p.suffix.lower() in SUFFIXES)
    if tests:
        paths.update(p for p in TEST_ROOT.glob("*") if p.suffix.lower() in HEADER_SUFFIXES)
    return paths


def header_names(paths):
    # A .d file lists the include that won the previous search. Adding a
    # nearer header can change that result without touching any listed file.
    return {p for p in paths if p.suffix.lower() in HEADER_SUFFIXES
            and (p.parent in INCLUDE_ROOTS or p.parent == TEST_ROOT
                 or any(root in p.parents for root in MODULES))}


def content_paths():
    paths = set()
    for root in (Path("OrraMetal/Graph"), Path("OrraMetal/Resources")):
        if root.exists():
            paths.add(root / "compile.py")
            paths.update(root.glob("*.json"))
            paths.update((root / "Generated").glob("*.orr"))
    return paths


def prepare_assets(check):
    # The isolated provenance unit fixtures have no asset targets.
    if not content_paths():
        return
    from Graph import compile as graphs
    from Resources import compile as resources
    try:
        used = {}
        graphs.produce(check=check, used=used)
        resources.produce(check=check, used=used)
    except (ValueError, TypeError, OverflowError, RecursionError) as error:
        raise InvalidBuild(f"invalid compiled content, {error}") from error


def inventory(metal, tests=()):
    paths = {MAKE, Path("OrraMetal/build.sh"), Path(__file__), *metal, *tests, *project_paths(tests), *content_paths()}
    return {p: stamp(p) for p in paths}


def products(config, objects, metal, sources, tests=(), watched=None):
    result = {}

    def existing(path):
        return stamp(path) if path.exists() else None

    def track(path, inputs):
        result[str(path)] = [existing(path), key([config, inputs])]

    def inputs(paths):
        if watched is not None:
            watched.update(paths)
        return {str(p): sources.get(p) for p in paths}

    track(LIBRARY, [existing(METAL), inputs(metal)])
    track(GAME, [existing(obj) for obj in objects])
    headers = header_names(sources)
    application = key(sorted(str(p) for p in headers if p.parent != TEST_ROOT))
    suite = key(sorted(map(str, headers))) if tests else None
    units = list(objects)
    for path in tests:
        require(re.fullmatch(r"\w+", path.stem), "unsupported test target")
        obj = OUT / ("tests-" + path.stem + ".o")
        units.append(obj)
        track(OUT / path.stem, existing(obj))
    for obj in units:
        dep = obj.with_suffix(".d")
        if not dep.exists():
            result[str(obj)] = [existing(obj), None]
            continue
        require(dep.stat().st_size <= 1 << 20, f"dependency budget exceeded at {dep}")
        files = dependencies(obj, dep.read_bytes())
        search = suite if files[0].parent == TEST_ROOT else application
        track(obj, [stamp(dep), inputs(files), search])
        if any(p not in sources for p in files):
            result[str(obj)][1] = None
    return result


def previous():
    if not GUARD.exists():
        return {}
    require(stamp(GUARD)[1] <= 1 << 20, "compile record exceeds budget")
    values = json.loads(GUARD.read_bytes())
    require(isinstance(values, dict), "invalid compile record")
    return values


def force_rules(before, known):
    # Keep the phony prerequisite out of the link and sed commands ($^).
    rules = [".PHONY: orra_recompile"]
    for name, entry in before.items():
        if entry[0] and (not entry[1] or known.get(name) != entry):
            rules.append(name + ": orra_recompile" if name.endswith(".o") else ".PHONY: " + name)
    return "\n".join(rules) + "\n"


def build(args):
    require(all(re.fullmatch(r"-B|all|check|style|analyze|Saved/OrraMetal/[\w.-]+", a) for a in args),
            "expected build targets or -B, set build flags in OrraMetal/Makefile")
    require(not any(os.getenv(k) for k in ("MAKEFLAGS", "MFLAGS", "GNUMAKEFLAGS", "MAKEFILES")),
            "clear inherited make overrides before building")
    prepare_assets(False)
    rules = MAKE.read_bytes()
    objects, metal = recipes(rules)
    config = key([toolchain(), sha256(rules).hexdigest()])
    tests = [p for pattern in ("*.cpp", "*.mm") for p in TEST_ROOT.glob(pattern)
             if "check" in args or str(OUT / p.stem) in args or str(OUT / ("tests-" + p.stem + ".o")) in args]
    sources = inventory(metal, tests)
    known = previous()
    before = products(config, objects, metal, sources, tests)
    job = subprocess.run(["make", "-s", "-f", str(MAKE), "-f", "-", *args],
                         input=force_rules(before, known), text=True)
    if job.returncode:
        sys.exit(job.returncode)
    watched = {MAKE, Path("OrraMetal/build.sh"), Path(__file__), *content_paths()}
    require(content_paths() == {p for p in sources if p.suffix in (".json", ".orr") or p.name == "compile.py"},
            "asset inventory changed during build, retry")
    after = products(config, objects, metal, sources, tests, watched)
    require(MAKE.read_bytes() == rules, "Makefile changed during build, retry")
    require(header_names(project_paths(tests)) == header_names(sources),
            "project header names changed during build, retry")
    for path in watched:
        if path in sources:
            require(stamp(path) == sources[path], f"compile input {path} changed during build, retry")
    # A partial make must never certify untouched objects from another
    # configuration. An interruption leaves the old guard in place.
    verified = known.copy()
    for name, entry in after.items():
        if entry[0] and (entry[0] != before[name][0] or known.get(name) == entry):
            require(entry[1], f"missing or untracked dependency for {name}")
            verified[name] = entry
    with NamedTemporaryFile(dir=OUT, delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(json.dumps(verified, sort_keys=True).encode())
            stream.flush()
            temp.replace(GUARD)
        finally:
            temp.unlink(missing_ok=True)


def checked_snapshot():
    data = snapshot()
    rules = MAKE.read_bytes()
    objects, metal = recipes(rules)
    config = key([toolchain(), sha256(rules).hexdigest()])
    known = previous()
    for name, entry in products(config, objects, metal, inventory(metal)).items():
        require(entry[0] and entry[1] and known.get(name) == entry, f"unverified {name}, run OrraMetal/build.sh")
    data.update(version=2, compile_sha256=config)
    return data


def snapshot():
    # Read each unique input once. Recheck metadata after hashing so an
    # editor save during launch cannot silently mix two revisions.
    stamps, content = {}, {}
    remaining = 64 << 20

    def read(path):
        nonlocal remaining
        if path not in content:
            stamps[path] = stamp(path)
            size = stamps[path][1]
            require(size <= min(remaining, 16 << 20), f"input budget exceeded at {path}")
            with path.open("rb") as stream:
                data = stream.read(size + 1)
            require(len(data) == size, f"changed during read {path}")
            remaining -= size
            content[path] = data
        return content[path]

    def current(output, inputs):
        for path in inputs:
            require(stamps[output][2] >= stamps[path][2], f"stale {output} after {path}")

    prepared = content_paths()
    for path in prepared:
        read(path)
    prepare_assets(True)
    require(prepared == content_paths(), "asset inventory changed during fingerprint")
    objects, metal = recipes(read(MAKE))
    read(Path("Play Saint Orra Metal.command"))
    read(Path("OrraMetal/build.sh"))
    read(GAME)
    require(GAME.stat().st_mode & stat.S_IXUSR, "SaintOrra is not executable")
    units = {}
    for obj in objects:
        dep = obj.with_suffix(".d")
        stamps[obj] = stamp(obj)
        inputs = dependencies(obj, read(dep))
        units[str(inputs[0])] = sorted(str(p) for p in inputs[1:])
        for path in inputs:
            read(path)
        current(obj, inputs)
        current(dep, inputs)
        current(GAME, [obj])

    # build.sh concatenates these headers, generated .ush functions and
    # Metal in prerequisite order using sed '/^#pragma once/d'.
    expected = b"".join(line for path in metal for line in read(path).splitlines(True)
                        if not line.startswith(b"#pragma once"))
    require(expected == read(METAL), "assembled Glass.metal differs from its inputs")
    read(LIBRARY)
    current(METAL, metal)
    current(LIBRARY, [METAL])
    hashes = {str(p): sha256(data).hexdigest() for p, data in content.items() if p.suffix != ".d"}
    for path, before in stamps.items():
        require(stamp(path) == before, f"changed during fingerprint {path}")
    return {"version": 1, "sha256": hashes, "units": units, "metal": list(map(str, metal))}


def record(digest, data):
    folder = OUT / "Builds"
    require(folder.resolve() == folder.absolute(), "unexpected redirected Builds directory")
    folder.mkdir(exist_ok=True)
    target = folder / (digest + ".json")
    if target.exists():
        require(not target.is_symlink() and target.stat().st_size == len(data)
                and target.read_bytes() == data, "existing build record differs from its digest")
        return
    with NamedTemporaryFile(dir=folder, delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            temp.replace(target)
        finally:
            temp.unlink(missing_ok=True)


if __name__ == "__main__":
    try:
        if sys.argv[1:2] == ["--build"]:
            with (OUT / "Compile.lock").open("a") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                build(sys.argv[2:])
            sys.exit(0)
        args = sys.argv[1:]
        require(args in ([], ["--record"], ["--id"], ["--record", "--id"]),
                "expected python3 OrraMetal/Provenance.py [--record] [--id]")
        state = checked_snapshot() if "--id" in args or GUARD.exists() else snapshot()
        data = (json.dumps(state, sort_keys=True, indent=2) + "\n").encode()
        digest = sha256(data).hexdigest()
        if "--record" in args:
            record(digest, data)
        if "--id" in args:
            print(digest)
        else:
            print("Saint Orra build sha256", digest, file=sys.stderr)
    except BlockingIOError:
        sys.exit("Saint Orra build rejected — another build holds Compile.lock")
    except InvalidBuild as error:
        sys.exit(f"Saint Orra build rejected — {error}")
    except (OSError, ValueError, RuntimeError, IndexError, subprocess.CalledProcessError):
        sys.exit("Saint Orra build rejected — unreadable input, malformed dependency or record failure")
