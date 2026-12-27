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

    def test_planning_preserves_the_gate_and_uses_the_audited_route_rotation(self):
        with patch.object(workloads, "audit") as audit:
            report, code = workloads.prepare(BLOCKED)
            audit.assert_not_called()
        self.assertEqual((code, report["development_gate"], report["workload_result"]), (2, "BLOCKED", "NOT_EVALUATED"))
        plan = report["preparation"]
        start, _ = soak_audit_test.SoakAuditTest.stage_start()
        for key in ("history_routes", "snapshot_routes", "history_series", "interval_s", "planned_route_gap_s",
                    "status_encoding", "min_valid_sensors", "required_sensor_sources", "require_zero_analog_setpoints"):
            self.assertEqual(plan[key], start[key])
        self.assertTrue(set(plan["required_recording_fields"]).issubset(start))
        self.assertEqual((plan["nominal_rotation_s"], plan["rotation_margin_s"]), (270, 30))
        self.assertEqual(plan["combined_duration_s"], 40 * 86400)
        self.assertNotIn("estimated_bytes", plan)
        self.assertNotIn("free_bytes", plan)
        for name, days, requests in (("72h", 0, 9600), ("7d", 3, 22400), ("30d", 10, 96000)):
            row = report["stages"][name]
            self.assertEqual(row["offset_s"], days * 86400)
            self.assertEqual(row["nominal_route_requests"], requests)
            self.assertEqual(row["nominal_status_attempts"], requests + 1)
            self.assertEqual(row["nominal_full_rotations"], requests // 10)
            self.assertEqual(row["result"], "NOT_SUBMITTED")
        with patch.object(workloads, "STATUS_INTERVAL_S", 30):
            report, code = workloads.prepare(READY)
            self.assertEqual((code, report["preparation"]["issues"]), (2, ["no_rotation_margin"]))

    def test_storage_planning_is_read_only_and_flags_collisions_and_shortfalls(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(workloads, "disk_usage") as usage:
            root = Path(folder)
            usage.return_value.free = budget = 128003 * 100
            report, code = workloads.prepare(READY, storage=root, bytes_per_interval=100)
            self.assertEqual(code, 0)
            self.assertEqual(report["preparation"]["estimated_bytes"], budget)
            self.assertEqual(report["stages"]["72h"]["estimated_bytes"], 960100)
            self.assertEqual(report["workload_result"], "NOT_EVALUATED")
            self.assertEqual(list(root.iterdir()), [])
            (root / "7d").mkdir()
            (root / "30d").write_bytes(b"untouched")
            usage.return_value.free -= 1
            report, code = workloads.prepare(READY, storage=root, bytes_per_interval=100)
            self.assertEqual((code, report["development_gate"]), (2, "READY"))
            self.assertEqual(report["preparation"]["occupied_stage_paths"], ["7d", "30d"])
            self.assertEqual(report["preparation"]["issues"], ["stage_paths_in_use", "estimate_exceeds_free_space"])
            self.assertEqual((root / "30d").read_bytes(), b"untouched")
            for path in (root / "30d", root / "missing"):
                with self.assertRaises(ValueError):
                    workloads.prepare(READY, storage=path)
            for value in (0, -1, True, 1.5):
                with self.assertRaises(ValueError):
                    workloads.prepare(READY, bytes_per_interval=value)

    def test_preparation_cli_is_distinct_from_audit(self):
        args = [sys.executable, workloads.__file__]
        result = subprocess.run([*args, "--prepare", "--bytes-per-interval", "1024"], capture_output=True)
        report = json.loads(result.stdout)
        self.assertEqual(result.returncode, 2 if report["pending"] else 0)
        self.assertEqual(report["preparation"]["estimated_bytes"], 128003 * 1024)
        for options in (["--storage", "."], ["--bytes-per-interval", "100"], ["--prepare", "--action-since", OPENED],
                        ["--prepare", "--run", "72h", "."], ["--prepare", "--bytes-per-interval", "0"]):
            result = subprocess.run([*args, *options], capture_output=True)
            self.assertEqual((result.returncode, result.stdout), (2, b""))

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
