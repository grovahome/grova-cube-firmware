"""Verify evidence gating, UTC boundaries and equal weighting of archived temperature."""

from contextlib import closing
from pathlib import Path
import sqlite3
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from archive_history import configure
from temperature_baseline import baseline, DAY, WINDOW


CUBE = "grova-core-001122334455"
OTHER = "grova-core-AABBCCDDEEFF"
SOURCE = "SHT4x@ch2/0x44"
NOW = 20000 * DAY + WINDOW


class TemperatureBaselineTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "history.sqlite"
        configure(self.path, "fixture", 10, NOW)

    def put(self, day, offsets, value, cube=CUBE, source=SOURCE, age=0, boot="12" * 8):
        with closing(sqlite3.connect(self.path)) as db, db:
            db.executemany("INSERT INTO points VALUES(?,?,?,?,?,?,?,?,?,?)", (
                (NOW - day * DAY + offset, source, "climate.temperature_c", "C", "sensor",
                 offset * 1000, value, age, cube, boot) for offset in offsets))

    def read(self, at=NOW):
        return baseline(self.path, CUBE, SOURCE, at, NOW)

    def test_equal_day_bin_and_slot_weights(self):
        self.put(1, range(0, WINDOW, 30), 18)
        self.put(2, range(0, WINDOW, 30), 21)
        self.put(7, range(0, WINDOW, 30), 24)
        # The sixth second shares the first slot with 18; it is not a new period.
        self.put(1, [6], 30)
        self.put(0, [0], 99)
        self.put(8, range(0, WINDOW, 30), 99)
        result = self.read()
        self.assertEqual(result["qualified_days"], 3)
        self.assertAlmostEqual(result["reference_c"], (18 + 6 / 60 + 21 + 24) / 3)
        self.assertEqual(result["coverage_score"], 3 / 7)
        self.assertEqual(result["prior_days"][-1]["observed_slots"], 60)
        self.assertAlmostEqual(result["qualified_day_mean_range_c"][0], 18.1)
        self.assertEqual(result["qualified_day_mean_range_c"][1], 24)

    def test_each_bin_needs_distinct_slots_and_physical_evidence(self):
        self.put(1, range(0, WINDOW, 30), 20)
        self.put(2, range(0, WINDOW, 30), 20)
        offsets = [b * 300 + s * 30 for b in range(6) for s in range(8)]
        self.put(3, offsets[:-1], 22)
        self.put(3, range(1, 25), 22)
        self.put(4, range(0, WINDOW, 30), 30, cube=OTHER)
        self.put(5, range(0, WINDOW, 30), 30, source="other")
        self.put(6, range(0, WINDOW, 30), 30, age=None)
        self.put(7, range(0, WINDOW, 30), 30, boot="invalid")
        result = self.read()
        self.assertIsNone(result["reference_c"])
        self.assertEqual(result["qualified_days"], 2)
        self.assertEqual(result["prior_days"][-3]["qualified_bins"], 5)
        self.put(3, offsets[-1:], 22)
        self.assertAlmostEqual(self.read()["reference_c"], 62 / 3)

    def test_sample_age_places_point_and_saved_retention_applies(self):
        offsets = [i * 30 for i in range(60)]
        self.put(1, offsets, 20, age=500)
        self.put(1, [WINDOW], 20, age=500)
        self.assertEqual(self.read()["prior_days"][-1]["observed_slots"], 60)
        self.put(2, offsets, 20)
        self.put(3, offsets, 20)
        configure(self.path, "fixture", 2, NOW)
        self.assertIsNone(self.read()["reference_c"])
        with self.assertRaises(ValueError):
            self.read(NOW + 1)


if __name__ == "__main__":
    unittest.main()
