"""Verify Board 2 report reconciliation distinguishes a failed run from inconsistent evidence."""

import hashlib
import json
import sys
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from audit_board2_soak import BOARD, HISTORY, REQUIRED_SENSORS, SNAPSHOTS, audit, check_interim_snapshot, confirm_qualification_start, counter_window, explain_gaps, gap_attempt, reconcile, verify_pretest


class SoakAuditTest(unittest.TestCase):
    def test_gap_window_reports_firmware_bytes_without_attributing_shared_requests(self):
        detail = {"reason": "deadline", "phase": "body", "requested_bytes": 100, "accepted_bytes": 61}
        before = {"cube_id": BOARD, "boot_session_id": "ab"*8, "status_http_send_failures": 1,
                  "status_http_timing": {"response_count": 9}}
        after = {**before, "status_http_send_failures": 2, "status_http_timing": {"response_count": 13},
                 "last_status_write_failure": detail}
        evidence = counter_window(before, after, "status")
        self.assertEqual((evidence["response_delta"], evidence["firmware_write_failure"]), (4, detail))
        for failures in (1, 3):
            self.assertNotIn("firmware_write_failure", counter_window(before, dict(after, status_http_send_failures=failures), "status"))
        for count in (True, 7, 2**32 - 1):
            self.assertNotIn("response_delta", counter_window(before, dict(after, status_http_timing={"response_count": count}), "status"))
        self.assertIsNone(counter_window(before, dict(after, boot_session_id="bc"*8), "status"))

    def test_body_interrupt_is_distinct_from_missing_headers(self):
        row = {"status": 200, "reason": "TimeoutError", "received_bytes": 3,
               "body_read_interrupted": True, "transport_error": "timeout"}
        self.assertEqual(gap_attempt(row)["observation"], "body_read_interrupted")
        self.assertEqual(gap_attempt(dict(row, advertised_bytes=10))["observation"], "incomplete_body")
        self.assertEqual(gap_attempt(dict(row, advertised_bytes=3))["observation"], "body_read_interrupted")
        self.assertEqual(gap_attempt({"reason": "TimeoutError"})["observation"], "no_http_status_recorded")

    def test_gap_evidence_distinguishes_missing_attempt_from_short_or_uncoded_reply(self):
        boot = "ab" * 8
        def sample(elapsed, failures, session=boot):
            return {"type": "sample", "elapsed_s": elapsed, "boot_session_id": session, "cube_id": BOARD,
                    "status_http_send_failures": failures, "untouched_http_routes": {"history": ["weekly"]}}
        evidence = {"replayed_gap_windows_s": {"started_at_utc": None, "status_elapsed": [0, 54],
                    "status_wall_clock": None, "routes_elapsed": {"history/weekly": [0, 540], "snapshot/events": [0, 540]}}}
        short = {"type": "error", "elapsed_s": 27, "status": 200, "reason": "body_length",
                 "received_bytes": 10, "advertised_bytes": 14}
        error = {"type": "history_request", "elapsed_s": 270, "route": "weekly", "error": "URLError",
                 "transport_error": "timeout"}
        with tempfile.TemporaryDirectory() as temp:
            raw = Path(temp) / "raw"
            def replay(rows):
                raw.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                return explain_gaps(raw, evidence)
            report = replay([sample(0, 1), short, sample(54, 2), error, sample(280, 2)])
            example = report["status_elapsed"]["examples"][0]
            self.assertEqual((example["observation"], example["status"], example["received_bytes"]), ("incomplete_body", 200, 10))
            self.assertEqual(example["counter_window"]["send_failure_delta"], 1)
            example = report["history/weekly"]["examples"][0]
            self.assertEqual((example["observation"], example["transport_error"]), ("no_http_status_recorded", "timeout"))
            self.assertEqual(example["counter_window"]["response_delta"], 0)
            self.assertEqual(report["snapshot/events"]["failed_attempts"], 0)
            errors = [dict(error, elapsed_s=60+i, status=503) for i in range(18)]
            report = replay([sample(54, 1), *errors, {**error, "elapsed_s": None}, sample(280, 2, "cd" * 8)])
            route = report["history/weekly"]
            self.assertEqual((route["failed_attempts"], route["untimed_route_errors"], len(route["examples"])), (18, 1, 16))
            self.assertEqual(route["examples"][0]["observation"], "http_status_recorded")
            self.assertNotIn("counter_window", route["examples"][0])

    def test_success_gaps_and_logged_attempt_coverage_are_independent(self):
        evidence = {"replayed_gap_windows_s": {"started_at_utc": "2026-12-09T00:00:00Z",
                    "status_elapsed": [0, 54], "status_wall_clock": [0, 54],
                    "routes_elapsed": {"history/weekly": [0, 540]}}}
        def row(kind, second, **fields):
            return {"type": kind, "elapsed_s": second,
                    "at": f"2026-12-09T00:{second // 60:02}:{second % 60:02}Z", **fields}
        with tempfile.TemporaryDirectory() as temp:
            raw = Path(temp) / "raw"
            def replay(rows):
                raw.write_text("".join(json.dumps(item) + "\n" for item in rows), encoding="utf-8")
                return explain_gaps(raw, evidence)
            rows = [row("sample", 0), row("error", 27, reason="body_length", advertised_bytes=9, received_bytes=2),
                    row("sample", 54), row("error", 81, reason="URLError"), row("sample", 108),
                    row("finished", 135)]
            report = replay(rows)
            for name in ("status_elapsed", "status_wall_clock"):
                self.assertEqual(report[name]["failed_attempts"], 1)
                self.assertEqual(report[name]["whole_run"], {
                    "logged_attempts": 5, "max_logged_attempt_gap_s": 27,
                    "logged_attempt_gap_exceeds_limit": False,
                    "failure_observations": {"incomplete_body": 1, "no_http_status_recorded": 1}})
            del rows[3]
            coverage = replay(rows)["status_elapsed"]["whole_run"]
            self.assertTrue(coverage["logged_attempt_gap_exceeds_limit"])
            self.assertEqual(coverage["max_logged_attempt_gap_s"], 54)
            rows[1]["elapsed_s"] = None
            unknown = replay(rows)
            self.assertIsNone(unknown["status_elapsed"]["whole_run"]["logged_attempt_gap_exceeds_limit"])
            self.assertEqual(unknown["status_wall_clock"]["whole_run"]["max_logged_attempt_gap_s"], 54)
            weekly = [row("history_request", 270, route="weekly", error="URLError"),
                      row("finished", 540)]
            self.assertFalse(replay(weekly)["history/weekly"]["whole_run"]["logged_attempt_gap_exceeds_limit"])
            weekly[1] = row("finished", 571)
            self.assertTrue(replay(weekly)["history/weekly"]["whole_run"]["logged_attempt_gap_exceeds_limit"])

    def test_archived_comparison_is_pinned_and_cannot_relax_qualification(self):
        start = {"type": "start", "expected_cube_id": BOARD, "expected_slot": "ota_0",
                 "expected_boot_session_id": "ab" * 8, "expected_equipment_revision": 0,
                 "expected_elf_sha256": "cd" * 32, "duration_s": 86400, "status_encoding": "alternating",
                 "interval_s": 30, "history_routes": [*HISTORY, "sensor_series"], "snapshot_routes": list(SNAPSHOTS),
                 "history_series": ["SHT4x@ch3/0x44", "climate.temperature_c"]}
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for name in ("report.json", "result.json"):
                (directory / name).write_text("{}", encoding="utf-8")
            raw = directory / "perf-003.jsonl"
            raw.write_bytes(json.dumps(start).encode())
            digest = hashlib.sha256(raw.read_bytes()).hexdigest()
            with patch("audit_board2_soak.subprocess.run") as replay:
                with self.assertRaisesRegex(ValueError, "archived .310"):
                    audit(directory, False, historical_310=True)
                with patch("audit_board2_soak.HISTORICAL_310_SHA256", digest):
                    with self.assertRaisesRegex(ValueError, "interval_s"):
                        audit(directory, True)
                    for option in ({"selected_series": True}, {"long_stage": "72h"}, {"pretest_image": raw}):
                        with self.assertRaisesRegex(ValueError, "cannot be used for qualification"):
                            audit(directory, historical_310=True, **{"selected_series": False, **option})
                    replay.assert_not_called()
                    replay.return_value = subprocess.CompletedProcess([], 1, "{}")
                    with patch("audit_board2_soak.reconcile", return_value={"qualification": "FAIL"}):
                        result = audit(directory, False, historical_310=True)
                    self.assertEqual(result, {"historical_comparison": "FAIL", "recording_sha256": digest})
                    args = replay.call_args.args[0]
                    self.assertIn("--require-history-sample-ages", args)
                    self.assertEqual(args[args.index("--max-workload-route-gap-s") + 1], "300")

    def test_cli_rejects_a_different_planned_workload_before_qualification(self):
        auditor = Path(__file__).resolve().parents[2] / "tools" / "audit_board2_soak.py"
        header = {"type": "start", "expected_cube_id": BOARD, "expected_slot": "ota_1",
                  "expected_boot_session_id": "ab" * 8, "expected_equipment_revision": 0,
                  "expected_elf_sha256": "ab" * 32, "duration_s": 86400, "status_encoding": "alternating",
                  "min_valid_sensors": 2, "required_sensor_sources": list(REQUIRED_SENSORS),
                  "require_zero_analog_setpoints": True, "expected_equipment_sha256": "cd"*32,
                  "interval_s": 27, "planned_route_gap_s": 300,
                  "history_routes": [*HISTORY, "sensor_series"], "snapshot_routes": list(SNAPSHOTS)}
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for name in ("report.json", "result.json"):
                (directory / name).write_text("{}", encoding="utf-8")
            for change, reason in (({"duration_s": 2100}, "24-hour"), ({"status_encoding": "identity"}, "status_encoding"),
                                   ({"interval_s": 3}, "interval_s"), ({"planned_route_gap_s": 320}, "300 s"),
                                   ({"expected_equipment_sha256": None}, "digest"),
                                   ({"required_sensor_sources": [REQUIRED_SENSORS[0]]}, "commissioned sensors"),
                                   ({"require_zero_analog_setpoints": 1}, "setpoint guard")):
                (directory / "perf-003.jsonl").write_text(json.dumps({**header, **change}) + "\n", encoding="utf-8")
                proc = subprocess.run([sys.executable, auditor, directory, "--selected-series"], text=True, capture_output=True)
                self.assertEqual((proc.returncode, proc.stdout), (2, ""))
                self.assertIn(reason, proc.stderr)

    def test_long_stage_replays_the_requested_duration_and_all_route_limits(self):
        start = {"type": "start", "expected_cube_id": BOARD, "expected_slot": "ota_1",
                 "expected_boot_session_id": "ab" * 8, "expected_equipment_revision": 0,
                 "expected_elf_sha256": "ab" * 32, "expected_equipment_sha256": "cd" * 32,
                 "min_valid_sensors": 2, "required_sensor_sources": list(REQUIRED_SENSORS), "require_zero_analog_setpoints": True,
                 "status_encoding": "alternating", "interval_s": 27, "planned_route_gap_s": 300.0,
                 "history_routes": [*HISTORY, "sensor_series"], "snapshot_routes": list(SNAPSHOTS),
                 "history_series": ["SHT4x@ch3/0x44", "climate.temperature_c"]}
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for name in ("report.json", "result.json"):
                (directory / name).write_text("{}", encoding="utf-8")
            raw = directory / "perf-003.jsonl"
            for stage, duration in (("72h", 259200), ("7d", 604800), ("30d", 2592000)):
                raw.write_text(json.dumps({**start, "duration_s": duration}), encoding="utf-8")
                with self.subTest(stage=stage), patch("audit_board2_soak.subprocess.run") as replay, patch(
                        "audit_board2_soak.reconcile", return_value={"qualification": "FAIL"}):
                    replay.return_value = subprocess.CompletedProcess([], 1, "{}")
                    self.assertEqual(audit(directory, False, long_stage=stage)["workload_stage"], stage)
                    args = replay.call_args.args[0]
                    for flag, value in (("--min-recorded-duration-s", str(duration)), ("--max-sample-gap-s", "45"),
                                        ("--max-wall-clock-gap-s", "45"), ("--max-workload-route-gap-s", "300"),
                                        ("--require-no-route-send-failures", "history/sensor_series")):
                        self.assertEqual(args[args.index(flag) + 1], value)
                    raw.write_text(json.dumps({**start, "duration_s": 86400}), encoding="utf-8")
                    with self.assertRaisesRegex(ValueError, "duration_s"):
                        audit(directory, False, long_stage=stage)
                    self.assertEqual(replay.call_count, 1)

    @staticmethod
    def stage_start():
        start = {"type": "start", "at": "2026-12-13T19:43:36+00:00", "duration_s": 86400, "interval_s": 27,
                 "status_encoding": "alternating", "planned_route_gap_s": 300, "firmware": "example",
                 "expected_cube_id": BOARD, "expected_slot": "ota_1", "expected_boot_session_id": "ab" * 8,
                 "expected_equipment_revision": 0, "expected_elf_sha256": "ab" * 32,
                 "expected_equipment_sha256": "cd" * 32, "min_valid_sensors": 2,
                 "required_sensor_sources": list(REQUIRED_SENSORS), "require_zero_analog_setpoints": True,
                 "history_routes": [*HISTORY, "sensor_series"], "snapshot_routes": list(SNAPSHOTS),
                 "history_series": ["SHT4x@ch3/0x44", "climate.temperature_c"]}
        sample = {"at": start["at"], "type": "sample", "cube_id": BOARD, "running_slot": "ota_1",
                  "boot_session_id": "ab" * 8, "equipment_revision": 0, "firmware_elf_sha256": "ab" * 32,
                  "healthy": True, "paused": True}
        return start, sample

    def test_pinned_snapshot_uses_full_limits_and_never_qualifies(self):
        start, sample = self.stage_start()
        prefix = (json.dumps(start) + "\n" + json.dumps(sample) + "\n").encode()
        digest = hashlib.sha256(prefix).hexdigest()
        report = dict(self.replay, terminal_record=None, complete=False, status_checks_passed=False,
                      interim_status_checks_passed=True, interim_age_check={"passed": True}, valid_sensors_min=2,
                      recorded_duration_s=8100, last_record_at_utc="2026-12-13T21:58:36+00:00")
        with tempfile.TemporaryDirectory() as folder, patch("audit_board2_soak.subprocess.run") as replay:
            raw = Path(folder) / "snapshot.jsonl"
            raw.write_bytes(prefix.replace(b"\n", b"\r\n"))
            for bad in (None, "0"*64):
                with self.assertRaises(ValueError):
                    check_interim_snapshot(raw, bad)
            replay.assert_not_called()
            replay.return_value = subprocess.CompletedProcess([], 0, json.dumps(report))
            result = check_interim_snapshot(raw, digest)
            self.assertTrue(result["interim_checks_passed"])
            self.assertEqual(result["failed_checks"], {})
            self.assertEqual(result["matched_start_sha256"], digest)
            for key in ("qualification", "pretest", "artifacts_agree", "result"):
                self.assertNotIn(key, result)
            args = replay.call_args.args[0]
            self.assertIn("--interim", args)
            self.assertEqual(args[args.index("--max-interim-age-s") + 1], "45")
            for flag in ("--min-recorded-duration-s", "--require-completed-recording"):
                self.assertNotIn(flag, args)
            for name in ("report.json", "result.json"):
                (Path(folder) / name).write_text("{}", encoding="utf-8")
            (Path(folder) / "perf-003.jsonl").write_bytes(prefix)
            with patch("audit_board2_soak.reconcile", return_value={"qualification": "FAIL"}):
                audit(Path(folder), True, expected_start_sha256=digest)
            final = replay.call_args.args[0]
            self.assertNotIn("--interim", final)
            self.assertIn("--require-completed-recording", final)
            self.assertEqual(final[final.index("--min-recorded-duration-s")+1], "86400")
            # Compare the entire set of gates after the mode-specific arguments.
            self.assertEqual(args[args.index("--cube-id"):], final[final.index("--cube-id"):])
            for key, value in (("interim_age_check", {"passed": False}), ("interim_status_checks_passed", False),
                               ("workload_route_gap_checks", {"snapshot/signals": {"measured_s": 540, "passed": False}})):
                replay.return_value = subprocess.CompletedProcess([], 1, json.dumps({**report, key: value}))
                blocked = check_interim_snapshot(raw, digest)
                self.assertFalse(blocked["interim_checks_passed"])
                self.assertEqual(blocked["failed_checks"], {key: value})
            for change in ({"terminal_record": "finished"}, {"terminal_record": "aborted"}, {"complete": True},
                           {"interim_age_check": {}}, {"interim_status_checks_passed": 1}):
                replay.return_value = subprocess.CompletedProcess([], 0, json.dumps({**report, **change}))
                with self.assertRaises(ValueError):
                    check_interim_snapshot(raw, digest)

            def growing(*args, **kwargs):
                raw.write_bytes(prefix + b"{}\n")
                return subprocess.CompletedProcess([], 0, json.dumps(report))
            replay.side_effect = growing
            with self.assertRaisesRegex(ValueError, "changed during review"):
                check_interim_snapshot(raw, digest)

    def test_snapshot_cli_rejects_mixed_modes_and_missing_pin(self):
        for extra in ([], ["--explain-gaps"], ["--confirm-24h-start", "path"], ["--long-stage", "7d"],
                      ["--historical-310"], ["--pretest-image", "app.bin"]):
            result = subprocess.run([sys.executable, str(Path(__file__).resolve().parents[2] / "tools" / "audit_board2_soak.py"),
                                     "unused", "--interim-snapshot", *extra], text=True, capture_output=True)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, "")
            self.assertNotIn("Traceback", result.stderr)

    def test_stage_handoff_checks_pins_first_sample_and_chronology(self):
        start, sample = self.stage_start()
        finished = "2026-12-13T19:43:35+00:00"
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "qualification.jsonl"
            def confirm(header, first, suffix="\n"):
                path.write_text(json.dumps(header) + "\n" + json.dumps(first) + suffix, encoding="utf-8")
                return confirm_qualification_start(start, finished, path)

            self.assertEqual(confirm(start, sample, "\nunfinished third line")["first_sample_at"], start["at"])
            digest = confirm(start, sample)["start_sha256"]
            directory = Path(folder)
            for name in ("report.json", "result.json"):
                (directory / name).write_text("{}", encoding="utf-8")
            raw = directory / "perf-003.jsonl"
            prefix = path.read_bytes().replace(b"\r\n", b"\n")
            with patch("audit_board2_soak.subprocess.run") as replay, patch(
                    "audit_board2_soak.reconcile", return_value={"qualification": "FAIL"}):
                replay.return_value = subprocess.CompletedProcess([], 1, "{}")
                for sep in (b"\n", b"\r\n"):
                    raw.write_bytes(prefix.replace(b"\n", sep) + b'{"type":"finished"}\n')
                    result = audit(directory, True, expected_start_sha256=digest.upper())
                    self.assertEqual(result, {"qualification": "FAIL", "matched_start_sha256": digest})
                for other, first in ((dict(start, at="2026-12-14T19:43:36+00:00"), sample),
                                     (start, dict(sample, uptime_s=99))):
                    raw.write_text(json.dumps(other) + "\n" + json.dumps(first) + "\n", encoding="utf-8")
                    with self.assertRaisesRegex(ValueError, "pinned qualification start"):
                        audit(directory, True, expected_start_sha256=digest)
                with self.assertRaisesRegex(ValueError, "Start pin"):
                    audit(directory, False, expected_start_sha256=digest)
                with self.assertRaisesRegex(ValueError, "Start pin"):
                    audit(directory, True, long_stage="72h", expected_start_sha256=digest)
                self.assertEqual(replay.call_count, 2)
            for key, changed in (("firmware", "newer"), ("expected_equipment_revision", 1),
                                 ("history_routes", []), ("duration_s", 2100), ("at", finished.replace("35", "30"))):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    confirm({**start, key: changed}, sample)
            for key, changed in (("type", "error"), ("boot_session_id", "cc"*8), ("equipment_revision", False),
                                 ("firmware_elf_sha256", "cd"*32), ("paused", False), ("at", finished)):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    confirm(start, {**sample, key: changed})
            with self.assertRaisesRegex(ValueError, "Incomplete"):
                confirm(start, sample, "")
            with self.assertRaisesRegex(ValueError, "Incomplete"):
                confirm(start, {**sample, "padding": "x"*131072})

    def test_cli_requires_both_completion_documents_before_opening_raw_capture(self):
        auditor = Path(__file__).resolve().parents[2] / "tools" / "audit_board2_soak.py"
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            for missing in ("report.json", "result.json", "perf-003.jsonl"):
                with self.subTest(missing=missing):
                    result = subprocess.run([sys.executable, auditor, directory, "--selected-series"],
                                            text=True, capture_output=True)
                    self.assertEqual(result.returncode, 2)
                    self.assertEqual(result.stdout, "")
                    self.assertIn(missing, result.stderr)
                    if missing != "perf-003.jsonl":
                        (directory / missing).write_text("{}", encoding="utf-8")

    def setUp(self):
        self.replay = {"terminal_record": "finished", "completion_failure": None, "firmware": ".310",
                       "firmware_elf_sha256": "a" * 64, "boot_session_id": "b" * 16,
                       "cube_id": "grova-core-7C4FADB7F400", "samples": 2881, "errors": 0,
                       "uptime_discontinuities": 0, "unhealthy_samples": 0, "recorded_duration_s": 86400.1,
                       "max_sample_gap_s": 30.1, "max_workload_route_gaps_s": {"history/live": 270.1},
                       "max_wall_clock_gap_s": 30.2, "loop_stack_low_water_min_bytes": 2340,
                       "http_body_length_failures": {},
                       "history_workload": {"routes": ["live"], "requests": 2880, "errors": 0},
                       "snapshot_workload": {"routes": [], "requests": 0, "errors": 0},
                       "workload_route_gap_checks": {"history/live": {"passed": True}}}
        self.result = {"result": "PASS", "report_exit": 0, "recorder_exit": 0}

    def test_sensor_abort_reconciles_only_as_blocked(self):
        report = dict(self.replay, terminal_record="aborted", completion_failure="recording_aborted",
                      abort_reason="inventory_below_requirement", min_valid_sensors=2, complete=False,
                      recorded_duration_s=80406, finished_at_utc=None, last_record_at_utc="2026-12-14T18:03:42Z")
        result = dict(result="BLOCKED", recorder_exit=2, report_exit=1, finished_utc="2026-12-14T18:03:46Z")
        replay = dict(report, abort_valid_sensor_count=0)
        for count in (0, 1):
            summary = reconcile(report, result, dict(replay, abort_valid_sensor_count=count), 1)
            self.assertEqual(summary["qualification"], "BLOCKED")
            self.assertEqual(summary["abort_valid_sensor_count"], count)
            self.assertNotIn("finished_at_utc", summary)
        for count in (None, False, -1, 2, 1.0):
            with self.assertRaises(ValueError):
                reconcile(report, result, dict(replay, abort_valid_sensor_count=count), 1)
        for change in (dict(result="PASS"), dict(result="FAIL"), dict(recorder_exit=1), dict(report_exit=0),
                       dict(finished_utc="2026-12-14T18:03:41Z")):
            with self.assertRaises(ValueError):
                reconcile(report, {**result, **change}, replay, 1)
        for change in (dict(abort_reason="operator_interrupt"), dict(min_valid_sensors=1),
                       dict(complete=True), dict(completion_failure="terminal_before_observation")):
            with self.assertRaises(ValueError):
                reconcile({**report, **change}, result, {**replay, **change}, 1)
        with self.assertRaises(ValueError):
            reconcile(report, result, replay, 0)

    def test_replaced_commissioned_source_is_blocked_even_if_inventory_is_full(self):
        server = dict(self.replay, terminal_record="aborted", completion_failure="recording_aborted",
                      abort_reason="required_sensor_source_unavailable", min_valid_sensors=2, complete=False,
                      recorded_duration_s=30, finished_at_utc=None, last_record_at_utc="2026-12-14T18:03:42Z")
        result = dict(result="BLOCKED", recorder_exit=2, report_exit=1, finished_utc="2026-12-14T18:03:46Z")
        sources = {REQUIRED_SENSORS[0]: dict(matches=1, signals=2, valid_signals=1), REQUIRED_SENSORS[1]: dict(matches=0)}
        stop = dict(required_sources=sources, i2c_root_scan=None, uptime_s=123)
        replay = dict(server, abort_missing_sources=[REQUIRED_SENSORS[1]], sensor_stop=stop)
        summary = reconcile(server, result, replay, 1)
        self.assertEqual(summary["qualification"], "BLOCKED")
        self.assertEqual(summary["sensor_stop"], stop)
        self.assertEqual(summary["abort_missing_sources"], [REQUIRED_SENSORS[1]])
        self.assertNotIn("abort_valid_sensor_count", summary)
        for missing in ([], [REQUIRED_SENSORS[0]] * 2, ["other"], None):
            with self.subTest(missing=missing), self.assertRaises(ValueError):
                reconcile(server, result, dict(replay, abort_missing_sources=missing), 1)
        with self.assertRaises(ValueError):
            reconcile(server, result, dict(replay, sensor_stop=dict(stop, required_sources={})), 1)
        with self.assertRaises(ValueError):
            reconcile(dict(server, sensor_stop=dict(stop, uptime_s=124)), result, replay, 1)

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

    def test_dated_result_cannot_predate_the_raw_finish(self):
        finish = "2026-12-10T09:40:37.706467+00:00"
        replay = {**self.replay, "finished_at_utc": finish}
        for issued in ("2026-12-10T10:40:37.706467+01:00", "2026-12-10T09:40:41.329735+00:00"):
            summary = reconcile(replay, {**self.result, "finished_utc": issued}, replay, 0)
            self.assertEqual((summary["finished_at_utc"], summary["result_finished_utc"]), (finish, issued))
        for issued in ("2026-12-10T09:40:37.706466+00:00", None, 123, "2026-12-10T09:40:41"):
            with self.subTest(issued=issued), self.assertRaises(ValueError):
                reconcile(replay, {**self.result, "finished_utc": issued}, replay, 0)
        with self.assertRaises(ValueError):
            reconcile(self.replay, {**self.result, "finished_utc": finish}, self.replay, 0)
        self.assertNotIn("result_finished_utc", reconcile(replay, self.result, replay, 0))

    def test_history_failure_without_status_failure(self):
        self.replay["history_workload"]["errors"] = 1
        result = {"result": "FAIL", "report_exit": 1, "recorder_exit": 1}
        self.assertEqual(reconcile(self.replay, result, self.replay, 1)["qualification"], "FAIL")

    def test_route_failures_distinguish_http_503_from_absent_status(self):
        clean = {"failed_reads": 0, "http_503": 0, "failures_without_status": 0}
        routes = {"status": {**clean, "failed_reads": 1, "failures_without_status": 1},
                  "history/live": {**clean, "failed_reads": 1, "http_503": 1}, "snapshot/events": clean}
        raw = {**self.replay, "errors": 1, "http_client_failures": routes,
               "history_workload": {**self.replay["history_workload"], "errors": 1}}
        result = {"result": "FAIL", "recorder_exit": 1, "report_exit": 1}
        audit = reconcile(raw, result, raw, 1)
        self.assertEqual(audit["client_failures_by_route"], {key: routes[key] for key in ("status", "history/live")})
        for partial in ({}, {**routes, "status": {"failed_reads": 1}}, {**routes, "history/live": clean}):
            with self.subTest(partial=partial), self.assertRaises(ValueError):
                reconcile({**raw, "http_client_failures": partial}, result, raw, 1)
        legacy = {key: value for key, value in raw.items() if key != "http_client_failures"}
        self.assertNotIn("client_failures_by_route", reconcile(legacy, result, raw, 1))

    def test_status_encoding_counts_require_corroboration(self):
        counts = {"attempts": 4, "samples": 2, "failures": 2, "short_bodies": 1}
        clean = {"attempts": 3, "samples": 3, "failures": 0, "short_bodies": 0}
        modes = {"identity": counts, "deflate": clean}
        evidence = {"order_and_measurements_complete": True, "modes": modes}
        raw = {**self.replay, "errors": 2, "samples": 5, "alternating_status": evidence}
        failed = {"result": "FAIL", "recorder_exit": 1, "report_exit": 1}
        self.assertEqual(reconcile(raw, failed, raw, 1)["alternating_status"], evidence)
        for partial in ({"identity": counts}, {**modes, "identity": {"attempts": 4}}):
            server = {**raw, "alternating_status": {**evidence, "modes": partial}}
            with self.assertRaisesRegex(ValueError, "alternating_status"):
                reconcile(server, failed, raw, 1)
        legacy = {key: value for key, value in raw.items() if key != "alternating_status"}
        self.assertNotIn("alternating_status", reconcile(legacy, failed, raw, 1))

    def test_body_size_evidence_uses_only_corroborated_measurements(self):
        sizes = {"count": 1, "measured": 1, "min_received_bytes": 5642,
                 "max_received_bytes": 5642, "max_shortfall_bytes": 12273}
        result = {**self.result, "result": "FAIL", "recorder_exit": 1, "report_exit": 1}
        def evidence(server_sizes, raw_sizes):
            raw = {**self.replay, "errors": raw_sizes["count"], "http_body_length_failures": {"status": raw_sizes}}
            server = {**raw, "http_body_length_failures": {"status": server_sizes}}
            return reconcile(server, result, raw, 1)["body_length_evidence_by_route"]
        self.assertEqual(evidence(sizes, sizes)["status"]["advertised_bytes"], 17915)
        legacy = {"count": 1, "measured": 1, "max_shortfall_bytes": 12273}
        self.assertEqual(evidence(legacy, sizes)["status"], {"measured": 1, "max_shortfall_bytes": 12273})
        many = {**sizes, "count": 2, "measured": 2, "max_received_bytes": 8000}
        self.assertNotIn("advertised_bytes", evidence(many, many)["status"])
        with self.assertRaises(ValueError):
            evidence({**sizes, "min_received_bytes": 0}, sizes)

    def test_pretest_contract(self):
        image = {"firmware_version": ".327", "firmware_elf_sha256": "a" * 64}
        start = {"firmware": ".327", "expected_elf_sha256": "a" * 64, "duration_s": 2100,
                 "interval_s": 27, "status_encoding": "alternating", "planned_route_gap_s": 300.0,
                 "expected_equipment_sha256": "b" * 64, "min_valid_sensors": 2,
                 "required_sensor_sources": list(reversed(REQUIRED_SENSORS)), "require_zero_analog_setpoints": True}
        verify_pretest(start, image)
        for key, wrong in (("firmware", ".310"), ("expected_elf_sha256", "c" * 64), ("duration_s", 86400),
                           ("interval_s", 30), ("status_encoding", "identity"), ("planned_route_gap_s", None),
                           ("expected_equipment_sha256", None), ("min_valid_sensors", True), ("min_valid_sensors", 1)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                verify_pretest({**start, key: wrong}, image)

    def test_read_counts_and_reserves_require_matching_server_evidence(self):
        self.replay["history_workload"]["errors"] = 3
        self.replay["http_body_length_failures"] = {"history/live": {"count": 2, "measured": 1}}
        result = {"result": "FAIL", "report_exit": 1, "recorder_exit": 1}
        limit = {"passed": False, "required_min_bytes": 1024, "measured_bytes": 540}
        self.replay.update(workload_checks_passed=False, memory_floor_checks={"loop_stack": limit, "heap": {"passed": True}},
                           sample_gap_check={"measured_s": 30.1, "required_max_s": 20, "passed": False})
        summary = reconcile(self.replay, result, self.replay, 1)
        self.assertEqual(summary["failed_checks"], {"workload_checks_passed": False,
                         "memory_floor_checks": {"loop_stack": limit}, "sample_gap_check": self.replay["sample_gap_check"]})
        self.assertEqual(summary["history_workload"], {"successful": 2877, "failed": 3})
        self.assertEqual(summary["snapshot_workload"], {"successful": 0, "failed": 0})
        self.assertEqual(summary["body_length_failures_by_route"], {"history/live": 2})
        for field in ("max_sample_gap_s", "max_wall_clock_gap_s", "max_workload_route_gaps_s", "loop_stack_low_water_min_bytes"):
            self.assertEqual(summary[field], self.replay[field])
            with self.subTest(field=field), self.assertRaises(ValueError):
                reconcile({k: v for k, v in self.replay.items() if k != field}, result, self.replay, 1)
        for changed in ({"history_workload": {"errors": 3}}, {"snapshot_workload": {}},
                        {"http_body_length_failures": {}}, {"http_body_length_failures": {"history/live": {}}}):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                reconcile({**self.replay, **changed}, result, self.replay, 1)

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
