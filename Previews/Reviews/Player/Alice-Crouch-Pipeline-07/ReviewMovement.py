"""Choose a scripted movement in the installed game and run it in the regular live player."""
import argparse
from hashlib import sha256
import importlib.util
import json
import os
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
GAME = HERE / "Game"


def digest(f):
    h = sha256()
    with f.open("rb") as src:
        for part in iter(lambda: src.read(1 << 20), b""):
            h.update(part)
    return h.hexdigest()


def sources():
    release = GAME / "Release.json"
    pin, path = (HERE / "Release.sha256").read_text().split()
    if (not re.fullmatch(r"[0-9a-f]{64}", pin) or path != "Game/Release.json"
            or digest(release) != pin):
        raise ValueError("Unexpected release. Keep the entire review folder together.")
    inventory = GAME / "Content.tsv"
    manifest = json.loads(release.read_bytes())
    if digest(inventory) != manifest["build_artifacts"]["Content.tsv"]:
        raise ValueError("Unexpected installed content")
    files = {}
    for line in inventory.read_text().splitlines():
        key, size, name = line.split("\t")
        if name in files:
            raise ValueError("Duplicate entry in the release")
        files[name] = (key, int(size))
    for where, original in (
            ("Play.command", "OrraMetal/Game/Build/Play.command"),
            ("Tools/serial-unreal.py", "Tools/serial-unreal.py"),
            ("Saved/OrraMetal/SaintOrra", "Saved/OrraMetal/SaintOrra"),
            ("OrraMetal/tests/Movie.py", "OrraMetal/tests/Movie.py")):
        target = GAME / where
        if (target.resolve() != target or not target.is_file()
                or (digest(target),target.stat().st_size) != files[original]):
            raise ValueError("Invalid installed file " + where)
    # Read the same route names and durations as the movie verifier.
    spec = importlib.util.spec_from_file_location("review_routes", GAME / "OrraMetal/tests/Movie.py")
    if spec is None or spec.loader is None: raise ValueError("Missing installed route table")
    movie = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(movie)
    routes = movie.PLAYER_SECONDS
    if not routes or any(not re.fullmatch("[a-z-]+", k) or type(v) is not int or v <= 0 for k, v in routes.items()):
        raise ValueError("Bad game route inventory")
    return routes


def menu(routes):
    def group(k):
        if k == "crouch-pace": return 0
        if k.startswith(("crouch", "sneak-")): return 1
        if k.startswith(("stride-", "burst-", "standing-pace", "turns", "analog")): return 2
        if k.startswith(("jump-", "vault", "climb", "descend","hang","pull-up","lower")): return 3
        if k.startswith(("dodge-","step-","backstep","footwork","roll","lateral","retreat")): return 4
        if k.startswith(("applause-","guards","return","stow","phrasing")): return 5
        return 6
    headings = ["Crouch review", "Crouched travel", "Upright travel", "Jump and traverse",
                "Evasion", "Equipment and encounters", "Street routes"]
    ordered = sorted(routes, key=group)
    print("Saint Orra   /   Nell   /   Live movement")
    print("The times below are in game seconds. Each route ends automatically.")
    for i, heading in enumerate(headings):
        cells = [f"{n:2}. {key:<22} {routes[key]:2}s" for n, key in enumerate(ordered, 1) if group(key) == i]
        if cells:
            print("\n" + heading)
            for start in range(0,len(cells),2): print("   ".join(cells[start:start+2]))
    return ordered


def live(route):
    args = ["bash", str(GAME / "Play.command"), "--live-player", route]
    if route == "crouch-pace": args.extend(["--yaw","1.57079632679","--zoom",".97","--ev",".17"])
    args.extend(["--rays","software","--width","1920"])
    return args


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("route",nargs="?")
    parser.add_argument("--list", action="store_true")
    opt=parser.parse_args()
    routes=sources()
    key=opt.route
    if opt.list or key is None:
        ordered=menu(routes)
        if opt.list: return
        choice=input("\nType a number or route name. Return plays the crouch. Q exits.\n> ").strip()
        if choice.lower()=="q": return
        if choice.isdigit() and 1<=int(choice)<=len(ordered):
            key=ordered[int(choice)-1]
        else:
            key=choice or "crouch-pace"
    if key not in routes: parser.error("Unknown route. Use --list for the installed choices.")
    # Take the project lock at launch, never while someone is reading the menu.
    print(f"Starting {key} ({routes[key]} s). Waiting for any current project build to finish.",flush=True)
    os.chdir(HERE)
    os.execv("/bin/bash",live(key))


if __name__=="__main__":
    try:
        main()
    except (ValueError, RuntimeError, KeyError, OSError) as error:
        sys.exit("Cannot launch this release. " + str(error))
    except (EOFError,KeyboardInterrupt):
        sys.exit(0)
