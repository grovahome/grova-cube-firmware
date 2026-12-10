"""Build an installation-specific rate curve from fixed-command meter observations."""

import argparse
import json
from pathlib import Path

from compare_actuation_history import SAMPLE_INTERVAL_MS, parse_history, read_history
from estimate_variable_usage import VARIABLE_PORTS, checked_curve, estimate, meter_delta, read_document


def add_meter_interval(intervals, meter):
    # Use half-open intervals on the 32-bit uptime clock, including rollover.
    start, end = meter["start_uptime_ms"], meter["end_uptime_ms"]
    spans = [(start, end)] if end > start else [(start, 2**32), (0, end)]
    previous = intervals.setdefault(meter["boot_session_id"], [])
    if any(max(a, c) < min(b, d) for a, b in spans for c, d in previous):
        raise ValueError("Overlapping meter windows for the same boot")
    previous.extend(spans)


def calibrate(windows, port, unit, *, holdout=None):
    if port not in VARIABLE_PORTS or unit not in ("Wh", "mL"):
        raise ValueError("Choose a variable output and a Wh or mL meter")
    cube = None
    totals = {}
    intervals = {}
    factor = 3_600_000 if unit == "Wh" else 1000
    for history, meter in windows:
        ticks, timeline, series = parse_history(history)
        measured = meter_delta(history, meter, port, unit, ticks)
        if cube is not None and meter["cube_id"] != cube:
            raise ValueError("Use observations from one Core and installed load")
        cube = meter["cube_id"]
        row = series.get((port, "actuation.percent"))
        if not row or row["kind"] != "output" or row["unit"] != "%":
            raise ValueError("Missing the selected output command series")
        duty = row["values"][0]
        if duty is None or not 0 <= duty <= 100 or any(value != duty for value in row["values"]):
            raise ValueError("Each calibration window needs a single known command percentage")
        if any(b - a > SAMPLE_INTERVAL_MS * 1.5 for a, b in zip(timeline, timeline[1:])):
            raise ValueError("A calibration window contains a capture gap")
        add_meter_interval(intervals, meter)
        duration = timeline[-1]
        rate = measured * factor / duration
        group = totals.setdefault(duty, {"windows": 0, "measured_amount": 0, "duration_ms": 0,
                                         "min_window_rate": rate, "max_window_rate": rate})
        group["windows"] += 1
        group["measured_amount"] += measured
        group["duration_ms"] += duration
        group["min_window_rate"] = min(group["min_window_rate"], rate)
        group["max_window_rate"] = max(group["max_window_rate"], rate)

    points = [[duty, group["measured_amount"] * factor / group["duration_ms"]] for duty, group in sorted(totals.items())]
    curve = {"cube_id": cube, "port": port, "rate_unit": "W" if unit == "Wh" else "mL/s", "points": points}
    checked_curve(curve)
    if holdout is not None:
        history, meter = holdout
        if not isinstance(meter, dict):
            raise ValueError("Expected a holdout meter reading pair")
        comparison = estimate(history, curve, meter)
        if not comparison["meter_comparison"]["coverage_complete"]:
            raise ValueError("Holdout requires complete command coverage within the calibrated range")
        add_meter_interval(intervals, meter)
        calibration = {"meter_unit": unit, "rate_unit": curve["rate_unit"],
                       "commands": [{"command_percent": duty, **group} for duty, group in sorted(totals.items())]}
        comparison.update(boot_session_id=meter["boot_session_id"], start_uptime_ms=meter["start_uptime_ms"],
                          end_uptime_ms=meter["end_uptime_ms"])
        return {"curve": curve, "calibration": calibration, "holdout": comparison}
    return curve


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", choices=VARIABLE_PORTS, required=True)
    parser.add_argument("--unit", choices=("Wh", "mL"), required=True)
    parser.add_argument("--window", action="append", nargs=2, type=Path, metavar=("HISTORY", "METER"), required=True)
    parser.add_argument("--holdout", nargs=2, type=Path, metavar=("HISTORY", "METER"),
                        help="Report the fitted curve and its comparison with a separate measured window")
    args = parser.parse_args()
    try:
        windows = ((read_history(history), read_document(meter, "Meter record")) for history, meter in args.window)
        holdout = None
        if args.holdout:
            history, meter = args.holdout
            holdout = read_history(history), read_document(meter, "Meter record")
        print(json.dumps(calibrate(windows, args.port, args.unit, holdout=holdout), indent=2, allow_nan=False))
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
