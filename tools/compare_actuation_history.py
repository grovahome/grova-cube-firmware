"""Compare sensor readings around one observed output change in Founder live history."""

import argparse
import json
import math
import re
from pathlib import Path
from statistics import median

from record_soak import BOOT_SESSION_HEX, FOUNDER_OUTPUT_IDS, UINT32_MAX, parse_controller_json


CUBE_ID = re.compile(r"grova-core-[0-9A-Fa-f]{12}")
MAX_HISTORY_BYTES = 384 * 1024
SAMPLE_INTERVAL_MS = 30_000
MAX_SAMPLES = 120
MAX_SERIES = 64
MIN_COVERAGE = 0.75
MAX_SAMPLE_VALUE = 3.4028235e38


def read_history(path):
    with path.open("rb") as source:
        raw = source.read(MAX_HISTORY_BYTES + 1)
    if len(raw) > MAX_HISTORY_BYTES:
        raise ValueError("Live history exceeds the 384 KiB limit")
    return parse_controller_json(raw.decode("utf-8"))


def check_capture_identity(history, cube_id=None, boot=None):
    evidence = history.get("capture") if isinstance(history, dict) else None
    if isinstance(history, dict) and "capture" not in history and cube_id is None and boot is None:
        return None
    if (not isinstance(evidence, dict) or not isinstance(evidence.get("cube_id"), str) or
            not CUBE_ID.fullmatch(evidence["cube_id"]) or
            not isinstance(evidence.get("boot_session_id"), str) or
            not BOOT_SESSION_HEX.fullmatch(evidence["boot_session_id"])):
        raise ValueError("Expected controller and boot identity in live history")
    if cube_id is not None and evidence["cube_id"] != cube_id or boot is not None and evidence["boot_session_id"] != boot:
        raise ValueError("History capture identity differs from the selected controller or boot")
    return {key: evidence[key] for key in ("cube_id", "boot_session_id")}


def valid_sample_value(value):
    return value is None or (type(value) in (int, float) and -MAX_SAMPLE_VALUE <= value <= MAX_SAMPLE_VALUE)


def valid_sample_age(age, value):
    return age is None or (type(age) is int and 0 <= age < 10000 and value is not None)


def parse_history(history):
    if not isinstance(history, dict) or history.get("volatile") is not True or history.get("interval_s") != 30:
        raise ValueError("Expected a Founder live history snapshot")
    check_capture_identity(history)
    samples, series = history.get("samples"), history.get("series")
    if not isinstance(samples, list) or not 0 <= len(samples) <= MAX_SAMPLES:
        raise ValueError("Invalid live history samples")
    if not isinstance(series, list) or not 0 <= len(series) <= MAX_SERIES:
        raise ValueError("Invalid live history series")
    ticks = [row.get("uptime_ms") if isinstance(row, dict) else None for row in samples]
    if any(type(tick) is not int or not 0 <= tick <= UINT32_MAX for tick in ticks):
        raise ValueError("Invalid live history uptime")
    timeline = [0] if ticks else []
    for previous, current in zip(ticks, ticks[1:]):
        elapsed = (current - previous) & UINT32_MAX
        if not 0 < elapsed < 2**31:
            raise ValueError("Live history samples are out of order")
        timeline.append(timeline[-1] + elapsed)

    indexed = {}
    for row in series:
        if (not isinstance(row, dict) or
                not all(isinstance(row.get(field), str) and row[field] for field in ("source", "signal", "unit", "kind"))):
            raise ValueError("Invalid live history series identity")
        key = (row["source"], row["signal"])
        values = row.get("values")
        if (key in indexed or not isinstance(values, list) or len(values) != len(ticks) or
                not all(valid_sample_value(value) for value in values)):
            raise ValueError("Duplicate or malformed live history series")
        if "sample_age_ms" in row:
            ages = row["sample_age_ms"]
            if (row["kind"] != "sensor" or not isinstance(ages, list) or len(ages) != len(ticks) or
                    not all(valid_sample_age(age, value) for age, value in zip(ages, values))):
                raise ValueError("Invalid sensor measurement ages in live history")
        indexed[key] = row
    return ticks, timeline, indexed


