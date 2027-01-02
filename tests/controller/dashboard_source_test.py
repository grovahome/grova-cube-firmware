"""Check dashboard source assembly and static markup without running the page."""

from html.parser import HTMLParser
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from embed_dashboard import read_dashboard


class DashboardMarkup(HTMLParser):
    """Collect references first so labels can precede the controls they describe."""

    def __init__(self):
        super().__init__()
        self.ids = {}
        self.references = set()

    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if key == "id":
                line, _ = self.getpos()
                if not value or any(c.isspace() for c in value):
                    raise ValueError(f"Invalid id {value!r} at line {line}")
                if value in self.ids:
                    raise ValueError(f"Duplicate id {value!r} at lines {self.ids[value]} and {line}")
                self.ids[value] = line
            elif key in {"for", "list", "form", "aria-controls", "aria-labelledby", "aria-describedby"}:
                self.references.update((value or "").split())
            elif key == "href" and value and value.startswith("#") and value != "#":
                self.references.add(value[1:])

    def check(self, html):
        self.feed(html)
        self.close()
        missing = self.references - self.ids.keys()
        if missing:
            raise ValueError(f"Missing dashboard IDs: {sorted(missing)}")


class DashboardMarkupTest(unittest.TestCase):
    def test_static_dashboard_references(self):
        page = DashboardMarkup()
        page.check(read_dashboard())
        self.assertIn("appContent", page.references)

    def test_duplicate_ids_after_html_decoding(self):
        with self.assertRaisesRegex(ValueError, "Duplicate id 'fan' at lines 1 and 2"):
            DashboardMarkup().check('<span id="fan"></span>\n<input ID="f&#97;n">')

    def test_forward_references_and_script_strings(self):
        html = ('<input aria-labelledby="name units"><label id="name"></label>'
                '<script>const dynamic = \'<b id="name"></b>\';</script>')
        with self.assertRaisesRegex(ValueError, "Missing dashboard IDs.*units"):
            DashboardMarkup().check(html)
        DashboardMarkup().check(html + '<span id="units"></span>')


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

    def test_compact_only_standalone_js_comments(self):
        js = self.directory / "app.js"
        js.write_text("  // hint\nx='// url' // inline\n", encoding="utf-8")
        self.assertEqual(read_dashboard(self.directory), "<script>\n\nx='// url' // inline\n")
        for source in ("x=`a\n// text\n`", "x='a\\\n// text'", "/*\n// text\n*/"):
            js.write_text(source, encoding="utf-8")
            self.assertEqual(read_dashboard(self.directory), "<script>\n" + source)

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
