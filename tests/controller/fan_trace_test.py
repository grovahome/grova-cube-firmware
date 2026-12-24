"""Verify sampled PWM timing against an independently observed loss of tachometer feedback."""

from decimal import Decimal
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from analyze_fan_trace import analyze


# The two levels lie exactly on the respective thresholds after accounting
# for level error. Positive samples span 2–6 ms. Capture ends at 10 ms.
TRACE = "time_ms,FAN1\n" + "".join(
    f"{t},{'0.55' if 2 <= t <= 6 else '0.05'}\n" for t in range(11)
)


def capture(text=TRACE, **changes):
    options = dict(fan="FAN1", levels_pct=("0.1", "0.5", "0.05"), loss_ms=("3.9", "4.1"),
                   max_cutoff_ms="3.2", max_gap_ms="1.2", time_uncertainty_ms="0.1", min_off_ms="2.8")
    return analyze(io.StringIO(text), **{**options, **changes})


class FanTraceTest(unittest.TestCase):
    def test_inclusive_bounds_for_both_channels(self):
        for port in ("FAN1", "FAN2"):
            with self.subTest(port=port):
                report = capture(TRACE.replace("FAN1", port), fan=port)
                self.assertEqual(report["electrical_verdict"], "PASS")
                self.assertEqual(Decimal(report["worst_case_gap_ms"]), Decimal("1.2"))
                self.assertEqual(Decimal(report["off_span_lower_bound_ms"]), Decimal("2.8"))
                # The cutoff spans [5.9, 7.1] and loss spans [3.9, 4.1].
                self.assertEqual(list(map(Decimal, report["cutoff_delay_ms"])),
                                 [Decimal("1.8"), Decimal("3.2")])

    def test_uncertainty_at_the_limits(self):
        for options in (dict(max_gap_ms="1.199999999999"), dict(min_off_ms="2.800000000001"),
                        dict(max_cutoff_ms="3.199999999999"), dict(max_cutoff_ms="1.8"),
                        dict(time_uncertainty_ms="0.100000000001")):
            with self.subTest(options=options):
                self.assertEqual(capture(**options)["electrical_verdict"], "INCONCLUSIVE")
        self.assertEqual(capture(max_cutoff_ms="1.799999999999")["electrical_verdict"], "FAIL")

    def test_late_drive_or_restart_fails_even_with_missing_tail(self):
        late = TRACE.split("7,0.05")[0] + "7,0.55\n8,0.55\n"
        self.assertEqual(capture(late)["electrical_verdict"], "FAIL")
        restart = TRACE.split("8,0.05")[0] + "8,0.55\n"
        self.assertEqual(capture(restart, max_cutoff_ms="10")["electrical_verdict"], "FAIL")

    def test_active_before_loss_and_past_deadline_even_if_start_was_not_captured(self):
        trace = "time_ms,FAN1\n" + "".join(f"{tick},20\n" for tick in range(2, 9))
        report = capture(trace)
        self.assertEqual(report["electrical_verdict"], "FAIL")
        self.assertEqual(report["reason"], "active_after_deadline")

    def test_ambiguity_inside_an_edge_versus_a_steady_region(self):
        transition = TRACE.replace("7,0.05", "6.5,0.3\n7,0.05")
        self.assertEqual(capture(transition)["electrical_verdict"], "PASS")
        for old, new in (("4,0.55", "4,0.549999999999"), ("8,0.05", "8,0.050000000001")):
            with self.subTest(row=new):
                self.assertEqual(capture(TRACE.replace(old, new))["electrical_verdict"], "INCONCLUSIVE")

    def test_inadequate_coverage(self):
        for trace in (TRACE.replace("4,0.55\n", ""), TRACE.split("7,0.05")[0],
                      TRACE.replace("0,0.05\n1,0.05\n", ""), TRACE.replace("0.55", "0.05"),
                      TRACE.split("10,0.05")[0]):
            with self.subTest(trace=trace):
                self.assertEqual(capture(trace)["electrical_verdict"], "INCONCLUSIVE")

    def test_loss_must_follow_start_and_precede_cutoff(self):
        # Equality with the latest start or earliest cutoff cannot prove ordering.
        for loss in (("0.5", "1"), ("1.5", "2.5"), ("2.1", "3"), ("5", "5.9"), ("5.5", "6.5"), ("8", "9")):
            with self.subTest(loss=loss):
                result = capture(loss_ms=loss, max_cutoff_ms="10")
                self.assertEqual(result["electrical_verdict"], "INCONCLUSIVE")
                self.assertEqual(result["reason"], "loss_not_inside_active_interval")
        inside = capture(loss_ms=("2.100000000001", "5.899999999999"), max_cutoff_ms="10")
        self.assertEqual(inside["electrical_verdict"], "PASS")

    def test_reject_invalid_measurements_or_columns(self):
        for trace in ("", "time_ms,FAN1\n", TRACE.replace("time_ms", "time_s"), TRACE.replace("FAN1", "FAN2"),
                      TRACE.replace("4,0.55", "3,0.55"), TRACE.replace("4,0.55", "2,0.55"),
                      TRACE.replace("4,0.55", "4,0.55,0"), TRACE.replace("4,0.55", "4")):
            with self.subTest(trace=trace), self.assertRaises(ValueError):
                capture(trace)
        for value in ("nan", "Inf", "1e-1", "0.0000000000001", "100.01", "-1", ""):
            with self.subTest(value=value), self.assertRaises(ValueError):
                capture(TRACE.replace("4,0.55", f"4,{value}"))

    def test_reject_invalid_limits_and_port(self):
        for options in (dict(loss_ms=("4", "3")), dict(max_gap_ms="0"), dict(max_cutoff_ms="-1"),
                        dict(time_uncertainty_ms="NaN"), dict(time_uncertainty_ms="-1"), dict(min_off_ms="-1"),
                        dict(levels_pct=("1", "1", "0")), dict(levels_pct=("1", "0.5", "0")),
                        dict(levels_pct=("0", "50", "-1")), dict(levels_pct=("0", "101", "0"))):
            with self.subTest(options=options), self.assertRaises(ValueError):
                capture(**options)
        with self.assertRaises(ValueError):
            capture(TRACE.replace("FAN1", "OUT12_1"), fan="OUT12_1")


if __name__ == "__main__":
    unittest.main()
