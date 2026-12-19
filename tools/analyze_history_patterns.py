"""Identify possible watering or enclosure opening in a saved Founder live history."""

import argparse
from contextlib import closing
import json
import math
from pathlib import Path
import sqlite3

from compare_actuation_history import SAMPLE_INTERVAL_MS, check_capture_identity, paired_ages, parse_history, read_history
from estimate_digital_usage import DIGITAL
from cycle_journal import connect as connect_journal
from record_soak import FOUNDER_OUTPUT_IDS, UINT32_MAX


def consecutive(timeline, start, end):
    return all(SAMPLE_INTERVAL_MS * 0.9 <= timeline[i] - timeline[i - 1] <= SAMPLE_INTERVAL_MS * 1.5
               for i in range(start + 1, end + 1))


def observed_time(history, timeline, start, end):
    """Require one offset from monotonic uptime that explains every whole-second timestamp."""
    epochs = [s.get("epoch_s") for s in history["samples"][start:end + 1]]
    if any(type(t) is not int or not 0 < t <= UINT32_MAX for t in epochs):
        return None
    # Each timestamp permits offsets in [offset, offset + 1000). The
    # intersection must cover the entire event, including both baselines.
    offsets = [t * 1000 - timeline[start + i] for i, t in enumerate(epochs)]
    if max(offsets) - min(offsets) >= 1000:
        return None
    return {"first_epoch_s": epochs[0], "last_epoch_s": epochs[-1]}


def trend_explains_change(values_before, values_after, timeline, start, stop, sign):
    """Check whether the pre-event slope already predicts both later readings."""
    first, second = values_before
    slope = sign * (second - first) / (timeline[start + 1] - timeline[start])
    if slope <= 0:
        return False
    return all(sign * (value - second) <= slope * (timeline[stop + i] - timeline[start + 1])
               for i, value in enumerate(values_after))


def output_evidence(series, start, end, exclude=None):
    for port in sorted(FOUNDER_OUTPUT_IDS - {exclude}):
        row = series.get((port, "actuation.percent"))
        if not row or (row["unit"], row["kind"]) != ("%", "output"):
            return "incomplete_output_history"
        values = row["values"][start:end + 1]
        if any(v is None or not 0 <= v <= 100 for v in values):
            return "incomplete_output_history"
        if min(values) != max(values):
            return "other_output_changed"
    return None


def watering_patterns(history, pump, sensor, minimum_rise, *, sensor_history=None):
    if pump not in DIGITAL:
        raise ValueError("Select the digital output connected to the pump")
    if not math.isfinite(minimum_rise) or not 0 < minimum_rise <= 100:
        raise ValueError("Minimum humidity rise must be in (0, 100] percentage points")
    ticks, timeline, series = parse_history(history)
    output = series.get((pump, "actuation.percent"))
    humidity = series.get((sensor, "climate.humidity_pct"))
    if not output or (output["kind"], output["unit"]) != ("output", "%"):
        raise ValueError("Missing digital pump history")
    if not humidity or (humidity["kind"], humidity["unit"]) != ("sensor", "%"):
        raise ValueError("Missing air-humidity history for the selected sensor")
    ages = (humidity.get("sample_age_ms") if sensor_history is None else
            paired_ages(history, ticks, timeline, humidity, sensor_history))
    measured = timeline if ages is None else [None if age is None else stamp - age for stamp, age in zip(timeline, ages)]
    duty, rh = output["values"], humidity["values"]
    if any(v not in (0, 100, None) for v in duty):
        raise ValueError("Expected on/off commands for the selected pump")
    if any(v is not None and not 0 <= v <= 100 for v in rh):
        raise ValueError("Invalid relative humidity")
    report = dict(capture=check_capture_identity(history), pump_output=pump, humidity_source=sensor,
                  minimum_rise_pp=minimum_rise, sensor_timing="capture_only" if ages is None else "measurement_age", pulses=[])
    for start in range(1, len(ticks)):
        if duty[start - 1:start + 1] != [0, 100]:
            continue
        stop = start + 1
        while stop < len(duty) and duty[stop] == 100:
            stop += 1
        if stop == len(duty) or duty[stop] != 0:
            continue
        if not consecutive(timeline, start - 1, stop):
            continue
        pulse = dict(first_on_ms=ticks[start], last_on_ms=ticks[stop - 1],
                     previous_off_ms=ticks[start - 1], first_off_ms=ticks[stop],
                     assessment="insufficient_evidence")
        report["pulses"].append(pulse)
        after_start = stop
        if measured[stop] is None or measured[stop] < timeline[stop]:
            after_start += 1
        end = after_start + 1
        if start < 2 or end >= len(ticks) or duty[start - 2] != 0 or any(value != 0 for value in duty[stop:end + 1]):
            continue
        before, after = rh[start - 2:start], rh[after_start:end + 1]
        if (None in before + after or None in measured[start - 2:start] + measured[after_start:end + 1]
                or not consecutive(timeline, start - 2, end)):
            continue
        # Both later readings must exceed both baseline readings by the selected margin.
        rise = min(after) - max(before)
        pulse.update(before_rh_pct=before, after_rh_pct=after, sustained_rise_pp=rise,
                     transition_time=observed_time(history, timeline, start - 1, stop),
                     evidence_time=observed_time(history, timeline, start - 2, end))
        if ages is not None:
            pulse["humidity_measurement_uptimes_ms"] = [(ticks[i] - ages[i]) & UINT32_MAX
                                                        for i in (start - 2, start - 1, after_start, end)]
        if rise < minimum_rise:
            pulse["assessment"] = "no_sustained_rise"
        elif trend_explains_change(before, after, measured, start - 2, after_start, 1):
            pulse["assessment"] = "humidity_already_rising"
        else:
            pulse["assessment"] = output_evidence(series, start - 2, end, exclude=pump) or "possible_watering"
    return report


