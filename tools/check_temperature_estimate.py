"""Compare a saved Founder five-minute estimate with the subsequent sensor measurement."""

import argparse
import json
from math import fsum
from pathlib import Path
from statistics import fmean, median, pstdev

from compare_actuation_history import (MAX_SAMPLE_VALUE, SAMPLE_INTERVAL_MS, check_capture_identity,
                                       observed_epoch, parse_history, read_history)


HORIZON_MS = 300_000
TOLERANCE_MS = 5_000
SAMPLE_ROUNDING_C = 0.0005  # HistoryResponse::sample writes three decimal places.


def replay_fit(summary, times, readings, predicted):
    """Check a five-minute least-squares fit against rounded exported samples."""
    x = [(stamp - times[-1]) / 60000 for stamp in times]
    center = fmean(x)
    variance = fsum((t - center) ** 2 for t in x)
    slope = [(t - center) / variance for t in x]

    def weights(t):
        return [1 / len(x) + (t - center) * w for w in slope]

    def linear(coefficients):
        # Bound the effect of each unknown rounding error on this quantity.
        value = fsum(w * y for w, y in zip(coefficients, readings))
        tolerance = SAMPLE_ROUNDING_C * fsum(map(abs, coefficients)) + 1e-6
        return value, tolerance

    minutes = HORIZON_MS / 60000
    trend, trend_error = linear(slope)
    if abs(trend) * minutes > 1.5 + trend_error * minutes:
        raise ValueError("Forecast exceeds the firmware extrapolation limit")
    for i, t in enumerate(x):
        residual = weights(t)
        residual[i] -= 1
        value, error = linear(residual)
        if abs(value) > .25 + error:
            raise ValueError("Forecast exceeds the firmware fit residual limit")
    projection, tolerance = linear(weights(minutes))
    if abs(predicted - projection) > tolerance:
        raise ValueError("Reported estimate disagrees with the captured temperature fit")
    span_s = (times[-1] - times[0]) / 1000
    change = readings[-1] - readings[0]
    # Locations and population deviation move by at most the sample
    # rounding bound. The endpoint difference includes two such errors.
    single = SAMPLE_ROUNDING_C + 1e-6
    endpoints = 2 * SAMPLE_ROUNDING_C + 1e-6
    for field, expected, error in (("trend_per_minute", trend, trend_error),
                                   ("change_span_s", span_s, 1e-6),
                                   ("minimum", min(readings), single),
                                   ("maximum", max(readings), single),
                                   ("mean", fmean(readings), single),
                                   ("median", median(readings), single),
                                   ("standard_deviation", pstdev(readings), single),
                                   ("change", change, endpoints),
                                   ("rate_per_minute", change * 60 / span_s, endpoints * 60 / span_s)):
        if field in summary and (type(summary[field]) not in (int, float) or
                                 (field == "standard_deviation" and summary[field] < 0) or
                                 not abs(summary[field] - expected) <= error):
            raise ValueError(f"Forecast summary disagrees with the original fit at {field}")
    return projection


