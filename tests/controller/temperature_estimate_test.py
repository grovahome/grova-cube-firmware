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
        summary = {**self.summary, "samples_valid": 10, "samples_expected": 10, "complete_window": True,
                   "temperature_estimate": {"ahead_s": 300, "value": 21}}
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

    def test_forecast_requires_one_origin_and_one_measured_endpoint(self):
        offsets = [-(2**32), -3 * 2**30, -(2**31), -(2**30), 0]
        original = snapshot(offsets, [21] * len(offsets), [1000] * len(offsets))
        later = snapshot([0, 300000], [21, 22], [1000, 0])
        with self.assertRaisesRegex(ValueError, "Ambiguous forecast origin"):
            evaluate(self.summary, original, later)
        # Even a closer reading cannot disambiguate two purported
        # captures that violate the controller's 30-second cadence.
        for final_age in (0, 1000, 2000):
            later = snapshot([0, 300000, 301000], [21, 22, 25], [1000, 0, final_age])
            with self.subTest(age=final_age), self.assertRaisesRegex(ValueError, "Ambiguous forecast measurement"):
                evaluate(self.summary, self.origin, later)
        for age in (5000, 5001):
            earlier = snapshot([0], [21], [age])
            later = snapshot([0, 300000], [21, 22], [age, age])
            if age == 5000:
                self.assertEqual(evaluate(self.summary, earlier, later)["measurement_offset_ms"], -5000)
            else:
                with self.assertRaisesRegex(ValueError, "No measured temperature"):
                    evaluate(self.summary, earlier, later)

    def test_estimate_must_follow_the_original_captures_with_rounding(self):
        offsets = [-275000, -244000, -213000, -183000, -153000, -122000, -91000, -61000, -30000, 0]
        values = [round(21 + t / 600000, 3) for t in offsets]
        original = snapshot(offsets, values, [1000] * 10)
        later = snapshot([0, 300000], [21, 22], [1000, 0])
        summary = dict(self.summary, samples_valid=10, samples_expected=10, complete_window=True,
                       trend_per_minute=.1, change_span_s=275)
        result = evaluate(summary, original, later)
        self.assertAlmostEqual(result["replayed_estimate_c"], 21.5, delta=.002)
        for wrong in (dict(temperature_estimate=dict(ahead_s=300, value=21.51)),
                      dict(trend_per_minute=.11), dict(change_span_s=270)):
            with self.subTest(wrong=wrong), self.assertRaises(ValueError):
                evaluate(dict(summary, **wrong), original, later)
        with self.assertRaisesRegex(ValueError, "coverage"):
            evaluate(summary, snapshot([-265000] + offsets[1:], values, [1000] * 10), later)

    def test_supplied_summary_statistics_must_describe_the_fitted_samples(self):
        offsets = list(range(-270000, 1, 30000))
        values = [21 + t / 600000 for t in offsets]
        original = snapshot(offsets, values, [1000] * 10)
        later = snapshot([0, 300000], [21, 22], [1000, 0])
        summary = dict(self.summary, samples_valid=10, samples_expected=10, complete_window=True,
                       minimum=20.55, maximum=21, mean=20.775, median=20.775,
                       standard_deviation=.143614, change=.45, rate_per_minute=.1)
        evaluate(summary, original, later)
        # Rounding the two endpoints in opposite directions affects both
        # change and rate. It does not justify a different measurement series.
        evaluate(dict(summary, minimum=20.5495, maximum=21.0005, change=.451,
                      rate_per_minute=.451 / 4.5), original, later)
        for field in ("minimum", "maximum", "mean", "median", "standard_deviation", "change", "rate_per_minute"):
            for value in (None, False, summary[field] + .002):
                with self.subTest(field=field, value=value), self.assertRaisesRegex(ValueError, field):
                    evaluate({**summary, field: value}, original, later)

    def test_firmware_fit_limits_are_checked_before_scoring(self):
        offsets = list(range(-270000, 1, 30000))
        later = snapshot([0, 300000], [21, 22], [1000, 0])
        for values, predicted, reason in (([21 + t / 150000 for t in offsets], 23, "extrapolation"),
                                           ([21] * 4 + [21.5] + [21] * 5, 21, "residual")):
            original = snapshot(offsets, values, [1000] * 10)
            summary = dict(self.summary, samples_valid=10, samples_expected=10, complete_window=True,
                           temperature_estimate=dict(ahead_s=300, value=predicted))
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, reason):
                evaluate(summary, original, later)

    def test_require_fit_applies_to_each_cli_window(self):
        command = [sys.executable, str(Path(__file__).resolve().parents[2] / "tools/check_temperature_estimate.py"),
                   "--require-fit", "--require-summary-identity"]
        with tempfile.TemporaryDirectory() as directory:
            for offset in (0, 600000):
                original = snapshot(list(range(offset - 270000, offset + 1, 30000)), [21] * 10, [1000] * 10)
                later = snapshot([offset, offset + 300000], [21, 22], [1000, 0])
                summary = dict(self.summary, latest_uptime_ms=original["samples"][-1]["uptime_ms"],
                               capture=original["capture"], temperature_estimate=dict(ahead_s=300, value=21),
                               complete_window=True, samples_valid=10, samples_expected=10)
                if offset:
                    command.append("--also")
                for name, doc in (("summary", summary), ("origin", original), ("later", later)):
                    path = Path(directory) / f"{name}-{offset}.json"
                    path.write_text(json.dumps(doc), encoding="utf-8")
                    command.append(str(path))
            report = json.loads(subprocess.check_output(command))
            self.assertEqual([round(row["replayed_estimate_c"], 3) for row in report["comparisons"]], [21, 21])
            for key in ("complete_window", "samples_valid", "samples_expected"):
                del summary[key]
            Path(command[-3]).write_text(json.dumps(summary), encoding="utf-8")
            rejected = subprocess.run(command, capture_output=True, text=True)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn("coverage", rejected.stderr)
            self.assertFalse(rejected.stdout)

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

    def test_adjacent_windows_share_one_capture_across_rollover(self):
        later = snapshot([0, 301000], [21, 22], [1000, 2000])
        later["samples"][-1]["epoch_s"] = 1700000000
        first = evaluate(self.summary, self.origin, later)

        def following(value=22, age=2000, epoch=1700000000):
            start = snapshot([301000], [value], [age])
            end = snapshot([301000, 601000], [value, 23], [age, 0])
            for history in (start, end):
                history["samples"][0]["epoch_s"] = epoch
            return evaluate(dict(self.summary, latest_uptime_ms=start["samples"][0]["uptime_ms"]), start, end)

        for pair in ([first, following()], [following(), first]):
            self.assertEqual(compare_windows(pair)["windows"], 2)
        for other in (following(value=19), following(age=2001), following(epoch=1700000001), following(epoch=None)):
            for pair in ([first, other], [other, first]):
                with self.assertRaisesRegex(ValueError, "shared capture"):
                    compare_windows(pair)
            independent = dict(other, boot_session_id="cd" * 8)
            self.assertEqual(compare_windows([first, independent])["windows"], 2)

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
