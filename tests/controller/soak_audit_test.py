"""Verify Board 2 report reconciliation distinguishes a failed run from inconsistent evidence."""

import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from audit_board2_soak import reconcile, verify_pretest


class SoakAuditTest(unittest.TestCase):
    def setUp(self):
        self.replay = {"terminal_record": "finished", "completion_failure": None, "firmware": ".310",
                       "firmware_elf_sha256": "a" * 64, "boot_session_id": "b" * 16,
                       "cube_id": "grova-core-7C4FADB7F400", "samples": 2881, "errors": 0,
                       "uptime_discontinuities": 0, "unhealthy_samples": 0, "recorded_duration_s": 86400.1,
                       "max_sample_gap_s": 30.1, "max_workload_route_gaps_s": {"history/live": 270.1},
                       "history_workload": {"routes": ["live"], "errors": 0}, "snapshot_workload": {"routes": [], "errors": 0},
                       "workload_route_gap_checks": {"history/live": {"passed": True}}}
        self.result = {"result": "PASS", "report_exit": 0, "recorder_exit": 0}

    def test_pass_and_consistent_failure(self):
        server = dict(self.replay)
        replay = {**self.replay, "new_diagnostic": 3}
        self.assertEqual(reconcile(server, self.result, replay, 0)["qualification"], "PASS")
        replay["errors"] = 1
        result = {"result": "FAIL", "report_exit": 1, "recorder_exit": 1}
        self.assertEqual(reconcile(replay, result, replay, 1)["qualification"], "FAIL")
        # Route timing alone can fail the report while the recorder exits successfully.
        replay["errors"] = 0
        result["recorder_exit"] = 0
        self.assertEqual(reconcile(replay, result, replay, 1)["qualification"], "FAIL")

    def test_history_failure_without_status_failure(self):
        self.replay["history_workload"]["errors"] = 1
        result = {"result": "FAIL", "report_exit": 1, "recorder_exit": 1}
        self.assertEqual(reconcile(self.replay, result, self.replay, 1)["qualification"], "FAIL")

    def test_pretest_contract(self):
        image = {"firmware_version": ".327", "firmware_elf_sha256": "a" * 64}
        start = {"firmware": ".327", "expected_elf_sha256": "a" * 64, "duration_s": 2100,
                 "interval_s": 27, "status_encoding": "alternating", "planned_route_gap_s": 300.0,
                 "expected_equipment_sha256": "b" * 64}
        verify_pretest(start, image)
        for key, wrong in (("firmware", ".310"), ("expected_elf_sha256", "c" * 64), ("duration_s", 86400),
                           ("interval_s", 30), ("status_encoding", "identity"), ("planned_route_gap_s", None),
                           ("expected_equipment_sha256", None)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                verify_pretest({**start, key: wrong}, image)

    def test_mutated_missing_or_partial_evidence(self):
        for field, wrong in (("samples", 2000), ("errors", False), ("workload_route_gap_checks", {}),
                             ("max_workload_route_gaps_s", {}), ("terminal_record", None)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                reconcile({**self.replay, field: wrong}, self.result, self.replay, 0)
        for bad_result in ({"recorder_exit": False}, {"report_exit": 1}, {"result": "FAIL"}):
            with self.assertRaises(ValueError):
                reconcile(self.replay, {**self.result, **bad_result}, self.replay, 0)
        with self.assertRaisesRegex(ValueError, "valid finished"):
            reconcile(self.replay, self.result, {**self.replay, "completion_failure": "short_recording"}, 1)


if __name__ == "__main__":
    unittest.main()
