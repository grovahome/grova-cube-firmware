"""Exercise UTC rollups, board-bound journal comparisons and standalone reports."""

from contextlib import closing
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))
from archive_history import configure
from cycle_journal import initialize, observe, change_phase, finish
from history_report import DAY, period_report, cycle_report
from history_report_html import write_html
from history_storage import read_snapshot, selected_points


CUBE = "grova-core-112233aabbcc"
OTHER = "grova-core-123456abcdef"
SOURCE = "SHT4x@ch2/0x44"
TEMP = (SOURCE, "climate.temperature_c")
HUM = (SOURCE, "climate.humidity_pct")
MONDAY = 1704067200  # 2024-01-01 00:00:00 UTC
NOW = MONDAY + 10 * DAY


class HistoryReportTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.archive = self.root / "archive.sqlite"
        configure(self.archive, "private label", 14, NOW)

    def put(self, rows, key=TEMP, unit="C", cube=CUBE):
        with closing(sqlite3.connect(self.archive)) as db, db:
            db.executemany("INSERT INTO points VALUES(?,?,?,?, 'sensor', 5, ?, NULL, ?, ?)",
                           ((epoch, *key, unit, value, cube, "ab"*8 if cube else None) for epoch, value in rows))

    def test_calendar_boundaries_zero_null_and_empty_periods(self):
        self.put([(MONDAY - 1, -3), (MONDAY, 0), (MONDAY + 10, 4), (MONDAY + 20, None),
                  (MONDAY + 2 * DAY, None), (MONDAY + 3 * DAY, 10)])
        self.put([(MONDAY + 12, 123)], cube=OTHER)
        self.put([(MONDAY + 13, 456)], cube=None)
        before = self.archive.read_bytes()
        args = (self.archive, CUBE, [TEMP, TEMP], NOW)
        daily, = period_report(*args, until=MONDAY + 3 * DAY)["series"]
        self.assertEqual(len(daily["periods"]), 4)
        sunday, monday, tuesday, wednesday = daily["periods"]
        self.assertEqual(sunday["mean"], -3)
        self.assertEqual(monday, dict(start_epoch_s=MONDAY, count=2, missing=1, min=0, max=4, mean=2,
                                      measured_minutes=1, window_minutes=1440))
        self.assertIsNone(tuesday["mean"])
        self.assertEqual((tuesday["missing"], wednesday["missing"]), (0, 1))
        self.assertEqual((tuesday["measured_minutes"], wednesday["measured_minutes"]), (0, 0))
        first, second = period_report(*args, interval="week")["series"][0]["periods"]
        self.assertEqual((first["start_epoch_s"], second["start_epoch_s"]), (MONDAY - 7 * DAY, MONDAY))
        self.assertAlmostEqual(second["mean"], 14 / 3)
        self.assertEqual((second["measured_minutes"], second["window_minutes"]), (2, 7 * 1440))
        self.assertEqual(self.archive.read_bytes(), before)

    def test_partial_minutes_at_utc_boundary_and_exclusive_stop(self):
        self.put([(MONDAY - 2, 11), (MONDAY - 1, 0), (MONDAY, None), (MONDAY + 60, 12)])
        self.put([(MONDAY + 30, 55), (MONDAY + 59, 56)], HUM, "%")
        for interval in ("day", "week"):
            result = period_report(self.archive, CUBE, [TEMP, HUM], NOW, start=MONDAY - 1,
                                   until=MONDAY + 60, interval=interval)
            temperature, humidity = result["series"]
            self.assertEqual([(r["measured_minutes"], r["window_minutes"]) for r in temperature["periods"]],
                             [(1, 1), (0, 1)])
            self.assertEqual([(r["measured_minutes"], r["window_minutes"]) for r in humidity["periods"]],
                             [(0, 1), (1, 1)])
            self.assertEqual(temperature["periods"][0]["mean"], 0)
            self.assertEqual(humidity["periods"][1]["count"], 2)

    def test_retention_and_future_and_reject_mixed_units(self):
        cutoff = NOW - 14 * DAY
        self.put([(cutoff - 1, 100), (cutoff, 0), (NOW, 1), (NOW + 1, 200)])
        args = self.archive, CUBE, [TEMP], NOW
        rows = period_report(*args, start=0, until=NOW + 2)["series"][0]["periods"]
        self.assertEqual(sum(r["count"] for r in rows), 2)
        self.put([(NOW - 30, 42)], unit="F")
        with self.assertRaisesRegex(ValueError, "unit"):
            period_report(*args)
        with self.assertRaises(ValueError):
            period_report(*args, start=NOW + 1)

    def test_interrupted_series_query_releases_temporary_selection(self):
        self.put([(MONDAY, 22)])
        self.put([(MONDAY, 55)], HUM, "%")
        with read_snapshot(self.archive) as db:
            with closing(selected_points(db, [TEMP, HUM], MONDAY, NOW, CUBE)) as rows:
                self.assertEqual(next(rows)[0][6], 22)
            self.assertEqual([p[6] for p, _ in selected_points(db, [HUM, TEMP], MONDAY, NOW, CUBE)], [55, 22])
            with self.assertRaises(sqlite3.IntegrityError):
                list(selected_points(db, [TEMP, TEMP], MONDAY, NOW, CUBE))
            self.assertEqual(len(list(selected_points(db, [TEMP, HUM], MONDAY, NOW, CUBE))), 2)

    def journal(self, name, start, cube=CUBE):
        path = self.root / name
        initialize(path, "private title", start, cube, [("A", 10), ("B", 0)])
        change_phase(path, "pause", start + 5, 0)
        change_phase(path, "resume", start + 95, 1)
        change_phase(path, "next", start + 100, 2)
        observe(path, start + 60, "watering", "hidden text", "hidden.jpg")
        observe(path, start + 100, "watering", "")
        observe(path, start + 120, "opening", "")
        finish(path, start + 120)
        return path

    def cycles(self, *journals):
        return cycle_report(self.archive, journals, NOW, temperature_source=SOURCE, humidity_source=SOURCE)

    def test_phase_boundaries_pauses_journal_privacy_and_comparison(self):
        a = self.journal("a", MONDAY)
        b = self.journal("b", MONDAY + DAY)
        self.put([(MONDAY - 1, 5), (MONDAY + 70, 18), (MONDAY + 100, 20), (MONDAY + 120, 25),
                  (MONDAY + 121, 55), (MONDAY + DAY, 24)])
        self.put([(MONDAY + 99, 99)], cube=OTHER)
        self.put([(MONDAY, 40), (MONDAY + 110, 50), (MONDAY + DAY, None)], HUM, "%")
        report = self.cycles(a, b)
        first, second = report["cycles"]
        grow, finish_phase = first["phases"]
        self.assertEqual((grow["active_s"], finish_phase["active_s"]), (10, 20))
        self.assertEqual((grow["watering_events"], finish_phase["watering_events"]), (1, 1))
        self.assertEqual((grow["temperature"]["count"], finish_phase["temperature"]["count"]), (1, 2))
        self.assertEqual(first["temperature"]["mean"], 21)
        self.assertEqual(first["temperature"]["measured_minutes"], 2)
        self.assertEqual(first["temperature"]["window_minutes"], 3)
        self.assertEqual([p["temperature"]["measured_minutes"] for p in (grow, finish_phase)], [1, 2])
        self.assertEqual(first["humidity"]["mean"], 45)
        self.assertEqual(second["difference_from_first"], dict(duration_s=0, watering_events=0,
                                                               temperature_mean=3, humidity_mean=None))
        for text in ("hidden", "private", CUBE, "ab" * 8):
            self.assertNotIn(text, json.dumps(report))

    def test_legacy_journal_without_plan_and_partial_retention(self):
        cutoff = NOW - 14 * DAY
        path = self.root / "no-plan"
        initialize(path, "title", cutoff - 60, CUBE)
        finish(path, cutoff + 60)
        self.put([(cutoff - 30, 11), (cutoff, 22), (MONDAY, 30)])
        old, recent = self.cycles(path, self.journal("new", MONDAY))["cycles"]
        self.assertTrue(old["retention_clipped"])
        self.assertEqual((old["temperature"]["mean"], old["phases"]), (22, []))
        self.assertEqual((old["temperature"]["measured_minutes"], old["temperature"]["window_minutes"]), (1, 3))
        self.assertIsNone(recent["difference_from_first"]["temperature_mean"])

    def test_instant_switch_and_closed_cycle_end_second(self):
        path = self.root / "instant"
        initialize(path, "title", MONDAY, CUBE, [("A", 0), ("B", 0)])
        change_phase(path, "next", MONDAY, 0)
        finish(path, MONDAY)
        self.put([(MONDAY, 20)])
        cycle, = self.cycles(path)["cycles"]
        phases = [p["temperature"] for p in cycle["phases"]]
        self.assertEqual([(p["measured_minutes"], p["window_minutes"]) for p in phases], [(0, 0), (1, 1)])

    def test_open_unbound_future_or_corrupt_journal_cannot_supply_a_comparison(self):
        bad = self.journal("broken", MONDAY)
        with closing(sqlite3.connect(bad)) as db, db:
            db.execute("UPDATE phase_changes SET active_s=1 WHERE revision=1")
        active = self.root / "active"
        initialize(active, "title", MONDAY, CUBE)
        for path in (bad, active, self.journal("future", NOW), self.journal("unbound", MONDAY, None)):
            with self.subTest(path=path), self.assertRaises(ValueError):
                self.cycles(path)

    def test_duplicate_links_cannot_multiply_watering_totals_or_survive_restore(self):
        path = self.journal("bad-links", MONDAY)
        with closing(sqlite3.connect(path)) as db, db:
            db.execute("CREATE TABLE observation_ids(event_id TEXT PRIMARY KEY, observation_id INTEGER)")
            db.execute("INSERT INTO observation_ids VALUES ('a',1),('b',1)")
        with self.assertRaisesRegex(ValueError, "unique observation"):
            self.cycles(path)
        dest = self.root / "restored"
        result = subprocess.run([sys.executable, TOOLS / "cycle_journal.py", "restore", path, dest],
                                capture_output=True)
        self.assertEqual((result.returncode, result.stdout), (1, b""))
        self.assertFalse(dest.exists())

    def test_cli_writes_self_contained_html_exclusively_and_escapes_labels(self):
        key = ("</script><img src=x>", TEMP[1])
        self.put([(int(time.time()) - 30, 23)], key)
        target = self.root / "report.html"
        args = [sys.executable, TOOLS / "history_report.py", "periods", self.archive,
                "--cube-id", CUBE, "--series", *key]
        report = json.loads(subprocess.check_output(args))
        self.assertEqual(report["series"][0]["periods"][0]["mean"], 23)
        self.assertEqual(subprocess.check_output([*args, "--html", target]), b"")
        html = target.read_text(encoding="utf-8")
        self.assertNotIn(key[0], html)
        self.assertIn(r"\u003c/script>", html)
        self.assertNotIn("private label", html)
        self.assertNotIn("<script src=", html)
        for dest in (target, self.archive):
            failed = subprocess.run([*args, "--html", dest], capture_output=True)
            self.assertEqual((failed.returncode, failed.stdout), (1, b""))
        self.assertEqual(target.read_text(encoding="utf-8"), html)

    def test_json_file_matches_stdout_for_both_commands_and_preserves_existing_data(self):
        start = int(time.time()) - 3600
        self.put([(start, 14)])
        journal = self.journal("completed", start)
        for options in (["periods", self.archive, "--cube-id", CUBE, "--series", *TEMP,
                         "--from-epoch", str(start), "--until-epoch", str(start + 120)],
                        ["cycles", self.archive, journal, "--temperature-source", SOURCE, "--humidity-source", SOURCE]):
            args = [sys.executable, TOOLS / "history_report.py", *options]
            target = self.root / (options[0] + ".json")
            self.assertEqual(subprocess.check_output([*args, "--json", target]), b"")
            saved = json.loads(target.read_bytes())
            expected = json.loads(subprocess.check_output(args))
            if options[0] == "cycles":
                # The retention cutoff follows the current wall clock on each invocation.
                self.assertLessEqual(saved.pop("retained_from_epoch_s"), expected.pop("retained_from_epoch_s"))
            self.assertEqual(saved, expected)
            if os.name != "nt":
                self.assertEqual(target.stat().st_mode & 0o077, 0)
            target.write_bytes(b"keep")
            result = subprocess.run([*args, "--json", target], capture_output=True)
            self.assertEqual((result.returncode, result.stdout, target.read_bytes()), (1, b"", b"keep"))
            both = subprocess.run([*args, "--json", target, "--html", self.root / "both.html"], capture_output=True)
            self.assertEqual(both.returncode, 2)
            self.assertFalse((self.root / "both.html").exists())

    def test_html_write_failure_and_racing_publisher_leave_no_partial_report(self):
        target = self.root / "result.html"

        def finish_first(_):
            self.assertFalse(target.exists())
            target.write_bytes(b"completed elsewhere")

        with patch("local_files.os.fsync", side_effect=OSError("disk full")), self.assertRaises(OSError):
            write_html({}, target)
        self.assertFalse(target.exists())
        with patch("local_files.os.fsync", side_effect=finish_first), self.assertRaises(FileExistsError):
            write_html({}, target)
        self.assertEqual(target.read_bytes(), b"completed elsewhere")
        self.assertEqual(list(self.root.glob(".grova-pending-*")), [])

    def test_abrupt_exit_before_publication_leaves_destination_available(self):
        target = self.root / "interrupted.html"
        script = """
import os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from history_report_html import write_html
os.fsync = lambda fd: os._exit(37)
write_html({}, Path(sys.argv[2]))
"""
        result = subprocess.run([sys.executable, "-c", script, TOOLS, target], timeout=10)
        self.assertEqual(result.returncode, 37)
        self.assertFalse(target.exists())
        write_html({}, target)
        self.assertTrue(target.read_bytes().startswith(b"<!doctype html>"))


if __name__ == "__main__":
    unittest.main()
