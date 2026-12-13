"""Analyze a saved loaded-output trace for the Board 1 CORE-003 worksheet."""

import argparse
import csv
from contextlib import ExitStack
from decimal import Decimal, InvalidOperation
import json
from pathlib import Path


def number(value):
    try:
        result = Decimal(value)
    except (InvalidOperation, TypeError, ValueError) as error:
        raise ValueError("Expected a decimal number") from error
    if not result.is_finite() or result.copy_abs() > 10**15:
        raise ValueError("Expected a finite bench measurement")
    return result


def load_events(stream, rise, fall, uncertainty):
    """Count independently observed protocol events on the scope timebase."""
    reader = csv.reader(stream, strict=True)
    if next(reader, None) != ["time_ms", "uncertainty_ms", "protocol"]:
        raise ValueError("Expected CSV columns time_ms,uncertainty_ms,protocol")
    counts = {protocol: {"inside": 0, "ambiguous": 0, "outside": 0, "unclassified": 0}
              for protocol in ("http", "mqtt")}
    for row in reader:
        if len(row) != 3 or row[2] not in counts:
            raise ValueError(f"Invalid protocol event at line {reader.line_num}")
        time, error = map(number, row[:2])
        if error < 0:
            raise ValueError("Protocol event uncertainty must be nonnegative")
        low, high = time - error, time + error
        if not rise or not fall:
            location = "unclassified"
        elif low > rise[1] + uncertainty and high < fall[0] - uncertainty:
            location = "inside"
        elif high < rise[0] - uncertainty or low > fall[1] + uncertainty:
            location = "outside"
        else:
            location = "ambiguous"
        counts[row[2]][location] += 1
    return {"events": counts, "both_protocols_observed_during_pulse":
            all(count["inside"] > 0 for count in counts.values())}


def analyze(stream, command, early, late, on_level, off_level, max_gap, uncertainty, water_stop=None, events=None):
    command, early, late, on_level, off_level, max_gap, uncertainty = map(
        number, (command, early, late, on_level, off_level, max_gap, uncertainty))
    if not 0 < command <= 10000 or not 0 <= early < command or late < 0 or max_gap <= 0 or uncertainty < 0:
        raise ValueError("Check the pulse duration, timing tolerances, sampling gap and edge uncertainty")
    if on_level == off_level:
        raise ValueError("On and off thresholds must differ")
    active_high = on_level > off_level
    reader = csv.reader(stream, strict=True)
    if next(reader, None) != ["time_ms", "load_signal"]:
        raise ValueError("Expected CSV columns time_ms,load_signal")
    first = previous = confirmed_at = state = None
    max_seen = Decimal(0)
    starts = rows = 0
    rise = fall = None
    begins_off = ends_off = False
    for fields in reader:
        if len(fields) != 2:
            raise ValueError(f"Expected two measurements at CSV line {reader.line_num}")
        stamp, value = map(number, fields)
        if previous is not None:
            if stamp <= previous:
                raise ValueError("Trace timestamps must strictly increase")
            max_seen = max(max_seen, stamp - previous)
        on = value >= on_level if active_high else value <= on_level
        off = value <= off_level if active_high else value >= off_level
        if first is None:
            first, begins_off = stamp, off
        previous, ends_off = stamp, off
        rows += 1
        if not (on or off):
            continue
        if on and state is not True:
            starts += 1
            if starts == 1 and state is False:
                rise = (confirmed_at, stamp)
        elif off and state is True and starts == 1:
            fall = (confirmed_at, stamp)
        confirmed_at, state = stamp, on
    if rows < 2:
        raise ValueError("Need at least two trace samples")
    low, high = command - early, command + late
    result = {"scope": "loaded_output_trace", "active_high": active_high, "sample_count": rows,
              "trace_window_ms": [float(first), float(previous)], "observed_starts": starts,
              "max_observed_sample_gap_ms": float(max_seen), "allowed_sample_gap_ms": float(max_gap),
              "edge_uncertainty_ms": float(uncertainty), "command_ms": float(command),
              "allowed_width_ms": [float(low), float(high)], "electrical_verdict": "INCONCLUSIVE"}
    def bounds(pair):
        return [float(pair[0] - uncertainty), float(pair[1] + uncertainty)]
    if rise:
        result["energized_edge_ms"] = bounds(rise)
    if fall:
        result["cutoff_edge_ms"] = bounds(fall)
    if rise and fall:
        minimum = max(Decimal(0), fall[0] - rise[1] - 2 * uncertainty)
        maximum = fall[1] - rise[0] + 2 * uncertainty
        result["observed_width_ms"] = [float(minimum), float(maximum)]
    if starts > 1:
        result.update(electrical_verdict="FAIL", reason="multiple_observed_starts")
    elif not begins_off or not ends_off or not rise or not fall:
        result["reason"] = "single_complete_pulse_not_bracketed"
    elif max_seen > max_gap:
        result["reason"] = "sampling_gap_exceeded"
    elif minimum > high or maximum < low:
        result.update(electrical_verdict="FAIL", reason="width_outside_tolerance")
    elif low <= minimum and maximum <= high:
        result.update(electrical_verdict="PASS", reason="single_width_within_tolerance")
    else:
        result["reason"] = "width_uncertainty_crosses_tolerance"
    if water_stop is not None:
        start, stop = map(number, water_stop)
        if start > stop:
            raise ValueError("Water-stop observation bounds must be in chronological order")
        water = {"observed_stop_window_ms": [float(start), float(stop)]}
        if starts == 1 and fall:
            water["delay_from_electrical_cutoff_ms"] = [float(start - fall[1] - uncertainty),
                                                        float(stop - fall[0] + uncertainty)]
        result["water_observation"] = water
    if events is not None:
        bracketed = starts == 1 and begins_off and ends_off and max_seen <= max_gap
        result["load_observation"] = load_events(events, rise if bracketed else None,
                                                 fall if bracketed else None, uncertainty)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--command-ms", required=True)
    parser.add_argument("--early-ms", required=True, help="Allowed early cutoff relative to the command")
    parser.add_argument("--late-ms", required=True, help="Allowed late cutoff relative to the command")
    parser.add_argument("--on-level", required=True, help="Threshold confirming electrical energization")
    parser.add_argument("--off-level", required=True, help="Threshold confirming electrical de-energization")
    parser.add_argument("--max-gap-ms", required=True, help="Maximum accepted interval between scope samples")
    parser.add_argument("--edge-uncertainty-ms", required=True, help="Additional uncertainty of each edge timestamp")
    parser.add_argument("--water-stop-ms", nargs=2, metavar=("EARLIEST", "LATEST"),
                        help="Independent visual stop bounds on the scope timebase, including synchronization uncertainty")
    parser.add_argument("--load-events", type=Path, help="Saved HTTP response and MQTT message observations on the scope timebase")
    args = parser.parse_args()
    try:
        with ExitStack() as stack:
            def open_csv(path):
                return stack.enter_context(path.open(encoding="utf-8-sig", newline=""))
            stream = open_csv(args.trace)
            events = open_csv(args.load_events) if args.load_events else None
            report = analyze(stream, args.command_ms, args.early_ms, args.late_ms, args.on_level,
                             args.off_level, args.max_gap_ms, args.edge_uncertainty_ms, args.water_stop_ms, events)
    except (ValueError, OSError, csv.Error) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2, allow_nan=False))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["electrical_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