def opening_patterns(history, light_source, co2_source, threshold, minimum_drop, *, light_history=None, co2_history=None):
    if not all(math.isfinite(v) and v > 0 for v in (threshold, minimum_drop)):
        raise ValueError("Supply positive finite light and CO2 thresholds")
    ticks, timeline, series = parse_history(history)
    light = series.get((light_source, "light.lux"))
    co2 = series.get((co2_source, "climate.co2_ppm"))
    if not light or (light["kind"], light["unit"]) != ("sensor", "lx"):
        raise ValueError("Missing illuminance history for the selected sensor")
    if not co2 or (co2["kind"], co2["unit"]) != ("sensor", "ppm"):
        raise ValueError("Missing CO2 history for the selected sensor")
    if any(v is not None and v < 0 for row in (light, co2) for v in row["values"]):
        raise ValueError("Negative illuminance or CO2")
    light_ages = (light.get("sample_age_ms") if light_history is None else
                  paired_ages(history, ticks, timeline, light, light_history))
    co2_ages = (co2.get("sample_age_ms") if co2_history is None else
                paired_ages(history, ticks, timeline, co2, co2_history))
    timed = light_ages is not None or co2_ages is not None
    report = dict(capture=check_capture_identity(history), light_source=light_source, co2_source=co2_source,
                  threshold_lux=threshold, minimum_drop_ppm=minimum_drop,
                  sensor_timing="measurement_age" if timed else "capture_only", brightenings=[])
    for i in range(2, len(ticks) - 1):
        lux = light["values"][i - 2:i + 2]
        if None in lux or not max(lux[:2]) < threshold <= min(lux[2:]):
            continue
        if not consecutive(timeline, i - 2, i + 1):
            continue
        event = dict(uptimes_ms=ticks[i - 2:i + 2], lux=lux, assessment="insufficient_evidence",
                     transition_time=observed_time(history, timeline, i - 1, i),
                     evidence_time=observed_time(history, timeline, i - 2, i + 1))
        report["brightenings"].append(event)
        readings = co2["values"][i - 2:i + 2]
        if None in readings:
            continue
        co2_time = timeline[i - 2:i + 2]
        if timed:
            if (light_ages is None or co2_ages is None or
                    None in light_ages[i - 2:i + 2] + co2_ages[i - 2:i + 2]):
                continue
            light_time = [timeline[j] - light_ages[j] for j in range(i - 2, i + 2)]
            co2_time = [timeline[j] - co2_ages[j] for j in range(i - 2, i + 2)]
            event["light_measurement_uptimes_ms"] = [(ticks[0] + t) & UINT32_MAX for t in light_time]
            event["co2_measurement_uptimes_ms"] = [(ticks[0] + t) & UINT32_MAX for t in co2_time]
            if event["transition_time"]:
                # Narrow the journal window to whole seconds inside the measured light transition.
                event["transition_time"]["first_epoch_s"] -= light_ages[i - 1] // 1000
                event["transition_time"]["last_epoch_s"] -= (light_ages[i] + 999) // 1000
            if co2_time[1] > light_time[1] or co2_time[2] < light_time[2]:
                continue
        drop = min(readings[:2]) - max(readings[2:])
        event.update(co2_ppm=readings, sustained_drop_ppm=drop)
        if drop < minimum_drop:
            event["assessment"] = "no_sustained_drop"
        elif trend_explains_change(readings[:2], readings[2:], co2_time, 0, 2, -1):
            event["assessment"] = "co2_already_falling"
        else:
            event["assessment"] = output_evidence(series, i - 2, i + 1) or "possible_opening"
    return report


