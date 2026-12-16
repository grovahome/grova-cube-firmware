"""Check synthetic readings independently of firmware setpoints and physical acceptance."""

import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from analyze_analog_worksheet import evaluate, status_context


FIRST, SECOND = "0_10V_OUT_1", "0_10V_OUT_2"
HEADER = "port,step,measured_v\n"


def readings(port):
    return "".join(f"{port},{step},{value}\n" for step, value in
                   (("start_zero", "-0.01"), ("1", "1.00"), ("2.5", "2.55"), ("5", "4.95"),
                    ("7.5", "7.500"), ("10", "10.0"), ("return_zero", "0")))


class WorksheetTest(unittest.TestCase):
    def test_blank_template_and_missing_return_never_confirm_a_port(self):
        with (ROOT / "docs/analog-worksheet.csv").open(newline="") as template:
            result = evaluate(template, "0.05")
        for port in (FIRST, SECOND):
            self.assertIsNone(result["outputs"][port]["max_absolute_error_v"])
            self.assertEqual(len(result["outputs"][port]["missing_steps"]), 6)
        partial = readings(SECOND).replace("return_zero,0", "return_zero,")
        result = evaluate(io.StringIO(HEADER + readings(FIRST) + partial), "0.05")
        self.assertEqual(result["worksheet_verdict"], "INCONCLUSIVE")
        self.assertEqual(result["outputs"][FIRST]["verdict"], "PASS")
        self.assertEqual(result["outputs"][SECOND]["missing_steps"], ["return_zero"])

    def test_decimal_boundaries_uncertainty_and_optional_reading(self):
        def check(rows, uncertainty="0"):
            return evaluate(io.StringIO(HEADER + rows), "0.05", uncertainty)["outputs"][FIRST]
        full = readings(FIRST)
        self.assertEqual(check(full)["worst_steps"], ["2.5", "5"])
        self.assertEqual(check(full)["max_absolute_error_v"], 0.05)
        self.assertEqual(check(full, "0.001")["verdict"], "INCONCLUSIVE")
        self.assertEqual(check(full.replace("1,1.00", "1,"))["verdict"], "PASS")
        self.assertEqual(check(full.replace("1,1.00", "1,1.06"), "0.01")["verdict"], "INCONCLUSIVE")
        self.assertEqual(check(full.replace("1,1.00", "1,1.061"), "0.01")["verdict"], "FAIL")
        self.assertEqual(check(full.replace("return_zero,0", "return_zero,0.2"))["verdict"], "FAIL")

    def test_malformed_or_repeated_steps(self):
        for row in ("unknown,5,5", f"{FIRST},5,5", f"{SECOND},7,7", f"{SECOND},5,5,0",
                    f"{SECOND},10,NaN", f"{SECOND},10,inf", f"{SECOND},10,1e-200",
                    f"{SECOND},return_zero,0\n{SECOND},10,10"):
            with self.subTest(row=row), self.assertRaises(ValueError):
                evaluate(io.StringIO(HEADER + readings(FIRST) + row), "0.05")
        for tolerance, uncertainty in (("-1", "0"), ("1", "-1"), ("NaN", "0")):
            with self.assertRaises(ValueError):
                evaluate(io.StringIO(HEADER), tolerance, uncertainty)

    def test_status_context_checks_endpoints_without_grading_unmeasured_voltages(self):
        before = {"cube_id": "grova-core-001122AABBCC", "hardware_profile": "grova_founder_s3",
                  "firmware_build_env": "grova_founder_s3", "chip_revision": 0,
                  "boot_session_id": "ab" * 8, "firmware_version": "founder-dev.20261214.389",
                  "firmware_elf_sha256": "12" * 32, "equipment_revision": 0, "uptime_s": 10,
                  "firmware_ota": {"running_slot": "ota_0"}, "rest_mode": {"enabled": True},
                  "fan1": {"current_pct": 0}, "fan2": {"current_pct": 0},
                  "outputs": [{"id": port, "percent": 0, "voltage_setpoint": 0}
                              for port in (FIRST, SECOND, "OUT12_1", "OUT12_2", "OUT5_1")]}
        after = dict(before, uptime_s=120)
        with tempfile.TemporaryDirectory() as folder:
            paths = [Path(folder) / name for name in ("before.json", "after.json")]
            for path, snapshot in zip(paths, (before, after)):
                path.write_text(json.dumps(snapshot), encoding="utf-8-sig")
            cmd = [sys.executable, ROOT / "tools/analyze_analog_worksheet.py", ROOT / "docs/analog-worksheet.csv",
                   "--tolerance-v", "0.05", "--local-status", *paths]
            result = subprocess.run(cmd, text=True, capture_output=True)
            self.assertEqual(result.returncode, 2)
            report = json.loads(result.stdout)
            self.assertEqual(report["status_context"]["uptime_s"], [10, 120])
            self.assertEqual(report["worksheet_verdict"], "INCONCLUSIVE")
            flags = dict(schedule_run_enabled=False, schedule_resume_pending=False, pause_save_failed=False)
            for path, snapshot in zip(paths, (before, after)):
                path.write_text(json.dumps({**snapshot, **flags}), encoding="utf-8")
                self.assertTrue(status_context(paths)["paused_zero_endpoints"])
                for field in flags:
                    for value in (True, 0):
                        path.write_text(json.dumps({**snapshot, **flags, field: value}), encoding="utf-8")
                        with self.subTest(path=path.name, field=field, value=value), self.assertRaises(ValueError):
                            status_context(paths)
                path.write_text(json.dumps(snapshot), encoding="utf-8")
            for change in (dict(cube_id="another"), dict(boot_session_id="cd" * 8),
                           dict(firmware_image_sha256="ef" * 32), dict(firmware_image_sha256=None),
                           dict(firmware_elf_sha256="34" * 32), dict(equipment_revision=1),
                           dict(firmware_ota={"running_slot": "ota_1"}), dict(uptime_s=10),
                           dict(chip_revision=1), dict(chip_revision=False), dict(firmware_build_env="other"),
                           dict(rest_mode={"enabled": 1}), dict(fan2={"current_pct": 1}),
                           dict(outputs=[dict(after["outputs"][0], voltage_setpoint=1), *after["outputs"][1:]])):
                paths[1].write_text(json.dumps({**after, **change}), encoding="utf-8")
                with self.subTest(change=change), self.assertRaises(ValueError):
                    status_context(paths)
            result = subprocess.run(cmd, text=True, capture_output=True)
            self.assertEqual((result.returncode, result.stdout), (2, ""))
            self.assertIn("setpoints", result.stderr)

    def test_offline_cli_grades_both_ports_independently(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "readings.csv"
            for other, code in ((readings(SECOND), 0), ("", 2), (f"{SECOND},5,5.2\n", 1)):
                path.write_text(HEADER + readings(FIRST) + other, encoding="utf-8-sig")
                result = subprocess.run([sys.executable, ROOT / "tools/analyze_analog_worksheet.py", path,
                                         "--tolerance-v", "0.05"], text=True, capture_output=True)
                self.assertEqual(result.returncode, code, result.stderr)
                self.assertEqual(json.loads(result.stdout)["outputs"][FIRST]["verdict"], "PASS")


if __name__ == "__main__":
    unittest.main()
