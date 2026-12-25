"""Check dashboard source assembly independently of the installed page."""

import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from embed_dashboard import read_dashboard


class DashboardSourceTest(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.directory = Path(workspace.name)
        (self.directory / "page.html").write_bytes(b"<script>\r\n")
        (self.directory / "app.js").write_bytes("title='Grün'".encode())
        self.index = self.directory / "index.json"
        self.names = ["page.html", "app.js"]
        self.index.write_text(json.dumps(self.names), encoding="utf-8")

    def test_index_order_and_checkout_line_endings(self):
        self.assertEqual(read_dashboard(self.directory), "<script>\ntitle='Grün'")

    def test_reject_incomplete_duplicate_or_external_entries(self):
        for names in ([], self.names[:1], self.names * 2, self.names + ["extra.css"],
                      ["page.html", "../app.js"], ["page.html", None], "app.js"):
            self.index.write_text(json.dumps(names), encoding="utf-8")
            with self.subTest(names=names), self.assertRaises(ValueError):
                read_dashboard(self.directory)

    def test_reject_nul_and_delimiter_spanning_fragments(self):
        for head, script in ((b"abc", b"\x00"), (b")HT", b'ML"')):
            (self.directory / "page.html").write_bytes(head)
            (self.directory / "app.js").write_bytes(script)
            with self.subTest(head=head), self.assertRaises(ValueError):
                read_dashboard(self.directory)


if __name__ == "__main__":
    unittest.main()
