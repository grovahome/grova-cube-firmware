"""Keep the Founder HTTP route table in sync with its WebServer registrations."""

from collections import Counter
from pathlib import Path
import re
import sys
import unittest


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from record_soak import HISTORY_PATHS, SNAPSHOT_PATHS, STATUS_PATH

ROUTE_SOURCES = ("src/controller/web.cpp", "src/modules/wifi_web.cpp")
PATH = r"/[a-zA-Z0-9_./~-]*"
METHOD = r"[A-Z]+"

# Recognize direct calls in the two route modules and skip comments and literals,
# including the raw string holding the Wi-Fi page.
CPP_TOKENS = re.compile(
    r'//[^\n]*|/\*.*?\*/'
    r'|R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"'
    r'|"(?:\\.|[^"\\])*"'
    r"|'(?:\\.|[^'\\])*'"
    r'|(?P<call>\bserver\s*\.\s*on\s*\()',
    re.DOTALL,
)
REGISTRATION = re.compile(rf'\s*"(?P<path>{PATH})"\s*,\s*HTTP_(?P<method>{METHOD})\s*,')
TABLE_ROW = re.compile(r"\|\s*(?P<routes>[^|]+?)\s*\|[^|]*\|")
DOC_ROUTE = re.compile(rf'`({METHOD}) ({PATH})`')


def registered_routes(source, filename):
    for token in CPP_TOKENS.finditer(source):
        if token.group("call") is None:
            continue
        registration = REGISTRATION.match(source, token.end())
        if registration is None or registration["method"] == "ANY":
            line = source.count("\n", 0, token.start()) + 1
            raise ValueError(f"{filename}:{line}: expected a literal route and explicit HTTP method")
        yield registration["method"], registration["path"]


def documented_routes(markdown):
    header = "| Method and route | Purpose |\n| --- | --- |\n"
    _, founder_heading, sections = markdown.partition("## Current Founder ESP32-S3 API\n")
    founder = sections.split("\n## ", 1)[0]
    _, table_heading, rows = founder.partition(header)
    if not founder_heading or not table_heading or not rows.startswith("|"):
        raise ValueError("docs/api.md: missing Founder HTTP route table")
    for line in rows.splitlines():
        if not line.startswith("|"):
            break
        row = TABLE_ROW.fullmatch(line)
        if row is None:
            raise ValueError(f"docs/api.md: invalid route table row: {line}")
        for entry in row["routes"].split(","):
            route = DOC_ROUTE.fullmatch(entry.strip())
            if route is None:
                raise ValueError(f"docs/api.md: invalid route entry: {entry}")
            yield route.groups()


def route_differences(registered, documented):
    registered = Counter(registered)
    documented = Counter(documented)
    differences = (
        ("Undocumented registration", registered.keys() - documented.keys()),
        ("Documented without registration", documented.keys() - registered.keys()),
        ("Duplicate registration", {route for route, count in registered.items() if count > 1}),
        ("Duplicate documentation", {route for route, count in documented.items() if count > 1}),
    )
    return [
        f"{label}: {method} {path}"
        for label, routes in differences
        for method, path in sorted(routes)
    ]


class FounderHttpRoutesTest(unittest.TestCase):
    def test_access_matrix_covers_each_registered_route_once(self):
        registered = [route for name in ROUTE_SOURCES
                      for route in registered_routes((ROOT / name).read_text(encoding="utf-8"), name)]
        matrix = (ROOT / "docs/founder-access.md").read_text(encoding="utf-8")
        rows = matrix.split("## Current HTTP access\n", 1)[1].split("\n## ", 1)[0]
        classified = []
        for line in rows.splitlines():
            if not line.startswith("| `"):
                continue
            requests, setup, direct, station = (field.strip() for field in line.split("|")[1:-1])
            self.assertTrue(setup and direct and station, line)
            for item in requests.split(", "):
                match = DOC_ROUTE.fullmatch(item)
                self.assertIsNotNone(match, line)
                method, path = match.groups()
                if path not in ("/", "/wifi", "/api/v1/wifi") and not path.startswith("/api/v1/wifi/"):
                    self.assertEqual(setup, "Denied", item)
                classified.append((method, path))
        differences = route_differences(registered, classified)
        self.assertFalse(differences, differences)

    def test_founder_reference_matches_registrations(self):
        registered = [
            route
            for filename in ROUTE_SOURCES
            for route in registered_routes((ROOT / filename).read_text(encoding="utf-8"), filename)
        ]
        documented = documented_routes((ROOT / "docs/api.md").read_text(encoding="utf-8"))
        differences = route_differences(registered, documented)
        self.assertFalse(differences, "\n" + "\n".join(differences))

    def test_bench_request_paths_are_documented_founder_gets(self):
        documented = set(documented_routes((ROOT / "docs/api.md").read_text(encoding="utf-8")))
        # The measured sensor export is an explicit query mode on the live history route.
        self.assertEqual(HISTORY_PATHS["sensor_series"], HISTORY_PATHS["live"])
        paths = (STATUS_PATH, *(path for key, path in HISTORY_PATHS.items() if key != "sensor_series"),
                 *SNAPSHOT_PATHS.values())
        self.assertEqual(len(paths), len(set(paths)))
        for path in paths:
            with self.subTest(path=path):
                self.assertIn(("GET", path), documented)

    def test_reports_both_directions_and_duplicates(self):
        registered = [("GET", "/api/status"), ("POST", "/api/v1/wifi")] * 2
        documented = [("GET", "/api/v1/wifi"), ("GET", "/api/status")] * 2
        self.assertEqual(route_differences(registered, documented), [
            "Undocumented registration: POST /api/v1/wifi",
            "Documented without registration: GET /api/v1/wifi",
            "Duplicate registration: GET /api/status",
            "Duplicate registration: POST /api/v1/wifi",
            "Duplicate documentation: GET /api/status",
            "Duplicate documentation: GET /api/v1/wifi",
        ])

    def test_ignores_comments_and_embedded_strings(self):
        source = '''
// server.on("/comment", HTTP_GET, handler);
/* server.on("/block", HTTP_POST, handler); */
const char* page = R"HTML(
server.on("/script", HTTP_GET, handler);
)HTML";
server . on(
  "/api/v1/real", HTTP_GET, handler);
'''
        self.assertEqual(list(registered_routes(source, "web.cpp")), [("GET", "/api/v1/real")])

    def test_rejects_unrecognized_registration(self):
        for call in ('server.on(path, HTTP_GET, handler);', 'server.on("/any", HTTP_ANY, handler);'):
            with self.subTest(call=call), self.assertRaisesRegex(ValueError, r"web\.cpp:2"):
                list(registered_routes("\n" + call, "web.cpp"))


if __name__ == "__main__":
    unittest.main()
