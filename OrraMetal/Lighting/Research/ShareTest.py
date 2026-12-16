"""Run with python3 -B OrraMetal/Lighting/Research/ShareTest.py. No engine build required."""
from concurrent.futures import ThreadPoolExecutor
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from unittest.mock import patch

import Share


class Exchange(TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name).resolve()
        state = patch.multiple(Share, PROJECT=root, BOARD=root / "Saved" / "Exchange",
                               INDEX=root / "Previews" / "test.html")
        state.start()
        self.addCleanup(state.stop)

    def publish(self, name, reply=None):
        Share.post(dict(id=name, reply=reply, author="trial", text="A<B & <script>", time="2026"))
        Share.page()

    def test_entries(self):
        with redirect_stdout(StringIO()):
            self.publish("first")
            with ThreadPoolExecutor(2) as users:
                replies = [users.submit(self.publish, name, "first") for name in ("left", "right")]
                for job in replies:
                    job.result()
            self.assertEqual(len(Share.entries()), 3)
            with self.assertRaises(ValueError):
                self.publish("first")
            with self.assertRaises(FileNotFoundError):
                self.publish("bad", "missing")
            with self.assertRaises(ValueError):
                self.publish("../outside")
        page = Share.INDEX.read_text()
        self.assertEqual(page.count("<article "), 3)
        self.assertEqual(page.count('href="#first"'), 3)
        self.assertNotIn("<script>", page)
        self.assertIn("A&lt;B &amp;", page)

    def test_compare(self):
        Share.INDEX.parent.mkdir()
        movie = Share.INDEX.parent / "film.mp4"
        movie.write_bytes(b"movie")
        receipt = dict(movie=movie.name, setup={"frames": 60}, stamps="one",
                       sha256=Share.digest(movie), gpu_ms=[11., 12.])
        entry = {"capture": receipt}
        with redirect_stdout(StringIO()):
            Share.compare(entry, entry)
        for key, value in (("setup", {"frames": 120}), ("stamps", "two")):
            with self.assertRaisesRegex(ValueError, "timing comparison withheld"):
                Share.compare(entry, {"capture": dict(receipt, **{key: value})})
        movie.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "clip changed"):
            Share.compare(entry, entry)


if __name__ == "__main__":
    main()
