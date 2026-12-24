"""Verify synthetic hardware reset observations and simultaneous seven-channel evidence."""

from copy import deepcopy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS
from fan_stall_test import snapshots
import check_reset_trace as reset


def save(path, data):
    raw = data if isinstance(data, bytes) else json.dumps(data).encode()
    path.write_bytes(raw)
    return hashlib.sha256(raw).hexdigest()


class ResetTraceTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        self.paths = [root / name for name in ("record.json", "before.json", "after.json", "trace.csv")]
        self.before = snapshots()[0]
        self.after = dict(deepcopy(self.before), boot_session_id="cd"*8, reset_reason="EXTERNAL", uptime_s=2)
        self.before["fan2"]["commanded_usage_since_boot"] = dict(starts=3, on_ms=4050)
        self.ports = sorted(reset.FOUNDER_OUTPUT_IDS)
        self.record = {
            "cube_id": BOARD, "reset_reason": "EXTERNAL", "reset_release_ms": ["0", "5"],
            "before": {"capture_ms": ["-550", "-450"]}, "after": {"capture_ms": ["2100", "2300"]},
            "channels": {port: ["0.1", "4.9", "0.1"] for port in self.ports},
            "max_gap_ms": "102", "min_pulse_ms": "103", "time_uncertainty_ms": "1",
        }
        self.record["channels"]["FAN2"] = ["4.9", "0.1", "0.1"]
        self.trace()

    def trace(self, change=None, first=-1000, last=3000):
        rows = [",".join(["time_ms", *self.ports])]
        for tick in range(first, last + 1, 100):
            row = {port: "5" if port == "FAN2" else "0" for port in self.ports}
            if change and change[0] == tick:
                row[change[1]] = change[2]
            rows.append(",".join([str(tick), *row.values()]))
        self.record["trace_sha256"] = save(self.paths[-1], ("\ufeff" + "\r\n".join(rows) + "\r\n").encode())

    def archive(self):
        for name, path, status in zip(("before", "after"), self.paths[1:3], (self.before, self.after)):
            self.record[name].update(boot_session_id=status["boot_session_id"], sha256=save(path, status))
        save(self.paths[0], self.record)

    def check(self):
        self.archive()
        return reset.check(*self.paths)

    def rejected(self, row, **fields):
        for key, value in fields.items():
            with self.subTest(field=key), patch.dict(row, {key: value}), self.assertRaises(ValueError):
                self.check()

    def test_independent_boot_and_mixed_polarity_all_off(self):
        for reason in ("EXTERNAL", "POWER_ON"):
            self.record["reset_reason"] = self.after["reset_reason"] = reason
            report = self.check()
            self.assertEqual(report["combined_verdict"], "PASS")
            self.assertEqual(report["trace"]["required_interval_ms"], ["-550", "2300"])
            self.assertEqual(report["trace"]["worst_case_gap_ms"], "102")
            self.assertTrue(report["trace"]["all_outputs"])
            self.assertEqual(report["post_reset_commands"], [])
            self.assertNotIn(STATUS["ip"], json.dumps(report))

    def test_reject_stale_boot_wrong_identity_or_unsupported_reason(self):
        self.rejected(self.after, boot_session_id=self.before["boot_session_id"], chip_revision=2,
                      firmware_build_env="other", equipment_revision=2, firmware_version="other",
                      firmware_image_sha256="b1"*32, firmware_elf_sha256="cd"*32,
                      firmware_ota={"running_slot": "ota_0"}, reset_reason="POWER_ON")
        self.rejected(self.record, cube_id="grova-core-112233445566", reset_release_ms=["-450", "0"])
        self.record["reset_reason"] = self.after["reset_reason"] = "SOFTWARE"
        with self.assertRaises(ValueError):
            self.check()

    def test_endpoints_must_be_paused_ready_and_idle(self):
        for status in self.before, self.after:
            self.rejected(status, healthy=False, outputs_ready=0, settings_ok=False, rest_mode={"enabled": False},
                          schedule_run_enabled=True, schedule_resume_pending=True, pause_save_failed=True,
                          outputs=status["outputs"][:-1], timed_digital_cutoff=None)
            self.rejected(status["outputs"][0], voltage_setpoint=0.1, percent=1)
            self.rejected(status["fan1"], current_pct=True, target_pct=40, commanded_usage_since_boot=None)
            self.rejected(status["fan1"]["commanded_usage_since_boot"], starts=2**32-1, on_ms=1)

    def test_new_boot_start_even_under_one_ms_fails_a_clean_trace(self):
        for row in [*self.after["outputs"], self.after["fan1"], self.after["fan2"]]:
            with patch.dict(row["commanded_usage_since_boot"], starts=1):
                report = self.check()
                self.assertEqual(report["trace"]["electrical_verdict"], "PASS")
                self.assertEqual(report["combined_verdict"], "FAIL")
                self.assertEqual(len(report["post_reset_commands"]), 1)

    def test_marker_order_and_uncertain_uptime(self):
        self.rejected(self.record, reset_release_ms=["2100", "2300"])
        self.rejected(self.record["after"], capture_ms=["1", "2"])
        self.rejected(self.after, uptime_s=3)
        self.record["after"]["capture_ms"] = ["2000", "2300"]
        self.assertEqual(self.check()["combined_verdict"], "INCONCLUSIVE")
        self.record["after"]["capture_ms"] = ["2005", "2300"]
        self.assertEqual(self.check()["combined_verdict"], "PASS")

    def test_coverage_gap_and_unresolved_pulse_width(self):
        for field, value in (("max_gap_ms", "101.999999999999"), ("min_pulse_ms", "102")):
            with patch.dict(self.record, {field: value}):
                self.assertEqual(self.check()["combined_verdict"], "INCONCLUSIVE")
        self.trace(first=-500)
        self.assertEqual(self.check()["combined_verdict"], "INCONCLUSIVE")
        self.trace(last=2300)
        self.assertEqual(self.check()["combined_verdict"], "INCONCLUSIVE")
        self.trace((0, "FAN2", "2"))
        self.assertEqual(self.check()["trace"]["reason"], "ambiguous_level")

    def test_seven_named_outputs_and_all_limits_required(self):
        self.rejected(self.record, channels={}, min_pulse_ms=None, max_gap_ms="-1", time_uncertainty_ms=True)
        self.rejected(self.record["channels"], FAN1=["0", "0", "0"], FAN2=["1", "4"])
        self.ports.pop()
        self.trace()
        with self.assertRaises(ValueError):
            self.check()

    def test_pinned_bytes_of_each_file_and_boot_id(self):
        self.archive()
        for path in self.paths[1:]:
            original = path.read_bytes()
            path.write_bytes(original.removeprefix(b"\xef\xbb\xbf") if path == self.paths[-1] else original + b" ")
            with self.assertRaises(ValueError):
                reset.check(*self.paths)
            path.write_bytes(original)
        self.record["before"]["boot_session_id"] = "ab"*7 + "00"
        save(self.paths[0], self.record)
        with self.assertRaises(ValueError):
            reset.check(*self.paths)

    def test_cli_and_electrical_failure_even_outside_minimum_window(self):
        command = [sys.executable, reset.__file__, *self.paths]
        for value, code in (("5", 0), ("2", 2), ("0", 1)):
            self.trace((-900, "FAN2", value))
            self.archive()
            run = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(run.returncode, code, run.stderr)
            self.assertEqual(json.loads(run.stdout)["combined_verdict"], ["PASS", "FAIL", "INCONCLUSIVE"][code])
        self.paths[0].write_text('{"after":{},"after":{}}')
        bad = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual((bad.returncode, bad.stdout), (2, ""))
        self.assertNotIn("Traceback", bad.stderr)


if __name__ == "__main__":
    unittest.main()
