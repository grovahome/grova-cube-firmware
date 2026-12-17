"""Estimate variable-load usage from a calibrated curve and sampled Founder output history."""

import argparse
from bisect import bisect_left
from decimal import Decimal, InvalidOperation
from fractions import Fraction
import hashlib
import json
import math
from pathlib import Path

from compare_actuation_history import SAMPLE_INTERVAL_MS, check_capture_identity, parse_history, read_history
from record_soak import FOUNDER_ANALOG_OUTPUT_IDS, parse_controller_json


VARIABLE_PORTS = sorted({"FAN1", "FAN2", *FOUNDER_ANALOG_OUTPUT_IDS})


def command_history(history, port):
    ticks, timeline, series = parse_history(history)
    row = series.get((port, "actuation.percent"))
    if not row or row["unit"] != "%" or row["kind"] != "output":
        raise ValueError("Expected the selected output command series in percent")
    if any(b - a < SAMPLE_INTERVAL_MS for a, b in zip(timeline, timeline[1:])):
        raise ValueError("Output history contains captures less than 30 seconds apart")
    return ticks, timeline, row["values"]


def read_document(path, label):
    with path.open("rb") as stream:
        raw = stream.read(8193)
    if len(raw) > 8192:
        raise ValueError(f"{label} exceeds 8 KiB")
    text = raw.decode("utf-8")
    document = parse_controller_json(text)
    if isinstance(document, dict) and {"start_reading", "end_reading"} <= document.keys():
        # The shared parser checks duplicates and finite numbers. Refuse a
        # meter pair if parsing rounded away any supplied decimal places.
        try:
            exact = json.loads(text, parse_float=Decimal)
            for key in ("start_reading", "end_reading"):
                if isinstance(exact[key], Decimal) and exact[key] != Decimal(str(document[key])):
                    raise ValueError("Cumulative meter reading loses precision in JSON conversion")
        except InvalidOperation as error:
            raise ValueError("Invalid decimal meter reading") from error
    return document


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


def meter_delta(history, meter, port, unit, ticks):
    fields = {"cube_id", "boot_session_id", "port", "unit", "start_uptime_ms", "end_uptime_ms",
              "start_reading", "end_reading"}
    if not isinstance(meter, dict) or set(meter) != fields:
        raise ValueError("Expected a meter reading pair with board, boot, port, unit and capture endpoints")
    identity = check_capture_identity(history)
    if not identity or any(meter[key] != value for key, value in identity.items()):
        raise ValueError("Meter board or boot differs from the history capture")
    if meter["port"] != port or meter["unit"] != unit:
        raise ValueError("Meter port or unit differs from the estimate")
    endpoints = (meter["start_uptime_ms"], meter["end_uptime_ms"])
    if len(ticks) < 2 or any(type(t) is not int for t in endpoints) or endpoints != (ticks[0], ticks[-1]):
        raise ValueError("Meter endpoints must match the first and last history capture")
    start, end = meter["start_reading"], meter["end_reading"]
    if any(type(x) not in (int, float) or not 0 <= x <= 3.4028235e38 for x in (start, end)):
        raise ValueError("Expected finite nondecreasing cumulative meter readings")
    # Subtract in the meter's decimal units before conversion to float.
    delta = Fraction(str(end)) - Fraction(str(start))
    if delta < 0:
        raise ValueError("Expected finite nondecreasing cumulative meter readings")
    return float(delta) if isinstance(start, float) or isinstance(end, float) else int(delta)


def compare_meter(history, meter, port, unit, ticks, spans, amount):
    measured = meter_delta(history, meter, port, unit, ticks)
    complete = spans["covered"] > 0 and spans["covered"] == sum(spans.values())
    return {"unit": unit, "measured": measured, "coverage_complete": complete,
            "estimated_minus_measured": amount - measured if complete else None}


def review_meter(comparison, meter, curve, ticks, commands, amount, tolerance, acknowledged):
    review = {key: meter[key] for key in ("cube_id", "boot_session_id", "port", "start_uptime_ms", "end_uptime_ms", "unit")}
    review["absolute_tolerance"] = tolerance
    difference = comparison["estimated_minus_measured"]
    if difference is None:
        review["status"] = "incomplete_coverage"
    else:
        # Rounding at a tolerance boundary depends on the interval, never
        # on the lifetime value displayed by a cumulative meter.
        rounding = sum(math.ulp(x) for x in (comparison["measured"], amount, tolerance, difference)
                       if isinstance(x, float))
        if abs(difference) <= tolerance + rounding:
            review["status"] = "within_tolerance"
        else:
            evidence = ["meter-review-v1", meter, curve, ticks, commands, amount, tolerance]
            encoded = json.dumps(evidence, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()
            review["id"] = hashlib.sha256(encoded).hexdigest()
            review["status"] = "acknowledged" if acknowledged == review["id"] else "review_requested"
            review["suggestion"] = "Check the meter interval, installed load and calibration curve."
    if acknowledged is not None and review.get("id") != acknowledged:
        raise ValueError("Acknowledgement does not match an active suggestion for this evidence")
    return review


def estimate(history, curve, meter=None, *, review_tolerance=None, acknowledge=None):
    if acknowledge is not None and review_tolerance is None:
        raise ValueError("Acknowledgement requires a meter review tolerance")
    if review_tolerance is not None and (meter is None or type(review_tolerance) not in (float, int)
                                          or not math.isfinite(review_tolerance) or review_tolerance < 0):
        raise ValueError("A meter review requires a meter record and a finite nonnegative absolute tolerance")
    duties, rates = checked_curve(curve)
    if "cube_id" in curve:
        if not isinstance(curve["cube_id"], str):
            raise ValueError("Expected a controller ID in the calibration curve")
        check_capture_identity(history, curve["cube_id"])
    ticks, timeline, commands = command_history(history, curve["port"])
    spans = {"covered": 0, "capture_gap": 0, "missing_command": 0, "outside_curve": 0}
    integral = 0.0
    for i in range(1, len(timeline)):
        duration = timeline[i] - timeline[i - 1]
        first, last = commands[i - 1:i + 1]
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
    report = {"port": curve["port"], "method": "linear_command_between_samples_and_piecewise_linear_calibration",
            "span_ms": spans, "calibrated_range_pct": [duties[0], duties[-1]],
            ("estimated_energy_wh" if energy else "estimated_volume_ml"): amount if spans["covered"] else None}
    if meter is not None:
        report["meter_comparison"] = compare_meter(history, meter, curve["port"], "Wh" if energy else "mL",
                                                   ticks, spans, amount)
        if review_tolerance is not None:
            report["meter_review"] = review_meter(report["meter_comparison"], meter, curve, ticks, commands,
                                                  amount, review_tolerance, acknowledge)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("snapshot", type=Path)
    parser.add_argument("curve", type=Path)
    parser.add_argument("--meter", type=Path, help="Cumulative meter readings at the two history endpoints")
    parser.add_argument("--review-tolerance", type=float, help="Request a review above this absolute difference in Wh or mL")
    parser.add_argument("--acknowledge", metavar="ID", help="Mark this exact meter finding as reviewed in the output")
    args = parser.parse_args()
    try:
        meter = read_document(args.meter, "Meter record") if args.meter else None
        if args.meter and not isinstance(meter, dict):
            raise ValueError("Expected a meter record object")
        report = estimate(read_history(args.snapshot), read_document(args.curve, "Calibration curve"), meter,
                          review_tolerance=args.review_tolerance, acknowledge=args.acknowledge)
        print(json.dumps(report, indent=2, allow_nan=False))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

