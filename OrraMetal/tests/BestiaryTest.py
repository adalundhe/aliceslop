"""Check the two offline indexes, every chapter and the boundary failure cases."""
from base64 import b64decode
from html.parser import HTMLParser
import json
from pathlib import Path
import re
from subprocess import run
import sys

from Bestiary import PREVIEWS, SAVED, HERE, chapters


class Viewer(HTMLParser):
    def __init__(self):
        super().__init__()
        self.movies, self.pages, self.current = [], [], []

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if tag == "video":
            self.movies.append(data["src"])
        if tag == "a" and data["href"].endswith(".html"):
            self.pages.append(data["href"])
            if data.get("aria-current") == "page":
                self.current.append(data["href"])


def check(tag, kind, expected):
    folder = PREVIEWS / "Reviews" / "Apparitions"
    stem = f"Saint-Orra-{kind}-{tag}"
    page = folder / (stem + ".html")
    text = page.read_text()
    assert not re.search(r"@[A-Z]+@", text)
    viewer = Viewer()
    viewer.feed(text)
    assert viewer.movies == [stem + ".mp4"]
    assert len(set(viewer.pages)) == 2 and viewer.current == [page.name]
    assert all((folder / name).is_file() for name in viewer.movies + viewer.pages)
    script = text.split("<script>")[1].split("</script>")[0]
    run(["node", "--check"], input=script, text=True, check=True)
    items = json.loads(re.search(r"^const roster=(.*);$", script, re.M)[1])
    log = (SAVED / f"{kind}-{tag}.log").read_text()
    notes = json.loads((HERE / "Bestiary.json").read_text())[tag]
    entries, count = chapters(log, notes, expected)
    assert len(items) == expected
    for item, entry in zip(items, entries):
        photo = b64decode(item.pop("still").split(",", 1)[1], validate=True)
        assert photo.startswith(b"\xff\xd8") and photo.endswith(b"\xff\xd9")
        assert item == entry
    assert f"{count} consecutive pictures at 60 Hz" in log
    lines = [line for line in log.splitlines() if line.startswith("ENTRY ")]
    bad = [lines[:-1], lines[1:], lines + lines[:1],
           [lines[0].replace("ENTRY 0 0 ", "ENTRY 0 1 ")] + lines[1:]]
    for rows in bad:
        try:
            chapters("\n".join(rows), notes, expected)
        except ValueError:
            continue
        raise AssertionError("incomplete, duplicated or shifted tour accepted")
    print(f"{kind} {tag}, {len(entries)} chapters, {count} frames")
    return viewer


if __name__ == "__main__":
    _, tour, witnesses = sys.argv
    a = check(tour, "Bestiary", 36)
    b = check(witnesses, "Witnesses", 21)
    assert a.pages == b.pages
    assert a.current[0] in (PREVIEWS / "index.html").read_text()
