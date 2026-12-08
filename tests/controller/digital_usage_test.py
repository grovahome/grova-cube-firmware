import copy
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from estimate_digital_usage import STATUS_MAX_BODY, estimate, read_status


from estimate_variable_usage import estimate as estimate_variable


class VariableUsageTest(unittest.TestCase):
    def setUp(self):
        self.curve = {"port": "FAN1", "rate_unit": "W", "points": [[0, 0], [50, 10], [100, 70]]}
        self.history = {"volatile": True, "interval_s": 30, "samples": [{"uptime_ms": x} for x in
                        (2**32 - 20000, 10000, 40000)],
                        "series": [{"source": "FAN1", "signal": "actuation.percent", "kind": "output",
                                    "unit": "%", "values": [0, 100, 0]}]}

    def test_integrates_crossed_curve_segments_in_both_directions(self):
        report = estimate_variable(self.history, self.curve)
        self.assertEqual(report["span_ms"]["covered"], 60000)
        self.assertEqual(report["estimated_energy_wh"], 22.5 / 60)
        self.curve["rate_unit"] = "mL/s"
        self.assertEqual(estimate_variable(self.history, self.curve)["estimated_volume_ml"], 22.5 * 60)
        self.history["series"][0]["values"] = [75, 75, 75]
        self.assertEqual(estimate_variable(self.history, self.curve)["estimated_volume_ml"], 40 * 60)

    def test_meter_comparison_checks_identity_endpoints_units_and_complete_coverage(self):
        identity = {"cube_id": "grova-core-001122AABBCC", "boot_session_id": "ab" * 8}
        self.history["capture"] = identity
        meter = {**identity, "port": "FAN1", "unit": "Wh", "start_uptime_ms": 2**32 - 20000,
                 "end_uptime_ms": 40000, "start_reading": 10, "end_reading": 10.5}
        def compare(record):
            return estimate_variable(self.history, self.curve, record)["meter_comparison"]
        self.assertEqual(compare(meter), {"unit": "Wh", "measured": 0.5, "coverage_complete": True,
                                         "estimated_minus_measured": -0.125})
        for field, wrong in (("cube_id", None), ("boot_session_id", "00" * 8), ("port", "FAN2"),
                             ("unit", "mL"), ("end_uptime_ms", 40001), ("start_reading", True),
                             ("end_reading", 9)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                compare({**meter, field: wrong})
        self.curve["rate_unit"] = "mL/s"
        volume = {**meter, "unit": "mL", "end_reading": 10}
        self.assertEqual(compare(volume)["estimated_minus_measured"], 1350)
        self.history["series"][0]["values"][-1] = None
        self.assertEqual(compare(volume), {"unit": "mL", "measured": 0, "coverage_complete": False,
                                          "estimated_minus_measured": None})
        del self.history["capture"]
        with self.assertRaises(ValueError):
            compare(volume)

    def test_board_specific_curve_requires_matching_capture(self):
        self.curve["cube_id"] = "grova-core-001122AABBCC"
        with self.assertRaises(ValueError):
            estimate_variable(self.history, self.curve)
        self.history["capture"] = {"cube_id": "grova-core-001122AABBCC", "boot_session_id": "ab" * 8}
        self.assertIsNotNone(estimate_variable(self.history, self.curve)["estimated_energy_wh"])
        self.curve["cube_id"] = "grova-core-001122AABBCD"
        with self.assertRaises(ValueError):
            estimate_variable(self.history, self.curve)

    def test_gaps_missing_and_uncalibrated_spans_remain_visible(self):
        self.history["samples"].append({"uptime_ms": 100000})
        self.history["series"][0]["values"] = [None, 50, 99, 75]
        self.curve["points"] = [[25, 5], [90, 50]]
        report = estimate_variable(self.history, self.curve)
        self.assertIsNone(report["estimated_energy_wh"])
        self.assertEqual(report["span_ms"], {"covered": 0, "capture_gap": 60000, "missing_command": 30000,
                                             "outside_curve": 30000})
        for changes in ({"port": "OUT12_1"}, {"rate_unit": "%"}, {"points": [[0, 1], [0, 2]]},
                        {"points": [[False, 1], [90, 2]]}, {"points": [[0, -1], [90, 2]]},
                        {"points": [[0, 1], [100, float("inf")]]}):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                estimate_variable(self.history, {**self.curve, **changes})


class DigitalUsageTest(unittest.TestCase):
    def setUp(self):
        self.port = "OUT12_1"
        self.before = {"cube_id": "grova-core-123456abcdef", "firmware_elf_sha256": "a" * 64,
                       "boot_session_id": "0" * 16, "equipment_revision": 1, "uptime_s": 100,
                       "equipment": [{"id": "dev2", "output": self.port, "profile": "pump", "name": "private"}],
                       "outputs": [{"id": self.port, "kind": "switch", "assigned": True, "device_slot": 1,
                                    "commanded_usage_since_boot": {"on_ms": 3000, "starts": 1}}]}
        self.after = copy.deepcopy(self.before)
        self.after["uptime_s"] += 3600
        self.after["outputs"][0]["commanded_usage_since_boot"].update(on_ms=1803000, starts=4)

    def test_units_and_cli(self):
        with tempfile.TemporaryDirectory() as directory:
            files = [Path(directory) / name for name in ("start.json", "end.json")]
            for file, data in zip(files, (self.before, self.after)):
                file.write_text(json.dumps(data))
            result = subprocess.run([sys.executable, str(ROOT / "tools/estimate_digital_usage.py"),
                                     *files, "--output", self.port, "--watts", "4", "--ml-per-second", ".5"],
                                    capture_output=True, text=True, check=True)
            self.assertEqual(json.loads(result.stdout), {"output": self.port, "device_id": "dev2",
                             "elapsed_uptime_s": 3600, "commanded_on_ms": 1800000, "commanded_starts": 3,
                             "fixed_power_w": 4, "estimated_energy_wh": 2, "fixed_flow_ml_per_s": 0.5,
                             "estimated_volume_ml": 900})
            files[0].write_bytes(b" " * (STATUS_MAX_BODY + 1))
            with self.assertRaises(ValueError):
                read_status(files[0])

    def test_inactive_and_subsecond(self):
        for duration in (0, 1, 250):
            self.after["outputs"][0]["commanded_usage_since_boot"].update(on_ms=3000 + duration, starts=1)
            report = estimate(self.before, self.after, self.port, millilitres_per_second=2)
            self.assertEqual(report["estimated_volume_ml"], duration / 500)
            self.assertNotIn("estimated_energy_wh", report)

    def test_identity_order_and_assignment(self):
        for key, value in (("cube_id", "grova-core-123456abcde0"), ("boot_session_id", "1" * 16),
                           ("firmware_elf_sha256", "b" * 64), ("equipment_revision", True),
                           ("equipment_revision", 2), ("uptime_s", 100), ("uptime_s", 99),
                           ("equipment", []), ("outputs", self.after["outputs"] * 2)):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                estimate(self.before, {**self.after, key: value}, self.port, watts=2)
        for key, value in (("profile", "switch"), ("output", "OUT5_1"), ("id", "dev1")):
            mutated = copy.deepcopy(self.after)
            mutated["equipment"][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                estimate(self.before, mutated, self.port, watts=2)

    def test_counters_and_ratings(self):
        for key, value in (("on_ms", 2999), ("on_ms", 4000000), ("on_ms", True),
                           ("starts", 0), ("starts", 2**32 - 1)):
            mutated = copy.deepcopy(self.after)
            mutated["outputs"][0]["commanded_usage_since_boot"][key] = value
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                estimate(self.before, mutated, self.port, watts=2)
        for port, rate in ((self.port, None), (self.port, 0), (self.port, float("nan")),
                           (self.port, float("inf")), ("FAN1", 3), ("0_10V_OUT_1", 8)):
            with self.subTest(port=port, rate=rate), self.assertRaises(ValueError):
                estimate(self.before, self.after, port, watts=rate)


if __name__ == "__main__":
    unittest.main()
