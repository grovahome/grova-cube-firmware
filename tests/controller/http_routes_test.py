"""Check Founder route coverage and the offline command permission contract."""

from collections import Counter
from pathlib import Path
import json
import re
import sys
import unittest


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from embed_dashboard import read_dashboard
from record_soak import (HISTORY_PATHS, HISTORY_ROUTES, LOOP_STAGES, PREVIEW_ROUTES,
                         SNAPSHOT_PATHS, SNAPSHOT_ROUTES, STATUS_PATH)

ROUTE_SOURCES = ("src/controller/web.cpp", "src/modules/wifi_web.cpp")
PATH = r"/[a-zA-Z0-9_./~-]*"
METHOD = r"[A-Z]+"

# Skip comments and literals, including the raw string holding the Wi-Fi page.
CPP_SKIP = (
    r'//[^\n]*|/\*.*?\*/'
    r'|R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"'
    r'|"(?:\\.|[^"\\])*"'
    r"|'(?:\\.|[^'\\])*'"
)
CPP_TOKENS = re.compile(CPP_SKIP + r'|(?P<call>\bserver\s*\.\s*on\s*\()', re.DOTALL)
COMMAND_COMPARE = r'\b(?:strcmp\s*\(\s*cmd|exactString\s*\(\s*j\s*\[\s*"cmd"\s*\])\s*,'
REGISTRATION = re.compile(rf'\s*"(?P<path>{PATH})"\s*,\s*HTTP_(?P<method>{METHOD})\s*,')
TABLE_ROW = re.compile(r"\|\s*(?P<routes>[^|]+?)\s*\|[^|]*\|")
DOC_ROUTE = re.compile(rf'`({METHOD}) ({PATH})`')


def dispatch_literals(source, prefix):
    """Collect direct dispatcher comparisons or assignments, skipping C++ comments and strings."""
    names = set()
    for token in re.finditer(CPP_SKIP + rf'|(?P<call>{prefix})', source, re.DOTALL):
        if token.group("call") is None:
            continue
        literal = re.match(r'\s*"([a-z0-9_]+)"\s*[);]', source[token.end():])
        if not literal:
            raise ValueError(f"Expected a literal after {token.group('call')}")
        names.add(literal.group(1))
    return names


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


