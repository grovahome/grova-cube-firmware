"""Compare a saved Founder five-minute estimate with the subsequent sensor measurement."""

import argparse
import json
from pathlib import Path
from statistics import fmean

from compare_actuation_history import MAX_SAMPLE_VALUE, check_capture_identity, parse_history, read_history


HORIZON_MS = 300_000
TOLERANCE_MS = 5_000


def evaluate(summary, original, later, *, require_summary_identity=False):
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
    original_ticks, original_timeline, original_series = parse_history(original)
    ticks, timeline, later_series = parse_history(later)
    tick = summary.get("latest_uptime_ms")
    if type(tick) is not int or not original_ticks or tick != original_ticks[-1] or tick not in ticks:
        raise ValueError("The two histories must contain the forecast origin as the original snapshot's last tick")
    origin = ticks.index(tick)
    if ticks.count(tick) != 1:
        raise ValueError("Ambiguous forecast origin across uptime rollovers")
    for series in (original_series, later_series):
        row = series.get(key)
        if not row or row["kind"] != "sensor" or row["unit"] != "C" or "sample_age_ms" not in row:
            raise ValueError("Expected the same physical Celsius series with measurement ages")
    first, second = original_series[key], later_series[key]
    baseline = first["values"][-1]
    if (baseline is None or first["sample_age_ms"][-1] is None or baseline != second["values"][origin] or
            first["sample_age_ms"][-1] != second["sample_age_ms"][origin]):
        raise ValueError("Forecast origin differs or lacks a physical reading")
    original_points = {t - original_timeline[-1]: (value, age) for t, value, age in
                       zip(original_timeline, first["values"], first["sample_age_ms"])}
    matching_points = 0
    for index in range(origin + 1):
        offset = timeline[index] - timeline[origin]
        if offset in original_points:
            if original_points[offset] != (second["values"][index], second["sample_age_ms"][index]):
                raise ValueError("Overlapping forecast history differs in value or measurement age")
            matching_points += 1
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
            matches.append((abs(offset), index, offset))
    if not matches:
        raise ValueError("No measured temperature within five seconds of the forecast horizon")
    _, index, offset = min(matches)
    measured = second["values"][index]
    return {**identity, "source": key[0], "signal": key[1], "origin_uptime_ms": tick,
            "matching_history_captures": matching_points, "horizon_s": HORIZON_MS // 1000, "measurement_offset_ms": offset,
            "measured_capture_uptime_ms": ticks[index], "sample_age_ms": second["sample_age_ms"][index],
            "predicted_c": predicted, "measured_c": measured, "prediction_minus_measured_c": predicted - measured,
            "origin_c": baseline, "persistence_minus_measured_c": baseline - measured}


def compare_windows(results):
    first = results[0]
    intervals = {}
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
    parser.add_argument("--also", nargs=3, action="append", type=Path, metavar=("SUMMARY", "ORIGINAL", "LATER"),
                        help="Compare an additional nonoverlapping forecast window for the same controller and source")
    args = parser.parse_args()
    try:
        files = [(args.summary, args.original, args.later), *(args.also or [])]
        results = [evaluate(*(read_history(path) for path in window), require_summary_identity=args.require_summary_identity)
                   for window in files]
        result = compare_windows(results) if args.also else results[0]
    except (ValueError, OSError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, allow_nan=False))
