"""Match prospective temperature estimates to timed physical readings across uptime wrap."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from check_temperature_estimate import evaluate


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