def observed_epoch(sample):
    epoch = sample.get("epoch_s")
    if epoch is not None and (type(epoch) is not int or not 0 < epoch <= UINT32_MAX):
        raise ValueError("Invalid observed epoch in live history")
    return epoch


def selected_dated_series(history, selection):
    ticks, _, indexed = parse_history(history)
    keys = list(dict.fromkeys(tuple(key) for key in selection))
    if not keys or any(key not in indexed for key in keys):
        raise ValueError("Choose an existing source and signal from the snapshot")
    epochs = [observed_epoch(sample) for sample in history["samples"]]
    dated = [epoch for epoch in epochs if epoch is not None]
    if len(set(dated)) != len(dated):
        raise ValueError("Repeated observed timestamp would overwrite points")
    return ticks, epochs, [indexed[key] for key in keys]


def paired_ages(history, ticks, timeline, sensor, selected):
    identity = check_capture_identity(history)
    if identity is None:
        raise ValueError("Pairing requires identified live and selected sensor exports")
    check_capture_identity(selected, identity["cube_id"], identity["boot_session_id"])
    other_ticks, other_time, rows = parse_history(selected)
    row = rows.get((sensor["source"], sensor["signal"]))
    if (len(rows) != 1 or not row or row["kind"] != "sensor" or row["unit"] != sensor["unit"] or
            "sample_age_ms" not in row):
        raise ValueError("Expected the selected sensor export with matching unit and measurement ages")
    if not timeline or not other_time or max(timeline[-1], other_time[-1]) >= 2**31:
        raise ValueError("Empty or ambiguous paired history")
    other_indices = {tick: i for i, tick in enumerate(other_ticks)}
    shared = [(i, other_indices[tick]) for i, tick in enumerate(ticks) if tick in other_indices]
    if not shared:
        raise ValueError("No shared captures in the paired history")
    start, other_start = shared[0]
    count = min(len(ticks) - start, len(other_ticks) - other_start)
    if (min(start, other_start) != 0 or ticks[start:start+count] != other_ticks[other_start:other_start+count]):
        raise ValueError("Paired histories disagree on the sequence of shared captures")
    ages = [None] * len(ticks)
    for i, j in shared:
        if (sensor["values"][i] != row["values"][j] or
                observed_epoch(history["samples"][i]) != observed_epoch(selected["samples"][j]) or
                ("sample_age_ms" in sensor and sensor["sample_age_ms"][i] != row["sample_age_ms"][j])):
            raise ValueError("Paired histories disagree on a shared reading")
        ages[i] = row["sample_age_ms"][j]
    return ages


