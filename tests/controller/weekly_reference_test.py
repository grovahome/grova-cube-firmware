"""Independent weekly temperature reference and paired error checks."""

import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from replay_weekly_reference import load, MAX_BYTES, replay


SOURCE = "SHT4x@ch2/0x44"


def fixture(size=193):
    rows = []
    for i in range(size):
        value = 20 + i // 48
        rows.append({"epoch_s": 1796000000 + 1800*i, "uptime_ms": (0xfff00000 + 1800000*i) % (1 << 32),
                     "time_consistent": True, "valid": 60, "captures": 60,
                     "mean": value, "minimum": value, "maximum": value})
    return {"source": SOURCE, "signal": "climate.temperature_c", "unit": "C",
            "available": True, "interval_s": 1800, "capacity": 336, "omitted_samples": 0,
            "buckets": rows,
            "temperature_reference": {"interval_start_epoch_s": rows[-1]["epoch_s"],
                                      "qualified_days": 4, "days_expected": 6, "days_required": 3,
                                      "samples_required_per_day": 48, "reason": "available",
                                      "coverage_score": 4/6, "reference_c": 21.5}}


class WeeklyReferenceTest(unittest.TestCase):
    def test_wrapped_uptime_equal_days_and_paired_errors(self):
        data = fixture()
        data["buckets"][0]["valid"] = 48
        result = replay(data, SOURCE)
        self.assertEqual(result["current"]["day_offsets"], [1, 2, 3, 4])
        self.assertEqual(result["reference"], {"intervals": 48, "bias_c": -2, "mae_c": 2})
        self.assertEqual(result["paired_previous_day"], {"intervals": 48, "bias_c": -1, "mae_c": 1})

    def test_unfinished_interval_is_excluded(self):
        data = fixture()
        before = replay(data, SOURCE)
        data["buckets"][-1].update(captures=1, valid=1, minimum=10, maximum=10, mean=10)
        self.assertEqual(before, replay(data, SOURCE))

    def test_full_ring_only_uses_six_prior_days(self):
        data = fixture(336)
        data["temperature_reference"].update(qualified_days=6, coverage_score=1, reference_c=22.5)
        result = replay(data, SOURCE)
        self.assertEqual(result["current"]["day_offsets"], list(range(1, 7)))
        self.assertEqual(result["reference"]["intervals"], 191)

    def test_unconfirmed_day_is_not_used(self):
        data = fixture()
        data["buckets"][48]["time_consistent"] = False
        data["temperature_reference"].update(qualified_days=3, coverage_score=0.5, reference_c=(20+22+23)/3)
        self.assertEqual(replay(data, SOURCE)["current"]["day_offsets"], [1, 2, 4])

    def test_utc_alignment_and_minimum_count(self):
        data = fixture()
        rows = data["buckets"]
        rows[0]["epoch_s"] += 1
        rows[48]["epoch_s"] -= 1
        rows[96]["epoch_s"] += 2
        report = data["temperature_reference"]
        report.update(qualified_days=3, coverage_score=0.5, reference_c=(20+21+23)/3)
        self.assertEqual(replay(data, SOURCE)["current"]["day_offsets"], [1, 3, 4])
        rows[144]["valid"] = 47
        report.update(qualified_days=2, coverage_score=2/6, reference_c=None, reason="insufficient_days")
        self.assertIsNone(replay(data, SOURCE)["current"]["reference_c"])
        report["reference_c"] = 20.5
        with self.assertRaises(ValueError):
            replay(data, SOURCE)

    def test_missing_yesterday_excludes_both_paired_scores(self):
        data = fixture(240)
        data["buckets"][150].update(captures=0, valid=0, minimum=None, maximum=None, mean=None)
        result = replay(data, SOURCE)
        self.assertEqual(result["reference"]["intervals"], 94)
        self.assertEqual(result["paired_previous_day"]["intervals"], 93)
        self.assertEqual(result["paired_reference"]["intervals"], 93)

    def test_short_series_has_no_error_estimate(self):
        data = fixture(97)
        data["temperature_reference"].update(qualified_days=2, coverage_score=2/6,
                                             reference_c=None, reason="insufficient_days")
        self.assertEqual(replay(data, SOURCE)["reference"], {"intervals": 0, "bias_c": None, "mae_c": None})

    def test_pinned_source_and_bounds(self):
        for key, value in (("signal", "light.lux"), ("unit", "F"), ("source", "other"),
                           ("capacity", 337), ("interval_s", 300), ("omitted_samples", 1),
                           ("available", False), ("buckets", []), ("temperature_reference", None)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                replay({**fixture(), key: value}, SOURCE)
        with self.assertRaises(ValueError):
            replay(fixture(337), SOURCE)

    def test_bad_evidence_and_report_disagreement(self):
        for key, value in (("epoch_s", False), ("uptime_ms", 0), ("valid", True), ("captures", 59),
                           ("minimum", 30), ("mean", float("nan")), ("maximum", float("inf")),
                           ("time_consistent", False)):
            data = fixture()
            data["buckets"][-1][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                replay(data, SOURCE)
        for key, value in (("days_required", 1), ("qualified_days", 3), ("coverage_score", float("nan")),
                           ("samples_required_per_day", 47), ("interval_start_epoch_s", 1),
                           ("reference_c", 21.501), ("reason", "insufficient_days")):
            data = fixture()
            data["temperature_reference"][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                replay(data, SOURCE)

    def test_bounded_json_input(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "week.json"
            path.write_text(json.dumps(fixture()), encoding="utf-8-sig")
            self.assertEqual(load(path), fixture())
            for payload in (b'{"source":1,"source":2}', b'{}' + b' ' * MAX_BYTES):
                path.write_bytes(payload)
                with self.assertRaises(ValueError):
                    load(path)


if __name__ == "__main__":
    unittest.main()
