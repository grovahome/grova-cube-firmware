"""Match prospective temperature estimates to timed physical readings across uptime wrap."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from check_temperature_estimate import compare_windows, evaluate


def snapshot(offsets, values, ages, boot="ab" * 8):
    return {"capture": {"cube_id": "grova-core-001122334455", "boot_session_id": boot},
            "volatile": True, "interval_s": 30,
            "samples": [{"uptime_ms": (0xffffff00 + n) % 2**32} for n in offsets],
            "series": [{"source": "SHT4x", "signal": "climate.temperature_c", "kind": "sensor",
                        "unit": "C", "values": values, "sample_age_ms": ages}]}


class TemperatureEstimateTest(unittest.TestCase):
    def setUp(self):
        self.summary = {"current": True, "source": "SHT4x", "signal": "climate.temperature_c",
                        "unit": "C", "latest_uptime_ms": 0xffffff00, "window_min": 5,
                        "temperature_estimate": {"ahead_s": 300, "value": 21.5}}
        self.origin = snapshot([0], [21], [1000])

    def test_measured_time_signed_difference_and_wrap(self):
        result = evaluate(self.summary, self.origin, snapshot([0, 301000], [21, 22], [1000, 2000]))
        self.assertEqual(result["measurement_offset_ms"], -1000)
        self.assertEqual(result["prediction_minus_measured_c"], -0.5)
        self.assertEqual(result["persistence_minus_measured_c"], -1)

    def test_identified_summary_matches_the_origin_and_later_boot(self):
        later = snapshot([0, 301000], [21, 22], [1000, 2000])
        identified = {**self.summary, "capture": self.origin["capture"]}
        self.assertEqual(evaluate(identified, self.origin, later, require_summary_identity=True)["predicted_c"], 21.5)
        with self.assertRaises(ValueError):
            evaluate(self.summary, self.origin, later, require_summary_identity=True)
        for field, wrong in (("cube_id", "grova-core-001122334456"), ("boot_session_id", "cd" * 8)):
            with self.assertRaises(ValueError):
                evaluate({**identified, "capture": {**identified["capture"], field: wrong}}, self.origin, later)

    def test_matching_origin_requires_consistent_shared_history(self):
        origin = snapshot([-90000, -60000, -30000, 0], [18, None, 20, 21], [100, None, 250, 1000])
        for value, age in ((20, 250), (19, 250), (20, 249), (None, None)):
            later = snapshot([-60000, -30000, 0, 301000], [None, value, 21, 22], [None, age, 1000, 2000])
            if (value, age) == (20, 250):
                self.assertEqual(evaluate(self.summary, origin, later)["matching_history_captures"], 3)
            else:
                with self.assertRaisesRegex(ValueError, "Overlapping forecast history"):
                    evaluate(self.summary, origin, later)
        for bad in (snapshot([-60000, 0, 301000], [None, 21, 22], [None, 1000, 2000]),
                    snapshot([-60000, -30001, 0, 301000], [None, 20, 21, 22], [None, 250, 1000, 2000])):
            with self.assertRaisesRegex(ValueError, "capture sequence"):
                evaluate(self.summary, origin, bad)
        offsets = [0, 2**30, 2**31, 3 * 2**30, 2**32, 2**32 + 300000]
        with self.assertRaisesRegex(ValueError, "Ambiguous forecast origin"):
            evaluate(self.summary, self.origin, snapshot(offsets, [21] * 6, [1000] * 6))

    def test_reported_fit_coverage_matches_the_original_window(self):
        summary = {**self.summary, "samples_valid": 10, "samples_expected": 10, "complete_window": True}
        offsets = list(range(-300000, 1, 30000))
        original = snapshot(offsets, [None] + [21] * 10, [None] + [1000] * 10)
        later = snapshot([0, 300000], [21, 22], [1000, 0])
        self.assertEqual(evaluate(summary, original, later)["verified_fit_samples"], 10)
        self.assertIsNone(evaluate(self.summary, self.origin, later)["verified_fit_samples"])
        for change in ({"samples_valid": 9}, {"samples_expected": True}, {"complete_window": False}):
            with self.assertRaisesRegex(ValueError, "window coverage"):
                evaluate({**summary, **change}, original, later)
        for invalid in (snapshot(offsets, [21] * 3 + [None] + [21] * 7, [1000] * 3 + [None] + [1000] * 7),
                        snapshot(offsets[:3] + [-194999] + offsets[4:], [21] * 11, [1000] * 11)):
            with self.assertRaisesRegex(ValueError, "window coverage"):
                evaluate(summary, invalid, later)

    def test_shared_clock_evidence_survives_rollover_and_partial_overlap(self):
        origin = snapshot([-60000, -30000, 0], [19, 20, 21], [100, 250, 1000])
        later = snapshot([-30000, 0, 301000], [20, 21, 22], [250, 1000, 2000])
        origin["samples"][1]["epoch_s"] = 1700000000
        later["samples"][0]["epoch_s"] = 1700000000
        self.assertEqual(evaluate(self.summary, origin, later)["matching_history_captures"], 2)
        for recorded in (None, 1700000001, 1700000000.0):
            later["samples"][0]["epoch_s"] = recorded
            with self.subTest(recorded=recorded), self.assertRaises(ValueError):
                evaluate(self.summary, origin, later)

    def test_nonoverlapping_forecasts_and_persistence_via_cli(self):
        command = [sys.executable, str(Path(__file__).resolve().parents[2] / "tools/check_temperature_estimate.py"),
                   "--require-summary-identity"]
        with tempfile.TemporaryDirectory() as root:
            for i, offset in enumerate((0, 330000)):
                original = snapshot([offset], [21], [1000])
                later = snapshot([offset, offset + 300000], [21, 22 - 2 * i], [1000, 0])
                summary = {**self.summary, "capture": original["capture"],
                           "latest_uptime_ms": original["samples"][0]["uptime_ms"]}
                if i:
                    command.append("--also")
                for name, doc in (("summary", summary), ("origin", original), ("later", later)):
                    path = Path(root) / f"{name}-{i}.json"
                    path.write_text(json.dumps(doc), encoding="utf-8")
                    command.append(str(path))
            report = json.loads(subprocess.check_output(command))
            self.assertEqual(report["windows"], 2)
            self.assertEqual(report["forecast"], {"bias_c": .5, "mean_absolute_error_c": 1})
            self.assertEqual(report["persistence"], {"bias_c": 0, "mean_absolute_error_c": 1})
            first, second = report["comparisons"]
            for change in ({"cube_id": "grova-core-001122334456"}, {"source": "SCD41"},
                           {"origin_uptime_ms": 25}, {"origin_uptime_ms": first["origin_uptime_ms"]}):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    compare_windows([first, {**second, **change}])
            with self.assertRaisesRegex(ValueError, "overlap"):
                compare_windows([{**second, "origin_uptime_ms": (first["origin_uptime_ms"] + 300000) % 2**32},
                                 {**first, "measurement_offset_ms": 1}])
            self.assertEqual(compare_windows([first, {**first, "boot_session_id": "cd" * 8}])["windows"], 2)

    def test_identity_gaps_age_and_forecast_availability(self):
        for later in (snapshot([0, 301000], [21, 22], [1000, 2000], boot="cd" * 8),
                      snapshot([0, 301000], [20, 22], [1000, 2000]),
                      snapshot([0, 305001], [21, 22], [1000, 0]),
                      snapshot([0, 300000], [21, None], [1000, None]),
                      snapshot([0, 299999], [21, 22], [1000, 1000])):
            with self.assertRaises(ValueError):
                evaluate(self.summary, self.origin, later)
        later = snapshot([0, 305000], [21, 22], [1000, 0])
        self.assertEqual(evaluate(self.summary, self.origin, later)["measurement_offset_ms"], 5000)
        for changes in ({"current": False}, {"source": "other"},
                        {"temperature_estimate": {"ahead_s": 300, "value": None}}):
            with self.assertRaises(ValueError):
                evaluate({**self.summary, **changes}, self.origin, later)


if __name__ == "__main__":
    unittest.main()