def compare_history(history, output, source, quantity, window_minutes=5, minimum_change=10, *, sensor_history=None):
    if (output not in FOUNDER_OUTPUT_IDS or type(window_minutes) is not int or not 2 <= window_minutes <= 15 or
            type(minimum_change) is not int or not 0 < minimum_change <= 100):
        raise ValueError("Choose a Founder output, a 2–15-minute window and a positive change of at most 100 points")
    ticks, timeline, series = parse_history(history)
    duty = {
        port: row["values"] for port in sorted(FOUNDER_OUTPUT_IDS)
        if (row := series.get((port, "actuation.percent"))) is not None and (row["kind"], row["unit"]) == ("output", "%")
    }
    measurement = series.get((source, quantity))
    if measurement is None or measurement["kind"] != "sensor" or output not in duty:
        raise ValueError("The snapshot must retain the selected sensor and a percentage series for the selected output")
    if any(value is not None and not 0 <= value <= 100 for values in duty.values() for value in values):
        raise ValueError("Invalid output percentage in the live history")
    ages = (measurement.get("sample_age_ms") if sensor_history is None else
            paired_ages(history, ticks, timeline, measurement, sensor_history))

    report = {
        "output": output, "sensor_source": source, "quantity": quantity, "unit": measurement["unit"],
        "window_minutes": window_minutes, "minimum_change_pp": minimum_change,
    }
    selected = duty[output]
    transitions = [
        index for index in range(1, len(selected))
        if selected[index - 1] is not None and selected[index] is not None and
        abs(selected[index] - selected[index - 1]) >= minimum_change and
        timeline[index] - timeline[index - 1] <= 2 * SAMPLE_INTERVAL_MS
    ]
    if not transitions:
        return {**report, "status": "no_observed_transition"}
    index = transitions[-1]
    center = timeline[index]
    span = window_minutes * 60_000
    low, high = center - span, center + span
    report["transition"] = {
        "previous_uptime_ms": ticks[index - 1], "changed_uptime_ms": ticks[index],
        "previous_percent": selected[index - 1], "changed_percent": selected[index],
    }
    if timeline[0] > low or timeline[-1] < high:
        return {**report, "status": "window_not_retained"}

    before = [i for i, stamp in enumerate(timeline) if low <= stamp < center]
    after = [i for i, stamp in enumerate(timeline) if center <= stamp < high]
    window = [i for i, stamp in enumerate(timeline) if low <= stamp <= high]
    stamps = [low, *(timeline[i] for i in window), high]
    if not before or not after or any(right - left > 2 * SAMPLE_INTERVAL_MS for left, right in zip(stamps, stamps[1:])):
        return {**report, "status": "capture_gap"}
    if any(timeline[right] - timeline[left] < SAMPLE_INTERVAL_MS for left, right in zip(window, window[1:])):
        return {**report, "status": "captures_too_close"}

    incomplete = {port for port, values in duty.items() if any(values[i] is None for i in window)}
    missing = sorted((FOUNDER_OUTPUT_IDS - duty.keys()) | incomplete)
    if missing:
        return {**report, "status": "output_coverage", "outputs_without_complete_evidence": missing}
    if (any(selected[i] != selected[index - 1] for i in before) or
            any(selected[i] != selected[index] for i in window if i >= index)):
        return {**report, "status": "additional_selected_output_changes"}
    concurrent = [port for port, values in duty.items() if port != output and
                  any(values[i] != values[window[0]] for i in window)]
    if concurrent:
        return {**report, "status": "concurrent_output_changes", "concurrent_outputs": concurrent}

    measured = measurement["values"]
    def window_values(indices, start):
        # A cached reading can predate the sampled output state at a window edge.
        return [measured[i] for i in indices if measured[i] is not None and
                (ages is None or (ages[i] is not None and timeline[i] - ages[i] >= start))]

    previous_values = window_values(before, low)
    following_values = window_values(after, center)
    report["sensor_timing"] = "measurement_age" if ages is not None else "capture_only"
    required = math.ceil(span / SAMPLE_INTERVAL_MS * MIN_COVERAGE)
    report.update(before_samples=len(previous_values), after_samples=len(following_values), required_samples_per_window=required)
    if min(len(previous_values), len(following_values)) < required:
        return {**report, "status": "insufficient_sensor_samples"}
    previous_median, following_median = median(previous_values), median(following_values)
    return {**report, "status": "observed", "before_median": previous_median, "after_median": following_median,
            "observed_difference": following_median - previous_median}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("history", type=Path, help="Saved GET /api/v1/history JSON from the controller")
    parser.add_argument("--output", required=True, choices=sorted(FOUNDER_OUTPUT_IDS))
    parser.add_argument("--sensor-source", required=True)
    parser.add_argument("--sensor-history", type=Path, help="Identified single-sensor export with measurement ages")
    parser.add_argument("--quantity", required=True)
    parser.add_argument("--window-minutes", type=int, default=5)
    parser.add_argument("--minimum-change-pp", type=int, default=10)
    args = parser.parse_args()
    try:
        report = compare_history(read_history(args.history), args.output, args.sensor_source,
                                 args.quantity, args.window_minutes, args.minimum_change_pp,
                                 sensor_history=read_history(args.sensor_history) if args.sensor_history else None)
    except (OSError, ValueError, OverflowError, RecursionError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2, allow_nan=False))
    return int(report["status"] != "observed")


if __name__ == "__main__":
    raise SystemExit(main())
