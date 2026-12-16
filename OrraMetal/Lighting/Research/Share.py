"""Local shared research log for Saint Orra. No service, agent session or network required."""
from argparse import ArgumentParser
from datetime import datetime, timezone
from hashlib import sha256
from html import escape
from pathlib import Path
from urllib.parse import quote
import fcntl
import json
import os
import re
import sys
import tempfile

PROJECT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(PROJECT / "OrraMetal/tests"))
import Movie

BOARD = PROJECT / "Saved/OrraMetal/Exchange"
INDEX = PROJECT / "Previews/Reviews/Lighting/Exchange.html"
ID = r"[a-zA-Z0-9][a-zA-Z0-9_-]{0,62}"


def identifier(text):
    if not re.fullmatch(ID, text):
        raise ValueError("use a short name with letters, numbers, dashes or underscores")
    return text


def path(name):
    return BOARD / (identifier(name) + ".json")


def read(name):
    entry = path(name)
    if entry.is_symlink() or entry.stat().st_size > 65536:
        raise ValueError("invalid exchange entry")
    data = json.loads(entry.read_text(), object_pairs_hook=Movie.unique_fields)
    if data["id"] != name:
        raise ValueError("entry and filename disagree")
    return data


def post(data):
    # Publish the complete entry at once. Two clients can contribute during
    # a capture without replacing one another's notes or editing one index.
    BOARD.mkdir(parents=True, exist_ok=True)
    identifier(data["author"])
    if not data["text"].strip():
        raise ValueError("entry text required")
    if data.get("reply"):
        read(data["reply"])
    name = path(data["id"])
    body = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    if len(body.encode()) > 65536:
        raise ValueError("entry too long")
    with tempfile.NamedTemporaryFile(dir=BOARD, mode="w", encoding="utf-8") as tmp:
        tmp.write(body)
        tmp.flush()
        try:
            os.link(tmp.name, name)
        except FileExistsError:
            raise ValueError(f"{name.stem} already exists. Use another name and --reply {name.stem}.")
    print(name)


