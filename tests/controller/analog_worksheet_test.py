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
from analyze_analog_worksheet import evaluate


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