def evaluate(summary, original, later, *, require_summary_identity=False, require_fit=False):
    identity = check_capture_identity(original)
    if identity is None:
        raise ValueError("Original history needs controller and boot identity")
    check_capture_identity(later, identity["cube_id"], identity["boot_session_id"])
    if (not isinstance(summary, dict) or summary.get("current") is not True or
            summary.get("signal") != "climate.temperature_c" or summary.get("unit") != "C" or
            summary.get("window_min") != 5 or not isinstance(summary.get("source"), str)):
        raise ValueError("Expected a current five-minute air temperature summary")
    if require_summary_identity or "capture" in summary:
        check_capture_identity(summary, identity["cube_id"], identity["boot_session_id"])
    estimate = summary.get("temperature_estimate")
    if not isinstance(estimate, dict) or estimate.get("ahead_s") != 300:
        raise ValueError("Expected a five-minute estimate")
    predicted = estimate.get("value")
    if type(predicted) not in (float, int) or not -MAX_SAMPLE_VALUE <= predicted <= MAX_SAMPLE_VALUE:
        raise ValueError("No finite estimate available")
    key = (summary["source"], summary["signal"])
    original_ticks, original_time, original_series = parse_history(original)
    ticks, timeline, later_series = parse_history(later)
    tick = summary.get("latest_uptime_ms")
    if type(tick) is not int or not original_ticks or tick != original_ticks[-1] or tick not in ticks:
        raise ValueError("The two histories must contain the forecast origin as the original snapshot's last tick")
    origin = ticks.index(tick)
    if original_ticks.count(tick) != 1 or ticks.count(tick) != 1:
        raise ValueError("Ambiguous forecast origin across uptime rollovers")
    for series in (original_series, later_series):
        row = series.get(key)
        if not row or row["kind"] != "sensor" or row["unit"] != "C" or "sample_age_ms" not in row:
            raise ValueError("Expected the same physical Celsius series with measurement ages")
    first, second = original_series[key], later_series[key]
    fit_samples = replayed = None
    if require_fit or any(field in summary for field in ("samples_valid", "samples_expected", "complete_window")):
        fit = [i for i, stamp in enumerate(original_time) if original_time[-1] - stamp < HORIZON_MS]
        expected = HORIZON_MS // SAMPLE_INTERVAL_MS
        if (summary.get("complete_window") is not True or original_time[-1] < HORIZON_MS - SAMPLE_INTERVAL_MS
                or type(summary.get("samples_expected")) is not int or summary["samples_expected"] != expected
                or type(summary.get("samples_valid")) is not int or summary["samples_valid"] != len(fit)
                or len(fit) < expected or any(first["values"][i] is None for i in fit)
                or any(not SAMPLE_INTERVAL_MS <= original_time[b] - original_time[a] <= 3 * SAMPLE_INTERVAL_MS // 2
                       for a, b in zip(fit, fit[1:]))):
            raise ValueError("Forecast window coverage disagrees with the original temperature history")
        fit_samples = len(fit)
        replayed = replay_fit(summary, [original_time[i] for i in fit], [first["values"][i] for i in fit], predicted)
    baseline = first["values"][-1]
    if (baseline is None or first["sample_age_ms"][-1] is None or baseline != second["values"][origin] or
            first["sample_age_ms"][-1] != second["sample_age_ms"][origin]):
        raise ValueError("Forecast origin differs or lacks a physical reading")
    matching_points = min(len(original_ticks), origin + 1)
    overlap = slice(origin + 1 - matching_points, origin + 1)
    if original_ticks[-matching_points:] != ticks[overlap]:
        raise ValueError("Overlapping forecast history differs in capture sequence")
    if any(observed_epoch(before) != observed_epoch(after) for before, after in
           zip(original["samples"][-matching_points:], later["samples"][overlap])):
        raise ValueError("Overlapping forecast history differs in recorded wall time")
    if any(first[field][-matching_points:] != second[field][overlap] for field in ("values", "sample_age_ms")):
        raise ValueError("Overlapping forecast history differs in value or measurement age")
    target = timeline[origin] + HORIZON_MS
    if timeline[-1] < target:
        raise ValueError("The later capture has not reached the forecast horizon")
    matches = []
    for index in range(origin + 1, len(ticks)):
        age = second["sample_age_ms"][index]
        if age is None:
            continue
        offset = timeline[index] - age - target
        if abs(offset) <= TOLERANCE_MS:
            matches.append((index, offset))
    if not matches:
        raise ValueError("No measured temperature within five seconds of the forecast horizon")
    if len(matches) != 1:
        raise ValueError("Ambiguous forecast measurement at the five-minute horizon")
    index, offset = matches[0]
    measured = second["values"][index]
    return {**identity, "source": key[0], "signal": key[1], "origin_uptime_ms": tick,
            "origin_sample_age_ms": first["sample_age_ms"][-1],
            "origin_epoch_s": observed_epoch(original["samples"][-1]),
            "measured_capture_epoch_s": observed_epoch(later["samples"][index]),
            "matching_history_captures": matching_points, "verified_fit_samples": fit_samples,
            "replayed_estimate_c": replayed,
            "horizon_s": HORIZON_MS // 1000, "measurement_offset_ms": offset,
            "measured_capture_uptime_ms": ticks[index], "sample_age_ms": second["sample_age_ms"][index],
            "predicted_c": predicted, "measured_c": measured, "prediction_minus_measured_c": predicted - measured,
            "origin_c": baseline, "persistence_minus_measured_c": baseline - measured}


def compare_windows(results):
    first = results[0]
    intervals = {}
    captures = {}
    for row in results:
        if (row["cube_id"], row["source"]) != (first["cube_id"], first["source"]):
            raise ValueError("Compare forecasts from the same controller and temperature source")
        start = row["origin_uptime_ms"]
        duration = HORIZON_MS + max(0, row["measurement_offset_ms"])
        stop = start + duration
        spans = [(start, min(stop, 2**32))]
        if stop > 2**32:
            spans.append((0, stop - 2**32))
        previous = intervals.setdefault(row["boot_session_id"], [])
        if any(a < d and c < b for a, b in spans for c, d in previous):
            raise ValueError("Forecast windows overlap in the same boot")
        previous.extend(spans)
        # Adjacent windows may touch at one stored capture. Measurement
        # time alone cannot identify it because ages vary between captures.
        for tick, value, age, epoch in (
                (start, row["origin_c"], row["origin_sample_age_ms"], row["origin_epoch_s"]),
                (row["measured_capture_uptime_ms"], row["measured_c"], row["sample_age_ms"],
                 row["measured_capture_epoch_s"])):
            key = row["boot_session_id"], tick
            reading = value, age, epoch
            if captures.setdefault(key, reading) != reading:
                raise ValueError("Forecast windows disagree about a shared capture")
    metrics = {}
    for method, key in (("forecast", "prediction_minus_measured_c"), ("persistence", "persistence_minus_measured_c")):
        errors = [row[key] for row in results]
        metrics[method] = {"bias_c": fmean(errors), "mean_absolute_error_c": fmean(abs(e) for e in errors)}
    return {"cube_id": first["cube_id"], "source": first["source"], "windows": len(results),
            **metrics, "comparisons": results}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("summary", "original", "later"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--require-summary-identity", action="store_true",
                        help="Require a summary captured with identity=1 on Founder .319 or newer")
    parser.add_argument("--require-fit", action="store_true",
                        help="Require reported coverage and verify the fit for every forecast")
    parser.add_argument("--also", nargs=3, action="append", type=Path, metavar=("SUMMARY", "ORIGINAL", "LATER"),
                        help="Compare an additional nonoverlapping forecast window for the same controller and source")
    args = parser.parse_args()
    try:
        files = [(args.summary, args.original, args.later), *(args.also or [])]
        results = [evaluate(*(read_history(path) for path in window), require_summary_identity=args.require_summary_identity,
                            require_fit=args.require_fit)
                   for window in files]
        result = compare_windows(results) if args.also else results[0]
    except (ValueError, OSError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, allow_nan=False))
