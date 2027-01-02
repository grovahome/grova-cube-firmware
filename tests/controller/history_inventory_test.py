"""Check offline inventory counts, retention boundaries and SQLite snapshots."""

from contextlib import closing
import json
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch


TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))
from archive_history import configure
from history_inventory import inspect_archive
from history_storage import archive_settings


NOW = 1_700_000_000
CUTOFF = NOW - 86400
CUBE = "grova-core-001122334455"
BOOT = "ab" * 8


class HistoryInventoryTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "board #1.sqlite"

    def test_cli_inspects_an_empty_archive_without_creating_a_missing_one(self):
        args = [sys.executable, TOOLS / "archive_history.py", "inspect", self.path]
        result = subprocess.run(args, capture_output=True, text=True)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertFalse(result.stdout)
        self.assertFalse(self.path.exists())
        configure(self.path, "table", 1, NOW)
        result = subprocess.run(args, check=True, capture_output=True, text=True)
        report = json.loads(result.stdout)
        self.assertEqual(report["controller"], "table")
        self.assertEqual(report["archive_version"], 3)
        self.assertNotIn("max_kib", report)
        self.assertIsNone(report["storage"]["growth_pages"])
        self.assertEqual(report["series"], [])

    def test_retained_series_separate_gaps_ages_identities_and_units(self):
        configure(self.path, "table", 1, NOW)
        with closing(sqlite3.connect(self.path)) as db, db:
            db.executemany("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?)", [
                (CUTOFF-1, "old", "t", "C", "sensor", 0, 10, None, None, None),
                (CUTOFF, "s", "t", "C", "sensor", 1, 0, 0, CUBE, BOOT),
                (CUTOFF+1, "s", "t", "C", "sensor", 2, None, None, CUBE, BOOT),
                (CUTOFF+2, "s", "t", "F", "sensor", 3, 70, 5, None, None),
                (NOW, "a", "level", "%", "output", 4, 0, None, None, None),
                (NOW, "s", "t", "C", "sensor", 4, 23, None, None, None),
                (NOW+1, "future", "t", "C", "sensor", 5, 24, None, None, None),
            ])
        original = self.path.read_bytes()
        report = inspect_archive(self.path, NOW)
        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(report["retained_from_epoch_s"], CUTOFF)
        self.assertEqual(report["retained_points"], 5)
        self.assertEqual(report["expired_points"], 1)
        self.assertEqual(report["future_points"], 1)
        self.assertEqual([(r["source"], r["unit"]) for r in report["series"]],
                         [("a", "%"), ("s", "C"), ("s", "F")])
        self.assertEqual(report["series"][1], dict(
            source="s", signal="t", unit="C", kind="sensor", first_epoch_s=CUTOFF, last_epoch_s=NOW,
            measured_points=2, missing_points=1, identified_points=2, timed_points=1))
        self.assertNotIn(CUBE, json.dumps(report))
        self.assertNotIn(BOOT, json.dumps(report))

    def test_detects_silent_intervals_and_null_runs_per_board_without_extrapolating(self):
        configure(self.path, "table", 1, NOW)
        other = "grova-core-223344556677"
        with closing(sqlite3.connect(self.path)) as db, db:
            db.executemany("INSERT INTO points VALUES(?, 's','t','C','sensor',1,?,NULL,?,?)", [
                (CUTOFF - 1, 21, CUBE, BOOT),
                (NOW - 1800, None, CUBE, BOOT), (NOW - 1500, 0, CUBE, BOOT),
                (NOW - 1350, 23, other, BOOT), (NOW - 1100, 18, CUBE, "01" * 8),
                (NOW - 1070, None, CUBE, BOOT), (NOW - 900, None, CUBE, BOOT),
                (NOW - 800, None, CUBE, BOOT), (NOW + 1, 20, CUBE, BOOT),
            ])
        report = inspect_archive(self.path, NOW)
        row, = report["interruptions"]
        self.assertEqual(row["count"], 3)
        self.assertEqual(row["longest"], dict(from_epoch_s=NOW - 1500, to_epoch_s=NOW - 1100, seconds=400))
        self.assertNotIn(CUBE, json.dumps(report))
        self.assertEqual(inspect_archive(self.path, NOW, 301)["interruptions"][0]["count"], 1)
        self.assertEqual(inspect_archive(self.path, NOW, 401)["interruptions"], [])
        for invalid in (False, 0, -4, 3.5):
            with self.assertRaises(ValueError):
                inspect_archive(self.path, NOW, invalid)

    def test_free_pages_are_separate_from_room_to_grow(self):
        with closing(sqlite3.connect(self.path)) as db:
            db.execute("PRAGMA auto_vacuum=NONE")
        configure(self.path, "table", 1, NOW, max_kib=257)
        with closing(sqlite3.connect(self.path)) as db, db:
            db.executemany("INSERT INTO points VALUES(?, 's', 't', 'C', 'sensor', 1, 20, NULL, NULL, NULL)",
                           ((NOW-i,) for i in range(1000)))
            db.execute("DELETE FROM points")
        report = inspect_archive(self.path, NOW)
        storage = report["storage"]
        self.assertEqual(report["max_kib"], 257)
        self.assertEqual(storage["database_bytes"], self.path.stat().st_size)
        self.assertGreater(storage["reusable_pages"], 0)
        self.assertEqual(storage["allocated_pages"] + storage["growth_pages"],
                         257 * 1024 // storage["page_bytes"])
        configure(self.path, "table", 1, NOW, max_kib=0)
        self.assertIsNone(inspect_archive(self.path, NOW)["storage"]["growth_pages"])

    def test_inspection_does_not_migrate_legacy_rows(self):
        for version in (1, 2):
            with self.subTest(version=version):
                path = self.path.with_suffix(f".v{version}")
                with closing(sqlite3.connect(path)) as db, db:
                    db.executescript(f"""
                        PRAGMA application_id=0x47524831;
                        PRAGMA user_version={version};
                        CREATE TABLE settings(id INTEGER PRIMARY KEY,controller TEXT,days INTEGER);
                        INSERT INTO settings VALUES(1,'table',1);
                        CREATE TABLE points(epoch INTEGER,source TEXT,signal TEXT,unit TEXT,
                            kind TEXT,uptime INTEGER,value REAL,PRIMARY KEY(epoch,source,signal)) WITHOUT ROWID;
                        INSERT INTO points VALUES({NOW},'s','t','C','sensor',50,18);
                    """)
                    if version == 2:
                        db.execute("ALTER TABLE points ADD COLUMN sample_age_ms INTEGER DEFAULT 5")
                original = path.read_bytes()
                report = inspect_archive(path, NOW)
                self.assertEqual(report["archive_version"], version)
                self.assertEqual(report["series"][0]["identified_points"], 0)
                self.assertEqual(report["series"][0]["timed_points"], version - 1)
                self.assertEqual(path.read_bytes(), original)

    def test_wal_writer_cannot_change_retention_between_settings_and_points(self):
        configure(self.path, "table", 1, NOW)
        with closing(sqlite3.connect(self.path)) as writer:
            writer.execute("PRAGMA journal_mode=WAL")

            def read_then_commit(reader):
                result = archive_settings(reader)
                with writer:
                    writer.execute("UPDATE settings SET days=2")
                    writer.execute("INSERT INTO points VALUES(?, 's','t','C','sensor',1,20,NULL,NULL,NULL)", (NOW,))
                return result

            with patch("history_inventory.archive_settings", side_effect=read_then_commit):
                old = inspect_archive(self.path, NOW)
            new = inspect_archive(self.path, NOW)
        self.assertEqual((old["retention_days"], old["retained_points"]), (1, 0))
        self.assertEqual((new["retention_days"], new["retained_points"]), (2, 1))

    def test_invalid_archive_settings_or_limit(self):
        configure(self.path, "table", 1, NOW, max_kib=256)
        for change in ("UPDATE settings SET days=0", "UPDATE settings SET days=1,max_kib=1",
                       "PRAGMA user_version=9"):
            with closing(sqlite3.connect(self.path)) as db, db:
                db.execute(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                inspect_archive(self.path, NOW)

    def test_invalid_stored_points_are_rejected_even_outside_the_window(self):
        configure(self.path, "table", 1, NOW)
        for epoch in (CUTOFF-1, NOW, NOW+1):
            with closing(sqlite3.connect(self.path)) as db, db:
                db.execute("DELETE FROM points")
                db.execute("INSERT INTO points VALUES(?, 's','t','C','sensor',1,NULL,NULL,?,NULL)", (epoch, CUBE))
            with self.subTest(epoch=epoch), self.assertRaisesRegex(ValueError, "identity"):
                inspect_archive(self.path, NOW)


if __name__ == "__main__":
    unittest.main()
