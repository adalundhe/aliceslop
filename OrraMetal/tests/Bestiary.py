"""Publish a local chapter viewer from a complete recorded Metal tour and its log.

Usage from the checkout: python3 -B OrraMetal/tests/Bestiary.py AC89c
After checking all frames, pass --publish to point the Finder launcher at this tour.
"""
from argparse import ArgumentParser
from base64 import b64encode
from html import escape
import json
from pathlib import Path
import re
from subprocess import check_output, run
from tempfile import TemporaryDirectory

import Movie

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PREVIEWS = ROOT / "Previews"
SAVED = ROOT / "Saved" / "OrraMetal"


def chapters(log, notes, expected=36):
    entries = []
    cursor = 0
    for row in log.splitlines():
        if not row.startswith("ENTRY "):
            continue
        _, actor, start, count, name = row.split(" ", 4)
        actor, start, count = int(actor), int(start), int(count)
        if start != cursor or actor != len(entries) or not name or count < 2:
            raise ValueError(f"Discontinuous bestiary at {row}")
        spec = notes[name]
        pick = spec.get("frame", count // 2)
        if not 0 <= pick < count:
            raise ValueError(f"Still outside {name}")
        entries.append(dict(id=actor, name=name, start=start, n=count, pick=start + pick,
                            note=spec["note"], review=spec.get("review", "")))
        cursor += count
    if len(entries) != expected or len({e["name"] for e in entries}) != len(entries):
        raise ValueError(f"Expected one complete tour of {expected} distinct encounters")
    return entries, cursor


def stills(movie, entries):
    """Decode the actual presentation frames, in order, at the source aspect ratio."""
    select = "+".join("eq(n,{})".format(e["pick"]) for e in entries)
    with TemporaryDirectory(dir=SAVED) as scratch:
        run(["ffmpeg", "-nostdin", "-loglevel", "error", "-threads", "3", "-i", movie,
             "-vf", f"select='{select}',scale=480:-2", "-fps_mode", "passthrough",
             "-q:v", "3", Path(scratch) / "%03d.jpg"], check=True)
        paths = sorted(Path(scratch).glob("*.jpg"))
        if len(paths) != len(entries):
            raise ValueError("Missing entry thumbnails")
        for e, path in zip(entries, paths):
            e["still"] = "data:image/jpeg;base64," + b64encode(path.read_bytes()).decode("ascii")


def render(tag, notes, cast, nav):
    kind = "Witnesses" if cast else "Bestiary"
    movie = PREVIEWS / "Reviews" / "Apparitions" / f"Saint-Orra-{kind}-{tag}.mp4"
    log = (SAVED / f"{kind}-{tag}.log").read_text()
    entries, count = chapters(log, notes, 21 if cast else 36)
    proof = Movie.verify(movie, count, proof=True)
    if proof not in log:
        raise ValueError("Recording settings disagree with the chapter log")
    _, _, _, build, _, shot, _, _ = proof.split()
    settings = Movie.record("Shots", shot, 65536)
    if not all(x in settings["options"] for x in ("--tour" if cast else "--bestiary", "--study")):
        raise ValueError("Expected an in-engine bestiary recorded using the study camera")
    video = json.loads(check_output(["ffprobe", "-v", "error", "-select_streams", "v:0",
                                     "-show_entries", "stream=width,height", "-of", "json", movie]))["streams"][0]
    stills(movie, entries)
    fields = {"TAG": tag, "MOVIE": movie.name, "BUILD": build[:12], "COUNT": str(count),
              "DEVICE": escape(settings["gpu"]), "SIZE": "{width} × {height}".format(**video),
              "ITEMS": json.dumps(entries, ensure_ascii=False, separators=(",", ":")).replace("<", r"\u003c")}
    fields.update({
        "TITLE": "Witnesses & bosses" if cast else "Bestiary",
        "LABEL": "21 story encounters" if cast else "36 apparitions",
        "TOTAL": str(len(entries)), "FIRST": "10" if cast else "0",
        "GROUPS": "16" if cast else "12",
        "FAMILIES": json.dumps(["Witnesses", "Boss encounters"] if cast else
                               ["The Mourners", "The Players", "The Deep"]),
        "FLAG": "--site" if cast else "--creature",
        "CUE": ("The camera travels around the figures. Only the Bell Widow has an articulated pose in this tour."
                if cast else "The study camera changes scale. Each chapter covers one call."),
        "PAGES": nav,
    })
    page = (HERE / "Bestiary.html").read_text()
    page = re.sub(r"@([A-Z]+)@", lambda m: fields[m[1]], page)
    dest = movie.with_suffix(".html")
    return dest, page


def publish(tag, notes, link, witnesses):
    nav = ""
    if witnesses:
        nav = ('<nav aria-label="Collections">'
               f'<a href="Saint-Orra-Bestiary-{tag}.html" {{0}}>Apparitions · 36</a>'
               f'<a href="Saint-Orra-Witnesses-{witnesses}.html" {{1}}>Story · 21</a></nav>')
    current = 'aria-current="page"'
    pages = [render(tag, notes[tag], False, nav.format(current, ""))]
    if witnesses:
        pages.append(render(witnesses, notes[witnesses], True, nav.format("", current)))
    for dest, page in pages:
        dest.write_text(page)
        print(dest)
    if link:
        dest = pages[0][0]
        path = dest.relative_to(PREVIEWS).as_posix()
        index = PREVIEWS / "index.html"
        if index.exists() and "Saint Orra bestiary launcher" not in index.read_text():
            raise ValueError(f"Existing gallery at {index} needs a link to {path}")
        index.write_text(
            '<!doctype html><html lang="en"><meta charset="utf-8"><title>Saint Orra bestiary launcher</title>'
            f'<a href="{path}">View the Saint Orra bestiary</a>'
            f'<script>location.replace("{path}"+location.hash)</script></html>\n')


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("--publish", action="store_true")
    parser.add_argument("--witnesses", help="Optional second take with all 21 story sites")
    args = parser.parse_args()
    if any(not re.fullmatch("[A-Za-z0-9-]+", t) for t in (args.tag, args.witnesses) if t is not None):
        parser.error("Use a review tag, e.g. AC89c")
    notes = json.loads((HERE / "Bestiary.json").read_text())
    publish(args.tag, notes, args.publish, args.witnesses)
