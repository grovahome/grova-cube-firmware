"""Test the development gate and independent stage selection without contacting a board."""

from datetime import datetime, timedelta, timezone
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_long_workloads as workloads
from founder_matrix import ROADMAP, TOTAL, parse_matrix
import soak_audit_test


OPENED = "2030-01-01T00:00:00Z"
STAGES = {"72h": 259200, "7d": 604800, "30d": 2592000}
RUNS = [(stage, stage) for stage in STAGES]
FIRST = "| TEST-000 | P0 | Software tested · H | scope | — | approach | criteria | tests | hardware |"
READY = "## Feature matrix\n" + "\n".join(FIRST.replace("TEST-000", f"TEST-{i:03}") for i in range(TOTAL))
BLOCKED = READY.replace("Software tested", "Partially implemented", 1)


def result(stage, start_day, verdict="PASS"):
    start = datetime(2030, 1, 1, tzinfo=timezone.utc) + timedelta(days=start_day)
    end = start + timedelta(seconds=STAGES[stage])
    return {"qualification": verdict, "firmware": "example", "status_errors": int(verdict != "PASS"),
            "recorded_duration_s": STAGES[stage], "failed_checks": {},
            "replayed_gap_windows_s": {"started_at_utc": start.isoformat()}, "finished_at_utc": end.isoformat()}


class LongWorkloadsTest(unittest.TestCase):
    def setUp(self):
        self.reports = {stage: result(stage, day) for stage, day in zip(STAGES, (0, 3, 10))}

    def replay(self, folder, series, long_stage):
        self.assertEqual(folder, Path(long_stage))
        self.assertFalse(series)
        return self.reports[long_stage]

    def test_published_matrix_is_read_by_the_cli(self):
        rows = parse_matrix(ROADMAP.read_text(encoding="utf-8"))
        self.assertEqual(len(rows), 117)
        pending = sorted(i for i, row in rows.items()
                         if row[2].split(" · ")[0] not in ("Software tested", "Hardware validated"))
        process = subprocess.run([sys.executable, workloads.__file__], capture_output=True, text=True)
        self.assertEqual(process.returncode, 2 if pending else 0)
        data = json.loads(process.stdout)
        self.assertEqual(data["pending"], pending)
        self.assertEqual(data["developed"], len(rows) - len(pending))
        self.assertEqual(data["workload_result"], "NOT_EVALUATED")
        self.assertEqual({name: row["duration_s"] for name, row in data["stages"].items()}, STAGES)

    def test_only_feature_rows_count_and_bad_rows_never_open_the_gate(self):
        text = f"117/117 developed\n{FIRST}\n{BLOCKED}\n## Another section\n{FIRST}"
        self.assertEqual(workloads.preflight(text)["pending"], ["TEST-000"])
        for bad in (READY.replace("TEST-000", "TEST-001"), READY.split("\n", 2)[0],
                    READY.replace("P0", "P9", 1), READY.replace("tests |", "", 1),
                    READY.replace("Software tested", "Software maybe", 1), READY.replace("· H", "· ?", 1),
                    READY + "|", READY[:-1], READY + "\n## Feature matrix"):
            with self.assertRaises(ValueError):
                workloads.preflight(bad)

    def test_pending_development_prevents_any_workload_evaluation(self):
        with patch.object(workloads, "audit") as audit:
            report, code = workloads.check(BLOCKED, RUNS, OPENED)
            audit.assert_not_called()
        self.assertEqual((code, report["development_gate"]), (2, "BLOCKED"))
        self.assertEqual(report["developed"], 116)
        self.assertEqual(report["stages"]["72h"]["result"], "NOT_EVALUATED")

    def test_eligible_does_not_mean_qualified(self):
        report, code = workloads.check(READY.replace("Software tested · H", "Hardware validated", 1))
        self.assertEqual((code, report["development_gate"]), (0, "READY"))
        self.assertEqual(report["workload_result"], "NOT_EVALUATED")

    def test_three_distinct_replays_needed_in_any_order(self):
        with patch.object(workloads, "audit", side_effect=self.replay) as audit:
            report, code = workloads.check(READY, reversed(RUNS), OPENED)
            self.assertEqual((code, report["workload_result"]), (0, "PASS"))
            self.assertEqual(audit.call_count, 3)
            report, code = workloads.check(READY, RUNS[:2], OPENED)
            self.assertEqual((code, report["workload_result"]), (2, "INCOMPLETE"))
            self.assertEqual(report["stages"]["30d"]["result"], "NOT_SUBMITTED")

    def test_failed_or_aborted_stage_is_retained(self):
        self.reports["7d"] = result("7d", 3, "BLOCKED")
        stage = self.reports["7d"]
        stage["last_record_at_utc"] = stage.pop("finished_at_utc")
        with patch.object(workloads, "audit", side_effect=self.replay):
            report, code = workloads.check(READY, RUNS, OPENED)
            self.assertEqual((code, report["workload_result"]), (2, "INCOMPLETE"))
            self.assertEqual(report["stages"]["7d"]["result"], "BLOCKED")
            self.reports["30d"] = result("30d", 10, "FAIL")
            report, code = workloads.check(READY, RUNS, OPENED)
            self.assertEqual((code, report["workload_result"]), (1, "FAIL"))
            self.assertEqual(report["stages"]["30d"]["status_errors"], 1)

    def test_no_historical_or_overlapping_credit(self):
        with patch.object(workloads, "audit", side_effect=self.replay):
            for bad in (result("7d", -1), result("7d", 2), dict(result("7d", 3), finished_at_utc=None),
                        dict(result("7d", 3), finished_at_utc="2030-01-04T00:00:00Z")):
                self.reports["7d"] = bad
                with self.assertRaises(ValueError):
                    workloads.check(READY, RUNS, OPENED)

    def test_date_stage_and_repeat_validation(self):
        for runs, since in (RUNS, None), (RUNS, "2030-01-01"), (RUNS * 2, OPENED), ([("24h", ".")], OPENED):
            with self.assertRaises(ValueError):
                workloads.check(READY, runs, since)

    def test_real_auditor_rejects_relabelled_24h_plan_and_truncated_run(self):
        start, sample = soak_audit_test.SoakAuditTest.stage_start()
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in ("report.json", "result.json"):
                (root / name).write_text("{}")
            for duration in (86400, STAGES["72h"]):
                start["duration_s"] = duration
                (root / "perf-003.jsonl").write_text(json.dumps(start) + "\n" + json.dumps(sample) + "\n")
                with self.assertRaises(ValueError):
                    workloads.check(READY, [("72h", root)], "2026-01-01T00:00:00Z")


if __name__ == "__main__":
    unittest.main()
