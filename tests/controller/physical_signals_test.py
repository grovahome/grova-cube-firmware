"""Verify the standalone gateway API and the checked-in firmware/dashboard views."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from founder_sensor_contract import GATEWAY_CONVERSIONS, PHYSICAL_SIGNALS, SENSOR_BOUNDS, SIGNALS, node_input_id
from generate_physical_signals import outputs


class PhysicalSignalsTest(unittest.TestCase):
    def test_checked_in_views_are_current(self):
        for path, expected in outputs().items():
            with self.subTest(path=path):
                self.assertEqual(path.read_text(encoding="utf-8"), expected,
                                 "Run python tools/generate_physical_signals.py and commit both outputs")

    def test_stable_ids_units_and_gateway_suffixes(self):
        # These IDs already identify stored rules, topics and ACL entries.
        original = [
            ("climate.temperature_c", "C", "t"), ("climate.humidity_pct", "%", "h"),
            ("climate.pressure_hpa", "hPa", "p"), ("climate.co2_ppm", "ppm", "c"),
            ("light.lux", "lx", "l"), ("light.uv_index", "index", "u"), ("distance.mm", "mm", "d"),
        ]
        for number, (name, unit, suffix) in enumerate(original):
            self.assertEqual(PHYSICAL_SIGNALS[name].number, number)
            self.assertEqual(SIGNALS[name][0], unit)
            self.assertEqual(node_input_id("001122AA55FF", name), "n001122aa55ff" + suffix)

    def test_environment_keys_are_stable_and_unique(self):
        keys = [s.environment_key for s in PHYSICAL_SIGNALS.values()]
        self.assertEqual(keys[:7], ["temperature_c", "humidity_pct", "pressure_hpa", "co2_ppm",
                                    "lux", "uv_index", "distance_mm"])
        self.assertEqual(len(set(keys)), len(keys))
        for key in keys:
            self.assertRegex(key, r"^[a-z][a-z0-9_]*$")

    def test_domains_and_defaults(self):
        self.assertEqual(len({s.suffix for s in PHYSICAL_SIGNALS.values()}), len(PHYSICAL_SIGNALS))
        for name, spec in PHYSICAL_SIGNALS.items():
            with self.subTest(name=name):
                self.assertRegex(name, r"^[a-z][a-z0-9_]*\.[a-z][a-z0-9_]*$")
                self.assertRegex(spec.suffix, r"^[a-z0-9]$")
                self.assertEqual(SIGNALS[name], (spec.unit, spec.minimum, spec.maximum))
                self.assertTrue(spec.minimum < spec.maximum)
                self.assertTrue(spec.minimum <= spec.example <= spec.maximum)
                self.assertTrue(spec.target is None or spec.minimum <= spec.target <= spec.maximum)
                self.assertTrue(spec.band > 0 and 0 <= spec.hysteresis <= spec.band)
        for model, (name, minimum, maximum) in SENSOR_BOUNDS.items():
            with self.subTest(model=model):
                self.assertRegex(model, r"^[A-Za-z][A-Za-z0-9]*$")
                target = PHYSICAL_SIGNALS[name].target
                self.assertLess(minimum, maximum)
                self.assertTrue(target is None or minimum <= target <= maximum)

    def test_gateway_units_are_reversible_for_the_examples(self):
        for name, alternatives in GATEWAY_CONVERSIONS.items():
            spec = PHYSICAL_SIGNALS[name]
            self.assertNotIn(spec.unit, alternatives)
            for unit, conversion in alternatives.items():
                with self.subTest(signal=name, unit=unit):
                    self.assertTrue(conversion.numerator > 0 and conversion.denominator > 0)
                    raw = spec.example * conversion.denominator / conversion.numerator + conversion.offset
                    self.assertAlmostEqual(conversion.convert(raw), spec.example)

    def test_local_distance_limits_are_independent(self):
        self.assertEqual(SIGNALS["distance.mm"], ("mm", 0, 100000))
        self.assertEqual(SENSOR_BOUNDS["VL53L0X"], ("distance.mm", 30, 2000))
        self.assertIsNone(PHYSICAL_SIGNALS["light.uv_index"].target)
        self.assertIsNone(PHYSICAL_SIGNALS["climate.pressure_hpa"].target)


if __name__ == "__main__":
    unittest.main()