class FutureCommandPermissionsTest(unittest.TestCase):
    """Keep the documented permissions aligned with the opt-in paired profile."""

    @classmethod
    def setUpClass(cls):
        cls.app = (ROOT / "src/controller/app.cpp").read_text(encoding="utf-8")
        matrix = (ROOT / "docs/founder-access.md").read_text(encoding="utf-8")
        section = matrix.split("## Future command permissions\n", 1)[1].split("\n## ", 1)[0]
        cls.permissions = {}
        for line in section.splitlines():
            if not line.startswith("| ") or line.startswith(("| Minimum role ", "| ---")):
                continue
            role, commands, transport, scope = (field.strip() for field in line.split("|")[1:-1])
            if role not in {"Operator", "Administrator", "Disabled"} or not scope:
                raise ValueError(f"Unknown role or missing scope: {line}")
            for item in commands.split(", "):
                match = re.fullmatch(r"`([a-z0-9_]+)`", item)
                if not match or match[1] in cls.permissions:
                    raise ValueError(f"Invalid or duplicate command: {item}")
                cls.permissions[match[1]] = (role, transport)

    def test_inventory_matches_shared_dispatcher(self):
        # The restore wrapper is translated before admission. Every other
        # command must have a typed route, including explicit rejections.
        self.assertEqual(dispatch_literals(self.app, COMMAND_COMPARE), {"restore_setting"})
        expected = {"".join(part.title() for part in name.split("_"))
                    for name in self.permissions if name != "restore_setting"}
        typed = re.finditer(CPP_SKIP + r"|\bCommand::(?P<kind>\w+)", self.app, re.DOTALL)
        self.assertEqual({m["kind"] for m in typed if m["kind"]}, expected | {"Unknown"})

    def test_dashboard_operator_commands_match_matrix(self):
        page = read_dashboard()
        commands = re.search(r"const\s+operatorCommands\s*=\s*\[([^]]*)\]", page)
        self.assertIsNotNone(commands)
        expected = [name for name, (role, _) in self.permissions.items() if role == "Operator"]
        self.assertCountEqual(re.findall(r"'([a-z0-9_]+)'", commands[1]), expected)
        self.assertIn("operatorCommands.includes(payload.cmd)", page)

    def test_paired_firmware_matches_matrix(self):
        source = (ROOT / "src/controller/access_policy.h").read_text(encoding="utf-8")
        rows = re.findall(r'\{"([a-z0-9_]+)", Command::(\w+), Role::(Operator|Administrator|None), (true|false)\}', source)
        for name, kind, _, _ in rows:
            self.assertEqual(kind, "".join(part.title() for part in name.split("_")))
        self.assertEqual(len(rows), len(self.permissions))
        actual = {name: ("Disabled", "None") if role == "None" and mqtt == "false" else
                  (role, "HTTP and MQTT" if mqtt == "true" else "HTTP")
                  for name, _, role, mqtt in rows}
        self.assertEqual(actual, self.permissions)

    def test_only_equipment_operations_and_pause_controls_allow_operator(self):
        operator = {"set_rest_mode", "stop_all", "run_device", "stop_device",
                    "set_device", "set_fan_manual", "apply_actions"}
        disabled = {"set_fan_auto", "set_fan_policy"}
        mqtt = (operator - {"apply_actions"}) | {"set_targets", "set_display_config", "set_rtc_config"}
        self.assertEqual({name for name, (role, _) in self.permissions.items() if role == "Operator"}, operator)
        self.assertEqual({name for name, (role, _) in self.permissions.items() if role == "Disabled"}, disabled)
        for name, (_, transport) in self.permissions.items():
            with self.subTest(command=name):
                if name in disabled:
                    self.assertEqual(transport, "None")
                else:
                    self.assertEqual(transport, "HTTP and MQTT" if name in mqtt else "HTTP")

    def test_group_actions_and_restore_targets_stay_in_scope(self):
        equipment = (ROOT / "src/controller/equipment.cpp").read_text(encoding="utf-8")
        self.assertEqual(dispatch_literals(equipment, r'\bstrcmp\s*\(\s*kind\s*,'),
                         {"stop", "switch", "level", "pulse"})
        restored = dispatch_literals(self.app, r'\bcommand\s*\[\s*"cmd"\s*\]\s*=')
        self.assertEqual(restored, {"set_targets", "set_climate_inputs", "set_rtc_config",
                                    "set_schedule_timezone", "set_ota_hostname",
                                    "set_history_retention", "set_display_config"})
        for name in restored:
            self.assertEqual(self.permissions[name][0], "Administrator", name)

    def test_command_extraction_skips_comments_and_rejects_dynamic_names(self):
        sample = '''
        // strcmp(cmd, "obsolete")
        const char* text = R"cmd(strcmp(cmd, "example"))cmd";
        if (exactString(j["cmd"], "restore_setting") || !strcmp(cmd, "set_device")) {}
        '''
        self.assertEqual(dispatch_literals(sample, COMMAND_COMPARE), {"restore_setting", "set_device"})
        with self.assertRaises(ValueError):
            dispatch_literals("strcmp(cmd, dynamicName)", COMMAND_COMPARE)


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

    def test_soak_recorder_tracks_every_firmware_timing_name(self):
        source = (ROOT / "src/controller/app.cpp").read_text(encoding="utf-8")
        for table, expected in (("HistoryRouteNames", HISTORY_ROUTES), ("PreviewRouteNames", PREVIEW_ROUTES),
                                ("SnapshotRouteNames", SNAPSHOT_ROUTES), ("LoopStageNames", LOOP_STAGES)):
            with self.subTest(table=table):
                match = re.search(rf"\b{table}\s*\[\s*\]\s*=\s*\{{([^}}]*)\}}\s*;", source)
                self.assertIsNotNone(match, table)
                # These arrays contain literal wire names in firmware enum order.
                names = json.loads("[" + match[1].strip().removesuffix(",") + "]")
                self.assertEqual(len(names), len(set(names)))
                self.assertEqual(tuple(names), expected)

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