def clock_spans(history):
    """Split the captured clock at missing times or steps against monotonic uptime."""
    first = previous = None
    for sample in history["samples"]:
        epoch = sample.get("epoch_s")
        tick = sample["uptime_ms"]
        valid = type(epoch) is int and 0 < epoch <= UINT32_MAX
        if first is not None:
            elapsed = (tick - previous_tick) & UINT32_MAX
            if not valid or epoch < previous or abs((epoch - previous) * 1000 - elapsed) >= 1000:
                yield first, previous
                first = None
        if valid:
            if first is None:
                first = epoch
            previous, previous_tick = epoch, tick
    if first is not None:
        yield first, previous


def compare_observations(path, history, report, mode):
    """Annotate hypotheses with same-controller observations in the onset window."""
    events = report["pulses" if mode == "watering" else "brightenings"]
    # A rollback can repeat an observation time even if the second span
    # has no candidate (for example, the light was already on).
    spans = list(clock_spans(history))
    windows = [event["transition_time"] for event in events
               if event["assessment"] == "possible_" + mode and event.get("transition_time")]
    with closing(connect_journal(path)) as db:
        cube, start, end = db.execute("SELECT cube_id,start,end FROM cycle WHERE id=1").fetchone()
        if not cube:
            raise ValueError("The journal needs a pinned controller for comparison")
        check_capture_identity(history, cube)
        for event in events:
            if event["assessment"] != "possible_" + mode:
                continue
            window = event["transition_time"]
            if not event.get("evidence_time") or not window:
                event["journal_comparison"] = {"status": "unqualified_clock"}
                continue
            first, last = window["first_epoch_s"], window["last_epoch_s"]
            if first < start or (end is not None and last > end):
                event["journal_comparison"] = {"status": "outside_cycle"}
                continue
            rows = db.execute("SELECT epoch FROM observations WHERE kind=? AND epoch>? AND epoch<=? "
                              "ORDER BY epoch,id LIMIT 2", (mode, first, last)).fetchall()
            comparison = {"after_epoch_s": first, "through_epoch_s": last}
            if len(rows) == 1:
                epoch = rows[0][0]
                if (sum(lo <= epoch <= hi for lo, hi in spans) == 1 and
                        sum(w["first_epoch_s"] < epoch <= w["last_epoch_s"] for w in windows) == 1):
                    comparison.update(status="one_observation", observed_epoch_s=epoch)
                else:
                    comparison["status"] = "ambiguous_capture_time"
            else:
                comparison["status"] = "multiple_observations" if rows else "no_observation"
            event["journal_comparison"] = comparison


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    water = modes.add_parser("watering", help="Find a pump pulse followed by an air-humidity rise")
    water.add_argument("snapshot", type=Path)
    water.add_argument("--pump-output", required=True, choices=DIGITAL)
    water.add_argument("--humidity-source", required=True)
    water.add_argument("--sensor-history", type=Path, help="Identified humidity export with measurement ages")
    water.add_argument("--minimum-rise-pp", required=True, type=float)
    opening = modes.add_parser("opening", help="Find sustained brightening accompanied by a CO2 drop")
    opening.add_argument("snapshot", type=Path)
    opening.add_argument("--light-source", required=True)
    opening.add_argument("--co2-source", required=True)
    opening.add_argument("--light-history", type=Path, help="Identified illuminance export with measurement ages")
    opening.add_argument("--co2-history", type=Path, help="Identified CO2 export with measurement ages")
    opening.add_argument("--threshold-lux", required=True, type=float)
    opening.add_argument("--minimum-drop-ppm", required=True, type=float)
    for mode in (water, opening):
        mode.add_argument("--journal", type=Path, help="Compare candidates with observations in a pinned cycle")
    args = parser.parse_args()
    try:
        history = read_history(args.snapshot)
        if args.mode == "watering":
            report = watering_patterns(history, args.pump_output, args.humidity_source, args.minimum_rise_pp,
                                       sensor_history=read_history(args.sensor_history) if args.sensor_history else None)
        else:
            report = opening_patterns(history, args.light_source, args.co2_source,
                                      args.threshold_lux, args.minimum_drop_ppm,
                                      light_history=read_history(args.light_history) if args.light_history else None,
                                      co2_history=read_history(args.co2_history) if args.co2_history else None)
        if args.journal is not None:
            compare_observations(args.journal, history, report, args.mode)
    except (OSError, ValueError, RecursionError, OverflowError, sqlite3.Error) as exc:
        parser.exit(1, f"{exc}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
