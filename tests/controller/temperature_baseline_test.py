"""Verify evidence gating, UTC boundaries and equal weighting of archived temperature."""

from contextlib import closing
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from archive_history import configure
from temperature_baseline import baseline, evaluate, DAY, WINDOW
from review_temperature_reference import decide, history, proposal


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

    def test_bad_capture_times_cannot_complete_a_temperature_bin(self):
        offsets = [b * 300 + s * 30 for b in range(6) for s in range(8)]
        for day in (1, 2, 3):
            self.put(day, offsets, 25)
        start = NOW - 3 * DAY
        for delta, uptime in ((0, -1), (0, 2**32), (0, 0.5), (0.5, 0), (0, 0), (0, 2**32 - 1)):
            with self.subTest(delta=delta, uptime=uptime):
                with closing(sqlite3.connect(self.path)) as db, db:
                    db.execute("UPDATE points SET epoch=?, uptime=? WHERE epoch>=? AND epoch<?",
                               (start + delta, uptime, start, start + 1))
                report = self.read()
                block = report["prior_days"][-3]
                valid = delta == 0 and uptime in (0, 2**32 - 1)
                self.assertEqual(block["observed_slots"], 48 if valid else 47)
                self.assertEqual(block["qualified_bins"], 6 if valid else 5)
                self.assertEqual(report["reference_c"], 25 if valid else None)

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

    def test_daily_evaluation_uses_only_prior_qualified_blocks(self):
        def score(count=3):
            return evaluate(self.path, CUBE, SOURCE, NOW, NOW + WINDOW, count)
        for day, temperature in [(6, 18), (5, 20), (4, 22), (2, 24), (0, 28)]:
            self.put(day, range(0, WINDOW, 30), temperature)
        self.put(1, range(0, 300, 30), 100)
        report = score()
        first, missing, last = report["daily_blocks"]
        self.assertEqual((first["training_days"], first["reference_c"], first["error_c"]), (3, 20, -4))
        self.assertEqual((missing["observed_c"], missing["error_c"], missing["qualified_bins"]), (None, None, 1))
        self.assertEqual((last["reference_c"], last["observed_c"], last["error_c"]), (21, 28, -7))
        self.assertEqual((report["scored_days"], report["mean_error_c"], report["mean_absolute_error_c"],
                          report["max_absolute_error_c"]), (2, -5.5, 5.5, 7))
        configure(self.path, "fixture", 1, NOW + WINDOW)
        self.assertEqual(score()["scored_days"], 0)
        self.assertIsNone(score()["mean_error_c"])

    def test_previous_day_and_weekly_reference_score_identical_eligible_days(self):
        for day, value in ((6, 16), (5, 18), (4, 20), (2, 22), (1, 24), (0, 26)):
            self.put(day, range(0, WINDOW, 30), value)
        report = evaluate(self.path, CUBE, SOURCE, NOW, NOW + WINDOW, 3)
        unpaired, middle, last = report["daily_blocks"]
        self.assertIsNone(unpaired["previous_day_error_c"])
        self.assertEqual(unpaired["error_c"], -4)
        self.assertEqual(last["training_block_epochs"], [last["start_epoch"] - d * DAY for d in (6, 5, 4, 2, 1)])
        self.assertEqual((middle["previous_day_c"], last["previous_day_c"]), (22, 24))
        self.assertEqual(report["scored_days"], 3)
        self.assertEqual(report["paired_comparison"], {"scored_days": 2, "reference_mae_c": 5.5, "previous_day_mae_c": 2})
        empty = evaluate(self.path, CUBE, SOURCE, NOW - 2 * DAY, NOW + WINDOW, 1)["paired_comparison"]
        self.assertEqual(empty, {"scored_days": 0, "reference_mae_c": None, "previous_day_mae_c": None})

    def test_daily_evaluation_rejects_incomplete_or_unbounded_requests(self):
        for at, count in [(NOW, 1), (NOW - DAY, 0), (NOW - DAY, 32)]:
            with self.subTest(at=at, count=count), self.assertRaises(ValueError):
                evaluate(self.path, CUBE, SOURCE, at, NOW + 1, count)

    def test_proposal_gates_and_stale_evidence(self):
        offsets = range(0, WINDOW, 30)
        reviews = self.path.with_name("reviews.sqlite")
        def preview(spread=1.0):
            return proposal(self.path, CUBE, SOURCE, spread, NOW)
        for day in range(2, 6):
            self.put(day, offsets, 22)
        self.assertEqual(preview()["status"], "insufficient_days")
        self.put(6, offsets, 22)
        self.assertEqual(preview()["status"], "missing_previous_day")
        self.put(1, offsets, 24)
        self.assertEqual(preview()["status"], "conflicting_days")
        ready = preview(2)
        self.assertEqual(ready["status"], "proposed")
        self.put(7, offsets, 23)
        changed = preview(2)
        with self.assertRaises(ValueError):
            decide(reviews, changed, ready["id"], "accept", lambda: NOW)
        with self.assertRaises(ValueError):
            decide(reviews, changed, changed["id"], "accept", lambda: NOW + WINDOW)
        self.assertEqual(history(reviews, CUBE, SOURCE), [])

    def test_concurrent_conflicting_reviews_and_independent_check(self):
        for day in range(1, 8):
            self.put(day, range(0, WINDOW, 30), 20)
        self.put(0, range(0, WINDOW, 30), 20.25)
        result = proposal(self.path, CUBE, SOURCE, 1, NOW + 60)
        self.assertEqual(result["proposed_value_c"], 20)
        reviews = self.path.with_name("reviews.sqlite")
        def attempt(action):
            try:
                return decide(reviews, result, result["id"], action, lambda: NOW + 60)["decision"]
            except ValueError as error:
                self.assertIn("different decision", str(error))
                return None
        with ThreadPoolExecutor(max_workers=2) as pool:
            outcomes = list(pool.map(attempt, ("accept", "reject")))
        self.assertEqual(outcomes.count(None), 1)
        records = history(reviews, CUBE, SOURCE)
        self.assertEqual(len(records), 1)
        self.assertIn(records[0]["decision"], outcomes)
        # The next day's baseline exposes the independently held-out block as its latest prior day.
        observed = baseline(self.path, CUBE, SOURCE, NOW + DAY, NOW + DAY)["prior_days"][-1]["mean_c"]
        self.assertEqual(observed - result["proposed_value_c"], .25)

    def test_review_history_and_retry_reject_damaged_evidence(self):
        for day in range(1, 8):
            self.put(day, range(0, WINDOW, 30), 20)
        result = proposal(self.path, CUBE, SOURCE, 1, NOW + 60)
        reviews = self.path.with_name("reviews.sqlite")
        def retry():
            return decide(reviews, result, result["id"], "accept", lambda: NOW + 60)
        with self.assertRaises(ValueError):
            decide(reviews, dict(result, max_spread_c=2), result["id"], "accept", lambda: NOW + 60)
        self.assertFalse(reviews.exists())
        receipt = retry()
        raw = json.dumps(receipt)
        for change in (dict(decision="invalid"), dict(reviewed_epoch=NOW-1), dict(reviewed_epoch=NOW+WINDOW),
                       dict(proposal=dict(result, proposed_value_c=21)),
                       dict(proposal=dict(result, evidence=dict(result["evidence"], qualified_days=5))),
                       dict(proposal=None)):
            with self.subTest(fields=list(change)):
                altered = json.dumps(dict(receipt, **change))
                with closing(sqlite3.connect(reviews)) as db, db:
                    db.execute("UPDATE reviews SET receipt=?", (altered,))
                with self.assertRaises(ValueError):
                    history(reviews, CUBE, SOURCE)
                with self.assertRaises(ValueError):
                    retry()
                with closing(sqlite3.connect(reviews)) as db:
                    self.assertEqual(db.execute("SELECT receipt FROM reviews").fetchone()[0], altered)
        # A valid proposal digest still cannot identify a different journal row.
        with closing(sqlite3.connect(reviews)) as db, db:
            db.execute("UPDATE reviews SET receipt=?, cube=?", (raw, OTHER))
        with self.assertRaises(ValueError):
            history(reviews, OTHER, SOURCE)

    def test_review_cli_is_offline_replayable_and_scoped(self):
        for day in range(1, 8):
            self.put(day, range(0, WINDOW, 30), 19 + day / 4)
        reviews = self.path.with_name("review.sqlite")
        original = self.path.read_bytes()
        script = Path(__file__).resolve().parents[2] / "tools/review_temperature_reference.py"
        # Keep all CLI processes in one deterministic UTC half-hour.
        bootstrap = ("import runpy,sys,time;time.time=lambda:" + str(NOW + 60) +
                     ";sys.path.insert(0,sys.argv.pop(1));runpy.run_path(sys.argv.pop(1),run_name='__main__')")
        def cli(action, *options, ok=True):
            args = [sys.executable, "-c", bootstrap, str(script.parent), str(script), action,
                    "--cube-id", CUBE, "--source", SOURCE]
            if action != "history":
                args.extend(["--archive", str(self.path), "--max-spread-c", "2"])
            result = subprocess.run([*args, *options], capture_output=True)
            self.assertEqual(result.returncode == 0, ok, result.stderr)
            return json.loads(result.stdout) if ok else None
        item = cli("preview")
        self.assertEqual(item["proposed_value_c"], 20)
        journal = ["--reviews", str(reviews)]
        self.assertEqual(cli("history", *journal), [])
        self.assertFalse(reviews.exists())
        cli("accept", *journal, "--id", "outdated", ok=False)
        self.assertFalse(reviews.exists())
        receipt = cli("accept", *journal, "--id", item["id"])
        self.assertEqual(receipt["decision"], "accept")
        self.assertEqual(cli("accept", *journal, "--id", item["id"]), receipt)
        self.assertEqual(cli("preview", *journal)["status"], "already_reviewed")
        cli("reject", *journal, "--id", item["id"], ok=False)
        self.assertEqual(cli("history", *journal), [receipt])
        self.assertEqual(history(reviews, OTHER, SOURCE), [])
        self.assertEqual(history(reviews, CUBE, "other"), [])
        rejected = cli("reject", "--reviews", str(self.path.with_name("other.sqlite")), "--id", item["id"])
        self.assertEqual(rejected["decision"], "reject")
        cli("reject", "--reviews", str(self.path), "--id", item["id"], ok=False)
        self.assertEqual(self.path.read_bytes(), original)

        self.put(1, [5], 24)
        updated = cli("preview", *journal)
        self.assertEqual((updated["status"], updated["current_status"]), ("prior_review_differs", "proposed"))
        self.assertNotEqual(updated["id"], item["id"])
        self.assertNotIn("decision", updated)
        self.assertEqual(updated["prior_review"], {"id": item["id"], "decision": "accept", "value_c": 20,
                                                  "reviewed_epoch": NOW + 60})
        cli("accept", *journal, "--id", updated["id"], ok=False)
        configure(self.path, "fixture", 1, NOW + 60)
        unavailable = cli("preview", *journal)
        self.assertEqual((unavailable["status"], unavailable["current_status"]),
                         ("prior_review_differs", "insufficient_days"))
        self.assertNotIn("decision", unavailable)
        self.assertNotIn("id", unavailable)
        self.assertEqual(cli("history", *journal), [receipt])


if __name__ == "__main__":
    unittest.main()
