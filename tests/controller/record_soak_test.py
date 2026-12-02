import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import record_soak

PAUSED_STATUS = {
    "cube_id": "test-controller", "firmware_version": "test-build",
    "equipment_revision": 0,
    "rest_mode": {"enabled": True}, "outputs": [{"percent": 0}] * 5,
    "fan1": {"current_pct": 0}, "fan2": {"current_pct": 0},
    "healthy": True, "warning": "OK", "devices": [],
}
ELF_SHA256 = "12" * 32


class RecordSoakTest(unittest.TestCase):
    def record_statuses(self, path, statuses):
        elapsed = 0

        def advance(delay):
            nonlocal elapsed
            elapsed += delay

        argv = ["record_soak.py", "http://grova.test", "--version", "test-build",
                "--output", str(path), "--duration", str(len(statuses) - 1), "--interval", "1"]
        responses = [io.StringIO(json.dumps(status)) for status in statuses]
        with (patch.object(sys, "argv", argv),
              patch.object(record_soak, "urlopen", side_effect=responses) as get_status,
              patch.object(record_soak.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(record_soak.time, "sleep", side_effect=advance)):
            result = record_soak.main()
        rows = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        return result, get_status.call_count, rows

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

    def test_records_mqtt_attempt_timings_when_present(self):
        statuses = [
            {**PAUSED_STATUS, "uptime_s": 100, "mqtt": {"last_connect_ms": 0, "max_connect_ms": 0}},
            {**PAUSED_STATUS, "uptime_s": 101, "mqtt": {"last_connect_ms": 20, "max_connect_ms": 125}},
            {**PAUSED_STATUS, "uptime_s": 102},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "mqtt.jsonl"
            result, requests, rows = self.record_statuses(path, statuses)
            self.assertEqual(result, 0)
            self.assertEqual(requests, 3)
            samples = [row for row in rows if row["type"] == "sample"]
            self.assertEqual([row["mqtt_last_connect_ms"] for row in samples], [0, 20, None])
            self.assertEqual([row["mqtt_max_connect_ms"] for row in samples], [0, 125, None])
            summary = record_soak.summarize(path)
        self.assertEqual(summary["mqtt_connect_peak_since_boot_ms"], 125)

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
        self.assertIsNone(summary["equipment_revision"])
        self.assertIsNone(summary["firmware_elf_sha256"])
        self.assertEqual(summary["free_heap_min_bytes"], 12345)
        self.assertIsNone(summary["heap_low_water_min_bytes"])
        self.assertIsNone(summary["loop_stack_low_water_min_bytes"])
        self.assertIsNone(summary["mqtt_connect_peak_since_boot_ms"])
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
        cases = (
            ("fan1 nonzero duty", {"fan1": {"current_pct": 25}}),
            ("fan2 nonzero duty", {"fan2": {"current_pct": 10}}),
            ("fan2 duty absent", {"fan2": {}}),
            ("fan1 duty boolean", {"fan1": {"current_pct": False}}),
            ("auxiliary nonzero duty", {"outputs": [{"percent": 5}] + PAUSED_STATUS["outputs"][1:]}),
            ("auxiliary output absent", {"outputs": PAUSED_STATUS["outputs"][:-1]}),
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


if __name__ == "__main__":
    unittest.main()
