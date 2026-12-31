from http.client import IncompleteRead
import io
import json
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from datetime import datetime, timedelta, timezone
from pathlib import Path
from urllib.error import HTTPError, URLError
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import record_soak

PAUSED_STATUS = {
    "cube_id": "test-controller", "firmware_version": "test-build",
    "equipment_revision": 0,
    "rest_mode": {"enabled": True},
    "outputs": [{"id": port, "percent": 0} for port in
                ("OUT12_1", "OUT5_1", "OUT12_2", "0_10V_OUT_1", "0_10V_OUT_2")],
    "fan1": {"current_pct": 0}, "fan2": {"current_pct": 0},
    "fan_ports": [{"enabled": False}, {"enabled": False}],
    "healthy": True, "warning": "OK", "devices": [],
}
ELF_SHA256 = "12" * 32


def mock_response(body, headers=None):
    response = io.BytesIO(body)
    response.status = 200
    response.headers = {} if headers is None else headers
    return response


def status_response(status):
    return mock_response(json.dumps(status).encode("utf-8"))


class RecordSoakTest(unittest.TestCase):
    def record_statuses(self, path, statuses):
        responses = [status_response(status) for status in statuses]
        result, requests, rows = self.record_responses(path, responses, len(statuses) - 1, 1)
        return result, len(requests), rows

    def record_responses(self, path, responses, duration, interval, options=(), read_delays=None):
        elapsed = 0

        def advance(delay):
            nonlocal elapsed
            elapsed += delay

        def respond():
            for index, response in enumerate(responses):
                if read_delays:
                    advance(read_delays.get(index, 0))
                yield response

        argv = ["record_soak.py", "http://grova.test", "--version", "test-build",
                "--output", str(path), "--duration", str(duration), "--interval", str(interval),
                *options]
        with (patch.object(sys, "argv", argv),
              patch.object(record_soak, "build_opener") as opener,
              patch.object(record_soak.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(record_soak.time, "sleep", side_effect=advance)):
            get_status = opener.return_value.open
            get_status.side_effect = respond()
            result = record_soak.main()
            self.assertIsInstance(opener.call_args.args[0], record_soak.NoRedirect)
        rows = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        return result, get_status.call_args_list, rows

    def test_status_deflate_measures_wire_and_decoded_body(self):
        body = json.dumps({**PAUSED_STATUS, "uptime_s": 100}).encode()
        wire = record_soak.zlib.compress(body)
        headers = {"Content-Encoding": "deflate", "Content-Length": str(len(wire)),
                   "X-GROVA-Status-Encoding": "compressed", "X-GROVA-Encode-Us": "2400"}
        with tempfile.TemporaryDirectory() as directory:
            result, requests, rows = self.record_responses(Path(directory) / "capture",
                [mock_response(wire, headers) for _ in range(2)], 1, 1, ["--status-deflate"])
        report = record_soak.summarize_rows(rows[0], rows[1:])
        self.assertEqual(report["status_encoder"], {"attempts_by_outcome": {"compressed": 2}, "peak_us": 2400})
        self.assertEqual(report["status_transfer"], {"samples_by_encoding": {"deflate": 2},
                          "decoded_bytes": 2 * len(body), "wire_bytes": 2 * len(wire)})
        self.assertEqual(result, 0)
        request = requests[0].args[0]
        self.assertTrue(request.full_url.endswith("/api/v1/status?compression=deflate"))
        self.assertEqual(dict(request.header_items()).get("Accept-encoding"), "deflate")
        self.assertEqual(rows[0]["status_encoding"], "deflate")
        self.assertEqual([(row["bytes"], row["decoded_bytes"]) for row in rows if row["type"] == "sample"],
                         [(len(wire), len(body))] * 2)

    def test_alternating_encoding_keeps_attempt_order_through_failed_status(self):
        status = {**PAUSED_STATUS, "boot_session_id": "1234567890abcdef", "firmware_elf_sha256": ELF_SHA256}
        responses = []
        for i in range(4):
            raw = json.dumps({**status, "uptime_s": 100 + i}).encode()
            if i == 2:
                responses.append(mock_response(raw[:-5], {"Content-Length": str(len(raw))}))
            elif i % 2:
                responses.append(mock_response(record_soak.zlib.compress(raw), {"Content-Encoding": "deflate"}))
            else:
                responses.append(mock_response(raw))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "record.jsonl"
            result, requests, rows = self.record_responses(path, responses, 3, 1, ["--alternate-status-encoding"])
            self.assertEqual(result, 1)
            self.assertEqual([isinstance(call.args[0], record_soak.Request) for call in requests], [False, True] * 2)
            self.assertEqual(next(row for row in rows if row["type"] == "error")["status"], 200)
            modes = record_soak.summarize_rows(rows[0], rows[1:])["alternating_status"]
            self.assertTrue(modes["order_and_measurements_complete"])
            self.assertEqual(modes["modes"]["identity"]["short_bodies"], 1)
            self.assertEqual(modes["modes"]["identity"]["attempts"], 2)
            self.assertEqual(modes["modes"]["deflate"]["samples"], 2)
            self.assertLess(modes["modes"]["deflate"]["wire_bytes"], modes["modes"]["deflate"]["decoded_bytes"])
            with patch.object(sys, "argv", ["record_soak.py", "--report", str(path)]), redirect_stdout(io.StringIO()) as out:
                self.assertEqual(record_soak.main(), 1)
            self.assertTrue(json.loads(out.getvalue())["alternating_status_check"]["passed"])
            next(row for row in rows if row["type"] == "error")["requested_encoding"] = "deflate"
            self.assertFalse(record_soak.summarize_rows(rows[0], rows[1:])["alternating_status"]["order_and_measurements_complete"])

    def test_status_gap_preserves_response_phase_and_missing_poll_slot(self):
        status = lambda i: status_response({**PAUSED_STATUS, "uptime_s": 100 + i})
        responses = [status(0), mock_response(b'{}', {"Content-Length": "3"}),
                     URLError(TimeoutError()), status(4)]
        with tempfile.TemporaryDirectory() as directory:
            code, requests, rows = self.record_responses(Path(directory) / "capture",
                responses, 4, 1, read_delays={2: 1.1})
        self.assertEqual((code, len(requests)), (1, 4))
        errors = [row for row in rows if row["type"] == "error"]
        self.assertEqual([(row["elapsed_s"], row.get("status")) for row in errors], [(1, 200), (2, None)])
        self.assertEqual(errors[0]["received_bytes"], 2)
        self.assertEqual(errors[1]["transport_error"], "timeout")
        self.assertEqual([row["elapsed_s"] for row in rows if row["type"] == "sample"], [0, 4])
        report = record_soak.summarize_rows(rows[0], rows[1:])
        self.assertEqual(report["http_client_failures"]["status"]["failures_without_status"], 1)

    def test_alternating_pairs_do_not_bridge_errors_reboots_or_missing_intervals(self):
        pair = record_soak.PairedStatusTiming(30)
        def read(mode, at, ms, boot="a" * 16, **changes):
            pair.record(mode, {"type": "sample", "content_encoding": mode, "elapsed_s": at,
                               "read_ms": ms, "boot_session_id": boot, **changes})
        for n, (first, last) in enumerate(((100, 80), (90, 110), (88, 88))):
            read("identity", 60 * n, first)
            read("deflate", 60 * n + 30, last)
        read("identity", 180, 60, type="error")
        read("deflate", 210, 60)
        read("identity", 240, 60)
        read("deflate", 286, 60)
        read("identity", 300, 60)
        read("deflate", 330, 60, boot="b" * 16)
        read("identity", 360, 60)
        self.assertEqual(pair.result(13), {
            "compared": 3, "skipped": 3, "unpaired_final_attempt": True, "deflate_faster": 1,
            "equal": 1, "deflate_slower": 1, "deflate_minus_identity_ms": {"min": -20, "max": 20, "mean": 0}})

    def test_identity_fallback_drains_body_and_preserves_measured_result(self):
        headers = {"X-GROVA-Status-Encoding": "deadline", "X-GROVA-Encode-Us": "25342",
                   "Content-Length": "7"}
        for body, reason in ((b"1234567", "status_encoding"), (b"12345", "body_length")):
            with self.assertRaises(record_soak.ResponseBodyError) as error:
                record_soak.read_status(lambda *a, **k: mock_response(body, headers),
                                        "http://grova.test/api/v1/status", True)
            self.assertEqual(str(error.exception), reason)
            self.assertEqual(error.exception.measurements["encode_outcome"], "deadline")
            self.assertEqual(error.exception.measurements["encode_us"], 25342)
            self.assertEqual(error.exception.measurements["received_bytes"], len(body))
        for key, value in (("X-GROVA-Status-Encoding", "private"), ("X-GROVA-Encode-Us", "-1"),
                           ("X-GROVA-Encode-Us", "4294967296")):
            self.assertEqual(record_soak.encoding_evidence({**headers, key: value}), {})

    def test_invalid_or_unbounded_status_encoding(self):
        wire = record_soak.zlib.compress(b"{}")
        for payload, encoding in [(wire[:-1], "deflate"), (wire + wire, "deflate"),
                                  (wire, "gzip"), (b"{}", "identity"), (b"abc", "deflate"),
                                  (record_soak.zlib.compress(b"x" * (record_soak.STATUS_MAX_BODY + 1)), "deflate")]:
            with self.subTest(encoding=encoding), self.assertRaises(record_soak.ResponseBodyError):
                record_soak.read_status(lambda *a, **k: mock_response(payload, {"Content-Encoding": encoding}),
                                        "http://grova.test/api/v1/status", True)

    def test_records_inventory_and_aborts_if_inventory_falls_below_minimum(self):
        supplied = {**PAUSED_STATUS, "uptime_s": 100, "equipment_settings_ok": True,
                    "equipment": [{"id": "dev1"}], "devices": [{"signals": [{"valid": True}]}]}
        options = ("--cube-id", supplied["cube_id"], "--min-configured-equipment", "1",
                   "--min-valid-sensors", "1", "--history-route", "live")
        with tempfile.TemporaryDirectory() as directory:
            for index, (change, counts) in enumerate((
                ({"equipment": []}, (0, 1)),
                ({"equipment": [{"id": "dev1"}, {"id": "dev1"}]}, (None, 1)),
                ({"equipment_settings_ok": False}, (None, 1)),
                ({"devices": [{"signals": [{"valid": 1}]}]}, (1, 0)),
            )):
                with self.subTest(change=change):
                    path = Path(directory) / f"inventory-{index}.jsonl"
                    result, requests, rows = self.record_responses(path, [
                        status_response(supplied), mock_response(b"{}"),
                        status_response({**supplied, "uptime_s": 105, **change}),
                    ], 10, 5, options)
                    self.assertEqual(result, 2)
                    self.assertEqual(len(requests), 3)
                    self.assertEqual(rows[-1]["reason"], "inventory_below_requirement")
                    self.assertEqual(rows[-1]["sensor_stop"]["uptime_s"], 105)
                    self.assertEqual((rows[-1]["configured_equipment_count"], rows[-1]["valid_sensor_count"]),
                                     counts)
                    report = record_soak.summarize(path)
                    self.assertEqual(report["expected_cube_id"], supplied["cube_id"])
                    self.assertEqual(report["min_configured_equipment"], 1)
                    self.assertEqual(report["min_valid_sensors"], 1)
                    self.assertEqual(report["configured_equipment_min"], 1)
                    self.assertEqual(report["valid_sensors_min"], 1)
                    self.assertEqual(report["abort_valid_sensor_count"], counts[1])
                    self.assertEqual(report["sensor_stop"], rows[-1]["sensor_stop"])
                    self.assertFalse(report["status_checks_passed"])

    def test_report_requires_inventory_evidence_in_every_sample(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        first = {"type": "sample", "healthy": True, "elapsed_s": 0, "configured_equipment_count": 7,
                 "automatic_rule_count": 42, "valid_sensor_count": 3}
        end = {"type": "finished", "elapsed_s": 5}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "offline-inventory.jsonl"
            args = ["record_soak.py", "--report", str(path), "--min-configured-equipment", "7",
                    "--min-automatic-rules", "42", "--min-valid-sensors", "3"]
            for field, value, measured, observed in (
                ("configured_equipment_count", 7, 7, 2),
                ("configured_equipment_count", 6, 6, 2),
                ("automatic_rule_count", 41, 41, 2),
                ("automatic_rule_count", None, 42, 1),
                ("valid_sensor_count", True, 3, 1),
                ("valid_sensor_count", 0, 0, 2),
            ):
                with self.subTest(field=field, value=value):
                    last = {**first, "elapsed_s": 5, field: value}
                    if value is None:
                        del last[field]
                    path.write_text("".join(json.dumps(row) + "\n" for row in (start, first, last, end)),
                                    encoding="utf-8")
                    passed = measured == first[field] and observed == 2
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["status_checks_passed"])
                    self.assertEqual(report["inventory_floors_passed"], passed)
                    self.assertEqual(report["inventory_floor_checks"][field], {
                        "measured_minimum": measured,
                        "required_minimum": first[field],
                        "samples_with_value": observed,
                        "passed": passed,
                    })

    def test_aborts_when_the_required_source_goes_invalid_at_the_same_sensor_count(self):
        required = "SHT4x@ch3/0x44"
        replacement = "SHT4x@ch2/0x44"
        first = {**PAUSED_STATUS, "uptime_s": 100,
                 "devices": [{"source": required, "signals": [{"valid": True}]},
                             {"source": replacement, "signals": [{"valid": False}]}]}
        lost = {**first, "uptime_s": 105,
                "devices": [{"source": required, "signals": [{"valid": 1}]},
                            {"source": replacement, "signals": [{"valid": True}]}]}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "required-live-sensor.jsonl"
            result, requests, rows = self.record_responses(path, [
                status_response(first), mock_response(b"{}"), status_response(lost),
            ], 10, 5, ("--min-valid-sensors", "1", "--require-sensor-source", required, "--history-route", "live"))
            report = record_soak.summarize(path)
            self.assertEqual(report["abort_missing_sources"], [required])
            self.assertEqual(report["sensor_stop"], rows[-1]["sensor_stop"])
            self.assertEqual(report["samples"], 1)
            self.assertNotIn("abort_valid_sensor_count", report)
        self.assertEqual(result, 2)
        self.assertEqual(len(requests), 3)
        self.assertEqual(rows[0]["required_sensor_sources"], [required])
        self.assertEqual(rows[1]["valid_sensor_count"], 1)
        self.assertEqual(rows[1]["valid_sensor_sources"], [required])
        self.assertEqual(rows[-1]["reason"], "required_sensor_source_unavailable")
        self.assertEqual(rows[-1]["missing_sensor_sources"], [required])
        self.assertEqual(rows[-1]["sensor_stop"]["required_sources"],
                         {required: {"matches": 1, "signals": 1, "valid_signals": 0}})

    def test_sensor_stop_distinguishes_absent_and_unready_sources(self):
        scan = dict(completed_count=1, scope_failure_count=0, transport_failure_count=1,
                    mux_state="available", inventory_age_ms=372)
        device = dict(source="A", age_ms=20000, ready=False, signals=[dict(valid=False)], unrelated="hidden")
        status = dict(devices=[device], i2c_root_scan=scan, uptime_s=123)
        evidence = record_soak.sensor_stop_evidence(status, ["A", "B"])
        self.assertEqual(evidence["required_sources"], {
            "A": dict(matches=1, age_ms=20000, ready=False, signals=1, valid_signals=0),
            "B": dict(matches=0)})
        self.assertEqual(evidence["i2c_root_scan"], scan)
        self.assertEqual(record_soak.sensor_stop_evidence(dict(devices=[device, device]), ["A"]),
                         {"required_sources": {"A": {"matches": 2}}, "i2c_root_scan": None})

    def test_sensor_stop_replay_validates_diagnostics_and_inventory(self):
        scan = dict(completed_count=1, scope_failure_count=0, transport_failure_count=1,
                    mux_state="available", inventory_age_ms=372)
        state = dict(matches=1, signals=2, valid_signals=1, age_ms=25, ready=True)
        stop = dict(required_sources={"A": state, "B": {"matches": 0}}, uptime_s=123, i2c_root_scan=scan)
        inventory = dict(reason="inventory_below_requirement", valid_sensor_count=1)
        replaced = dict(reason="required_sensor_source_unavailable", missing_sensor_sources=["B"])
        def summary(last, evidence=stop):
            return record_soak.sensor_abort_report(dict(last, sensor_stop=evidence), ["A", "B"])
        for last in (inventory, replaced):
            self.assertEqual(summary(last)["sensor_stop"], stop)
            self.assertNotIn("sensor_stop", record_soak.sensor_abort_report(last, ["A", "B"]))
        for change in (dict(uptime_s=True), dict(private="hidden"), dict(required_sources={"A": state}),
                       dict(i2c_root_scan=dict(scan, mux_state="invalid")), dict(i2c_root_scan={})):
            with self.subTest(change=change), self.assertRaises(ValueError):
                summary(inventory, dict(stop, **change))
        for change in (dict(signals=False), dict(matches=0), dict(matches=2), dict(ready=1),
                       dict(valid_signals=3), dict(age_ms=-1), dict(extra="private")):
            with self.subTest(change=change), self.assertRaises(ValueError):
                summary(inventory, dict(stop, required_sources={"A": dict(state, **change), "B": {"matches": 0}}))
        with self.assertRaises(ValueError):
            summary(dict(inventory, valid_sensor_count=0))
        for missing in ([], ["B", "B"], ["C"], ["A"], ["A", "B"], None):
            with self.subTest(missing=missing), self.assertRaises(ValueError):
                summary(dict(replaced, missing_sensor_sources=missing))

    def test_report_requires_each_source_in_every_sample(self):
        required = "SHT4x@ch3/0x44"
        other = "SCD41@ch1/0x62"
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        first = {"type": "sample", "healthy": True, "elapsed_s": 0, "valid_sensor_count": 2,
                 "valid_sensor_sources": [required, other, required]}
        end = {"type": "finished", "elapsed_s": 5}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "offline-required-sensors.jsonl"
            args = ["record_soak.py", "--report", str(path), "--min-valid-sensors", "2",
                    "--require-sensor-source", required, "--require-sensor-source", other]
            for sources, expected_count in (([required, other], 2), ([other, 1], 1), (None, 1)):
                with self.subTest(sources=sources):
                    last = {**first, "elapsed_s": 5}
                    if sources is None:
                        del last["valid_sensor_sources"]
                    else:
                        last["valid_sensor_sources"] = sources
                    path.write_text("".join(json.dumps(row) + "\n" for row in (start, first, last, end)),
                                    encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(expected_count != 2))
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["inventory_floors_passed"])
                    self.assertEqual(report["required_sensor_source_checks"][required], {
                        "samples_with_valid_signal": expected_count, "passed": expected_count == 2,
                    })

    def test_wrong_controller_id_aborts_before_workload(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "wrong-cube.jsonl"
            result, requests, rows = self.record_responses(path, [status_response(PAUSED_STATUS)], 5, 5,
                ("--cube-id", "other-controller", "--snapshot-route", "events"))
            self.assertEqual(result, 2)
            self.assertEqual(len(requests), 1)
            self.assertEqual(rows[-1]["reason"], "controller_state_changed")

    def test_can_pin_qualified_elf_slot_and_equipment_revision(self):
        fingerprint = "ab" * 32
        status = {**PAUSED_STATUS, "uptime_s": 100, "firmware_elf_sha256": fingerprint,
                  "firmware_ota": {"running_slot": "ota_0"}, "boot_session_id": "ab" * 8}
        options = ("--expect-elf-sha256", fingerprint.upper(), "--expect-slot", "ota_0",
                   "--expect-boot-session", status["boot_session_id"].upper(),
                   "--expect-equipment-revision", "0", "--snapshot-route", "events")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "qualified.jsonl"
            result, _, _ = self.record_responses(path, [
                status_response(status), mock_response(b"{}"), status_response({**status, "uptime_s": 105})
            ], 5, 5, options)
            self.assertEqual(result, 0)
            report = record_soak.summarize(path)
            self.assertEqual(report["firmware_elf_sha256"], report["expected_elf_sha256"])
            self.assertEqual(report["running_slot"], report["expected_slot"])
            self.assertEqual(report["equipment_revision"], report["expected_equipment_revision"])
            self.assertEqual(report["boot_session_id"], report["expected_boot_session_id"])
            for index, (change, reason) in enumerate((
                ({"firmware_elf_sha256": ELF_SHA256}, "firmware_build_mismatch"),
                ({"firmware_ota": {"running_slot": "ota_1"}}, "ota_slot_mismatch"),
                ({"firmware_ota": None}, "ota_slot_mismatch"),
                ({"equipment_revision": 1}, "equipment_revision_mismatch"),
                ({"boot_session_id": "cd" * 8}, "boot_session_mismatch"),
                ({"boot_session_id": "invalid"}, "invalid_boot_session"),
            )):
                with self.subTest(change=change):
                    path = Path(directory) / f"unqualified-{index}.jsonl"
                    result, requests, rows = self.record_responses(
                        path, [status_response({**status, **change})], 5, 5, options)
                    self.assertEqual(result, 2)
                    self.assertEqual(len(requests), 1)
                    self.assertEqual(rows[-1]["reason"], reason)

    def test_unpinned_capture_and_replay_bind_the_same_first_sample(self):
        base = dict(PAUSED_STATUS, firmware_elf_sha256=ELF_SHA256, boot_session_id="ab" * 8,
                    firmware_ota={"running_slot": "ota_0"})
        first, last = (dict(base, uptime_s=t) for t in (100, 101))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "complete.jsonl"
            result, _, rows = self.record_statuses(path, [first, last])
            self.assertEqual(result, 0)
            for field, value, reason in (
                ("cube_id", "other-board", "controller_state_changed"),
                ("equipment_revision", 27, "equipment_revision_changed"),
                ("firmware_elf_sha256", "cd" * 32, "firmware_build_changed"),
                ("boot_session_id", "cd" * 8, "boot_session_changed"),
                ("running_slot", "ota_1", "ota_slot_changed"),
                ("cube_id", first["cube_id"], None),
            ):
                with self.subTest(field=field, reason=reason):
                    change = {"firmware_ota": {field: value}} if field == "running_slot" else {field: value}
                    live_path = Path(directory) / f"{reason}.jsonl"
                    result, _, live = self.record_statuses(live_path, [first, {**last, **change}])
                    self.assertEqual(result, 2 if reason else 0)
                    self.assertEqual(live[-1].get("reason"), reason)

                    replay = [rows[0], rows[1], {**rows[2], field: value}, rows[3]]
                    path.write_text("".join(json.dumps(row) + "\n" for row in replay), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--require-completed-recording"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), 1 if reason else 0)
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["status_checks_passed"], not reason)
                    self.assertEqual(report["identity_continuity"], {
                        "failure_reason": reason, "changed_fields": [field] if reason else [],
                        "missing_fields": [], "limited_evidence": False,
                    })
                    interim = record_soak.summarize_rows(replay[0], replay[1:-1], interim=True)
                    self.assertEqual(interim["interim_status_checks_passed"], not reason)

    def test_unpinned_invalid_identities_fail_capture_and_replay_even_when_constant(self):
        base = dict(PAUSED_STATUS, uptime_s=20, firmware_elf_sha256=ELF_SHA256, boot_session_id="ab" * 8,
                    firmware_ota={"running_slot": "ota_0"})
        with tempfile.TemporaryDirectory() as directory:
            result, _, rows = self.record_statuses(Path(directory) / "valid", [base, dict(base, uptime_s=21)])
            self.assertEqual(result, 0)
            for index, (field, value, reason) in enumerate((
                ("cube_id", " ", "invalid_controller_identity"),
                ("equipment_revision", False, "equipment_revision_unavailable"),
                ("equipment_revision", 2**32, "equipment_revision_unavailable"),
                ("firmware_elf_sha256", "0" * 64, "invalid_firmware_build"),
                ("boot_session_id", "invalid", "invalid_boot_session"),
                ("running_slot", "other", "invalid_ota_slot"),
            )):
                with self.subTest(field=field, value=value):
                    change = {"firmware_ota": {field: value}} if field == "running_slot" else {field: value}
                    bad = {**base, **change}
                    result, requests, live = self.record_statuses(Path(directory) / str(index), [bad, bad])
                    self.assertEqual((result, requests, live[-1]["reason"]), (2, 1, reason))
                    samples = [{**sample, field: value} for sample in rows[1:-1]]
                    replay = record_soak.summarize_rows(rows[0], [*samples, rows[-1]])
                    self.assertFalse(replay["status_checks_passed"])
                    evidence = replay["identity_continuity"]
                    self.assertEqual(evidence["failure_reason"], reason)
                    self.assertEqual(evidence["invalid_fields"], [field])
                    self.assertEqual(evidence["changed_fields"], [])
                    self.assertTrue(evidence["limited_evidence"])
                    interim = record_soak.summarize_rows(rows[0], samples, interim=True)
                    self.assertFalse(interim["interim_status_checks_passed"])

    def test_zero_elf_pin_rejected_before_capture_or_replay(self):
        for mode in (["--report", "unused"], ["http://grova.test", "--output", "unused", "--version", "test"]):
            args = ["record_soak.py", *mode, "--expect-elf-sha256", "0" * 64]
            with (self.subTest(mode=mode), patch.object(sys, "argv", args), patch.object(record_soak, "build_opener") as opener,
                  patch.object(record_soak, "summarize") as replay, redirect_stderr(io.StringIO()) as stderr):
                with self.assertRaises(SystemExit):
                    record_soak.main()
                self.assertIn("--expect-elf-sha256 must be a nonzero fingerprint", stderr.getvalue())
                opener.assert_not_called()
                replay.assert_not_called()
        with self.assertRaisesRegex(ValueError, "Invalid recorded identity"):
            record_soak.replay_identity_requirements({"expected_elf_sha256": "0" * 64}, {})

    def test_offline_identity_pins_require_matching_evidence_in_every_sample(self):
        identity = {"cube_id": "test-controller", "firmware_elf_sha256": "ab" * 32,
                    "running_slot": "ota_0", "equipment_revision": 0, "boot_session_id": "ab" * 8}
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        first = {"type": "sample", "healthy": True, "elapsed_s": 0, **identity}
        end = {"type": "finished", "elapsed_s": 5}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "offline-board.jsonl"
            args = ["record_soak.py", "--report", str(path), "--cube-id", identity["cube_id"],
                    "--expect-elf-sha256", identity["firmware_elf_sha256"].upper(),
                    "--expect-boot-session", identity["boot_session_id"].upper(),
                    "--expect-slot", "ota_0", "--expect-equipment-revision", "0"]
            for field, value, count in (
                ("equipment_revision", 0, 2),
                ("equipment_revision", False, 1),
                ("equipment_revision", 1, 1),
                ("cube_id", "other-controller", 1),
                ("firmware_elf_sha256", "cd" * 32, 1),
                ("boot_session_id", "cd" * 8, 1),
                ("boot_session_id", None, 1),
                ("running_slot", "ota_1", 1),
                ("running_slot", None, 1),
            ):
                with self.subTest(field=field, value=value):
                    last = {**first, "elapsed_s": 5, field: value}
                    if value is None:
                        del last[field]
                    path.write_text("".join(json.dumps(row) + "\n" for row in (start, first, last, end)),
                                    encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(count != 2))
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["status_checks_passed"], count == 2)
                    self.assertEqual(report["controller_identity_checks"][field], {
                        "expected": identity[field], "matching_samples": count, "passed": count == 2,
                    })

    def test_recorded_identity_pins_survive_replay_without_cli_overrides(self):
        fields = {"expected_cube_id": ("cube_id", "board"), "expected_slot": ("running_slot", "ota_1"),
                  "expected_equipment_revision": ("equipment_revision", 0),
                  "expected_elf_sha256": ("firmware_elf_sha256", "ab" * 32),
                  "expected_boot_session_id": ("boot_session_id", "12" * 8)}
        start = {"duration_s": 1, "interval_s": 1, "firmware": "test", **{k: v for k, (_, v) in fields.items()}}
        sample = {"type": "sample", "healthy": True, "elapsed_s": 0, **dict(fields.values())}
        report = record_soak.summarize_rows(start, [sample])
        self.assertEqual(set(report["controller_identity_checks"]), set(dict(fields.values())))
        self.assertTrue(all(c["passed"] for c in report["controller_identity_checks"].values()))
        for field, value in fields.values():
            with self.subTest(field=field):
                incomplete = {k: v for k, v in sample.items() if k != field}
                checks = record_soak.summarize_rows(start, [incomplete])["controller_identity_checks"]
                self.assertFalse(checks[field]["passed"])
                with self.assertRaisesRegex(ValueError, "requirements disagree"):
                    record_soak.summarize_rows(start, [sample], expected_identity={field: False})

        for header in fields:
            with self.subTest(header=header), self.assertRaisesRegex(ValueError, "Invalid recorded identity"):
                record_soak.summarize_rows({**start, header: False}, [sample])

    def test_replay_keeps_recorded_source_floor_and_analog_requirements(self):
        start = {"duration_s": 1, "interval_s": 1, "firmware": "test", "min_valid_sensors": 2,
                 "required_sensor_sources": ["primary"], "require_zero_analog_setpoints": True}
        sample = {"type": "sample", "healthy": True, "elapsed_s": 0,
                  "valid_sensor_count": 1, "valid_sensor_sources": ["secondary"]}
        report = record_soak.summarize_rows(start, [sample], ["secondary"])
        self.assertFalse(report["required_sensor_source_checks"]["primary"]["passed"])
        self.assertTrue(report["required_sensor_source_checks"]["secondary"]["passed"])
        checks = record_soak.bench_fixture_checks(report, {"min_valid_sensors": 0})
        self.assertFalse(checks["inventory_floors_passed"])
        self.assertEqual(checks["inventory_floor_checks"]["valid_sensor_count"]["required_minimum"], 2)
        self.assertFalse(checks["analog_setpoint_check"]["passed"])
        for invalid in ({"min_valid_sensors": False}, {"require_zero_analog_setpoints": 1},
                        {"required_sensor_sources": "primary"}, {"required_sensor_sources": [None]}):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "Invalid"):
                record_soak.summarize_rows({**start, **invalid}, [sample])

    def test_inventory_counts_all_five_auxiliary_and_two_enabled_pwm_slots(self):
        automatic = {"mode": "automatic", "automation": {"rules": [{}] * 6}}
        status = {**PAUSED_STATUS, "equipment_settings_ok": True, "uptime_s": 100,
                  "equipment": [{"id": f"dev{slot}", **automatic} for slot in range(1, 6)],
                  "fan_ports": [{"enabled": True, **automatic} for _ in range(2)]}
        self.assertEqual(record_soak.equipment_inventory(status), (7, 42))
        self.assertEqual(record_soak.equipment_inventory(
            {**status, "fan_ports": [{"enabled": True}, {"enabled": 1}]}
        ), (None, None))
        self.assertEqual(record_soak.equipment_inventory({**status, "equipment": [{"id": "dev6"}]}),
                         (None, None))
        self.assertEqual(record_soak.equipment_inventory({
            **status, "fan_ports": [{"enabled": False, **automatic}, {"enabled": True, "mode": "manual"}],
        }), (6, 30))
        self.assertEqual(record_soak.equipment_inventory({
            **status, "fan_ports": [{"enabled": True, **automatic}, {"enabled": True, "mode": "automatic"}],
        }), (7, None))

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "full-rules.jsonl"
            result, requests, _ = self.record_responses(path, [
                status_response(status), status_response({**status, "uptime_s": 101}),
            ], 1, 1, ("--min-automatic-rules", "42"))
            self.assertEqual((result, len(requests)), (0, 2))
            report = record_soak.summarize(path)
            self.assertEqual(report["min_automatic_rules"], 42)
            self.assertEqual(report["automatic_rules_min"], 42)

            path = Path(directory) / "manual-slots.jsonl"
            manual = {**status, "fan_ports": [{"enabled": True, "mode": "manual"} for _ in range(2)]}
            result, requests, rows = self.record_responses(path, [status_response(manual)], 5, 5,
                ("--min-configured-equipment", "7", "--min-automatic-rules", "42", "--history-route", "live"))
            self.assertEqual((result, len(requests)), (2, 1))
            self.assertEqual(rows[-1]["reason"], "inventory_below_requirement")
            self.assertEqual(rows[-1]["configured_equipment_count"], 7)
            self.assertEqual(rows[-1]["automatic_rule_count"], 30)

    def test_exact_sensor_history_workload_checks_board_boot_series_timing_and_gaps(self):
        boot = "ab" * 8
        first = {**PAUSED_STATUS, "boot_session_id": boot, "uptime_s": 100}
        end = {**first, "uptime_s": 105}
        source, signal = "SHT4x@ch0/0x44", "climate.temperature_c"
        fixture = (first["cube_id"], boot, source, signal)
        series = {"source": source, "signal": signal, "kind": "sensor", "values": [21, None], "sample_age_ms": [25, None]}
        snapshot = {"capture": {"cube_id": first["cube_id"], "boot_session_id": boot}, "series": [series],
                    "samples": [{"uptime_ms": 0xfffffff0}, {"uptime_ms": 29984}]}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "timed.jsonl"
            result, requests, rows = self.record_responses(path, [status_response(first), status_response(snapshot),
                status_response(end)], 5, 5, ("--history-route", "sensor_series", "--history-series", source, signal))
            self.assertEqual(result, 0)
            self.assertTrue(requests[1].args[0].endswith(
                "/api/v1/history?source=SHT4x%40ch0%2F0x44&signal=climate.temperature_c&sample_ages=1&identity=1"))
            reads = [row for row in rows if row["type"] == "history_request"]
            evidence = reads[0]["sensor_series"]
            self.assertEqual(evidence, {"capture_count": 2, "measured_samples": 1, "max_age_ms": 25})
            self.assertTrue(record_soak.summarize(path)["workload_checks_passed"])
            for change in (None, {}, {"capture_count": 121}, {"measured_samples": 0}, {"measured_samples": 3},
                           {"measured_samples": True}, {"max_age_ms": 10000}, {"max_age_ms": -1},
                           {"max_age_ms": 15.5}, {"max_age_ms": 15000, "measured_samples": 0}):
                with self.subTest(change=change):
                    if change is None:
                        reads[0].pop("sensor_series")
                    else:
                        reads[0]["sensor_series"] = {**evidence, **change} if change else {}
                    path.write_text("".join(json.dumps(r) + "\n" for r in rows))
                    report = record_soak.summarize(path)
                    self.assertFalse(report["workload_checks_passed"])
            reads[0]["sensor_series"] = dict(capture_count=120, measured_samples=120, max_age_ms=9999)
            path.write_text("".join(json.dumps(r) + "\n" for r in rows))
            self.assertTrue(record_soak.summarize(path)["workload_checks_passed"])
        for body, reason in [
            ({**snapshot, "capture": {"cube_id": first["cube_id"], "boot_session_id": "cd" * 8}}, "identity"),
            ({**snapshot, "series": [series, series]}, "selection"),
            ({**snapshot, "series": [{**series, "sample_age_ms": [25]}]}, "shape"),
            ({**snapshot, "series": [{**series, "sample_age_ms": [True, None]}]}, "sample"),
            ({**snapshot, "series": [{**series, "values": [None, None], "sample_age_ms": [None, None]}]}, "no_observations"),
            ({**snapshot, "samples": [{"uptime_ms": 20}, {"uptime_ms": 10}]}, "timeline"),
        ]:
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, "sensor_series_" + reason):
                record_soak.sensor_series_evidence(json.dumps(body).encode(), fixture)

    def test_system_history_does_not_inherit_a_selected_sensor(self):
        responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}), mock_response(b"{}"),
                     status_response({**PAUSED_STATUS, "uptime_s": 105}), mock_response(b"{}"),
                     status_response({**PAUSED_STATUS, "uptime_s": 110})]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "monitor.jsonl"
            result, requests, _ = self.record_responses(path, responses, 10, 5, (
                "--history-route", "system", "--history-route", "monthly",
                "--history-series", "sensor", "air.temp"))
            report = record_soak.summarize(path)
        self.assertEqual(result, 0)
        self.assertEqual(requests[1].args[0], "http://grova.test/api/v1/history/system")
        self.assertEqual(requests[3].args[0], "http://grova.test/api/v1/history/monthly?source=sensor&signal=air.temp")
        self.assertEqual(report["history_workload"]["routes"], ["system", "monthly"])

    def test_history_workload_rotates_routes_and_keeps_final_status(self):
        responses = []
        for elapsed in (0, 5, 10, 12):
            responses.append(status_response({**PAUSED_STATUS, "uptime_s": 100 + elapsed}))
            if elapsed < 12:
                response = io.BytesIO(b"{}")
                response.status = 200
                response.headers = {"Content-Length": "2"}
                responses.append(response)
        options = ("--history-route", "live", "--history-route", "monthly", "--history-route", "summary",
                   "--history-route", "live", "--history-series", "sensor/a?", "air.temp")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "workload.jsonl"
            result, requests, rows = self.record_responses(path, responses, 12, 5, options)
            report = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual([request.args[0].removeprefix("http://grova.test") for request in requests], [
            "/api/v1/status", "/api/v1/history", "/api/v1/status",
            "/api/v1/history/monthly?source=sensor%2Fa%3F&signal=air.temp", "/api/v1/status",
            "/api/v1/history/summary?source=sensor%2Fa%3F&signal=air.temp&minutes=15", "/api/v1/status",
        ])
        self.assertTrue(all(request.kwargs == {"timeout": 5} for request in requests))
        reads = [row for row in rows if row["type"] == "history_request"]
        self.assertEqual([row["elapsed_s"] for row in reads], [0, 5, 10])
        self.assertEqual([row["bytes"] for row in reads], [2, 2, 2])
        self.assertTrue(report["status_checks_passed"])
        self.assertEqual(report["history_workload"], {
            "routes": ["live", "monthly", "summary"], "series": ["sensor/a?", "air.temp"],
            "requests": 3, "errors": 0, "read_peaks_ms": {"live": 0, "monthly": 0, "summary": 0},
            "response_peaks_bytes": {"live": 2, "monthly": 2, "summary": 2}, "routes_without_success": [],
        })
        self.assertTrue(report["workload_checks_passed"])

    def test_workload_rotation_does_not_skip_a_tick_after_a_slower_status_read(self):
        status = {**PAUSED_STATUS, "uptime_s": 100}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "rotation.jsonl"
            result, _, rows = self.record_responses(path, [
                status_response(status), mock_response(b"{}"),
                status_response({**status, "uptime_s": 105}), mock_response(b"{}"),
                status_response({**status, "uptime_s": 110}), mock_response(b"{}"),
                status_response({**status, "uptime_s": 115}),
            ], 15, 5, ("--history-route", "live", "--snapshot-route", "events"), read_delays={0: 0.2})

        self.assertEqual(result, 0)
        self.assertEqual([(row["route"], row["elapsed_s"]) for row in rows if "route" in row],
                         [("live", 0.2), ("events", 5), ("live", 10)])

    def test_memory_snapshot_validates_both_regions_and_requires_full_floor_coverage(self):
        region = {"free_bytes": 100, "largest_block_bytes": 70, "free_blocks": 4}
        document = {"version": 1, "internal_8bit": region, "psram_8bit": region, "private": "ignored"}
        for changed, expected in (({}, None), ({"version": True}, "invalid_memory_snapshot"),
                                  ({"internal_8bit": {**region, "largest_block_bytes": 101}}, "invalid_memory_snapshot")):
            outcome = record_soak.probe_workload(lambda *a, **k: status_response({**document, **changed}),
                                                  "unused", measure_memory=True)
            self.assertEqual(outcome.get("error"), expected)
            self.assertNotIn("private", json.dumps(outcome))
        with tempfile.TemporaryDirectory() as directory:
            for fail in (False, True):
                path = Path(directory) / str(fail)
                responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}), status_response(document),
                             status_response({**PAUSED_STATUS, "uptime_s": 105}),
                             status_response({} if fail else document),
                             status_response({**PAUSED_STATUS, "uptime_s": 110})]
                self.record_responses(path, responses, 10, 5, ["--snapshot-route", "memory_blocks"])
                for floor in (70, 71):
                    argv = ["record_soak.py", "--report", str(path), "--min-region-block", "internal_8bit", str(floor)]
                    with patch.object(sys, "argv", argv), redirect_stdout(io.StringIO()) as output:
                        self.assertEqual(record_soak.main(), int(fail or floor == 71))
                    report = json.loads(output.getvalue())
                    evidence = report["byte_addressable_memory"]
                    self.assertEqual((evidence["reads"], evidence["snapshots"]), (2, 1 if fail else 2))
                    self.assertEqual(evidence["regions"]["internal_8bit"]["max_bytes_outside_largest_block"], 30)
                    self.assertEqual(report["memory_region_checks"]["internal_8bit"]["passed"], not fail and floor == 70)

    def test_history_allocation_evidence_counts_shortfall_and_older_firmware(self):
        region = {"free_bytes": 100, "largest_block_bytes": 70, "free_blocks": 4}
        base = dict(version=1, internal_8bit=region, psram_8bit=region)
        sizes = dict(live_ring_bytes=128, psram_budget_bytes=40,
                     **dict.fromkeys(record_soak.HISTORY_ALLOCATIONS, 10))
        rows = []
        for i, change in enumerate([{}, {"history_storage": sizes}, {"history_storage": {**sizes, "daily_bytes": 0}}]):
            evidence = record_soak.probe_workload(lambda *a, **k: status_response({**base, **change}),
                                                   "unused", measure_memory=True)
            rows.append(dict(type="snapshot_request", route="memory_blocks", elapsed_s=i, **evidence))
        report = record_soak.summarize_rows({"firmware": "test", "interval_s": 1, "duration_s": 3}, rows, interim=True)
        self.assertEqual(report["fixed_history_storage"],
                         {"samples": 2, "fully_allocated_samples": 1, "max_psram_shortfall_bytes": 10,
                          "max_psram_budget_bytes": 40})
        for invalid in (None, {**sizes, "psram_budget_bytes": 1}, {**sizes, "daily_bytes": True}):
            result = record_soak.probe_workload(lambda *a, **k: status_response({**base, "history_storage": invalid}),
                                                 "unused", measure_memory=True)
            self.assertEqual(result["error"], "invalid_memory_snapshot")

    def test_full_history_storage_gate_requires_every_snapshot(self):
        region = {"free_bytes": 100, "largest_block_bytes": 70, "free_blocks": 4}
        base = dict(version=1, internal_8bit=region, psram_8bit=region)
        sizes = dict(live_ring_bytes=128, psram_budget_bytes=40, **dict.fromkeys(record_soak.HISTORY_ALLOCATIONS, 10))
        complete = {**base, "history_storage": sizes}
        with tempfile.TemporaryDirectory() as directory:
            for index, second in enumerate((complete, base, {**base, "history_storage": {**sizes, "monthly_bytes": 0}}, {})):
                path = Path(directory) / str(index)
                responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}), status_response(complete),
                             status_response({**PAUSED_STATUS, "uptime_s": 105}), status_response(second),
                             status_response({**PAUSED_STATUS, "uptime_s": 110})]
                self.record_responses(path, responses, 10, 5, ["--snapshot-route", "memory_blocks"])
                with patch.object(sys, "argv", ["record_soak.py", "--report", str(path), "--require-full-history-storage"]), redirect_stdout(io.StringIO()) as output:
                    self.assertEqual(record_soak.main(), int(index != 0))
                check = json.loads(output.getvalue())["history_storage_check"]
                self.assertEqual(check["passed"], index == 0)
                self.assertEqual(check["required_reads"], 2)
                with patch.object(sys, "argv", ["record_soak.py", "--report", str(path),
                                                "--max-history-psram-bytes", "40"]), redirect_stdout(io.StringIO()) as output:
                    self.assertEqual(record_soak.main(), int(index in (1, 3)))
                budget = json.loads(output.getvalue())["history_psram_budget_check"]
                self.assertEqual(budget["passed"], index in (0, 2))
                self.assertEqual(budget["samples"], 2 if index in (0, 2) else 1)
            path = Path(directory) / "no-snapshots"
            self.record_responses(path, [status_response({**PAUSED_STATUS, "uptime_s": t}) for t in (100,105,110)],
                                  10, 5, [])
            with patch.object(sys, "argv", ["record_soak.py", "--report", str(path), "--require-full-history-storage"]), redirect_stdout(io.StringIO()) as output:
                self.assertEqual(record_soak.main(), 1)
            self.assertEqual(json.loads(output.getvalue())["history_storage_check"]["required_reads"], 0)

    def test_history_psram_ceiling_checks_earlier_snapshots_and_exact_byte_limit(self):
        region = {"free_bytes": 100, "largest_block_bytes": 70, "free_blocks": 4}
        def memory(monthly):
            sizes = {"daily_bytes": 246232, "weekly_bytes": 286744, "monthly_bytes": monthly, "sample_ages_bytes": 15360}
            return status_response({"version": 1, "internal_8bit": region, "psram_8bit": region,
                                    "history_storage": {**sizes, "psram_budget_bytes": sum(sizes.values()), "live_ring_bytes": 34528}})
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "memory.jsonl"
            responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}), memory(610841),
                         status_response({**PAUSED_STATUS, "uptime_s": 105}), memory(610840),
                         status_response({**PAUSED_STATUS, "uptime_s": 110})]
            self.record_responses(path, responses, 10, 5, ["--snapshot-route", "memory_blocks"])
            for limit, code in ((1159177, 0), (1159176, 1)):
                with patch.object(sys, "argv", ["record_soak.py", "--report", str(path), "--require-full-history-storage",
                                                "--max-history-psram-bytes", str(limit)]), redirect_stdout(io.StringIO()) as output:
                    self.assertEqual(record_soak.main(), code)
                report = json.loads(output.getvalue())
                self.assertTrue(report["history_storage_check"]["passed"])
                self.assertEqual(report["history_psram_budget_check"], {"required_reads": 2, "samples": 2,
                                 "max_bytes": 1159177, "required_max_bytes": limit, "passed": code == 0})

    def test_snapshot_workload_shares_cadence_and_records_only_size_and_status(self):
        paths = ["/api/v1/history", "/api/v1/events", "/api/v1/signals", "/api/v1/configuration",
                 "/api/v1/virtual-sensors/configuration", "/api/v1/dashboard/layout"]
        options = ("--history-route", "live", "--snapshot-route", "events", "--snapshot-route", "signals",
                   "--snapshot-route", "equipment_configuration", "--snapshot-route",
                   "virtual_sensor_configuration", "--snapshot-route", "dashboard_layout", "--snapshot-route", "events")
        responses = []
        for index, elapsed in enumerate((0, 5, 10, 15, 20, 25, 27)):
            responses.append(status_response({**PAUSED_STATUS, "uptime_s": 100 + elapsed,
                                              "minimum_free_heap": 500}))
            if elapsed < 27:
                responses.append(HTTPError("http://grova.test" + paths[index], 503, "Unavailable", {}, None)
                                 if index == 3 else mock_response(b'{"private":"fixture"}'))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "snapshot-workload.jsonl"
            result, requests, rows = self.record_responses(path, responses, 27, 5, options)
            report = record_soak.summarize(path)
            self.assertNotIn('"private"', path.read_text(encoding="utf-8"))
            args = ["record_soak.py", "--report", str(path), "--min-heap-low-water-bytes", "500"]
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()):
                self.assertEqual(record_soak.main(), 1)

        self.assertEqual(result, 1)
        urls = [request.args[0].removeprefix("http://grova.test") for request in requests]
        self.assertEqual(urls[::2], ["/api/v1/status"] * 7)
        self.assertEqual(urls[1::2], paths)
        snapshots = [row for row in rows if row["type"] == "snapshot_request"]
        self.assertEqual([row["elapsed_s"] for row in snapshots], [5, 10, 15, 20, 25])
        self.assertEqual([row["status"] for row in snapshots], [200, 200, 503, 200, 200])
        self.assertEqual([row.get("bytes") for row in snapshots], [21, 21, None, 21, 21])
        self.assertEqual(report["snapshot_workload"], {
            "routes": ["events", "signals", "equipment_configuration", "virtual_sensor_configuration", "dashboard_layout"], "requests": 5, "errors": 1,
            "read_peaks_ms": dict.fromkeys(("events", "signals", "equipment_configuration", "virtual_sensor_configuration", "dashboard_layout"), 0),
            "response_peaks_bytes": {"events": 21, "signals": 21, "virtual_sensor_configuration": 21,
                                     "dashboard_layout": 21},
            "routes_without_success": ["equipment_configuration"],
        })
        self.assertEqual(report["history_workload"]["requests"], 1)
        self.assertTrue(report["status_checks_passed"])
        self.assertFalse(report["workload_checks_passed"])

    def test_descriptor_download_and_external_pid_preview_retain_counters_without_sensor_serials(self):
        initial = dict(PAUSED_STATUS, uptime_s=100, http_route_counts_omit_zero=True)
        body = b'{"sensors":[{"serial":"private-device-id"}]}'
        timing = {"last_status": 200, "response_count": 1, "unavailable_count": 0,
                  **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10)}
        preview = "preview/pid"
        snapshot = "snapshot/sensor_descriptors"
        with tempfile.TemporaryDirectory() as directory:
            for index, failed in enumerate((None, preview, snapshot)):
                with self.subTest(failed=failed):
                    last = dict(initial, uptime_s=105,
                                preview_http_timing={"pid": dict(timing, send_failure_count=int(failed == preview))},
                                snapshot_http_timing={
                                    "sensor_descriptors": dict(timing, send_failure_count=int(failed == snapshot))})
                    path = Path(directory) / f"routes-{index}.jsonl"
                    result, requests, rows = self.record_responses(path, [
                        status_response(initial), mock_response(body), status_response(last)
                    ], 5, 5, ["--snapshot-route", "sensor_descriptors"])
                    self.assertEqual(result, 0)
                    self.assertEqual([request.args[0] for request in requests], [
                        "http://grova.test/api/v1/status", "http://grova.test/api/v1/sensors/descriptors",
                        "http://grova.test/api/v1/status",
                    ])
                    self.assertNotIn("private-device-id", path.read_text(encoding="utf-8"))
                    self.assertIn("pid", rows[1]["untouched_http_routes"]["preview"])
                    self.assertIn("sensor_descriptors", rows[1]["untouched_http_routes"]["snapshot"])
                    args = ["record_soak.py", "--report", str(path),
                            "--require-no-route-send-failures", preview, "--require-no-route-send-failures", snapshot,
                            "--max-http-peak", preview, "build_us", "10",
                            "--max-http-peak", snapshot, "read_bytes", str(len(body))]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as output:
                        self.assertEqual(record_soak.main(), int(failed is not None))
                    report = json.loads(output.getvalue())
                    checks = report["route_http_send_failure_checks"]
                    for route in (preview, snapshot):
                        self.assertEqual(checks[route]["responses_observed"], 1)
                        self.assertEqual(checks[route]["new_failures"], int(failed == route))
                        self.assertIs(checks[route]["passed"], failed != route)
                    self.assertIsNone(checks[preview]["read_observed"])
                    self.assertTrue(checks[snapshot]["read_observed"])
                    self.assertEqual(report["preview_http_peaks_since_boot"]["pid"]["max_build_us"], 10)
                    self.assertEqual(report["snapshot_http_peaks_since_boot"]["sensor_descriptors"]["max_send_us"], 10)

    def test_report_with_limits_requires_a_successful_read_of_each_selected_route(self):
        options = ("--history-route", "live", "--snapshot-route", "events")
        status = {**PAUSED_STATUS, "uptime_s": 100, "minimum_free_heap": 500}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "short-workload.jsonl"
            self.record_responses(path, [status_response(status), mock_response(b"{}"),
                                         status_response({**status, "uptime_s": 105})], 5, 5, options)
            args = ["record_soak.py", "--report", str(path), "--min-heap-low-water-bytes", "500"]
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
            report = json.loads(stdout.getvalue())

        self.assertTrue(report["status_checks_passed"])
        self.assertTrue(report["memory_floors_passed"])
        self.assertFalse(report["workload_checks_passed"])
        self.assertEqual(report["snapshot_workload"]["routes_without_success"], ["events"])

    def test_report_checks_maximum_gap_between_status_samples(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "sample-gap.jsonl"
            start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5}
            first = {"type": "sample", "elapsed_s": 0, "healthy": True}
            last = {"type": "sample", "elapsed_s": 10, "healthy": True}
            end = {"type": "finished", "elapsed_s": 10}
            for rows, limit, measured, expected in (
                ([start, first, last, end], "10", 10, 0),
                ([start, first, last, end], "9.99", 10, 1),
                ([start, first, end], "10", None, 1),
                ([start, {**first, "elapsed_s": 8}, last, end], "5", 8, 1),
                ([start, first, {**last, "elapsed_s": 2}, end], "5", 8, 1),
                ([start, last, first, end], "10", None, 1),
                ([start, first, {**last, "elapsed_s": 11}, end], "12", None, 1),
            ):
                with self.subTest(limit=limit, measured=measured):
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--max-sample-gap-s", limit]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["sample_gap_check"], {
                        "measured_s": measured, "required_max_s": float(limit), "passed": expected == 0,
                    })
                    window = report["sample_gap_window_s"]
                    if measured is None:
                        self.assertIsNone(window)
                    else:
                        self.assertEqual(window[1] - window[0], measured)
                    self.assertIsNone(report["wall_clock_gap_window_s"])

    def test_route_plan_leaves_room_for_jitter_before_opening_capture(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "planned.jsonl"
            routes = ["--history-route", "live", "--snapshot-route", "events"]
            for limit in ("9", "10", "nan"):
                args = ["record_soak.py", "http://grova.test", "--version", "test-build",
                        "--interval", "5", "--duration", "30", "--output", str(path),
                        "--plan-route-gap-s", limit, *routes]
                with (self.subTest(limit=limit), patch.object(sys, "argv", args),
                      patch.object(record_soak, "build_opener") as opener, redirect_stderr(io.StringIO()),
                      self.assertRaises(SystemExit)):
                    record_soak.main()
                opener.assert_not_called()
                self.assertFalse(path.exists())
            status = {**PAUSED_STATUS, "uptime_s": 10}
            _, requests, rows = self.record_responses(path, [status_response(status), mock_response(b"{}"),
                status_response({**status, "uptime_s": 15})], 5, 5, [*routes, "--plan-route-gap-s", "11"])
            self.assertGreater(len(requests), 0)
            self.assertEqual(rows[0]["planned_route_gap_s"], 11)

    def test_report_caps_each_workload_routes_gap_including_both_ends(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 30, "interval_s": 5,
                 "history_routes": ["live"], "snapshot_routes": ["events"]}
        first_status = {"type": "sample", "healthy": True, "elapsed_s": 0}
        final_status = {**first_status, "elapsed_s": 30}
        end = {"type": "finished", "elapsed_s": 30}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "workload-gap.jsonl"
            for times, options, maximum, expected in (
                ((1, 11, 21), [], 10, 0),
                ((12, 20, 28), [], 12, 1),
                ((1, 8, 18), [], 12, 1),
                ((1, 11, 21), ["--history-route", "weekly"], None, 1),
                ((1, 11, None), [], None, 1),
            ):
                with self.subTest(times=times, options=options):
                    workload = [
                        {"type": "history_request", "route": "live", "status": 200, "bytes": 4,
                         "elapsed_s": stamp}
                        for stamp in times
                    ]
                    workload.extend({
                        "type": "snapshot_request", "route": "events", "status": 200, "bytes": 4,
                        "elapsed_s": stamp,
                    } for stamp in (3, 13, 23))
                    rows = [start, first_status, *workload, final_status, end]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--max-workload-route-gap-s", "10", *options]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["workload_checks_passed"])
                    self.assertTrue(report["workload_route_gap_checks"]["snapshot/events"]["passed"])
                    route = "history/weekly" if options else "history/live"
                    if not options:
                        expected_bounds = {(1, 11, 21): [1, 11], (12, 20, 28): [0, 12],
                                           (1, 8, 18): [18, 30], (1, 11, None): None}
                        self.assertEqual(report["workload_route_gap_windows_s"][route], expected_bounds[times])
                    self.assertEqual(report["workload_route_gap_checks"][route], {
                        "measured_s": maximum, "required_max_s": 10.0, "passed": expected == 0,
                    })

    def test_recorded_route_gap_remains_in_force_on_replay(self):
        start = {"type": "start", "firmware": "test", "duration_s": 30, "interval_s": 5,
                 "history_routes": ["live"], "snapshot_routes": ["events"], "planned_route_gap_s": 12}
        rows = [start, {"type": "sample", "elapsed_s": 0, "healthy": True}]
        for second in (5, 15, 25):
            rows.append({"type": "history_request", "route": "live", "status": 200, "bytes": 10, "elapsed_s": second})
        rows.extend([{"type": "snapshot_request", "route": "events", "status": 200, "bytes": 10, "elapsed_s": 26},
                     {"type": "sample", "elapsed_s": 30, "healthy": True}, {"type": "finished", "elapsed_s": 30}])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "planned.jsonl"
            path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            for options, history_limit in (([], 12), (["--max-workload-route-gap-s", "50"], 12),
                                           (["--max-workload-route-gap-s", "9", "--history-route", "live"], 9)):
                with patch.object(sys, "argv", ["record_soak.py", "--report", str(path), *options]), redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(record_soak.main(), 1)
                checks = json.loads(out.getvalue())["workload_route_gap_checks"]
                self.assertEqual(checks["history/live"]["required_max_s"], history_limit)
                self.assertEqual(checks["snapshot/events"]["required_max_s"], history_limit)
                self.assertFalse(checks["snapshot/events"]["passed"])

    def test_interim_report_checks_open_recording_through_its_last_row(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 30, "interval_s": 5,
                 "history_routes": ["live"]}
        sample = {"type": "sample", "healthy": True, "minimum_free_heap": 700}
        workload = {"type": "history_request", "route": "live", "status": 200, "bytes": 4}
        beginning = datetime(2026, 12, 4, tzinfo=timezone.utc)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "interim.jsonl"
            args = ["record_soak.py", "--report", str(path), "--max-sample-gap-s", "8",
                    "--max-wall-clock-gap-s", "8", "--max-workload-route-gap-s", "8",
                    "--min-heap-low-water-bytes", "600"]
            for last, elapsed, interim_passed in (
                (workload, 6, True),
                (workload, 15, False),
                (sample, 10, False),
                ({**sample, "healthy": False}, 6, False),
                ({"type": "error"}, 6, False),
                ({"type": "aborted", "reason": "fixture"}, 6, None),
                ({"type": "finished"}, 6, None),
            ):
                with self.subTest(last=last, elapsed=elapsed):
                    rows = [(start, 0), (sample, 0), (workload, 1), (sample, 5), (last, elapsed)]
                    path.write_text("".join(json.dumps({
                        **row, "elapsed_s": stamp, "at": (beginning + timedelta(seconds=stamp)).isoformat(),
                    }) + "\n" for row, stamp in rows), encoding="utf-8")
                    for options in ([], ["--interim"]):
                        with patch.object(sys, "argv", [*args, *options]), redirect_stdout(io.StringIO()) as stdout:
                            self.assertEqual(record_soak.main(), 0 if options and interim_passed else 1)
                        report = json.loads(stdout.getvalue())
                        self.assertFalse(report["complete"])
                        self.assertFalse(report["status_checks_passed"])
                        self.assertEqual(report["last_record_at_utc"],
                                         (beginning + timedelta(seconds=elapsed)).isoformat())
                        expected_failure = {
                            "aborted": "recording_aborted",
                            "finished": "short_recording",
                        }.get(last["type"])
                        if expected_failure is None and not options:
                            expected_failure = "missing_terminal_record"
                        self.assertEqual(report["completion_failure"], expected_failure)
                        if options and interim_passed is not None:
                            self.assertIs(report["interim_status_checks_passed"], last.get("healthy") is not False
                                          and last["type"] != "error")
                        else:
                            self.assertNotIn("interim_status_checks_passed", report)
            with (patch.object(sys, "argv", [*args, "--interim", "--min-recorded-duration-s", "30"]),
                  redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as result):
                record_soak.main()
            self.assertEqual(result.exception.code, 2)

    def test_interim_report_distinguishes_a_live_recording_from_a_stale_log(self):
        now = datetime(2026, 12, 5, 18, 0, tzinfo=timezone.utc)
        start = {"type": "start", "firmware": "test-build", "duration_s": 100, "interval_s": 5,
                 "at": (now - timedelta(seconds=20)).isoformat()}
        cases = (
            ((now - timedelta(seconds=5)).isoformat(), [], 0),
            ((now - timedelta(seconds=300)).isoformat(), [], 1),
            ((now + timedelta(seconds=300)).isoformat(), [], 1),
            (None, [], 1),
            (None, [{"type": "finished", "elapsed_s": 100}], 0),
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "recorder-heartbeat.jsonl"
            args = ["record_soak.py", "--report", str(path), "--interim", "--max-interim-age-s", "30"]
            for timestamp, tail, expected in cases:
                with self.subTest(timestamp=timestamp, tail=tail):
                    sample = {"type": "sample", "healthy": True, "elapsed_s": 5, "at": timestamp}
                    path.write_text("".join(json.dumps(row) + "\n" for row in (start, sample, *tail)),
                                    encoding="utf-8")
                    with (patch.object(sys, "argv", args),
                          patch.object(record_soak, "datetime", wraps=datetime) as clock,
                          redirect_stdout(io.StringIO()) as stdout):
                        clock.now.return_value = now
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertEqual("interim_age_check" in report, not tail)
                    if not tail:
                        self.assertEqual(report["interim_age_check"]["passed"], expected == 0)

    def test_operator_interrupt_records_an_abort_and_fails_completed_report(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "operator-interrupted.jsonl"
            with self.assertRaises(KeyboardInterrupt):
                self.record_responses(path, [
                    status_response({**PAUSED_STATUS, "uptime_s": 100}), KeyboardInterrupt(),
                ], 10, 5)
            report = record_soak.summarize(path)
            self.assertEqual(report["samples"], 1)
            self.assertEqual(report["terminal_record"], "aborted")
            self.assertEqual(report["abort_reason"], "operator_interrupt")
            self.assertEqual(report["recorded_duration_s"], 5)
            args = ["record_soak.py", "--report", str(path)]
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()):
                self.assertEqual(record_soak.main(), 0)
            with patch.object(sys, "argv", [*args, "--require-completed-recording"]), redirect_stdout(io.StringIO()):
                self.assertEqual(record_soak.main(), 1)

    def test_completed_recording_option_fails_an_open_log_or_incomplete_workload(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        sample = {"type": "sample", "healthy": True, "elapsed_s": 0}
        finish = {"type": "finished", "elapsed_s": 5}
        cases = (
            (start, [], 1),
            (start, [finish], 0),
            ({**start, "snapshot_routes": ["events"]}, [finish], 1),
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "completion-check.jsonl"
            args = ["record_soak.py", "--report", str(path), "--require-completed-recording"]
            for header, tail, expected in cases:
                with self.subTest(header=header, tail=tail):
                    path.write_text("".join(json.dumps(row) + "\n" for row in (header, sample, *tail)),
                                    encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()):
                        self.assertEqual(record_soak.main(), expected)
            with (patch.object(sys, "argv", [*args, "--interim"]),
                  redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as result):
                record_soak.main()
            self.assertEqual(result.exception.code, 2)

    def test_report_checks_completed_duration_against_an_independent_floor(self):
        statuses = [{**PAUSED_STATUS, "uptime_s": uptime} for uptime in (100, 101)]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "short-reference.jsonl"
            self.record_statuses(path, statuses)
            for duration, result in ((1, 0), (86400, 1)):
                with self.subTest(duration=duration):
                    args = ["record_soak.py", "--report", str(path), "--min-recorded-duration-s", str(duration)]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), result)
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["status_checks_passed"])
                    self.assertEqual(report["recorded_duration_check"], {
                        "recorded_s": 1, "required_min_s": duration, "passed": result == 0,
                    })
                    self.assertTrue(report["started_at_utc"].endswith("+00:00"))
                    self.assertTrue(report["finished_at_utc"].endswith("+00:00"))
                    self.assertEqual(report["last_record_at_utc"], report["finished_at_utc"])
                    self.assertIsNone(report["completion_failure"])

    def test_report_qualifies_uptime_advance_with_complete_single_boot_evidence(self):
        boot = "0123456789abcdef"
        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5}
        cases = (
            ((100, 105, 110), (boot, boot, boot), 10, True),
            ((100, 105, 109), (boot, boot, boot), 9, False),
            ((100, 105, 110), (boot, "fedcba9876543210", boot), None, False),
            ((100, 99, 110), (boot, boot, boot), None, False),
            ((100, True, 110), (boot, boot, boot), 10, False),
            ((100, 105, 110), (boot, None, boot), 10, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "controller-uptime.jsonl"
            args = ["record_soak.py", "--report", str(path), "--min-controller-uptime-advance-s", "10"]
            for uptimes, boots, advance, passed in cases:
                with self.subTest(uptimes=uptimes, boots=boots):
                    samples = [{"type": "sample", "healthy": True, "elapsed_s": index * 5,
                                "uptime_s": uptime, "boot_session_id": session}
                               for index, (uptime, session) in enumerate(zip(uptimes, boots))]
                    rows = [start, *samples, {"type": "finished", "elapsed_s": 10}]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    check = json.loads(stdout.getvalue())["controller_uptime_check"]
                    self.assertEqual(check["advance_s"], advance)
                    self.assertEqual(check["passed"], passed)

    def test_report_duration_requires_a_valid_and_consistent_terminal_record(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        sample = {"type": "sample", "healthy": True, "elapsed_s": 0}
        finish = {"type": "finished", "elapsed_s": 5, "samples": 1, "failures": 0,
                  "uptime_discontinuities": 0}
        cases = (
            ({}, None),
            ({"elapsed_s": True}, "invalid_terminal_duration"),
            ({"elapsed_s": "5"}, "invalid_terminal_duration"),
            ({"samples": 2}, "terminal_counter_mismatch"),
            ({"failures": False}, "terminal_counter_mismatch"),
            ({"failures": 1}, "terminal_counter_mismatch"),
            ({"uptime_discontinuities": 1}, "terminal_counter_mismatch"),
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "terminal-record.jsonl"
            args = ["record_soak.py", "--report", str(path), "--min-recorded-duration-s", "5"]
            for changes, failure in cases:
                with self.subTest(changes=changes):
                    rows = (start, sample, {**finish, **changes})
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(failure is not None))
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["terminal_record"], "finished")
                    self.assertEqual(report["completion_failure"], failure)
                    self.assertEqual(report["recorded_duration_check"]["passed"], failure is None)

    def test_nonfinite_values_rejected_in_live_and_recorded_json(self):
        start = '{"type":"start","firmware":"test","duration_s":5,"interval_s":5}\n'
        sample = '{"type":"sample","healthy":true,"elapsed_s":0,"extra":{"nested":%s}}\n'
        finish = '{"type":"finished","elapsed_s":%s}\n'
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "nonfinite.jsonl"
            for token in ("NaN", "Infinity", "-Infinity", "1e999"):
                with self.subTest(token=token), self.assertRaisesRegex(ValueError, "Non-finite"):
                    record_soak.parse_controller_json(sample % token)
                for line, text in ((2, start + sample % token + finish % 5),
                                   (3, start + sample % 1 + finish % token)):
                    path.write_text(text, encoding="utf-8")
                    for interim in (False, True):
                        with self.subTest(token=token, line=line, interim=interim), self.assertRaisesRegex(
                                ValueError, f"Recording line {line}: Non-finite"):
                            record_soak.summarize(path, interim=interim)
        # Programmatic callers bypassing the JSON reader still get a failed duration check.
        report = record_soak.summarize_rows(json.loads(start), [json.loads(sample % 1),
                                            {"type": "finished", "elapsed_s": float("inf")}])
        self.assertEqual(report["completion_failure"], "invalid_terminal_duration")
        self.assertFalse(report["status_checks_passed"])

    def test_report_rejects_ambiguous_and_non_object_complete_records(self):
        start = '{"type":"start","duration_s":5,"interval_s":5}\n'
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "samples.jsonl"
            for line in ('{"type":"aborted","type":"finished"}', '[]', 'null', '{}', '{"type":[]}'):
                path.write_text(start + line + "\n", encoding="utf-8")
                for interim in (True, False):
                    with self.subTest(line=line, interim=interim):
                        with self.assertRaisesRegex(ValueError, "Recording line 2"):
                            record_soak.summarize(path, interim=interim)

    def test_report_checks_wall_clock_gaps_independently_of_elapsed_time(self):
        origin = datetime(2026, 12, 4, tzinfo=timezone.utc)

        def stamp(seconds):
            return (origin + timedelta(seconds=seconds)).isoformat() if seconds is not None else None

        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "at": stamp(0)}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "wall-clock.jsonl"
            for times, finish, measured in (
                ((0, 5, 10), 10, 5),
                ((0, 5, 125), 125, 120),
                ((12, 17, 22), 22, 12),
                ((0, 5, 10), 23, 13),
                ((0, 5, 4), 10, None),
                ((0, None, 10), 10, None),
                ((0, 5, 10), None, None),
            ):
                with self.subTest(times=times, finish=finish):
                    rows = [start, *({"type": "sample", "elapsed_s": elapsed, "healthy": True, "at": stamp(at)}
                                     for elapsed, at in zip((0, 5, 10), times)),
                            {"type": "finished", "elapsed_s": 10, "at": stamp(finish)}]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--max-sample-gap-s", "6",
                            "--max-wall-clock-gap-s", "6"]
                    expected = measured is not None and measured <= 6
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not expected))
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["sample_gap_check"]["passed"])
                    self.assertEqual(report["wall_clock_gap_check"], {
                        "measured_s": measured, "required_max_s": 6.0, "passed": expected,
                    })
                    self.assertEqual(report["sample_gap_window_s"], [0, 5])
                    expected_window = {5: [0, 5], 120: [5, 125], 12: [0, 12], 13: [10, 23]}
                    self.assertEqual(report["wall_clock_gap_window_s"], expected_window.get(measured))

    def test_report_requires_observed_http_responses_without_new_unavailable_counts(self):
        def timing(responses, unavailable=0):
            return {"last_status": 200, **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10),
                    "response_count": responses, "unavailable_count": unavailable}

        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "history_routes": ["live"], "snapshot_routes": ["events"]}
        first = {"type": "sample", "elapsed_s": 0, "healthy": True, "status_http_timing": timing(10, 1),
                 "history_http_timing": {"live": timing(2)}, "snapshot_http_timing": {"events": timing(2)}}
        last = {**first, "elapsed_s": 10, "status_http_timing": timing(12, 1),
                "history_http_timing": {"live": timing(3)}}
        requests = [{"type": "history_request", "route": "live", "status": 200, "bytes": 4},
                    {"type": "snapshot_request", "route": "events", "status": 200, "bytes": 4}]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "unavailable-count.jsonl"
            for events, response_delta, unavailable_delta, expected in (
                (timing(3), 1, 0, 0),
                (timing(3, 1), 1, 1, 1),
                (timing(2), 0, 0, 1),
                (timing(1), None, None, 1),
                (timing(record_soak.UINT32_MAX), None, None, 1),
                (None, None, None, 1),
            ):
                with self.subTest(events=events):
                    rows = [start, first, *requests, {**last, "snapshot_http_timing": {"events": events}},
                            {"type": "finished", "elapsed_s": 10}]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--require-no-http-unavailable"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["workload_checks_passed"])
                    self.assertTrue(report["http_unavailable_checks"]["status"]["passed"])
                    self.assertTrue(report["http_unavailable_checks"]["history/live"]["passed"])
                    self.assertEqual(report["http_unavailable_checks"]["snapshot/events"], {
                        "responses_observed": response_delta, "unavailable_observed": unavailable_delta,
                        "passed": expected == 0,
                    })

    def test_first_successful_workload_read_counts_with_zero_baseline_from_firmware(self):
        status = {**PAUSED_STATUS, "uptime_s": 100}
        completed = {"last_status": 200, **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10),
                     "response_count": 1, "unavailable_count": 0}
        options = ("--snapshot-route", "events")
        preview_baseline = {"preview": list(record_soak.PREVIEW_ROUTES)}
        with tempfile.TemporaryDirectory() as directory:
            for index, (before, baseline) in enumerate((
                ({"http_route_counts_omit_zero": True}, {"status": True, "snapshot": ["events"], **preview_baseline}),
                ({}, None),
                ({"http_route_counts_omit_zero": "true"}, None),
                ({"http_route_counts_omit_zero": True, "snapshot_http_timing": {"events": False}},
                 {"status": True, **preview_baseline}),
            )):
                with self.subTest(before=before):
                    path = Path(directory) / f"cold-route-{index}.jsonl"
                    first = {**status, **before}
                    last = {**first, "uptime_s": 105, "snapshot_http_timing": {"events": completed}}
                    result, _, rows = self.record_responses(path, [
                        status_response(first), mock_response(b"{}"), status_response(last),
                    ], 5, 5, options)
                    self.assertEqual(result, 0)
                    self.assertEqual(rows[1]["untouched_http_routes"], baseline)
                    report = record_soak.summarize(path)
                    self.assertTrue(report["workload_checks_passed"])
                    snapshot_baseline = "snapshot" in (baseline or {})
                    self.assertEqual(record_soak.check_http_unavailable(report)["snapshot/events"], {
                        "passed": snapshot_baseline,
                        "responses_observed": 1 if snapshot_baseline else None,
                        "unavailable_observed": 0 if snapshot_baseline else None,
                    })

    def test_report_caps_http_peaks_with_complete_workload_evidence(self):
        def timing(count, build=10, send=20, size=30):
            return {"last_status": 200, "response_count": count, "unavailable_count": 0,
                    "last_build_us": build, "max_build_us": build, "last_send_us": send,
                    "max_send_us": send, "last_bytes": size, "max_bytes": size}

        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "history_routes": ["live"], "snapshot_routes": ["events"]}
        first = {"type": "sample", "elapsed_s": 0, "healthy": True,
                 "untouched_http_routes": {"status": True, "history": ["live"], "snapshot": ["events"]}}
        middle = {"type": "sample", "elapsed_s": 5, "healthy": True, "status_http_timing": timing(1),
                  "history_http_timing": {"live": timing(1, send=32)},
                  "untouched_http_routes": {"snapshot": ["events"]}}
        last = {"type": "sample", "elapsed_s": 10, "healthy": True, "status_http_timing": timing(2),
                "history_http_timing": {"live": timing(2, send=32)},
                "snapshot_http_timing": {"events": timing(1, size=45)}}
        # An explicit but malformed timing cannot establish a zero baseline.
        report = record_soak.summarize_rows(start, [{**first, "status_http_timing": {}}, middle, last])
        checks = record_soak.check_http_peaks(report, {("status", "build_us"): 10})
        self.assertFalse(checks["status"]["build_us"]["passed"])
        history = {"type": "history_request", "route": "live", "status": 200, "bytes": 30}
        snapshot = {"type": "snapshot_request", "route": "events", "status": 200, "bytes": 45}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "http-peaks.jsonl"
            options = ["record_soak.py", "--report", str(path),
                       "--max-http-peak", "status", "build_us", "10",
                       "--max-http-peak", "history/live", "send_us", "32",
                       "--max-http-peak", "snapshot/events", "bytes", "45"]
            for changed_last, snapshot_rows, changed_options, rejected in (
                ({}, [snapshot], options, ()),
                ({}, [snapshot], [*options[:-1], "44"], ("snapshot/events",)),
                ({"history_http_timing": {"live": timing(0)}}, [snapshot], options, ("history/live",)),
                ({"status_http_timing": {**timing(2), "max_build_us": True}}, [snapshot], options, ("status",)),
                ({"status_http_timing": {**timing(2), "last_build_us": 11}}, [snapshot], options, ("status",)),
                ({"history_http_timing": {"live": {**timing(2), "last_send_us": 33}}},
                 [snapshot], options, ("history/live",)),
                ({"snapshot_http_timing": {"events": {**timing(1), "last_bytes": 46}}},
                 [snapshot], options, ("snapshot/events",)),
                ({"snapshot_http_timing": {}}, [snapshot], options, ("snapshot/events",)),
                ({}, [], options, ("snapshot/events",)),
            ):
                with self.subTest(rejected=rejected, changed_last=changed_last, snapshot_rows=snapshot_rows):
                    rows = [start, first, history, middle, *snapshot_rows, {**last, **changed_last},
                            {"type": "finished", "elapsed_s": 10}]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    with patch.object(sys, "argv", changed_options), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(rejected)))
                    checks = json.loads(stdout.getvalue())["http_peak_checks"]
                    self.assertEqual(tuple(route for route, metrics in checks.items()
                                           if not all(check["passed"] for check in metrics.values())), rejected)
            for extra in (
                ("status", "build_us", "20"), ("history/unknown", "build_us", "20"),
                ("status", "elapsed", "20"), ("status", "bytes", "not-a-number"),
                ("status", "bytes", str(record_soak.UINT32_MAX)),
            ):
                with self.subTest(extra=extra), patch.object(sys, "argv", [*options, "--max-http-peak", *extra]):
                    with redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as failure:
                        record_soak.main()
                    self.assertEqual(failure.exception.code, 2)

    def test_report_caps_client_read_peaks_without_firmware_timings(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "history_routes": ["live"], "snapshot_routes": ["events"]}
        status = {"type": "sample", "healthy": True, "read_ms": 20}
        history = {"type": "history_request", "route": "live", "status": 200, "bytes": 30, "read_ms": 50}
        snapshot = {"type": "snapshot_request", "route": "events", "status": 200, "bytes": 45, "read_ms": 75}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "client-peaks.jsonl"
            options = ["record_soak.py", "--report", str(path),
                       "--max-http-peak", "status", "read_ms", "20",
                       "--max-http-peak", "history/live", "read_ms", "50",
                       "--max-http-peak", "snapshot/events", "read_ms", "75"]
            for measured, rejected in (
                (status, None), ({**status, "read_ms": 21}, "status"),
                ({**history, "read_ms": None}, "history/live"),
                ({**snapshot, "read_ms": True}, "snapshot/events"),
            ):
                with self.subTest(rejected=rejected):
                    rows = [start, status, history, snapshot, measured, {"type": "finished", "elapsed_s": 10}]
                    path.write_text("".join(json.dumps({"elapsed_s": elapsed, **row}) + "\n"
                                            for elapsed, row in enumerate(rows)), encoding="utf-8")
                    with patch.object(sys, "argv", options), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(rejected is not None))
                    checks = json.loads(stdout.getvalue())["http_peak_checks"]
                    failures = [key for key, metrics in checks.items() if not metrics["read_ms"]["passed"]]
                    self.assertEqual(failures, [rejected] if rejected else [])
                    if rejected and type(measured["read_ms"]) is not int:
                        self.assertEqual(checks[rejected]["read_ms"]["timed_reads"], 1)
                        self.assertEqual(checks[rejected]["read_ms"]["reads"], 2)

    def test_report_caps_client_body_sizes_with_complete_read_evidence(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "history_routes": ["weekly"], "snapshot_routes": ["events"]}
        samples = {
            "status": {"type": "sample", "elapsed_s": 0, "healthy": True, "bytes": 100},
            "history/weekly": {"type": "history_request", "elapsed_s": 1, "route": "weekly", "status": 200, "bytes": 75},
            "snapshot/events": {"type": "snapshot_request", "elapsed_s": 2, "route": "events", "status": 200, "bytes": 30},
        }
        cases = ((None, 0), ("status", 101), ("status", None), ("history/weekly", 101), ("snapshot/events", True))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "client-body-sizes.jsonl"
            args = ["record_soak.py", "--report", str(path)]
            for route in samples:
                args.extend(("--max-http-peak", route, "read_bytes", "100"))
            for changed_route, size in cases:
                with self.subTest(route=changed_route, size=size):
                    second = [{**row, "elapsed_s": row["elapsed_s"] + 5,
                               "bytes": size if route == changed_route else row["bytes"]}
                              for route, row in samples.items()]
                    rows = (start, *samples.values(), *second, {"type": "finished", "elapsed_s": 10})
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(changed_route is not None))
                    checks = json.loads(stdout.getvalue())["http_peak_checks"]
                    self.assertEqual({route for route in checks if not checks[route]["read_bytes"]["passed"]},
                                     {changed_route} if changed_route else set())
                    if changed_route:
                        expected_sized = 1 if type(size) is not int else 2
                        self.assertEqual(checks[changed_route]["read_bytes"]["sized_reads"], expected_sized)

    def test_report_requires_zero_new_route_send_failures_with_complete_counters(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 10,
                 "interval_s": 10, "snapshot_routes": ["events"]}
        request = {"type": "snapshot_request", "route": "events", "status": 200, "bytes": 45, "elapsed_s": 1}
        def sample(at, response_count, failures):
            timing = {"last_status": 200, "response_count": response_count, "unavailable_count": 0,
                      **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10)}
            if failures is not None:
                timing["send_failure_count"] = failures
            return {"type": "sample", "elapsed_s": at, "healthy": True,
                    "snapshot_http_timing": {"events": timing}}

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "route-sends.jsonl"
            args = ["record_soak.py", "--report", str(path),
                    "--require-no-route-send-failures", "snapshot/events"]
            for workload, response_count, failures, passes in (
                ([request], 3, 1, True), ([request], 3, 2, False), ([request], 3, 0, False),
                ([request], 3, None, False), ([request], 3, True, False),
                ([request], 2, 1, False), ([], 3, 1, False),
            ):
                with self.subTest(workload=bool(workload), response_count=response_count, failures=failures):
                    rows = [start, sample(0, 2, 1), *workload, sample(10, response_count, failures),
                            {"type": "finished", "elapsed_s": 10}]
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passes))
                    check = json.loads(stdout.getvalue())["route_http_send_failure_checks"]["snapshot/events"]
                    self.assertIs(check["passed"], passes)
                    self.assertEqual(check["samples_with_counter"], 1 if failures is None or failures is True else 2)

    def test_report_checks_cold_route_sends_with_an_explicit_zero_baseline(self):
        before = {**PAUSED_STATUS, "uptime_s": 100, "http_route_counts_omit_zero": True}
        timing = {"last_status": 200, "response_count": 1, "unavailable_count": 0,
                  **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10)}
        cases = (
            ({}, 0, True),
            ({}, 1, False),
            ({}, None, False),
            ({"http_route_counts_omit_zero": False}, 0, False),
            ({"preview_http_timing": {"climate_score": False}}, 0, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (baseline_changes, send_failures, passed) in enumerate(cases):
                with self.subTest(baseline_changes=baseline_changes, send_failures=send_failures):
                    path = Path(directory) / f"cold-routes-{index}.jsonl"
                    result, requests, _ = self.record_responses(path, [
                        status_response({**before, **baseline_changes}), mock_response(b"{}"),
                        status_response({**before, "uptime_s": 105,
                                         "preview_http_timing": {"climate_score": {
                                             **timing, "send_failure_count": send_failures}},
                                         "snapshot_http_timing": {"events": {
                                             **timing, "send_failure_count": send_failures}}}),
                    ], 5, 5, ("--snapshot-route", "events"))
                    self.assertEqual((result, len(requests)), (0, 3))
                    args = ["record_soak.py", "--report", str(path),
                            "--require-no-route-send-failures", "preview/climate_score",
                            "--require-no-route-send-failures", "snapshot/events"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    checks = json.loads(stdout.getvalue())["route_http_send_failure_checks"]
                    self.assertEqual(checks["preview/climate_score"]["passed"], passed)
                    self.assertEqual(checks["snapshot/events"]["passed"],
                                     send_failures == 0 and baseline_changes.get("http_route_counts_omit_zero") is not False)

    def test_report_qualifies_preview_sends_from_controller_counters(self):
        route = "preview/climate_score"
        first = {"last_status": 200, "response_count": 2, "unavailable_count": 0,
                 "send_failure_count": 1, **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10)}
        cases = (
            ({"response_count": 3}, True, True),
            ({"response_count": 3, "max_send_us": 21}, True, False),
            ({"response_count": 3, "send_failure_count": 2}, False, True),
            ({"response_count": 3, "send_failure_count": None}, False, True),
            ({"response_count": 3, "max_send_us": None}, False, False),
            ({}, False, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (changes, sends_pass, peak_pass) in enumerate(cases):
                with self.subTest(changes=changes):
                    path = Path(directory) / f"preview-{index}.jsonl"
                    result, requests, _ = self.record_statuses(path, [
                        {**PAUSED_STATUS, "uptime_s": 100, "preview_http_timing": {"climate_score": first}},
                        {**PAUSED_STATUS, "uptime_s": 101, "preview_http_timing": {"climate_score": {**first, **changes}}},
                    ])
                    self.assertEqual((result, requests), (0, 2))
                    args = ["record_soak.py", "--report", str(path)]
                    options = [*args, "--require-no-route-send-failures", route,
                               "--max-http-peak", route, "send_us", "20"]
                    with patch.object(sys, "argv", options), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not (sends_pass and peak_pass)))
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["route_http_send_failure_checks"][route]["passed"], sends_pass)
                    self.assertEqual(report["http_peak_checks"][route]["send_us"]["passed"], peak_pass)
                    self.assertIsNone(report["http_peak_checks"][route]["send_us"]["read_observed"])
            with (patch.object(sys, "argv", [*args, "--max-http-peak", route, "read_ms", "20"]),
                  redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as result):
                record_soak.main()
            self.assertEqual(result.exception.code, 2)

    def test_report_requires_zero_new_status_send_failures_with_complete_counters(self):
        field = record_soak.STATUS_SEND_FAILURE_FIELD
        with tempfile.TemporaryDirectory() as directory:
            cases = (
                ((5, 5, 5), 3, 0, True),
                ((5, 6, 6), 3, 1, False),
                ((5, None, 5), 2, 0, False),
                ((False, False, False), 0, None, False),
                ((5, 3, 5), 3, None, False),
                ((record_soak.UINT32_MAX,) * 3, 3, None, False),
            )
            for case_index, (counters, samples, delta, passed) in enumerate(cases):
                with self.subTest(counters=counters):
                    path = Path(directory) / f"status-send-failures-{case_index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100 + index, field: counter}
                                for index, counter in enumerate(counters)]
                    result, _, rows = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    self.assertEqual([row[field] for row in rows if row["type"] == "sample"],
                                     [counter if type(counter) is int else None for counter in counters])
                    options = ["record_soak.py", "--report", str(path), "--require-no-status-send-failures"]
                    with patch.object(sys, "argv", options), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    self.assertEqual(json.loads(stdout.getvalue())["status_http_send_failure_check"], {
                        "failures_observed": delta, "samples_with_counter": samples, "passed": passed,
                    })

    def test_report_caps_loop_peak_and_requires_a_value_in_every_sample(self):
        first = {**PAUSED_STATUS, "uptime_s": 100, "loop_timing": {"max_us": 100}}
        with tempfile.TemporaryDirectory() as directory:
            for index, (limit, timing, peak, observed, expected) in enumerate((
                (200, {"max_us": 200}, 200, 2, 0),
                (199, {"max_us": 200}, 200, 2, 1),
                (200, {"max_us": True}, 100, 1, 1),
                (200, None, 100, 1, 1),
            )):
                with self.subTest(timing=timing, limit=limit):
                    path = Path(directory) / f"loop-{index}.jsonl"
                    self.record_statuses(path, [first, {**first, "uptime_s": 101, "loop_timing": timing}])
                    args = ["record_soak.py", "--report", str(path), "--max-loop-us", str(limit)]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertTrue(report["status_checks_passed"])
                    self.assertEqual(report["loop_peak_check"], {
                        "measured_us": peak, "required_max_us": limit, "samples_with_value": observed,
                        "passed": expected == 0,
                    })

    def test_report_checks_history_capture_peak_and_observed_count(self):
        timing = {"capture_count": 5, "last_capture_us": 200, "max_capture_us": 300}
        first = {**PAUSED_STATUS, "uptime_s": 100, "history_capture_timing": timing}
        with tempfile.TemporaryDirectory() as directory:
            for index, (limit, second_timing, peak, captured, expected) in enumerate((
                (400, {**timing, "capture_count": 6, "max_capture_us": 400}, 400, 1, 0),
                (399, {**timing, "capture_count": 6, "max_capture_us": 400}, 400, 1, 1),
                (400, timing, 300, 0, 1),
                (400, {**timing, "capture_count": 2}, 300, 0, 1),
                (400, {**timing, "capture_count": 6, "last_capture_us": 500}, 300, 0, 1),
                (400, None, 300, 0, 1),
            )):
                with self.subTest(limit=limit, timing=second_timing):
                    path = Path(directory) / f"capture-{index}.jsonl"
                    self.record_statuses(path, [first, {
                        **first, "uptime_s": 130, "history_capture_timing": second_timing,
                    }])
                    args = ["record_soak.py", "--report", str(path), "--max-history-capture-us", str(limit)]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["history_capture_check"], {
                        "measured_us": peak, "required_max_us": limit,
                        "captures_observed": captured, "passed": expected == 0,
                    })

    def test_history_sample_age_allocation_requires_progress_and_complete_same_boot_evidence(self):
        timing = {"capture_count": 3, "last_capture_us": 10, "max_capture_us": 12, "sample_ages_retained": True}
        first = {**PAUSED_STATUS, "uptime_s": 100, "boot_session_id": "ab" * 8, "history_capture_timing": timing}
        with tempfile.TemporaryDirectory() as directory:
            for name, flag, count, boot, passed in [
                ("healthy", True, 4, "ab" * 8, True), ("unavailable", False, 4, "ab" * 8, False),
                ("missing", None, 4, "ab" * 8, False), ("numeric", 1, 4, "ab" * 8, False),
                ("idle", True, 3, "ab" * 8, False), ("reboot", True, 4, "cd" * 8, False),
            ]:
                with self.subTest(name=name):
                    second_timing = {**timing, "capture_count": count, "sample_ages_retained": flag}
                    if flag is None:
                        del second_timing["sample_ages_retained"]
                    path = Path(directory) / (name + ".jsonl")
                    self.record_statuses(path, [first, {**first, "uptime_s": 130, "boot_session_id": boot,
                                                       "history_capture_timing": second_timing}])
                    args = ["record_soak.py", "--report", str(path), "--require-history-sample-ages"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stream:
                        self.assertEqual(record_soak.main(), 0 if passed else 1)
                    report = json.loads(stream.getvalue())["history_sample_age_check"]
                    self.assertEqual(report["passed"], passed)
                    if passed:
                        self.assertEqual(report["allocated_samples"], 2)
                        self.assertEqual(report["captures_observed"], 1)

    def test_idle_output_window_requires_all_seven_counters_from_one_boot(self):
        first = {**PAUSED_STATUS, "boot_session_id": "1234567890abcdef", "uptime_s": 100}
        baseline = {"on_ms": record_soak.UINT32_MAX, "starts": 6}
        first["outputs"] = [{**row, "commanded_usage_since_boot": baseline} for row in first["outputs"]]
        for fan in ("fan1", "fan2"):
            first[fan] = {**first[fan], "commanded_usage_since_boot": baseline}
        with tempfile.TemporaryDirectory() as directory:
            for name, change, passed in [
                ("idle", baseline, True),
                ("short_pulse", {**baseline, "starts": 7}, False),
                ("runtime_only", {**baseline, "on_ms": 2**32}, False),
                ("missing", None, False),
                ("invalid", {**baseline, "on_ms": True}, False),
                ("saturated", {**baseline, "starts": record_soak.UINT32_MAX}, False),
                ("decreased", {**baseline, "starts": 5}, False),
            ]:
                with self.subTest(name=name):
                    last = {**first, "uptime_s": 130, "fan2": {**first["fan2"], "commanded_usage_since_boot": change}}
                    path = Path(directory) / f"{name}.jsonl"
                    self.record_statuses(path, [first, last])
                    args = ["record_soak.py", "--report", str(path), "--require-no-output-activity"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), 0 if passed else 1)
                    check = json.loads(stdout.getvalue())["output_activity_check"]
                    self.assertIs(check["passed"], passed)
                    self.assertIs(check["unchanged_ports"]["FAN2"], passed)
                    self.assertIs(check["unchanged_ports"]["OUT5_1"], True)
            rows = [json.loads(line) for line in path.read_text().splitlines()]
            samples = [row for row in rows if row["type"] == "sample"]
            samples[-1]["output_command_usage"] = samples[0]["output_command_usage"]
            samples[-1]["boot_session_id"] = "abcdef1234567890"
            path.write_text("".join(json.dumps(row) + "\n" for row in rows))
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
            self.assertFalse(json.loads(stdout.getvalue())["output_activity_check"]["single_boot"])
            samples[-1]["boot_session_id"] = samples[0]["boot_session_id"]
            samples[-1]["equipment_revision"] += 1
            path.write_text("".join(json.dumps(row) + "\n" for row in rows))
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
            self.assertFalse(json.loads(stdout.getvalue())["output_activity_check"]["unchanged_fixture"])

    def test_history_omission_check_needs_an_active_fully_measured_window(self):
        timing = {"capture_count": 8, "last_capture_us": 40, "max_capture_us": 70,
                  "last_omitted_samples": 0, "omitted_samples_total": 3}
        first = {**PAUSED_STATUS, "uptime_s": 60, "history_capture_timing": timing}
        with tempfile.TemporaryDirectory() as directory:
            for name, end, expected in [
                ("two_captures", {"capture_count": 10}, 0),
                ("missed_overflow", {"capture_count": 10, "omitted_samples_total": 4}, 1),
                ("no_captures", {}, 1),
                ("counter_reset", {"capture_count": 9, "omitted_samples_total": 2}, 1),
                ("older_firmware", {"capture_count": 9, "omitted_samples_total": None}, 1),
                ("bad_counts", {"capture_count": 9, "last_omitted_samples": 4}, 1),
                ("saturated", {"capture_count": 9, "omitted_samples_total": record_soak.UINT32_MAX}, 1),
            ]:
                with self.subTest(name=name):
                    path = Path(directory) / f"{name}.jsonl"
                    self.record_statuses(path, [first, {**first, "uptime_s": 120,
                                                        "history_capture_timing": {**timing, **end}}])
                    args = ["record_soak.py", "--report", str(path), "--require-no-history-omissions", "live"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    check = json.loads(stdout.getvalue())["history_omission_checks"]["live"]
                    self.assertEqual(check["passed"], expected == 0)
                    if name == "missed_overflow":
                        self.assertEqual(check["omitted_samples_observed"], 1)

    def test_aggregate_omissions_are_independent_and_missing_tiers_remain_unknown(self):
        timing = {"capture_count": 6, "last_capture_us": 40, "max_capture_us": 50,
                  "daily_omitted_samples_total": 1, "weekly_omitted_samples_total": 0}
        first = {**PAUSED_STATUS, "uptime_s": 60, "history_capture_timing": timing}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "aggregate-omissions.jsonl"
            self.record_statuses(path, [first, {**first, "uptime_s": 120, "history_capture_timing":
                                                {**timing, "capture_count": 8, "weekly_omitted_samples_total": 2}}])
            args = ["record_soak.py", "--report", str(path)]
            for tier in ("daily", "weekly", "monthly"):
                args.extend(["--require-no-history-omissions", tier])
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
            checks = json.loads(stdout.getvalue())["history_omission_checks"]
            self.assertTrue(checks["daily"]["passed"])
            self.assertEqual(checks["weekly"]["omitted_samples_observed"], 2)
            self.assertFalse(checks["weekly"]["passed"])
            self.assertIsNone(checks["monthly"]["omitted_samples_observed"])
            self.assertFalse(checks["monthly"]["passed"])

    def test_capture_window_peak_qualifies_only_new_contiguous_captures_in_one_boot(self):
        baseline = {"capture_count": 5, "last_capture_us": 90, "max_capture_us": 100}
        next_capture = {**baseline, "capture_count": 6, "last_capture_us": 50}
        sample = {**PAUSED_STATUS, "boot_session_id": "0123456789abcdef"}
        cases = ((next_capture, 50, 50, 0), (next_capture, 49, 50, 1),
                 ({**next_capture, "capture_count": 7}, 100, None, 1),
                 ({**next_capture, "max_capture_us": 101}, 100, None, 1),
                 (baseline, 100, None, 1), (None, 100, None, 1))
        with tempfile.TemporaryDirectory() as directory:
            for i, (last, limit, measured, expected) in enumerate(cases):
                with self.subTest(last=last, limit=limit):
                    path = Path(directory) / f"capture-window-{i}.jsonl"
                    statuses = [{**sample, "uptime_s": 100 + j, "history_capture_timing": timing}
                                for j, timing in enumerate((baseline, baseline, last, last))]
                    self.assertEqual(self.record_statuses(path, statuses)[0], 0)
                    args = ["record_soak.py", "--report", str(path), "--max-window-history-capture-us", str(limit)]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    check = json.loads(stdout.getvalue())["history_capture_window_check"]
                    self.assertEqual(check["measured_us"], measured)

    def test_capture_window_withholds_peak_on_reset_missing_sample_or_saturation(self):
        start = {"firmware": "test", "duration_s": 60, "interval_s": 5}
        def sample(n, counter, boot="0123456789abcdef"):
            return {"type": "sample", "healthy": True, "elapsed_s": n, "uptime_s": n, "boot_session_id": boot,
                    "history_capture_timing": {"capture_count": counter, "last_capture_us": 5, "max_capture_us": 10}}

        cases = ([sample(0, 5), sample(30, 6, "2222222222222222")],
                 [sample(0, 5), sample(15, 5), {**sample(30, 6), "history_capture_timing": None}],
                 [sample(0, record_soak.UINT32_MAX - 1), sample(30, record_soak.UINT32_MAX)],
                 [sample(0, 5), sample(30, 4), sample(60, 5)])
        for rows in cases:
            with self.subTest(rows=rows):
                report = record_soak.summarize_rows(start, rows, interim=True)
                self.assertIsNone(report["history_capture_window_peak_us"])

    def test_clean_i2c_scans_require_stable_topology_and_new_completed_scans(self):
        initial = {"mux_state": "available", "completed_count": 7, "inventory_age_ms": 23,
                   "scope_failure_count": 3, "transport_failure_count": 1}
        later = {**initial, "completed_count": 8}
        cases = (
            ("available", initial, later, 2, True),
            ("direct bus", {**initial, "mux_state": "absent"}, {**later, "mux_state": "absent"}, 2, True),
            ("no fresh scan", initial, initial, 2, False),
            ("topology changed", initial, {**later, "mux_state": "absent"}, 2, False),
            ("scope fault", initial, {**later, "scope_failure_count": 4}, 2, False),
            ("transport fault", initial, {**later, "transport_failure_count": 2}, 2, False),
            ("counter reset", initial, {**later, "scope_failure_count": 0}, 2, False),
            ("unknown topology", initial, {**later, "mux_state": "unknown"}, 2, False),
            ("missing data", None, later, 1, False),
            ("invalid inventory age", initial, {**later, "inventory_age_ms": True}, 1, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (name, first, last, observations, passed) in enumerate(cases):
                with self.subTest(name=name):
                    path = Path(directory) / f"i2c-{index}.jsonl"
                    self.record_statuses(path, [
                        {**PAUSED_STATUS, "uptime_s": 100, "i2c_root_scan": first},
                        {**PAUSED_STATUS, "uptime_s": 101, "i2c_root_scan": last},
                    ])
                    args = ["record_soak.py", "--report", str(path), "--require-clean-i2c-root-scans"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    check = json.loads(stdout.getvalue())["i2c_root_scan_check"]
                    self.assertEqual(check["samples_with_counters"], observations)
                    self.assertIs(check["passed"], passed)
                    if passed:
                        self.assertEqual(check["observed_deltas"], {
                            "completed_count": 1, "scope_failure_count": 0, "transport_failure_count": 0,
                        })

    def test_report_keeps_client_read_peaks_separate_from_server_timings(self):
        start = {"firmware": "test-build", "duration_s": 5, "interval_s": 5}
        report = record_soak.summarize_rows(start, [
            {"type": "sample", "elapsed_s": 0, "healthy": True, "read_ms": 220, "bytes": 2500},
            {"type": "history_request", "route": "live", "read_ms": 1200},
            {"type": "snapshot_request", "route": "events", "read_ms": 310},
            {"type": "snapshot_request", "route": "events", "read_ms": 400, "error": "http_status"},
            {"type": "snapshot_request", "route": "unknown", "read_ms": 9999},
            {"type": "sample", "elapsed_s": 5, "healthy": True, "read_ms": True, "bytes": 1500},
            {"type": "finished", "elapsed_s": 5},
        ])
        self.assertEqual(report["status_read_peak_ms"], 220)
        self.assertEqual(report["status_response_peak_bytes"], 2500)
        self.assertEqual(report["history_workload"]["read_peaks_ms"], {"live": 1200})
        self.assertEqual(report["snapshot_workload"]["read_peaks_ms"], {"events": 400})
        self.assertEqual(report["snapshot_http_peaks_since_boot"], {})

    def test_body_length_report_counts_legacy_failures_and_measures_only_valid_shortfalls(self):
        start = {"firmware": "test-build", "duration_s": 10, "interval_s": 5}
        rows = [{"type": "sample", "elapsed_s": 0, "healthy": True}]
        for measures in ({}, {"advertised_bytes": 80, "received_bytes": 60},
                         {"advertised_bytes": 90, "received_bytes": 20},
                         {"advertised_bytes": 8, "received_bytes": True}):
            rows.append({"type": "error", "reason": "body_length", **measures})
        rows.extend([
            {"type": "snapshot_request", "route": "signals", "status": 200, "error": "body_length"},
            {"type": "history_request", "route": "live", "status": 200, "error": "body_length",
             "advertised_bytes": 90, "received_bytes": 0},
            {"type": "error", "reason": "URLError"},
            {"type": "finished", "elapsed_s": 10},
        ])
        report = record_soak.summarize_rows(start, rows)
        self.assertEqual(report["http_body_length_failures"], {
            "status": {"count": 4, "measured": 2, "max_shortfall_bytes": 70,
                       "min_received_bytes": 20, "max_received_bytes": 60},
            "snapshot/signals": {"count": 1, "measured": 0, "max_shortfall_bytes": None,
                       "min_received_bytes": None, "max_received_bytes": None},
            "history/live": {"count": 1, "measured": 1, "max_shortfall_bytes": 90,
                       "min_received_bytes": 0, "max_received_bytes": 0},
        })
        self.assertFalse(report["status_checks_passed"])
        self.assertFalse(report["workload_checks_passed"])

    def test_workload_failures_share_only_adjacent_same_boot_route_counters(self):
        start = {"firmware": "test", "duration_s": 60, "interval_s": 5,
                 "history_routes": ["weekly"], "snapshot_routes": ["events"]}
        failed = {"type": "history_request", "route": "weekly", "error": "URLError"}
        failed_snapshot = {"type": "snapshot_request", "route": "events", "status": 503}
        sample = {"type": "sample", "healthy": True, "cube_id": "board2", "boot_session_id": "1234567890abcdef"}
        def timing(responses, failures):
            return {**dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 1), "last_status": 200,
                    "unavailable_count": 0, "response_count": responses, "send_failure_count": failures}
        first = {**sample, "untouched_http_routes": {"history": ["weekly"], "snapshot": ["events"]}}
        seen = {**sample, "history_http_timing": {"weekly": timing(4, 1)}}
        rows = [failed, first, failed, failed_snapshot, failed, seen, failed, seen, failed]
        def report(rows):
            return record_soak.summarize_rows(start, [dict(row, elapsed_s=i) for i, row in enumerate(rows)],
                                              interim=True)["workload_failure_windows"]
        result = report(rows)
        self.assertEqual(result["history/weekly"], {"bracketed_reads": 3, "unbracketed_reads": 2, "windows": 2,
                         "unchanged_windows": 1, "responses_in_windows": 4, "send_failures_in_windows": 1})
        self.assertEqual(result["snapshot/events"]["unbracketed_reads"], 1)
        self.assertEqual(result["snapshot/events"]["windows"], 0)
        for final in ({**seen, "cube_id": "other"}, {**seen, "boot_session_id": "0" * 16}, sample,
                      {**sample, "history_http_timing": {"weekly": timing(3, 1)}},
                      {**sample, "history_http_timing": {"weekly": timing(record_soak.UINT32_MAX, 1)}}):
            with self.subTest(final=final):
                result = report([seen, failed, final, seen])["history/weekly"]
                self.assertEqual((result["windows"], result["unbracketed_reads"]), (0, 1))

    def test_status_short_read_windows_require_matching_board_boot_and_usable_counters(self):
        start = {"firmware": "test", "duration_s": 60, "interval_s": 5}
        error = {"type": "error", "reason": "body_length"}
        def sample(count, **extra):
            return {"type": "sample", "healthy": True, "cube_id": "board2",
                    "boot_session_id": "1234567890abcdef", "status_http_send_failures": count, **extra}
        detail = {"reason": "deadline", "requested_bytes": 200, "accepted_bytes": 80}
        rows = [error, sample(2), error, error, sample(4, last_status_write_failure=detail),
                error, sample(4, last_status_write_failure=detail), error, sample(5, cube_id="board1"),
                error, sample(6), error, sample(7, boot_session_id="fedcba0987654321"),
                error, sample(8), error, sample(1), error, sample(True), error,
                sample(record_soak.UINT32_MAX), error, sample(record_soak.UINT32_MAX), error]
        rows = [dict(row, elapsed_s=index) for index, row in enumerate(rows)]
        result = record_soak.summarize_rows(start, rows, interim=True)["status_short_read_windows"]
        self.assertEqual(result, {"equal_count_windows": 1, "different_count_windows": 1,
                                 "bracketed_short_reads": 3, "send_failures_in_windows": 2,
                                 "unbracketed_short_reads": 10, "last_write_reasons": {"deadline": 1}})

    def test_equipment_digest_pins_the_export_without_logging_the_configuration(self):
        configuration = {"revision": 0, "equipment": [{"name": "private fixture"}], "fan_ports": []}
        backup = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                  "firmware_version": "test-build", "configuration": configuration}
        digest = record_soak.json_digest(configuration)
        options = ("--snapshot-route", "equipment_configuration", "--expect-equipment-sha256", digest.upper())
        with tempfile.TemporaryDirectory() as directory:
            for name, document, expected_error in (
                    ("match", backup, None), ("revision", {**backup, "configuration": {**configuration, "revision": 1}},
                                             "invalid_equipment_export"),
                    ("changed", {**backup, "configuration": {**configuration, "equipment": []}}, "equipment_digest_mismatch"),
                    ("build", {**backup, "firmware_version": "other"}, "invalid_equipment_export")):
                with self.subTest(name=name):
                    path = Path(directory) / (name + ".jsonl")
                    result, _, rows = self.record_responses(path, [
                        status_response({**PAUSED_STATUS, "uptime_s": 50}), status_response(document),
                        status_response({**PAUSED_STATUS, "uptime_s": 55})], 5, 5, options)
                    self.assertEqual(result, int(expected_error is not None))
                    self.assertEqual(rows[0]["expected_equipment_sha256"], digest)
                    self.assertNotIn("private fixture", path.read_text())
                    probe = next(row for row in rows if row["type"] == "snapshot_request")
                    self.assertEqual(probe.get("error"), expected_error)
                    with patch.object(sys, "argv", ["record_soak.py", "--report", str(path)]), redirect_stdout(io.StringIO()) as out:
                        report_result = record_soak.main()
                    report = json.loads(out.getvalue())
                    self.assertEqual(report["equipment_digest_check"]["passed"], expected_error is None)
                    self.assertEqual(report_result, int(expected_error is not None))
                    if expected_error is None:
                        self.assertEqual(report["equipment_digest_evidence"], {"reads": 1, "observed": 1,
                                                                              "first": digest, "stable": True})
                        # Old logs may report a successful read but retain no configuration digest.
                        probe.pop("equipment_sha256")
                        replay = record_soak.summarize_rows(rows[0], rows[1:])["equipment_digest_evidence"]
                        self.assertFalse(replay["stable"])

    def test_last_short_write_timing_excludes_ambiguous_response_counts_or_lengths(self):
        start = {"firmware": "test", "duration_s": 20, "interval_s": 1}
        def sample(count, failures, elapsed):
            return {"type": "sample", "cube_id": "board2", "boot_session_id": "a" * 16, "healthy": True,
                    "status_http_send_failures": failures, "status_http_timing": {"response_count": count,
                         "last_status": 200, "last_bytes": 17064, "last_send_us": elapsed}}
        short = {"type": "error", "reason": "body_length"}
        rows = [sample(0, 0, 200), dict(short, advertised_bytes=17064), sample(2, 1, 250553),
                short, short, sample(5, 3, 1000), short, sample(8, 4, 999999),
                dict(short, advertised_bytes=12), sample(10, 5, 999999), short,
                {"type": "error", "reason": "URLError"}, sample(12, 6, 999999)]
        report = record_soak.summarize_rows(start, [dict(row, elapsed_s=i) for i, row in enumerate(rows)], interim=True)
        self.assertEqual(report["status_short_read_timing"], {"matched_windows": 2, "confirmed_lengths": 1,
                         "at_least_250_ms": 1, "min_last_send_us": 1000, "max_last_send_us": 250553})

    def test_client_and_firmware_short_body_bytes_need_one_identified_write(self):
        def sample(n, failures, phase="body", requested=100):
            return dict(type="sample", elapsed_s=n, cube_id="board", boot_session_id="a"*16, healthy=True,
                        status_http_send_failures=failures,
                        status_http_timing=dict(response_count=n, last_status=200, last_bytes=100, last_send_us=251000),
                        last_status_write_failure=dict(phase=phase, reason="deadline", accepted_bytes=60,
                                                       requested_bytes=requested))
        def short(received):
            return dict(type="error", reason="body_length", advertised_bytes=100, received_bytes=received)
        rows = [sample(0, 0), short(60), sample(2, 1), short(41), sample(4, 2),
                short(60), sample(6, 3, "header"), short(60), sample(8, 4, requested=101),
                short(60), short(60), sample(11, 6), short(60), sample(14, 7),
                short(True), sample(16, 8), short(60), sample(18, 10)]
        report = record_soak.summarize_rows({"firmware": "test", "interval_s": 1, "duration_s": 30},
                                             [dict(row, elapsed_s=i) for i, row in enumerate(rows)], interim=True)
        self.assertEqual(report["status_short_body_byte_comparison"],
                         {"exclusive": {"equal": 1, "different": 1}, "shared_or_unknown": {"equal": 1, "different": 0}})

    def test_rssi_coverage_and_short_read_window(self):
        start = {"firmware": "test", "duration_s": 12, "interval_s": 1}
        baseline = {"type": "sample", "cube_id": "board2", "boot_session_id": "a" * 16,
                    "status_http_send_failures": 1, "healthy": True}
        error = {"type": "error", "reason": "body_length"}
        rows = [dict(baseline, wifi_rssi_dbm=-70), error, dict(baseline, wifi_rssi_dbm=-61),
                dict(baseline, wifi_rssi_dbm=-81), error, dict(baseline, wifi_rssi_dbm=True),
                dict(baseline, wifi_rssi_dbm=0), error, dict(baseline, wifi_rssi_dbm=-128)]
        report = record_soak.summarize_rows(start, [dict(row, elapsed_s=i) for i, row in enumerate(rows)],
                                            interim=True)["wifi_signal"]
        self.assertEqual(report, {"samples_with_rssi": 3, "weakest_dbm": -81, "strongest_dbm": -61,
                         "short_read_windows_with_rssi": 1, "latest_short_read_window_with_rssi": {
                             "before_dbm": -70, "after_dbm": -61, "short_reads": 1, "send_failure_delta": 0}})
        self.assertIsNone(record_soak.wifi_rssi("-55"))
        self.assertEqual(record_soak.wifi_rssi(-127), -127)

    def test_status_capture_keeps_valid_last_write_failure_detail(self):
        failure = {"reason": "deadline", "requested_bytes": 15000, "accepted_bytes": 5760}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "failed-write.jsonl"
            states = [status_response({**PAUSED_STATUS, "uptime_s": 50 + index,
                                       "last_status_write_failure": detail}) for index, detail in enumerate(
                (None, failure, {**failure, "requested_bytes": 20}, {**failure, "accepted_bytes": False},
                 {**failure, "reason": "unknown"}, {**failure, "phase": "body"},
                 {**failure, "phase": "private"}))]
            result, _, rows = self.record_responses(path, states, 6, 1)
            self.assertEqual(result, 0)
            self.assertEqual([row["last_status_write_failure"] for row in rows if row["type"] == "sample"],
                             [None, failure, None, None, None, {**failure, "phase": "body"}, failure])

    def test_client_503s_are_attributed_to_the_failed_route(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "client-errors.jsonl"
            responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}),
                         HTTPError("http://grova.test/history", 503, "Unavailable", {}, None),
                         HTTPError("http://grova.test/status", 503, "Unavailable", {}, None),
                         TimeoutError(), status_response({**PAUSED_STATUS, "uptime_s": 115})]
            result, _, rows = self.record_responses(path, responses, 15, 5, ("--history-route", "live"))
            self.assertEqual(result, 1)
            self.assertEqual([row.get("status") for row in rows if row["type"] == "error"], [503, None])
            report = record_soak.summarize(path)
            self.assertEqual(report["http_client_failures"], {
                "status": {"failed_reads": 2, "http_503": 1, "failures_without_status": 1},
                "history/live": {"failed_reads": 1, "http_503": 1, "failures_without_status": 0}})
            self.assertEqual(report["http_transport_failures_by_route"], {"status": {"timeout": 1}})
            self.assertFalse(report["status_checks_passed"])

    def test_transport_error_evidence_is_typed_and_route_specific(self):
        self.assertEqual(record_soak.transport_evidence(record_soak.RemoteDisconnected()),
                         {"transport_error": "remote_disconnected"})
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "transport.jsonl"
            marker = "private host name"
            responses = [status_response({**PAUSED_STATUS, "uptime_s": 100}),
                         URLError(TimeoutError(marker)), URLError(ConnectionRefusedError(marker)),
                         URLError(marker), status_response({**PAUSED_STATUS, "uptime_s": 115})]
            code, _, rows = self.record_responses(path, responses, 15, 5, ("--history-route", "weekly"))
            self.assertEqual(code, 1)
            self.assertNotIn(marker, path.read_text(encoding="utf-8"))
            failures = [row for row in rows if row["type"] == "error" or row.get("error")]
            self.assertEqual([row.get("transport_error") for row in failures], ["timeout", "connection_refused", None])
            report = record_soak.summarize(path)
            self.assertEqual(report["http_transport_failures_by_route"],
                             {"history/weekly": {"timeout": 1}, "status": {"connection_refused": 1}})
            self.assertEqual(report["http_client_failures"]["status"]["failed_reads"], 2)
            for row in failures:
                row.pop("transport_error", None)
            self.assertEqual(record_soak.summarize_rows(rows[0], rows[1:])["http_transport_failures_by_route"], {})

    def test_history_workload_records_errors_and_aborts_on_state_change(self):
        with tempfile.TemporaryDirectory() as directory:
            for change, reason in (({"equipment_revision": 1}, "equipment_revision_changed"),
                                   ({"rest_mode": {"enabled": False}}, "controller_state_changed")):
                with self.subTest(change=change):
                    path = Path(directory) / f"{reason}.jsonl"
                    responses = [
                        status_response({**PAUSED_STATUS, "uptime_s": 100}),
                        HTTPError("http://grova.test/api/v1/history", 503, "Unavailable", {}, None),
                        status_response({**PAUSED_STATUS, "uptime_s": 105, **change}),
                    ]
                    result, requests, rows = self.record_responses(path, responses, 10, 5,
                                                                  ("--history-route", "live"))
                    self.assertEqual(result, 2)
                    self.assertEqual(len(requests), 3)
                    self.assertEqual(rows[2]["status"], 503)
                    self.assertEqual(rows[-1]["reason"], reason)
                    self.assertEqual(record_soak.summarize(path)["history_workload"]["errors"], 1)

    def test_read_probe_bounds_body_and_rejects_short_or_empty_read(self):
        for body, headers, error in ((b"1234", {}, "body_limit"),
                                     (b"12", {"Content-Length": "3"}, "body_length"),
                                     (b"", {}, "empty_body")):
            with self.subTest(error=error), patch.object(record_soak, "WORKLOAD_MAX_BODY", 3):
                response = io.BytesIO(body)
                response.status = 200
                response.headers = headers
                expected = {"status": 200, "error": error}
                if error == "body_length":
                    expected.update(advertised_bytes=3, received_bytes=2)
                self.assertEqual(record_soak.probe_workload(lambda *args, **kwargs: response, "unused"), expected)

    def test_report_counts_legacy_empty_read_after_success_as_workload_failure(self):
        start = {"firmware": "test-build", "duration_s": 10, "interval_s": 5, "history_routes": ["live"]}
        request = {"type": "history_request", "route": "live", "status": 200, "bytes": 2, "elapsed_s": 1}
        report = record_soak.summarize_rows(start, [
            request, {**request, "bytes": 0, "elapsed_s": 6}, {"type": "finished", "elapsed_s": 10},
        ])
        self.assertEqual(report["history_workload"]["routes_without_success"], [])
        self.assertEqual(report["history_workload"]["errors"], 1)
        self.assertFalse(report["workload_checks_passed"])

    def test_report_requires_one_recording_and_accepts_an_open_log(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5}
        sample = {"type": "sample", "elapsed_s": 5, "healthy": True}
        self.assertFalse(record_soak.summarize_rows(start, [sample])["complete"])
        for rows in ([sample, start, sample],
                     [sample, {"type": "finished", "elapsed_s": 10}, sample],
                     [sample, {"type": "aborted", "elapsed_s": 7}, sample]):
            with self.subTest(rows=rows), self.assertRaisesRegex(ValueError, "one recording per log"):
                record_soak.summarize_rows(start, rows)

    def test_terminal_duration_covers_the_last_workload_observation(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 10, "interval_s": 5,
                 "history_routes": ["live"]}
        rows = [{"type": "sample", "elapsed_s": 9, "healthy": True},
                {"type": "history_request", "route": "live", "status": 200, "bytes": 42, "elapsed_s": 11},
                {"type": "finished", "elapsed_s": 10}]
        report = record_soak.summarize_rows(start, rows)
        self.assertFalse(report["complete"])
        self.assertEqual(report["completion_failure"], "terminal_before_observation")
        rows[-1]["elapsed_s"] = 11
        self.assertTrue(record_soak.summarize_rows(start, rows)["complete"])
        for duration, interval in ((True, 1), (10, False), (0, 1), (5, 6), ("10", 1)):
            with self.subTest(duration=duration, interval=interval), self.assertRaisesRegex(ValueError, "start record"):
                record_soak.summarize_rows({**start, "duration_s": duration, "interval_s": interval}, rows)

    def test_first_status_requires_typed_health_before_workload(self):
        for health in ({"healthy": "true"}, {"warning": None}, {"warning": False}):
            with self.subTest(health=health), tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "invalid-health.jsonl"
                response = status_response({**PAUSED_STATUS, "uptime_s": 100, **health})
                result, requests, rows = self.record_responses(
                    path, [response], 5, 5, ("--history-route", "live"),
                )
                self.assertEqual(result, 2)
                self.assertEqual(len(requests), 1)
                self.assertEqual([row["type"] for row in rows], ["start", "error", "aborted"])
                self.assertEqual(rows[-1]["reason"], "initial_status_unavailable")

    def test_interrupted_body_retains_http_phase_and_delivered_bytes(self):
        for headers, failure, count in (({"Content-Length": "10"}, TimeoutError(), 3),
                                         ({}, IncompleteRead(b"12", 5), 5)):
            for route in ("status", "weekly"):
                response = mock_response(b"", headers)
                with self.subTest(route=route, headers=headers), patch.object(
                        response, "read1", side_effect=[b"123", failure]), tempfile.TemporaryDirectory() as temp:
                    if route == "status":
                        _, _, rows = self.record_responses(Path(temp) / "record.jsonl", [response], 1, 1)
                        row = rows[1]
                    else:
                        row = record_soak.probe_workload(lambda *a, **kw: response, "http://grova.test/weekly")
                    self.assertEqual(row["status"], 200)
                    self.assertTrue(row["body_read_interrupted"])
                    self.assertEqual(row["received_bytes"], count)
                    self.assertEqual(row.get("advertised_bytes"), 10 if headers else None)
                    if isinstance(failure, TimeoutError):
                        self.assertEqual(row["transport_error"], "timeout")

    def test_status_body_limits_and_short_read_abort_before_the_first_sample(self):
        cases = (
            (b"1234", {}, "body_limit"),
            (b"{}", {"Content-Length": "4"}, "body_limit"),
            (b"{}", {"Content-Length": "3"}, "body_length"),
            (b"[]", {}, "ValueError"),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (body, headers, error) in enumerate(cases):
                with self.subTest(error=error), patch.object(record_soak, "STATUS_MAX_BODY", 3):
                    path = Path(directory) / f"invalid-status-{index}.jsonl"
                    result, requests, rows = self.record_responses(path, [mock_response(body, headers)], 1, 1)
                    self.assertEqual(result, 2)
                    self.assertEqual(len(requests), 1)
                    self.assertEqual(rows[1]["reason"], error)
                    if error == "body_length":
                        self.assertEqual(rows[1]["advertised_bytes"], 3)
                        self.assertEqual(rows[1]["received_bytes"], 2)
                    self.assertEqual(rows[-1]["reason"], "initial_status_unavailable")

    def test_status_read_rejects_a_body_received_after_the_deadline(self):
        response = mock_response(b"{}")
        with patch.object(record_soak.time, "monotonic", side_effect=[0, 10]):
            with self.assertRaisesRegex(record_soak.ResponseBodyError, "body_deadline"):
                record_soak.read_status(lambda *args, **kwargs: response, "unused")

    def test_status_read_rejects_conflicting_and_nonfinite_measurements(self):
        for fields, reason in (
            (b'"fan1":{"current_pct":100,"current_pct":0}', "Duplicate field"),
            (b'"value":NaN', "Non-finite number"),
            (b'"value":1e500', "Non-finite number"),
        ):
            with self.subTest(reason=reason):
                response = mock_response(b'{"healthy":true,"warning":"",' + fields + b'}')
                with self.assertRaisesRegex(ValueError, reason):
                    record_soak.read_status(lambda *args, **kwargs: response, "unused")

    def test_status_read_reports_parser_recursion_failure_as_invalid_data(self):
        with patch.object(record_soak.json, "loads", side_effect=RecursionError):
            with self.assertRaisesRegex(ValueError, "nesting limit"):
                record_soak.read_status(lambda *args, **kwargs: mock_response(b'{}'), "unused")

    def test_history_workload_rejects_invalid_options_before_opening_file(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "invalid.jsonl"
            base = ["record_soak.py", "http://grova.test", "--version", "test-build",
                    "--output", str(path), "--duration", "10"]
            for options, message in (
                (["--interval", "4", "--history-route", "live"], "at least 5 seconds"),
                (["--interval", "4", "--snapshot-route", "events"], "at least 5 seconds"),
                (["--interval", "5", "--history-route", "summary"], "requires --history-series"),
            ):
                with (self.subTest(options=options), patch.object(sys, "argv", [*base, *options]),
                      redirect_stderr(io.StringIO()) as stderr, self.assertRaises(SystemExit) as exit_code):
                    record_soak.main()
                self.assertEqual(exit_code.exception.code, 2)
                self.assertIn(message, stderr.getvalue())
                self.assertFalse(path.exists())

    def test_records_and_summarizes_psram_with_missing_and_zero_values(self):
        initial = {"free_psram": 6000, "minimum_free_psram": 5000, "largest_free_psram_block": 4000}
        final = {"free_psram": 0, "minimum_free_psram": 0, "largest_free_psram_block": 0}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, **initial},
            {**PAUSED_STATUS, "uptime_s": 101},
            {**PAUSED_STATUS, "uptime_s": 102, **final},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "soak.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            self.assertEqual(requests, 3)
            samples = [row for row in rows if row["type"] == "sample"]
            for key in initial:
                self.assertEqual([sample[key] for sample in samples], [initial[key], None, final[key]])
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertEqual(summary["equipment_revision"], 0)
        self.assertEqual(summary["free_psram_first_bytes"], 6000)
        self.assertEqual(summary["free_psram_last_bytes"], 0)
        self.assertEqual(summary["free_psram_min_bytes"], 0)
        self.assertEqual(summary["psram_low_water_min_bytes"], 0)
        self.assertEqual(summary["largest_free_psram_block_min_bytes"], 0)

    def test_preserves_heap_and_loop_stack_low_water_marks(self):
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "free_heap": 1000,
             "minimum_free_heap": 900, "minimum_free_loop_stack": 800},
            {**PAUSED_STATUS, "uptime_s": 101, "free_heap": 1100},
            {**PAUSED_STATUS, "uptime_s": 102, "free_heap": 1200,
             "minimum_free_heap": 700, "minimum_free_loop_stack": 0},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "memory.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            self.assertEqual(requests, 3)
            self.assertEqual([row["minimum_free_loop_stack"] for row in rows
                              if row["type"] == "sample"], [800, None, 0])
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertEqual(summary["free_heap_min_bytes"], 1000)
        self.assertEqual(summary["heap_low_water_min_bytes"], 700)
        self.assertEqual(summary["loop_stack_low_water_min_bytes"], 0)
        self.assertEqual(summary["first_sample_memory_bytes"], {
            "free_heap": 1000, "minimum_free_heap": 900, "minimum_free_loop_stack": 800,
        })
        self.assertEqual(summary["last_sample_memory_bytes"], {
            "free_heap": 1200, "minimum_free_heap": 700, "minimum_free_loop_stack": 0,
        })

    def test_memory_change_compares_disjoint_windows_with_complete_boot_evidence(self):
        start = {"type": "start", "duration_s": 60, "interval_s": 5, "firmware": "test"}
        values = [0, 100, 100, 110, 120, 50, 60, 60, 70, 900]
        samples = [{"type": "sample", "elapsed_s": n * 5, "uptime_s": n * 5, "healthy": True,
                    "boot_session_id": "0123456789abcdef", "free_heap": value, "free_psram": 8000}
                   for n, value in enumerate(values)]
        def changes(rows):
            return record_soak.summarize_rows(start, rows, interim=True)["memory_change_bytes"]
        self.assertEqual(changes(samples)["free_heap"], {"first_median": 100, "last_median": 60, "change": -40})
        self.assertEqual(changes(samples[:-1]), {})
        samples[3].pop("free_heap")
        self.assertNotIn("free_heap", changes(samples))
        self.assertEqual(changes(samples)["free_psram"]["change"], 0)
        samples[-1]["boot_session_id"] = "0000000000000001"
        self.assertEqual(changes(samples), {})

    def test_memory_drop_limit_requires_evidence_and_accepts_exact_limit(self):
        statuses = [{**PAUSED_STATUS, "boot_session_id": "0123456789abcdef", "uptime_s": i,
                     "free_heap": 100 if i < 5 else 60} for i in range(10)]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "drop.jsonl"
            self.assertEqual(self.record_statuses(path, statuses)[0], 0)
            for field, limit, change, expected in (("free_heap", 40, -40, 0), ("free_heap", 39, -40, 1),
                                                   ("free_psram", 0, None, 1)):
                with self.subTest(field=field, limit=limit):
                    args = ["record_soak.py", "--report", str(path), "--max-memory-drop-bytes", field, str(limit)]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), expected)
                    check = json.loads(stdout.getvalue())["memory_drop_checks"][field]
                    self.assertEqual(check, {"median_change_bytes": change, "max_drop_bytes": limit,
                                             "passed": expected == 0})

    def test_report_checks_configured_memory_floors(self):
        first = {**PAUSED_STATUS, "uptime_s": 100, "minimum_free_heap": 700,
                 "minimum_free_loop_stack": 0, "largest_free_heap_block": 1000,
                 "minimum_free_psram": False, "largest_free_psram_block": 5000}
        last = {**first, "uptime_s": 101, "minimum_free_heap": 600, "largest_free_heap_block": 900,
                "largest_free_psram_block": 4000}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "floors.jsonl"
            self.record_statuses(path, [first, last])
            base = ["record_soak.py", "--report", str(path)]
            for args, expected_code, expected_checks in (
                ([], 0, None),
                (["--min-heap-low-water-bytes", "600", "--min-loop-stack-low-water-bytes", "0"], 0,
                 {"heap_low_water": (600, 600, True), "loop_stack_low_water": (0, 0, True)}),
                (["--min-largest-heap-block-bytes", "901", "--min-psram-low-water-bytes", "0"], 1,
                 {"largest_heap_block": (900, 901, False), "psram_low_water": (None, 0, False)}),
                (["--min-largest-psram-block-bytes", "4000"], 0,
                 {"largest_psram_block": (4000, 4000, True)}),
                (["--min-largest-psram-block-bytes", "4001"], 1,
                 {"largest_psram_block": (4000, 4001, False)}),
            ):
                with (self.subTest(args=args), patch.object(sys, "argv", [*base, *args]),
                      redirect_stdout(io.StringIO()) as stdout):
                    self.assertEqual(record_soak.main(), expected_code)
                report = json.loads(stdout.getvalue())
                self.assertEqual(report["cube_id"], PAUSED_STATUS["cube_id"])
                if expected_checks is None:
                    self.assertNotIn("memory_floor_checks", report)
                    continue
                self.assertEqual(report["memory_floors_passed"], expected_code == 0)
                self.assertEqual(report["memory_floor_checks"], {
                    name: {"measured_bytes": measured, "required_min_bytes": required, "passed": passed,
                           "samples_with_value": 0 if measured is None else 2}
                    for name, (measured, required, passed) in expected_checks.items()
                })

    def test_memory_floor_rejects_a_missing_sample_even_when_the_minimum_meets_it(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing-memory-sample.jsonl"
            statuses = [
                {**PAUSED_STATUS, "uptime_s": 100, "minimum_free_heap": 700},
                {**PAUSED_STATUS, "uptime_s": 101},
            ]
            self.record_statuses(path, statuses)
            args = ["record_soak.py", "--report", str(path), "--min-heap-low-water-bytes", "700"]
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
        report = json.loads(stdout.getvalue())
        self.assertTrue(report["status_checks_passed"])
        self.assertEqual(report["memory_floor_checks"]["heap_low_water"], {
            "measured_bytes": 700, "required_min_bytes": 700, "samples_with_value": 1, "passed": False,
        })

    def test_memory_floors_require_completed_report(self):
        status = {**PAUSED_STATUS, "uptime_s": 100, "minimum_free_heap": 700}
        changed = {**status, "uptime_s": 101, "equipment_revision": 1}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "aborted.jsonl"
            self.record_statuses(path, [status, changed])
            args = ["record_soak.py", "--report", str(path), "--min-heap-low-water-bytes", "1"]
            with (patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout):
                self.assertEqual(record_soak.main(), 1)
        report = json.loads(stdout.getvalue())
        self.assertTrue(report["memory_floors_passed"])
        self.assertFalse(report["status_checks_passed"])

    def test_rejects_live_and_negative_memory_floors(self):
        for args, message in (
            (["--min-heap-low-water-bytes", "0"], "Memory floors require --report"),
            (["--report", "unused", "--min-heap-low-water-bytes", "-1"], "non-negative byte counts"),
        ):
            with (self.subTest(args=args), patch.object(sys, "argv", ["record_soak.py", *args]),
                  redirect_stderr(io.StringIO()) as stderr, self.assertRaises(SystemExit) as result):
                record_soak.main()
            self.assertEqual(result.exception.code, 2)
            self.assertIn(message, stderr.getvalue())

    def test_report_ignores_an_unterminated_record_while_open(self):
        start = {"type": "start", "firmware": "test-build", "duration_s": 5, "interval_s": 5}
        sample = {"type": "sample", "elapsed_s": 0, "healthy": True, "free_heap": 900}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "running.jsonl"
            path.write_text(f'{json.dumps(start)}\n{json.dumps(sample)}\n{{"type":"finished"',
                            encoding="utf-8")
            running = record_soak.summarize(path)
            self.assertFalse(running["complete"])
            self.assertEqual(running["recorded_duration_s"], 0)
            self.assertEqual(running["samples"], 1)
            self.assertEqual(running["free_heap_min_bytes"], 900)
            with path.open("a", encoding="utf-8") as output:
                output.write(',"elapsed_s":5}\n')
            self.assertTrue(record_soak.summarize(path)["status_checks_passed"])
            with path.open("a", encoding="utf-8") as output:
                output.write('{"type":"start"')
            for interim in (False, True):
                with self.assertRaisesRegex(ValueError, "after terminal record"):
                    record_soak.summarize(path, interim=interim)

    def test_detects_boot_changes_even_with_increasing_sampled_uptime(self):
        session = "1234567890abcdef"
        first = {**PAUSED_STATUS, "uptime_s": 100, "boot_session_id": session}
        for name, value, reason in (
            ("same", session, None), ("restarted", "abcdef1234567890", "boot_session_changed"),
            ("missing", None, "boot_session_changed"), ("malformed", "missing", "invalid_boot_session"),
        ):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "boot-session.jsonl"
                final = {**first, "uptime_s": 101}
                if value is None:
                    del final["boot_session_id"]
                else:
                    final["boot_session_id"] = value
                result, requests, rows = self.record_statuses(path, [first, final])
                report = record_soak.summarize(path)
                self.assertEqual(result, 2 if reason else 0)
                self.assertEqual(requests, 2)
                self.assertEqual(rows[1]["boot_session_id"], session)
                self.assertEqual(report["boot_session_id"], session)
                self.assertEqual(report["status_checks_passed"], reason is None)
                self.assertEqual(rows[-1].get("reason"), reason)

    def test_requires_valid_controller_identity_and_integer_uptime(self):
        first = {**PAUSED_STATUS, "uptime_s": 100}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing-identity.jsonl"
            result, requests, rows = self.record_statuses(path, [{**first, "cube_id": None}, first])
            self.assertEqual((result, requests), (2, 1))
            self.assertEqual([row["type"] for row in rows], ["start", "aborted"])
            self.assertEqual(rows[-1]["reason"], "invalid_controller_identity")
        for field, value, result, terminal, reason in (
            ("cube_id", None, 2, "aborted", "invalid_controller_identity"),
            ("cube_id", "", 2, "aborted", "invalid_controller_identity"),
            ("cube_id", " ", 2, "aborted", "invalid_controller_identity"),
            ("cube_id", 99, 2, "aborted", "invalid_controller_identity"),
            ("uptime_s", True, 1, "error", "ValueError"),
            ("uptime_s", -1, 1, "error", "ValueError"),
        ):
            with self.subTest(field=field, value=value), tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "typed-status.jsonl"
                bad = {**first, "uptime_s": 101, field: value}
                code, requests, rows = self.record_statuses(path, [first, bad])
                self.assertEqual((code, requests), (result, 2))
                self.assertEqual(len([row for row in rows if row["type"] == "sample"]), 1)
                self.assertIn(terminal, [row["type"] for row in rows if row.get("reason") == reason])
                self.assertFalse(record_soak.summarize(path)["status_checks_passed"])

    def test_detects_different_builds_with_the_same_version(self):
        first = {**PAUSED_STATUS, "uptime_s": 100, "firmware_elf_sha256": ELF_SHA256}
        second = {**first, "uptime_s": 101}
        with tempfile.TemporaryDirectory() as directory:
            for name, change, abort_reason in (
                ("same", {}, None),
                ("changed", {"firmware_elf_sha256": "34" * 32}, "firmware_build_changed"),
                ("disappeared", {}, "firmware_build_changed"),
                ("malformed", {"firmware_elf_sha256": "missing"}, "invalid_firmware_build"),
            ):
                with self.subTest(name=name):
                    path = Path(directory) / f"{name}.jsonl"
                    final = {**second, **change}
                    if name == "disappeared":
                        del final["firmware_elf_sha256"]
                    result, requests, rows = self.record_statuses(path, [first, final])
                    self.assertEqual(result, 2 if abort_reason else 0)
                    self.assertEqual(requests, 2)
                    self.assertEqual(rows[1]["firmware_elf_sha256"], ELF_SHA256)
                    summary = record_soak.summarize(path)
                    self.assertEqual(summary["firmware_elf_sha256"], ELF_SHA256)
                    self.assertEqual(summary["status_checks_passed"], abort_reason is None)
                    if abort_reason:
                        self.assertEqual([row["type"] for row in rows], ["start", "sample", "aborted"])
                        self.assertEqual(rows[-1]["reason"], abort_reason)

    def test_http_input_window_keeps_only_identified_unsaturated_deltas(self):
        data = dict(active=1, max_active=2, slots=2, external_slots=1, complete=9, rejected=2, idle=1,
                    timeouts=3, disconnected=4, errors=1, max_elapsed_ms=5002, max_step_us=712)
        last = dict(data, active=0, complete=12, idle=4, disconnected=5, timeouts=4, max_step_us=901)
        statuses = [dict(PAUSED_STATUS, uptime_s=100+i, boot_session_id="a"*16, http_input=row)
                    for i, row in enumerate((dict(data, private="hidden"), dict(data, active=3),
                                             dict(data, rejected=True), last))]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "input.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual((result, requests), (0, 4))
            self.assertEqual([r["http_input"] for r in rows if r["type"] == "sample"], [data, None, None, last])
            window = record_soak.summarize(path)["http_input_window"]
            self.assertEqual(window["delta"], dict(complete=3, rejected=0, idle=3, timeouts=1, disconnected=1, errors=0))
            self.assertEqual(window["peaks"], dict(active=1, max_active=2, max_step_us=901, max_elapsed_ms=5002))
            self.assertEqual(window["samples"], 2)
        for invalid in (dict(external_slots=3), dict(slots=3), dict(max_active=0), dict(idle=-1), dict(errors=None)):
            self.assertIsNone(record_soak.http_input_timing(dict(data, **invalid)))
        first = dict(type="sample", cube_id="test", boot_session_id="a"*16, healthy=True, elapsed_s=0, http_input=data)
        for change in (dict(boot_session_id="b"*16), dict(cube_id="other"), dict(http_input=dict(last, complete=1)),
                       dict(http_input=dict(last, errors=record_soak.UINT32_MAX))):
            report = record_soak.summarize_rows(dict(firmware="test", duration_s=15, interval_s=5),
                                                [first, dict(first, elapsed_s=5, **change)], interim=True)
            self.assertIsNone(report["http_input_window"]["delta"])

    def test_dashboard_window_keeps_transfer_outcomes_and_separate_peaks(self):
        page = dict(active=2, completed=3, timeouts=1, errors=0, busy=1, max_step_us=37, max_elapsed_ms=51)
        last = dict(page, active=0, completed=5, timeouts=2, errors=1, busy=4, max_elapsed_ms=5000)
        statuses = [dict(PAUSED_STATUS, uptime_s=100+i, boot_session_id="a"*16, dashboard_http_timing=p)
                    for i, p in enumerate((dict(page, private="hidden"), dict(page, active=3),
                                           dict(page, busy=True), last))]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "dashboard.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual((result, requests), (0, 4))
            self.assertEqual([r["dashboard_http_timing"] for r in rows if r["type"] == "sample"],
                             [page, None, None, last])
            window = record_soak.summarize(path)["dashboard_http_window"]
            self.assertEqual(window["delta"], dict(completed=2, timeouts=1, errors=1, busy=3))
            self.assertEqual(window["peaks"], dict(active=2, max_step_us=37, max_elapsed_ms=5000))
            self.assertEqual(window["samples"], 2)

    def test_dashboard_window_requires_identified_monotonic_counters(self):
        page = dict(active=0, completed=3, timeouts=1, errors=0, busy=1, max_step_us=37, max_elapsed_ms=51)
        sample = dict(type="sample", cube_id="test", boot_session_id="a"*16, healthy=True, elapsed_s=0)
        def window(first, last):
            return record_soak.summarize_rows(dict(firmware="test", duration_s=60, interval_s=5),
                                              [first, dict(last, elapsed_s=5)], interim=True)["dashboard_http_window"]
        self.assertIsNone(window(sample, sample))
        row = dict(sample, dashboard_http_timing=page)
        for patch in (dict(cube_id="other"), dict(boot_session_id="b"*16), dict(boot_session_id=None),
                      dict(dashboard_http_timing=dict(page, completed=1)),
                      dict(dashboard_http_timing=dict(page, errors=record_soak.UINT32_MAX))):
            self.assertIsNone(window(row, dict(row, **patch))["delta"])

    def test_records_mqtt_connection_and_service_timings_when_present(self):
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "mqtt": {"last_connect_ms": 0, "max_connect_ms": 0,
                                                      "last_service_us": 0, "max_service_us": 1200,
                                                      "receive_budget_disconnects": 1,
                                                      "receive_frame_disconnects": 0,
                                                      "transport_write_failures": 0}},
            {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {"last_connect_ms": 20, "max_connect_ms": 125,
                                                      "last_service_us": 9, "max_service_us": 2400,
                                                      "receive_budget_disconnects": 3,
                                                      "receive_frame_disconnects": 4,
                                                      "transport_write_failures": 1}},
            {**PAUSED_STATUS, "uptime_s": 102,
             "mqtt": {"receive_budget_disconnects": True, "receive_frame_disconnects": "5",
                      "transport_write_failures": -1}},
            {**PAUSED_STATUS, "uptime_s": 103, "mqtt": {"receive_budget_disconnects": 3}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "mqtt.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            self.assertEqual(requests, 4)
            samples = [row for row in rows if row["type"] == "sample"]
            self.assertEqual([row["mqtt_last_connect_ms"] for row in samples], [0, 20, None, None])
            self.assertEqual([row["mqtt_max_connect_ms"] for row in samples], [0, 125, None, None])
            self.assertEqual([row["mqtt_last_service_us"] for row in samples], [0, 9, None, None])
            self.assertEqual([row["mqtt_max_service_us"] for row in samples], [1200, 2400, None, None])
            self.assertEqual([row["mqtt_service_counts"] for row in samples], [
                {"receive_budget_disconnects": 1}, {"receive_budget_disconnects": 3}, None,
                {"receive_budget_disconnects": 3},
            ])
            self.assertEqual([row["mqtt_receive_frame_counts"] for row in samples], [
                {"receive_frame_disconnects": 0}, {"receive_frame_disconnects": 4}, None, None,
            ])
            self.assertEqual([row["mqtt_transport_counts"] for row in samples], [
                {"transport_write_failures": 0}, {"transport_write_failures": 1}, None, None,
            ])
            summary = record_soak.summarize(path)
        self.assertEqual(summary["mqtt_connect_peak_since_boot_ms"], 125)
        self.assertEqual(summary["mqtt_service_peak_since_boot_us"], 2400)
        self.assertEqual(summary["mqtt_service_counts"]["delta"], {"receive_budget_disconnects": 2})
        self.assertEqual(summary["mqtt_receive_frame_counts"]["delta"], {"receive_frame_disconnects": 4})
        self.assertEqual(summary["mqtt_transport_counts"]["delta"], {"transport_write_failures": 1})

    def test_records_mqtt_broker_lookup_independently_of_connection_timing(self):
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100},
            {**PAUSED_STATUS, "uptime_s": 101,
             "mqtt": {"broker_lookup_pending": True, "broker_lookup_failures": 2}},
            {**PAUSED_STATUS, "uptime_s": 102,
             "mqtt": {"broker_lookup_pending": False, "broker_lookup_failures": 3,
                      "last_broker_lookup_ms": 17, "max_broker_lookup_ms": 6000, "max_connect_ms": 150}},
            {**PAUSED_STATUS, "uptime_s": 103,
             "mqtt": {"broker_lookup_pending": 1, "broker_lookup_failures": False,
                      "max_broker_lookup_ms": -1}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "mqtt-lookup.jsonl"
            result, _, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            samples = [row["mqtt_broker_lookup"] for row in rows if row["type"] == "sample"]
            self.assertEqual(samples, [
                None,
                {"broker_lookup_pending": True, "broker_lookup_failures": 2},
                {"broker_lookup_pending": False, "broker_lookup_failures": 3,
                 "last_broker_lookup_ms": 17, "max_broker_lookup_ms": 6000},
                None,
            ])
            summary = record_soak.summarize(path)
        self.assertEqual(summary["mqtt_broker_lookup_pending_samples"], 1)
        self.assertEqual(summary["mqtt_broker_lookup_peak_since_boot_ms"], 6000)
        self.assertEqual(summary["mqtt_broker_lookup_counts"]["delta"], {"broker_lookup_failures": 1})
        self.assertEqual(summary["mqtt_connect_peak_since_boot_ms"], 150)

    def test_tracks_tcp_worker_timing_stack_and_pending_phases(self):
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100},
            {**PAUSED_STATUS, "uptime_s": 101,
             "mqtt": {"tcp_connect_pending": True, "tcp_connect_failures": 0}},
            {**PAUSED_STATUS, "uptime_s": 102,
             "mqtt": {"broker_handshake_pending": True, "tcp_connect_failures": 1,
                      "last_tcp_connect_ms": 10, "max_tcp_connect_ms": 150,
                      "minimum_free_mqtt_connect_stack": 1800}},
            {**PAUSED_STATUS, "uptime_s": 103,
             "mqtt": {"tcp_connect_pending": 1, "broker_handshake_pending": False,
                      "max_tcp_connect_ms": -1, "tcp_connect_failures": 2,
                      "minimum_free_mqtt_connect_stack": 1300, "max_connect_ms": 200}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "mqtt-tcp.jsonl"
            result, _, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            samples = [row["mqtt_tcp_connect"] for row in rows if row["type"] == "sample"]
            self.assertIsNone(samples[0])
            self.assertEqual(samples[-1], {"broker_handshake_pending": False, "tcp_connect_failures": 2,
                                           "minimum_free_mqtt_connect_stack": 1300})
            summary = record_soak.summarize(path)
        self.assertEqual(summary["mqtt_tcp_pending_samples"], 1)
        self.assertEqual(summary["mqtt_handshake_pending_samples"], 1)
        self.assertEqual(summary["mqtt_tcp_connect_peak_since_boot_ms"], 150)
        self.assertEqual(summary["mqtt_connect_peak_since_boot_ms"], 200)
        self.assertEqual(summary["minimum_free_mqtt_connect_stack_bytes"], 1300)
        self.assertEqual(summary["mqtt_tcp_connect_counts"]["delta"], {"tcp_connect_failures": 2})

    def test_report_qualifies_observed_mqtt_worker_metrics(self):
        measured = {"connected": True, "max_tcp_connect_ms": 150, "max_connect_ms": 0,
                    "minimum_free_mqtt_connect_stack": 1300}
        options = ("--max-mqtt-tcp-connect-ms", "150", "--max-mqtt-handshake-ms", "10",
                   "--min-mqtt-connect-stack-bytes", "1300", "--require-mqtt-connected")
        with tempfile.TemporaryDirectory() as directory:
            for index, (change, failed_checks) in enumerate((
                ({}, set()),
                ({"connected": "true"}, {"connected"}),
                ({"max_tcp_connect_ms": 151, "minimum_free_mqtt_connect_stack": 1299},
                 {"mqtt_tcp_connect_peak_since_boot_ms", "minimum_free_mqtt_connect_stack_bytes"}),
                ({"max_connect_ms": record_soak.UINT32_MAX}, {"mqtt_connect_peak_since_boot_ms"}),
                ({"max_tcp_connect_ms": True, "max_connect_ms": None, "minimum_free_mqtt_connect_stack": -1},
                 {"mqtt_tcp_connect_peak_since_boot_ms", "mqtt_connect_peak_since_boot_ms",
                  "minimum_free_mqtt_connect_stack_bytes"}),
            )):
                with self.subTest(change=change):
                    path = Path(directory) / f"mqtt-qualification-{index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100},
                                {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {**measured, **change}}]
                    result, _, rows = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    self.assertFalse(rows[1]["mqtt_connected"])
                    args = ["record_soak.py", "--report", str(path), *options]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(failed_checks)))
                    checks = json.loads(stdout.getvalue())["mqtt_checks"]
                    self.assertEqual({field for field, check in checks.items() if not check["passed"]}, failed_checks)

    def test_report_qualifies_tls_sessions_and_handshake_peak(self):
        measured = {"connected": True, "tls": True, "last_tls_handshake_ms": 30,
                    "max_tls_handshake_ms": 50, "tls_failures": 0, "tls_ca": "private configuration"}
        with tempfile.TemporaryDirectory() as directory:
            for index, (change, peak, throughout) in enumerate((
                    ({}, 50, True), ({"max_tls_handshake_ms": 51}, 51, True),
                    ({"connected": False}, 50, False), ({"tls": False}, None, False),
                    ({"tls": "true"}, None, False), ({"max_tls_handshake_ms": True}, None, True))):
                with self.subTest(change=change):
                    path = Path(directory) / f"tls-{index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100 + offset, "mqtt": {**measured, **change}}
                                for offset in range(2)]
                    result, _, _ = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    self.assertNotIn("private configuration", path.read_text())
                    args = ["record_soak.py", "--report", str(path), "--max-mqtt-tls-handshake-ms", "50",
                            "--require-mqtt-tls-throughout"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not (throughout and peak == 50)))
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["mqtt_tls_handshake_peak_since_boot_ms"], peak)
                    self.assertEqual(report["mqtt_checks"]["tls_throughout"]["passed"], throughout)

    def test_report_requires_mqtt_session_in_every_status_sample(self):
        with tempfile.TemporaryDirectory() as directory:
            for index, (middle, expected) in enumerate((
                ({"connected": True}, True), ({"connected": False}, False),
                ({"connected": 1}, False), ({}, False),
            )):
                with self.subTest(middle=middle):
                    path = Path(directory) / f"mqtt-continuity-{index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100 + offset, "mqtt": mqtt}
                                for offset, mqtt in enumerate(({"connected": True}, middle, {"connected": True}))]
                    result, _, rows = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    measured = [row["mqtt_connected"] for row in rows if row["type"] == "sample"]
                    self.assertIs(measured[1], middle["connected"] if type(middle.get("connected")) is bool else None)
                    args = ["record_soak.py", "--report", str(path),
                            "--require-mqtt-connected", "--require-mqtt-connected-throughout"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not expected))
                    checks = json.loads(stdout.getvalue())["mqtt_checks"]
                    self.assertTrue(checks["connected"]["passed"])
                    self.assertEqual(checks["connected_throughout"], {
                        "samples_connected": 3 if expected else 2, "samples_required": 3, "passed": expected,
                    })

    def test_report_rejects_reconnects_between_connected_status_samples(self):
        cases = (
            ((4, 4, 4), True, True),
            ((4, 4, 5), True, False),
            ((4, 3, 4), True, False),
            ((4, None, 4), True, False),
            ((4, 4, 4), False, False),
            ((0, 0, 0), True, False),
            ((record_soak.UINT32_MAX,) * 3, True, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (counts, middle_connected, passed) in enumerate(cases):
                with self.subTest(counts=counts, middle_connected=middle_connected):
                    path = Path(directory) / f"mqtt-one-session-{index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100 + offset, "mqtt": {
                        "connected": offset != 1 or middle_connected, "session_count": count,
                    }} for offset, count in enumerate(counts)]
                    result, _, rows = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    self.assertEqual([row["mqtt_session_count"] for row in rows if row["type"] == "sample"],
                                     list(counts))
                    args = ["record_soak.py", "--report", str(path), "--require-no-mqtt-reconnects"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    check = json.loads(stdout.getvalue())["mqtt_checks"]["no_reconnects"]
                    self.assertEqual(check["passed"], passed)

    def test_records_mqtt_telemetry_timing_and_failure_deltas(self):
        skipped = {"last_build_us": 40, "max_build_us": 40, "last_bytes": 35000, "max_bytes": 35000}
        sent = {**skipped, "last_build_us": 9, "last_bytes": 400, "last_send_us": 13, "max_send_us": 13}
        first = {"telemetry_build_failures": 1, "telemetry_oversize_skips": 2,
                 "telemetry_publish_failures": 0}
        last = {**first, "telemetry_oversize_skips": 3, "telemetry_publish_failures": 2}
        virtual_first = {"last_build_us": 6, "max_build_us": 6, "last_bytes": 60, "max_bytes": 60,
                         "build_failures": 0, "oversize_skips": 0, "publish_failures": 0}
        virtual_last = {**virtual_first, "last_send_us": 7, "max_send_us": 7, "publish_failures": 1}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "mqtt": {
                **first, "telemetry_timing": skipped,
                "virtual_telemetry_timing": {**virtual_first, "private_value": "hidden"}}},
            {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {
                **first, "telemetry_oversize_skips": True, "telemetry_timing": {**skipped, "last_bytes": True}}},
            {**PAUSED_STATUS, "uptime_s": 102, "mqtt": {"max_service_us": 20}},
            {**PAUSED_STATUS, "uptime_s": 103, "mqtt": {
                **last, "telemetry_timing": sent, "virtual_telemetry_timing": virtual_last, "max_service_us": 22}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "mqtt-telemetry.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(requests, 4)
        samples = [row for row in rows if row["type"] == "sample"]
        self.assertEqual([row["mqtt_telemetry_timing"] for row in samples], [skipped, None, None, sent])
        self.assertEqual([row["mqtt_telemetry_counts"] for row in samples], [first, None, None, last])
        self.assertEqual([row["mqtt_virtual_telemetry"] for row in samples], [virtual_first, None, None, virtual_last])
        self.assertEqual(summary["mqtt_virtual_telemetry_peaks_since_boot"],
                         {"max_build_us": 6, "max_send_us": 7, "max_bytes": 60})
        self.assertEqual(summary["mqtt_virtual_telemetry_counts"]["delta"],
                         {"build_failures": 0, "oversize_skips": 0, "publish_failures": 1})
        self.assertEqual(summary["mqtt_telemetry_peaks_since_boot"],
                         {"max_build_us": 40, "max_send_us": 13, "max_bytes": 35000})
        self.assertEqual(summary["mqtt_service_peak_since_boot_us"], 22)
        counts = summary["mqtt_telemetry_counts"]
        self.assertEqual(counts["samples"], 2)
        self.assertEqual(counts["delta"], {"telemetry_build_failures": 0, "telemetry_oversize_skips": 1,
                                          "telemetry_publish_failures": 2})

    def test_report_requires_complete_selected_loop_stage_peaks(self):
        baseline = {"max_us": 2500, "max_stage_us": {"web": 2000, "mqtt": 0}}
        cases = (({"web": 2000, "mqtt": 110}, set()),
                 ({"web": 2001, "mqtt": 110}, {"web"}),
                 ({"web": 2000}, {"mqtt"}),
                 ({"web": True, "mqtt": 111}, {"web", "mqtt"}))
        with tempfile.TemporaryDirectory() as directory:
            for index, (stages, failed) in enumerate(cases):
                with self.subTest(stages=stages):
                    path = Path(directory) / f"loop-stages-{index}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100, "loop_timing": baseline},
                                {**PAUSED_STATUS, "uptime_s": 101,
                                 "loop_timing": {**baseline, "max_stage_us": stages}}]
                    result, _, _ = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    args = ["record_soak.py", "--report", str(path),
                            "--max-loop-stage-us", "web", "2000", "--max-loop-stage-us", "mqtt", "110"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(failed)))
                    checks = json.loads(stdout.getvalue())["loop_stage_checks"]
                    self.assertEqual({stage for stage, check in checks.items() if not check["passed"]}, failed)

    def test_report_rejects_invalid_or_duplicate_stage_limits_before_reading(self):
        cases = ((("diag", "10"), "requires a distinct stage"),
                 (("web", "invalid"), "requires an integer"),
                 (("web", "-1"), "an unsigned limit"),
                 (("web", str(record_soak.UINT32_MAX)), "below saturation"),
                 (("web", "10", "--max-loop-stage-us", "web", "11"), "requires a distinct stage"))
        for options, message in cases:
            with self.subTest(options=options):
                args = ["record_soak.py", "--report", "missing.jsonl", "--max-loop-stage-us", *options]
                with (patch.object(sys, "argv", args), redirect_stderr(io.StringIO()) as stderr,
                      self.assertRaises(SystemExit) as failure):
                    record_soak.main()
                self.assertEqual(failure.exception.code, 2)
                self.assertIn(message, stderr.getvalue())

    def test_report_requires_full_mqtt_status_publishes(self):
        timing = {"last_build_us": 1, "max_build_us": 2, "last_bytes": 12,
                  "max_bytes": 14, "max_send_us": 4}
        initial = {"telemetry_published_count": 10, "telemetry_compact_published_count": 2,
                   "telemetry_timing": timing}
        cases = ((11, 2, True), (10, 2, False), (11, 3, False), (11, 1, False),
                 (11, None, False), (11, 12, False), (11, True, False))
        with tempfile.TemporaryDirectory() as directory:
            for index, (total, compact, passed) in enumerate(cases):
                with self.subTest(total=total, compact=compact):
                    path = Path(directory) / f"full-status-{index}.jsonl"
                    final = {**initial, "telemetry_published_count": total,
                             "telemetry_compact_published_count": compact}
                    statuses = [{**PAUSED_STATUS, "uptime_s": 100, "mqtt": initial},
                                {**PAUSED_STATUS, "uptime_s": 101, "mqtt": final}]
                    result, _, _ = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    args = ["record_soak.py", "--report", str(path), "--require-full-mqtt-status"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(not passed))
                    check = json.loads(stdout.getvalue())["mqtt_checks"]["full_status_publish"]
                    self.assertIs(check["passed"], passed)

    def test_report_requires_mqtt_failure_counter_coverage_and_zero_new_failures(self):
        first = {"telemetry_build_failures": 2, "telemetry_oversize_skips": 0,
                 "telemetry_publish_failures": 0, "virtual_telemetry_published_count": 0}
        virtual = {"build_failures": 0, "oversize_skips": 0, "publish_failures": 0}
        last = {**first, "virtual_telemetry_published_count": 1, "virtual_telemetry_timing": virtual}
        cases = (
            ({}, {}, set()),
            ({}, {"telemetry_build_failures": 3}, {"status_publish_failures"}),
            ({}, {"telemetry_build_failures": 1}, {"status_publish_failures"}),
            ({}, {"virtual_telemetry_timing": {**virtual, "oversize_skips": 1}}, {"virtual_publish_failures"}),
            ({"virtual_telemetry_published_count": None}, {}, {"virtual_publish_failures"}),
            ({}, {"virtual_telemetry_timing": None}, {"virtual_publish_failures"}),
            ({"telemetry_oversize_skips": None}, {}, {"status_publish_failures"}),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (before, after, failures) in enumerate(cases):
                with self.subTest(before=before, after=after):
                    path = Path(directory) / f"mqtt-failures-{index}.jsonl"
                    statuses = [
                        {**PAUSED_STATUS, "uptime_s": 100, "mqtt": {**first, **before}},
                        {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {**last, **after}},
                    ]
                    result, _, _ = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    args = ["record_soak.py", "--report", str(path), "--require-no-mqtt-publish-failures"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(failures)))
                    checks = json.loads(stdout.getvalue())["mqtt_checks"]
                    self.assertEqual({key for key, check in checks.items() if not check["passed"]}, failures)

    def test_report_requires_complete_and_unchanged_mqtt_transport_counters(self):
        baseline = {"transport_write_failures": 3, "receive_budget_disconnects": 2,
                    "receive_frame_disconnects": 1}
        cases = (
            ({}, set()),
            ({"transport_write_failures": 4}, {"transport_write_failures"}),
            ({"receive_budget_disconnects": 1}, {"receive_budget_disconnects"}),
            ({"receive_frame_disconnects": None}, {"receive_frame_disconnects"}),
            ({"transport_write_failures": record_soak.UINT32_MAX}, {"transport_write_failures"}),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (changes, expected_failures) in enumerate(cases):
                with self.subTest(changes=changes):
                    path = Path(directory) / f"mqtt-transport-{index}.jsonl"
                    result, _, _ = self.record_statuses(path, [
                        {**PAUSED_STATUS, "uptime_s": 100, "mqtt": baseline},
                        {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {**baseline, **changes}},
                    ])
                    self.assertEqual(result, 0)
                    args = ["record_soak.py", "--report", str(path), "--require-no-mqtt-transport-failures"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(expected_failures)))
                    checks = json.loads(stdout.getvalue())["mqtt_checks"]
                    self.assertEqual(checks.keys(), baseline.keys())
                    self.assertEqual({key for key, check in checks.items() if not check["passed"]},
                                     expected_failures)

    def test_report_requires_independent_mqtt_publish_progress_and_send_peaks(self):
        status_timing = {"last_build_us": 12, "max_build_us": 12, "last_bytes": 120,
                         "max_bytes": 120, "max_send_us": 50}
        virtual_timing = {**status_timing, "max_send_us": 20}
        first_mqtt = {"telemetry_published_count": 0, "virtual_telemetry_published_count": 5,
                      "virtual_telemetry_timing": virtual_timing}
        last_mqtt = {"telemetry_published_count": 1, "virtual_telemetry_published_count": 7,
                     "telemetry_timing": status_timing, "virtual_telemetry_timing": virtual_timing}
        cases = (
            ({}, {}, set()),
            ({}, {"telemetry_published_count": 0}, {"status_publish"}),
            ({}, {"virtual_telemetry_published_count": 5}, {"virtual_publish"}),
            ({}, {"virtual_telemetry_published_count": 4}, {"virtual_publish"}),
            ({"telemetry_published_count": None}, {}, {"status_publish"}),
            ({}, {"virtual_telemetry_published_count": record_soak.UINT32_MAX}, {"virtual_publish"}),
            ({}, {"telemetry_timing": {**status_timing, "max_send_us": 51}}, {"status_publish"}),
            ({}, {"virtual_telemetry_timing": {**virtual_timing, "max_send_us": True}}, {"virtual_publish"}),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (first, last, failed_checks) in enumerate(cases):
                path = Path(directory) / f"publish-qualification-{index}.jsonl"
                with self.subTest(first=first, last=last):
                    statuses = [
                        {**PAUSED_STATUS, "uptime_s": 100, "mqtt": {**first_mqtt, **first}},
                        {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {**last_mqtt, **last}},
                    ]
                    result, _, _ = self.record_statuses(path, statuses)
                    self.assertEqual(result, 0)
                    args = ["record_soak.py", "--report", str(path),
                            "--max-mqtt-status-send-us", "50", "--max-mqtt-virtual-send-us", "20"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), int(bool(failed_checks)))
                    checks = json.loads(stdout.getvalue())["mqtt_checks"]
                    self.assertEqual({key for key, check in checks.items() if not check["passed"]}, failed_checks)

    def test_records_timed_cutoff_peak_deltas_and_report_limit(self):
        exact = {"deadline_count": 1, "last_lag_us": 0, "max_lag_us": 0}
        late = {"deadline_count": 3, "last_lag_us": 2000, "max_lag_us": 3000}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "timed_digital_cutoff": exact},
            {**PAUSED_STATUS, "uptime_s": 101, "timed_digital_cutoff": {**exact, "last_lag_us": 1}},
            {**PAUSED_STATUS, "uptime_s": 102},
            {**PAUSED_STATUS, "uptime_s": 103, "timed_digital_cutoff": late},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cutoff.jsonl"
            missing = Path(directory) / "missing-cutoff.jsonl"
            saturated = Path(directory) / "saturated-cutoff.jsonl"
            result, _, rows = self.record_statuses(path, statuses)
            self.record_statuses(missing, statuses[1:3])
            self.record_statuses(saturated, [statuses[2], {**PAUSED_STATUS, "uptime_s": 103,
                "timed_digital_cutoff": {**late, "max_lag_us": record_soak.UINT32_MAX}}])
            summary = record_soak.summarize(path)
            for source, limit, measured, passed in ((path, 3000, 3000, True), (path, 2999, 3000, False),
                                                    (missing, 3000, None, False),
                                                    (saturated, record_soak.UINT32_MAX, record_soak.UINT32_MAX, False)):
                args = ["record_soak.py", "--report", str(source), "--max-cutoff-lag-us", str(limit)]
                with (self.subTest(source=source, limit=limit), patch.object(sys, "argv", args),
                      redirect_stdout(io.StringIO()) as output):
                    self.assertEqual(record_soak.main(), int(not passed))
                    self.assertEqual(json.loads(output.getvalue())["cutoff_lag_check"], {
                        "measured_us": measured, "required_max_us": limit, "passed": passed,
                    })
        self.assertEqual(result, 0)
        samples = [row["timed_digital_cutoff"] for row in rows if row["type"] == "sample"]
        self.assertEqual(samples, [exact, None, None, late])
        self.assertEqual(summary["timed_digital_cutoff_peak_since_boot_us"], 3000)
        self.assertEqual(summary["timed_digital_cutoff_counts"]["delta"], {"deadline_count": 2})

    def test_no_timed_cutoffs_requires_complete_stable_counter_evidence(self):
        zero = {"deadline_count": 0, "last_lag_us": 0, "max_lag_us": 0}
        expired = {**zero, "deadline_count": 1}
        saturated = {**zero, "deadline_count": record_soak.UINT32_MAX}
        cases = (
            ("quiet", zero, zero, 2, 0, True),
            ("prior expiration", expired, expired, 2, 0, True),
            ("new expiration", zero, expired, 2, 1, False),
            ("decrease", expired, zero, 2, None, False),
            ("saturation", saturated, saturated, 2, None, False),
            ("legacy absence", None, zero, 1, None, False),
            ("contradictory zero", {**zero, "max_lag_us": 1}, zero, 1, None, False),
        )
        with tempfile.TemporaryDirectory() as directory:
            for index, (name, first, last, observed, count, passed) in enumerate(cases):
                with self.subTest(name=name):
                    path = Path(directory) / f"cutoff-{index}.jsonl"
                    self.record_statuses(path, [
                        {**PAUSED_STATUS, "uptime_s": 100, "timed_digital_cutoff": first},
                        {**PAUSED_STATUS, "uptime_s": 101, "timed_digital_cutoff": last},
                    ])
                    args = ["record_soak.py", "--report", str(path), "--require-no-timed-cutoffs"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as output:
                        self.assertEqual(record_soak.main(), int(not passed))
                    report = json.loads(output.getvalue())
                    self.assertEqual(report["timed_cutoff_count_check"], {
                        "samples_with_counter": observed, "new_expirations": count, "passed": passed,
                    })
                    if name == "quiet":
                        self.assertIsNone(report["timed_digital_cutoff_peak_since_boot_us"])

    def test_records_status_http_timings_and_reports_independent_peaks(self):
        first = {"last_status": 200, "last_build_us": 9, "last_send_us": 20, "last_bytes": 40,
                 "max_build_us": 90, "max_send_us": 20, "max_bytes": 500}
        last = {**first, "last_status": 503, "last_send_us": 30, "last_bytes": 25,
                "max_build_us": 110, "max_send_us": 30}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "status_http_timing": first},
            {**PAUSED_STATUS, "uptime_s": 101, "status_http_timing": {**first, "max_bytes": False}},
            {**PAUSED_STATUS, "uptime_s": 102},
            {**PAUSED_STATUS, "uptime_s": 103, "status_http_timing": last},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "status-timing.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(requests, 4)
        self.assertEqual([row["status_http_timing"] for row in rows if row["type"] == "sample"],
                         [first, None, None, last])
        self.assertEqual(summary["status_http_peaks_since_boot"],
                         {"max_build_us": 110, "max_send_us": 30, "max_bytes": 500})
        self.assertIsNone(summary["status_http_counts"])

    def test_control_acknowledgment_report_requires_complete_counters_and_a_dispatch(self):
        timing = {"last_status": 200, **dict.fromkeys(record_soak.HTTP_TIMING_FIELDS, 10),
                  "fallback_count": 0}
        for replies, failures, passed in [
            ((4, 5), (1, 1), True), ((4, 5), (1, 2), False),
            ((4, 4), (1, 1), False), ((4, 5), (1, None), False),
            ((4, 5), (1, True), False), ((4, 5), (1, 6), False),
            ((4, 3), (1, 1), False), ((4, 5), (1, 0), False),
        ]:
            with self.subTest(replies=replies, failures=failures), tempfile.TemporaryDirectory() as directory:
                statuses = []
                for index, (response_count, failure_count) in enumerate(zip(replies, failures)):
                    row = {**timing, "response_count": response_count}
                    if failure_count is not None:
                        row["send_failure_count"] = failure_count
                    statuses.append({**PAUSED_STATUS, "uptime_s": 100 + index, "control_http_timing": row})
                path = Path(directory) / "control.jsonl"
                result, _, _ = self.record_statuses(path, statuses)
                self.assertEqual(result, 0)
                options = ["record_soak.py", "--report", str(path), "--require-no-control-send-failures"]
                with patch.object(sys, "argv", options), redirect_stdout(io.StringIO()) as stdout:
                    self.assertEqual(record_soak.main(), int(not passed))
                check = json.loads(stdout.getvalue())["control_http_send_check"]
                self.assertEqual(check["passed"], passed)
                if passed:
                    self.assertEqual(check["responses_observed"], 1)
                    self.assertEqual(check["new_failures"], 0)

    def test_records_control_timing_and_fixed_acknowledgment_deltas(self):
        first = {"last_status": 200, "last_build_us": 80, "last_send_us": 30, "last_bytes": 41,
                 "max_build_us": 80, "max_send_us": 30, "max_bytes": 41,
                 "response_count": 4, "fallback_count": 1}
        last = {**first, "last_status": 400, "last_build_us": 10, "last_send_us": 44,
                "last_bytes": 43, "max_send_us": 44, "max_bytes": 43,
                "response_count": 7, "fallback_count": 2}
        malformed = {**first, "fallback_count": 5}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "control_http_timing": first},
            {**PAUSED_STATUS, "uptime_s": 101, "control_http_timing": malformed},
            {**PAUSED_STATUS, "uptime_s": 102},
            {**PAUSED_STATUS, "uptime_s": 103, "control_http_timing": last},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "control-timing.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(requests, 4)
        samples = [row["control_http_timing"] for row in rows if row["type"] == "sample"]
        self.assertEqual(samples[0], first)
        self.assertNotIn("fallback_count", samples[1])
        self.assertIsNone(samples[2])
        self.assertEqual(samples[3], last)
        self.assertEqual(summary["control_http_peaks_since_boot"],
                         {"max_build_us": 80, "max_send_us": 44, "max_bytes": 43})
        self.assertEqual(summary["control_http_counts"]["delta"], {"response_count": 3, "fallback_count": 1})
        self.assertEqual(summary["control_http_counts"]["samples"], 2)
        self.assertIsNone(summary["status_http_counts"])

    def test_records_preview_timings_and_reports_peaks_and_count_deltas_by_route(self):
        first = {"last_status": 200, "last_build_us": 13, "last_send_us": 20, "last_bytes": 40,
                 "max_build_us": 100, "max_send_us": 20, "max_bytes": 500,
                 "response_count": 2, "unavailable_count": 0}
        last = {**first, "last_status": 503, "max_send_us": 70,
                "response_count": 5, "unavailable_count": 1}
        other = {**first, "max_build_us": 250, "max_bytes": 700}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "preview_http_timing": {
                "profile_bindings": first, "profile_import": other, "unknown": first}},
            {**PAUSED_STATUS, "uptime_s": 101, "preview_http_timing": {
                "profile_bindings": {**first, "max_bytes": True},
                "profile_import": {**other, "unavailable_count": 3}}},
            {**PAUSED_STATUS, "uptime_s": 102},
            {**PAUSED_STATUS, "uptime_s": 103, "preview_http_timing": {
                "profile_bindings": last}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "preview-timing.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(requests, 4)
        samples = [row["preview_http_timing"] for row in rows if row["type"] == "sample"]
        self.assertEqual(samples[0], {"profile_bindings": first, "profile_import": other})
        self.assertEqual(set(samples[1]), {"profile_import"})
        self.assertNotIn("unavailable_count", samples[1]["profile_import"])
        self.assertEqual(samples[2], {})
        self.assertEqual(samples[3], {"profile_bindings": last})
        self.assertEqual(summary["preview_http_peaks_since_boot"], {
            "profile_bindings": {"max_build_us": 100, "max_send_us": 70, "max_bytes": 500},
            "profile_import": {"max_build_us": 250, "max_send_us": 20, "max_bytes": 700},
        })
        windows = summary["preview_http_counts"]
        self.assertEqual(windows["profile_bindings"]["samples"], 2)
        self.assertEqual(windows["profile_bindings"]["delta"], {"response_count": 3, "unavailable_count": 1})
        self.assertEqual(windows["profile_import"]["samples"], 1)
        self.assertEqual(summary["history_http_peaks_since_boot"], {})

    def test_records_snapshot_download_timings_independently(self):
        reply = {"last_status": 200, "last_build_us": 50, "last_send_us": 12, "last_bytes": 40,
                 "max_build_us": 50, "max_send_us": 12, "max_bytes": 40,
                 "response_count": 4, "unavailable_count": 0}
        error = {**reply, "last_status": 503, "last_send_us": 30, "max_send_us": 30,
                 "response_count": 5, "unavailable_count": 1}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "snapshot_http_timing": {
                "events": reply, "signals": reply, "equipment_configuration": reply,
                "virtual_sensor_configuration": reply, "profile_bindings": reply}},
            {**PAUSED_STATUS, "uptime_s": 101, "snapshot_http_timing": {"events": error}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "snapshot-timing.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(requests, 2)
        samples = [row["snapshot_http_timing"] for row in rows if row["type"] == "sample"]
        self.assertEqual(set(samples[0]), {
            "events", "signals", "equipment_configuration", "virtual_sensor_configuration"})
        self.assertEqual(samples[1], {"events": error})
        self.assertEqual(summary["snapshot_http_peaks_since_boot"]["events"],
                         {"max_build_us": 50, "max_send_us": 30, "max_bytes": 40})
        self.assertEqual(summary["snapshot_http_peaks_since_boot"]["signals"]["max_send_us"], 12)
        self.assertEqual(summary["snapshot_http_counts"]["events"]["delta"],
                         {"response_count": 1, "unavailable_count": 1})
        self.assertIsNone(summary["snapshot_http_counts"]["signals"]["delta"])
        self.assertEqual(summary["preview_http_peaks_since_boot"], {})

    def test_reports_http_counter_windows_and_detects_unreliable_deltas(self):
        def timing(responses, unavailable):
            return {"last_status": 200, "last_build_us": 9, "last_send_us": 20, "last_bytes": 40,
                    "max_build_us": 90, "max_send_us": 20, "max_bytes": 500,
                    "response_count": responses, "unavailable_count": unavailable}

        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "status_http_timing": timing(10, 1),
             "history_http_timing": {"live": timing(10, 2), "monthly": timing(100, 0)}},
            {**PAUSED_STATUS, "uptime_s": 101, "status_http_timing": timing(10, True),
             "history_http_timing": {"live": timing(3, 1), "daily": timing(3, 4)}},
            {**PAUSED_STATUS, "uptime_s": 102, "status_http_timing": timing(14, 3),
             "history_http_timing": {"live": timing(13, 2), "monthly": timing(2**32 - 1, 0),
                                     "daily": timing(4, 0)}},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "http-counts.jsonl"
            result, _, rows = self.record_statuses(path, statuses)
            summary = record_soak.summarize(path)

        self.assertEqual(result, 0)
        self.assertEqual(rows[1]["status_http_timing"]["response_count"], 10)
        self.assertNotIn("response_count", rows[2]["status_http_timing"])
        self.assertEqual(summary["status_http_counts"], {
            "first": {"response_count": 10, "unavailable_count": 1},
            "last": {"response_count": 14, "unavailable_count": 3},
            "delta": {"response_count": 4, "unavailable_count": 2},
            "samples": 2, "decreased": False,
        })
        histories = summary["history_http_counts"]
        self.assertTrue(histories["live"]["decreased"])
        self.assertEqual(histories["live"]["samples"], 3)
        self.assertIsNone(histories["live"]["delta"])
        self.assertIsNone(histories["monthly"]["delta"])
        self.assertEqual(histories["daily"]["samples"], 1)
        self.assertIsNone(histories["daily"]["delta"])

    def test_records_history_routes_and_reports_independent_peaks(self):
        live = {"last_status": 200, "last_build_us": 9, "last_send_us": 20, "last_bytes": 40,
                "max_build_us": 90, "max_send_us": 20, "max_bytes": 500}
        live_error = {**live, "last_status": 503, "last_build_us": 2, "last_send_us": 120,
                      "last_bytes": 28, "max_send_us": 120}
        monthly = {**live, "last_build_us": 0, "last_send_us": 0,
                   "max_build_us": 0, "max_send_us": 0}
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "history_http_timing": {
                "live": {**live, "extra": 123}, "unknown": live, "daily": True,
                "weekly": {**live, "max_bytes": False}, "summary": {"last_status": 200},
            }},
            {**PAUSED_STATUS, "uptime_s": 101, "history_http_timing": {"live": live_error}},
            {**PAUSED_STATUS, "uptime_s": 102, "history_http_timing": {"monthly": monthly}},
            {**PAUSED_STATUS, "uptime_s": 103},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "history.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            self.assertEqual(requests, 4)
            self.assertEqual([row["history_http_timing"] for row in rows if row["type"] == "sample"],
                             [{"live": live}, {"live": live_error}, {"monthly": monthly}, {}])
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertEqual(summary["history_http_peaks_since_boot"], {
            "live": {"max_build_us": 90, "max_send_us": 120, "max_bytes": 500},
            "monthly": {"max_build_us": 0, "max_send_us": 0, "max_bytes": 500},
        })

    def test_summarizes_existing_logs_without_psram_fields(self):
        rows = [
            {"type": "start", "firmware": "prior-build", "duration_s": 1, "interval_s": 1},
            {"type": "sample", "healthy": True, "elapsed_s": 0, "free_heap": 12345},
            {"type": "finished", "elapsed_s": 1},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "prior-soak.jsonl"
            path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            summary = record_soak.summarize(path)

        self.assertTrue(summary["status_checks_passed"])
        self.assertTrue(summary["workload_checks_passed"])
        self.assertNotIn("preview/pid", summary["route_http_send_failure_counts"])
        self.assertNotIn("snapshot/sensor_descriptors", summary["route_http_send_failure_counts"])
        evidence = summary["identity_continuity"]
        self.assertTrue(evidence["limited_evidence"])
        self.assertEqual(evidence["missing_fields"],
                         ["boot_session_id", "cube_id", "equipment_revision", "firmware_elf_sha256", "running_slot"])
        self.assertIsNone(evidence["failure_reason"])
        self.assertIsNone(summary["equipment_revision"])
        self.assertIsNone(summary["firmware_elf_sha256"])
        self.assertEqual(summary["free_heap_min_bytes"], 12345)
        self.assertIsNone(summary["heap_low_water_min_bytes"])
        self.assertIsNone(summary["loop_stack_low_water_min_bytes"])
        self.assertIsNone(summary["mqtt_connect_peak_since_boot_ms"])
        self.assertIsNone(summary["mqtt_service_peak_since_boot_us"])
        self.assertEqual(summary["history_http_peaks_since_boot"], {})
        for key in ("free_psram_first_bytes", "free_psram_last_bytes", "free_psram_min_bytes",
                    "psram_low_water_min_bytes", "largest_free_psram_block_min_bytes"):
            self.assertIsNone(summary[key])

    def test_aborts_when_paused_equipment_revision_changes(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "changed.jsonl"
            result, requests, rows = self.record_statuses(path, [
                {**PAUSED_STATUS, "uptime_s": 100},
                {**PAUSED_STATUS, "uptime_s": 101, "equipment_revision": 1},
            ])
            self.assertEqual(result, 2)
            self.assertEqual(requests, 2)
            self.assertEqual([row["type"] for row in rows], ["start", "sample", "aborted"])
            self.assertEqual(rows[1]["equipment_revision"], 0)
            self.assertEqual(rows[-1]["reason"], "equipment_revision_changed")
            self.assertFalse(record_soak.summarize(path)["status_checks_passed"])

    def test_detects_uptime_going_backwards_within_tolerance(self):
        with tempfile.TemporaryDirectory() as directory:
            for uptimes, discontinuities in (((100, 99, 100), 1), ((100, 100, 101), 0)):
                with self.subTest(uptimes=uptimes):
                    path = Path(directory) / f"uptime-{discontinuities}.jsonl"
                    statuses = [{**PAUSED_STATUS, "uptime_s": uptime} for uptime in uptimes]
                    result, requests, rows = self.record_statuses(path, statuses)
                    self.assertEqual(result, discontinuities)
                    self.assertEqual(requests, 3)
                    markers = [row for row in rows if row["type"] == "uptime_discontinuity"]
                    self.assertEqual(len(markers), discontinuities)
                    if discontinuities:
                        self.assertEqual(markers[0]["uptime_s"], 99)
                    summary = record_soak.summarize(path)
                    self.assertTrue(summary["complete"])
                    self.assertEqual(summary["uptime_discontinuities"], discontinuities)
                    self.assertEqual(summary["status_checks_passed"], discontinuities == 0)

    def test_aborts_when_revision_is_missing_or_invalid(self):
        with tempfile.TemporaryDirectory() as directory:
            for index, change in enumerate(({}, {"equipment_revision": False},
                                           {"equipment_revision": -1},
                                           {"equipment_revision": 2**32})):
                with self.subTest(change=change):
                    path = Path(directory) / f"invalid-{index}.jsonl"
                    status = {**PAUSED_STATUS, "uptime_s": 100}
                    del status["equipment_revision"]
                    result, requests, rows = self.record_statuses(path, [
                        {**status, **change}, {**PAUSED_STATUS, "uptime_s": 101},
                    ])
                    self.assertEqual(result, 2)
                    self.assertEqual(requests, 1)
                    self.assertEqual([row["type"] for row in rows], ["start", "aborted"])
                    self.assertEqual(rows[-1]["reason"], "equipment_revision_unavailable")

    def test_aborts_when_output_duty_is_nonzero_or_unavailable(self):
        paused = {**PAUSED_STATUS, "uptime_s": 100}
        first, *rest = PAUSED_STATUS["outputs"]
        cases = (
            ("fan1 nonzero duty", {"fan1": {"current_pct": 25}}),
            ("fan2 nonzero duty", {"fan2": {"current_pct": 10}}),
            ("fan2 duty absent", {"fan2": {}}),
            ("fan1 duty boolean", {"fan1": {"current_pct": False}}),
            ("auxiliary nonzero duty", {"outputs": [{**first, "percent": 5}, *rest]}),
            ("auxiliary output absent", {"outputs": PAUSED_STATUS["outputs"][:-1]}),
            ("auxiliary output duplicate", {"outputs": [rest[0], *rest]}),
            ("auxiliary output unknown", {"outputs": [{**first, "id": "OUT12_3"}, *rest]}),
            ("auxiliary id unavailable", {"outputs": [{"percent": 0}, *rest]}),
        )
        with tempfile.TemporaryDirectory() as directory:
            for name, change in cases:
                with self.subTest(name=name):
                    path = Path(directory) / (name + ".jsonl")
                    duty = {**paused, **change, "uptime_s": 101}
                    result, requests, rows = self.record_statuses(path, [paused, duty])
                    self.assertEqual(result, 2)
                    self.assertEqual(requests, 2)
                    self.assertEqual([row["type"] for row in rows], ["start", "sample", "aborted"])
                    self.assertEqual(rows[-1]["reason"], "controller_state_changed")
                    self.assertFalse(record_soak.summarize(path)["status_checks_passed"])

    def test_can_require_zero_analog_setpoints_during_capture_and_in_the_report(self):
        def status(second_setpoint, uptime):
            outputs = [{**output, "voltage_setpoint": 0 if output["id"] == "0_10V_OUT_1" else second_setpoint}
                       if output["id"] in record_soak.FOUNDER_ANALOG_OUTPUT_IDS else output
                       for output in PAUSED_STATUS["outputs"]]
            return status_response({**PAUSED_STATUS, "outputs": outputs, "uptime_s": uptime})

        option = "--require-zero-analog-setpoints"
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "analog-zero.jsonl"
            result, _, rows = self.record_responses(path, [status(0, 100), status(0.0, 105)], 5, 5, (option,))
            self.assertEqual(result, 0)
            self.assertEqual(rows[1]["analog_setpoints_v"], {"0_10V_OUT_1": 0, "0_10V_OUT_2": 0})
            args = ["record_soak.py", "--report", str(path), option]
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 0)
            self.assertEqual(json.loads(stdout.getvalue())["analog_setpoint_check"]["matching_samples"], 2)

            rows[-2].pop("analog_setpoints_v")
            path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                self.assertEqual(record_soak.main(), 1)
            self.assertEqual(json.loads(stdout.getvalue())["analog_setpoint_check"]["matching_samples"], 1)

            for index, setpoint in enumerate((0.1, None, False, "0")):
                with self.subTest(setpoint=setpoint):
                    path = Path(directory) / f"analog-invalid-{index}.jsonl"
                    result, requests, rows = self.record_responses(
                        path, [status(setpoint, 100)], 5, 5, (option, "--history-route", "live"))
                    self.assertEqual((result, len(requests)), (2, 1))
                    self.assertEqual(rows[-1]["reason"], "analog_setpoint_nonzero_or_unavailable")

    def test_report_requires_explicit_pause_and_each_zero_output(self):
        statuses = [{**PAUSED_STATUS, "uptime_s": uptime} for uptime in (100, 101)]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "pause-evidence.jsonl"
            result, _, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            recorded = rows[2]
            outputs = recorded["output_duties"]
            self.assertTrue(recorded["paused"])
            self.assertEqual(outputs, {
                "OUT12_1": 0, "OUT5_1": 0, "OUT12_2": 0, "0_10V_OUT_1": 0, "0_10V_OUT_2": 0,
                "FAN1": 0, "FAN2": 0,
            })
            for change in ({}, {"paused": False}, {"paused": 1}, {"output_duties": None},
                           {"output_duties": {**outputs, "FAN1": False}},
                           {"output_duties": {**outputs, "FAN2": 8}},
                           {"output_duties": {key: value for key, value in outputs.items() if key != "FAN2"}}):
                with self.subTest(change=change):
                    rows[2] = {**recorded, **change}
                    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                    args = ["record_soak.py", "--report", str(path), "--require-recorded-pause"]
                    with patch.object(sys, "argv", args), redirect_stdout(io.StringIO()) as stdout:
                        self.assertEqual(record_soak.main(), 1 if change else 0)
                    report = json.loads(stdout.getvalue())
                    self.assertEqual(report["paused_output_check"], {
                        "matching_samples": 1 if change else 2, "required_samples": 2, "passed": not change,
                    })


if __name__ == "__main__":
    unittest.main()
