"""Estimate variable-load usage from a calibrated curve and sampled Founder output history."""

import argparse
from bisect import bisect_left
import json
from pathlib import Path

from compare_actuation_history import SAMPLE_INTERVAL_MS, check_capture_identity, parse_history, read_history
from record_soak import FOUNDER_ANALOG_OUTPUT_IDS, parse_controller_json


VARIABLE_PORTS = sorted({"FAN1", "FAN2", *FOUNDER_ANALOG_OUTPUT_IDS})


def read_curve(path):
    with path.open("rb") as stream:
        raw = stream.read(8193)
    if len(raw) > 8192:
        raise ValueError("Calibration curve exceeds 8 KiB")
    return parse_controller_json(raw.decode("utf-8"))


def checked_curve(curve):
    if (not isinstance(curve, dict) or set(curve) - {"port", "rate_unit", "points", "cube_id"} or
            not {"port", "rate_unit", "points"}.issubset(curve) or
            curve["port"] not in VARIABLE_PORTS or curve["rate_unit"] not in ("W", "mL/s")):
        raise ValueError("Choose one variable output and a calibrated W or mL/s curve")
    points = curve["points"]
    if not isinstance(points, list) or not 2 <= len(points) <= 101:
        raise ValueError("Expected 2–101 calibration points")
    duties, rates = [], []
    for point in points:
        if not isinstance(point, list) or len(point) != 2:
            raise ValueError("Expected [command_percent, measured_rate] pairs")
        duty, rate = point
        if (type(duty) not in (int, float) or not 0 <= duty <= 100 or duties and duty <= duties[-1] or
                type(rate) not in (int, float) or not 0 <= rate <= 3.4028235e38):
            raise ValueError("Expected increasing percentages and finite nonnegative rates")
        duties.append(duty)
        rates.append(rate)
    return duties, rates


def rate_at(percent, duties, rates):
    high = bisect_left(duties, percent)
    if duties[high] == percent:
        return rates[high]
    fraction = (percent - duties[high - 1]) / (duties[high] - duties[high - 1])
    return rates[high - 1] + fraction * (rates[high] - rates[high - 1])


def average_rate(first, last, duties, rates):
    lower, upper = sorted((first, last))
    if lower == upper:
        return rate_at(lower, duties, rates)
    previous_duty, previous_rate = lower, rate_at(lower, duties, rates)
    area = 0.0
    for duty, rate in zip(duties, rates):
        if lower < duty < upper:
            area += (duty - previous_duty) * (rate + previous_rate) / 2
            previous_duty, previous_rate = duty, rate
    area += (upper - previous_duty) * (rate_at(upper, duties, rates) + previous_rate) / 2
    return area / (upper - lower)


def estimate(history, curve):
    duties, rates = checked_curve(curve)
    if "cube_id" in curve:
        if not isinstance(curve["cube_id"], str):
            raise ValueError("Expected a controller ID in the calibration curve")
        check_capture_identity(history, curve["cube_id"])
    _, timeline, series = parse_history(history)
    row = series.get((curve["port"], "actuation.percent"))
    if not row or row["unit"] != "%" or row["kind"] != "output":
        raise ValueError("Expected the curve's exact output command series in percent")
    spans = {"covered": 0, "capture_gap": 0, "missing_command": 0, "outside_curve": 0}
    integral = 0.0
    for i in range(1, len(timeline)):
        duration = timeline[i] - timeline[i - 1]
        first, last = row["values"][i - 1:i + 1]
        if duration > SAMPLE_INTERVAL_MS * 1.5:
            spans["capture_gap"] += duration
        elif first is None or last is None:
            spans["missing_command"] += duration
        elif min(first, last) < duties[0] or max(first, last) > duties[-1]:
            spans["outside_curve"] += duration
        else:
            spans["covered"] += duration
            integral += average_rate(first, last, duties, rates) * duration / 1000
    energy = curve["rate_unit"] == "W"
    amount = integral / 3600 if energy else integral
    return {"port": curve["port"], "method": "linear_command_between_samples_and_piecewise_linear_calibration",
            "span_ms": spans, "calibrated_range_pct": [duties[0], duties[-1]],
            ("estimated_energy_wh" if energy else "estimated_volume_ml"): amount if spans["covered"] else None}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("snapshot", type=Path)
    parser.add_argument("curve", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(estimate(read_history(args.snapshot), read_curve(args.curve)), indent=2, allow_nan=False))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