def digest(source):
    h = sha256()
    with source.open("rb") as file:
        for block in iter(lambda: file.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def one(pattern, source):
    hits = set(re.findall("^" + pattern, source, flags=re.MULTILINE))
    if len(hits) != 1:
        raise ValueError("missing or conflicting log field " + pattern[:30])
    return hits.pop()


def measured(movie, log, receipts):
    # Check identity against the already verified native output. Do not
    # transcode it or claim that validating the seal measures appearance.
    local = movie.resolve(strict=True).relative_to(PROJECT / "Previews")
    if movie.suffix.lower() != ".mp4":
        raise ValueError("share an MP4 from Previews")
    Movie.ROOT = receipts.resolve(strict=True)
    text = log.read_text()
    note = Movie.mp4_description(movie)
    match = re.fullmatch(rf"Saint Orra build ({Movie.SHA256}) shot ({Movie.SHA256}) take ({Movie.SHA256})", note)
    if not match or note not in text:
        raise ValueError("movie and run have different receipts")
    build, shot_id, take_id = match.groups()
    length, width, height, mode, med, tail = one(
        r"Rendered (\d+) at (\d+)x(\d+) in [\d.]+s incl\. export, "
        r"(GPU|sum of isolated GPU passes) median ([\d.]+) ms p95 ([\d.]+) ms", text)
    video = dict(width=int(width), height=int(height))
    Movie.verify_proof(movie, {}, video, int(length))
    raw = digest(movie)
    seal = Movie.ROOT / "Movies" / (raw + ".txt")
    if raw != one(r"Movie SHA-256 ([a-f0-9]{64})$", text) or seal.read_text() != note:
        raise ValueError("movie bytes or export seal changed")
    shot = Movie.record("Shots", shot_id, 65536)
    take = Movie.record("Takes", take_id, 4096)
    assets = json.dumps(shot["assets"], sort_keys=True, separators=(",", ":")).encode()
    setup = {key: shot[key] for key in ("gpu", "ray_mode", "scripted", "options")}
    setup.update(video, frames=int(length), mode=mode, assets=sha256(assets).hexdigest(),
                 start=take["start_tick"], inputs=take["input_ticks"])
    grade = re.findall(r"^Grade ([\d.]+) ([\d.]+) ", text, re.M)
    return dict(movie=str(local), sha256=raw, log_sha256=digest(log), build=build, shot=shot_id,
                take=take_id, setup=setup, stamps=take["stamps"], gpu_ms=[float(med), float(tail)],
                grade_ms=list(map(float, grade[0])) if len(grade) == 1 else None)


def compare(left, right):
    if "capture" not in left or "capture" not in right:
        raise ValueError("select two entries with verified native movies")
    a, b = left["capture"], right["capture"]
    diffs = [key for key in sorted(a["setup"].keys() | b["setup"].keys())
             if a["setup"].get(key) != b["setup"].get(key)]
    if a["stamps"] != b["stamps"]:
        diffs.append("simulation stamps")
    for x in (a, b):
        clip = (PROJECT / "Previews" / x["movie"]).resolve()
        clip.relative_to(PROJECT / "Previews")
        if digest(clip) != x["sha256"]:
            raise ValueError("clip changed after posting")
    if diffs:
        raise ValueError("timing comparison withheld, different " + ", ".join(diffs))
    print("Matched setup and simulation stamps. Review the images separately.")
    for field in ("gpu_ms", "grade_ms"):
        if a.get(field) and b.get(field):
            x, y = a[field], b[field]
            print(f"{field} median / p95 {x} → {y}  difference {y[0]-x[0]:+.3f} / {y[1]-x[1]:+.3f}")


def entries():
    return sorted((read(p.stem) for p in BOARD.glob("*.json")), key=lambda x: x["time"])


def local_url(root, relative):
    file = (root / relative).resolve(strict=True)
    file.relative_to(root)
    return quote(os.path.relpath(file, INDEX.parent))


def card(item):
    key = identifier(item["id"])
    reply = item["reply"]
    parent = f' · <a href="#{identifier(reply)}">Reply to {reply}</a>' if reply else ""
    title = escape(item["author"]) + " · " + escape(item["time"][:19].replace("T", " ")) + " UTC"
    lines = [f'<article id="{key}"><small>{title}{parent}</small>',
             f'<h2><a href="#{key}">{key}</a></h2><p>{escape(item["text"])}</p>']
    if "capture" in item:
        c = item["capture"]
        setup = c["setup"]
        desc = f'{setup["width"]} × {setup["height"]} · {setup["frames"]} frames · {setup["ray_mode"]}'
        try:
            src = local_url(PROJECT / "Previews", c["movie"])
            lines.append(f'<video controls muted playsinline preload="metadata" src="{src}" '
                         f'aria-label="{key}"></video><a href="{src}">Open original</a> · {escape(desc)}')
        except (OSError, ValueError):
            lines.append("<strong>Clip unavailable</strong>")
        timing = f'{setup["mode"]} {c["gpu_ms"][0]:.3f} / {c["gpu_ms"][1]:.3f} ms'
        if c.get("grade_ms"):
            timing += f' · Grade {c["grade_ms"][0]:.3f} / {c["grade_ms"][1]:.3f} ms'
        lines.append(f'<p>{escape(timing)}<br>Median / p95 · export</p>')
        lines.append(f'<details><summary>Run and receipts</summary>'
                     f'<pre>{escape(json.dumps(c, indent=2, ensure_ascii=False))}</pre></details>')
    lines.append(f'<p><small>To contribute, post a new entry with <code>--reply {key}</code></small></p></article>')
    return "".join(lines)


def page():
    # Take a short local write lock while reading the list and swapping the
    # index. The larger per-movie verification never holds this lock.
    BOARD.mkdir(parents=True, exist_ok=True)
    INDEX.parent.mkdir(parents=True, exist_ok=True)
    with (BOARD / ".page-lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        records = entries()
        title = "Saint Orra · Engine trials"
        prefix = f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>{title}</title><style>
*{{box-sizing:border-box}}body{{max-width:1280px;margin:3rem auto;padding:0 4%;background:#12191d;
color:#e1e5e7;font:16px/1.52 system-ui}}h1,h2{{font:normal 2.25rem Georgia;margin:.6em 0}}
h2{{font-size:1.5rem}}a,code{{color:#95d9cf}}small{{color:#b6c3c9}}p,pre{{white-space:pre-wrap;overflow-wrap:anywhere}}
main{{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,430px),1fr));gap:1rem;margin:2rem 0}}
article{{background:#1d282d;border-top:2px solid #466263;padding:1.25rem;min-width:0}}
article:target{{border-color:#fbbc7d}}video{{display:block;width:100%;aspect-ratio:16/9;margin:1em 0;background:#0c1012}}
summary{{cursor:pointer}}pre{{font-size:.9rem;color:#c6d7dc}}</style>
<header><small>LIGHTING / ENGINE · LOCAL RESEARCH</small><h1>{title}</h1>
<p>This page includes rejected controls and diagnostic movies. Read timings only for matched setups. Use the command below in the project to reply, then refresh this page.</p>
<code>python3 -B OrraMetal/Lighting/Research/Share.py post ID AUTHOR 'Finding' --reply PARENT</code></header>
<main>"""
        content = prefix + "\n".join(map(card, reversed(records))) + "</main></html>\n"
        with tempfile.NamedTemporaryFile(dir=INDEX.parent, mode="w", encoding="utf-8",
                                         delete=False) as tmp:
            tmp.write(content)
        os.replace(tmp.name, INDEX)
    print(INDEX)


def main():
    cli = ArgumentParser(description=__doc__)
    ops = cli.add_subparsers(dest="action", required=True)
    add = ops.add_parser("post")
    add.add_argument("id", type=identifier)
    add.add_argument("author", type=identifier)
    add.add_argument("text")
    add.add_argument("--reply", type=identifier)
    add.add_argument("--movie", type=Path)
    add.add_argument("--log", type=Path)
    add.add_argument("--receipts", type=Path, default=PROJECT / "Saved/OrraMetal")
    ops.add_parser("read").add_argument("id", nargs="?")
    ops.add_parser("page")
    ops.add_parser("compare").add_argument("ids", nargs=2)
    args = cli.parse_args()
    if args.action == "post":
        if bool(args.movie) != bool(args.log) or not args.text.strip():
            cli.error("include text and supply movie and log together")
        data = dict(id=args.id, author=args.author, reply=args.reply,
                    time=datetime.now(timezone.utc).isoformat(), text=args.text)
        if args.movie:
            data["capture"] = measured(args.movie, args.log, args.receipts)
        post(data)
        page()
    elif args.action == "page":
        page()
    elif args.action == "read":
        if args.id:
            print(json.dumps(read(args.id), indent=2, ensure_ascii=False))
        else:
            for item in entries():
                parent = " → " + item["reply"] if item["reply"] else ""
                print(item["time"][:19], item["author"], item["id"] + parent, item["text"])
                if "capture" in item:
                    c = item["capture"]
                    print("  ", c["build"][:12], c["gpu_ms"], "Previews/" + c["movie"])
    else:
        compare(*(read(name) for name in args.ids))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError) as error:
        sys.exit(str(error))
