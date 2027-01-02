"""Measure PWM cutoff after an independently marked tachometer loss in a saved Founder trace."""

import argparse
import csv
from decimal import Decimal
import io
import json
from pathlib import Path

from analyze_off_trace import TraceReader, measurement
from fan_stall_evidence import match_run


def bounds(low, high):
    return [format(low, "f"), format(high, "f")]


def analyze(stream, fan, levels_pct, loss_ms, max_cutoff_ms, max_gap_ms, time_uncertainty_ms, min_off_ms):
    off, on, error = map(measurement, levels_pct)
    early, late = map(measurement, loss_ms)
    deadline, gap, skew, hold = map(measurement, (max_cutoff_ms, max_gap_ms, time_uncertainty_ms, min_off_ms))
    if not 0 <= off < on <= 100 or not 0 <= error <= 100:
        raise ValueError("Expected increasing OFF and ON duty thresholds and nonnegative error in percent")
    if early > late or min(deadline, gap, hold) <= 0 or skew < 0:
        raise ValueError("Check the loss interval, positive timing limits and timestamp uncertainty")

    reader = csv.reader(stream, strict=True)
    if fan not in ("FAN1", "FAN2") or next(reader, None) != ["time_ms", fan]:
        raise ValueError("Expected time_ms and the selected FAN1 or FAN2 duty column")
    first = previous = confirmed = state = None
    rise = fall = None
    rows = starts = 0
    largest_gap = Decimal(0)
    begins_off = ends_off = uncertain_plateau = False
    active_before_loss = overdue = False
    for row in reader:
        if len(row) != 2:
            raise ValueError(f"Expected timestamp and duty at row {reader.line_num}")
        stamp, duty = map(measurement, row)
        if not 0 <= duty <= 100:
            raise ValueError(f"Expected PWM duty in percent at row {reader.line_num}")
        active, idle = duty - error >= on, duty + error <= off
        if previous is None:
            first, begins_off = stamp, idle
        elif stamp <= previous:
            raise ValueError("Trace timestamps must strictly increase")
        else:
            largest_gap = max(largest_gap, stamp - previous)
        rows += 1
        ends_off = idle
        if active or idle:
            # Unknown levels can widen one edge. Between two equal states
            # they could instead conceal an additional start or stop.
            if state == active and confirmed != previous:
                uncertain_plateau = True
            if active and state is not True:
                starts += 1
                if starts == 1 and state is False:
                    rise = (confirmed - skew, stamp + skew)
            elif idle and state is True and starts == 1:
                fall = (confirmed - skew, stamp + skew)
            if active:
                active_before_loss |= stamp + skew < early
                overdue |= active_before_loss and stamp - skew > late + deadline
            state, confirmed = active, stamp
        previous = stamp

    if rows < 2:
        raise ValueError("Need at least two trace samples")
    worst_gap = largest_gap + 2 * skew
    result = {
        "scope": "sampled_fan_pwm_cutoff", "fan": fan, "sample_count": rows, "observed_starts": starts,
        "trace_interval_ms": bounds(first, previous), "loss_ms": list(loss_ms),
        "off_pct": levels_pct[0], "on_pct": levels_pct[1], "level_uncertainty_pct": levels_pct[2],
        "time_uncertainty_ms": time_uncertainty_ms, "max_cutoff_ms": max_cutoff_ms,
        "max_gap_ms": max_gap_ms, "worst_case_gap_ms": format(worst_gap, "f"), "min_off_ms": min_off_ms,
    }
    if rise:
        result["start_edge_ms"] = bounds(*rise)
    if fall:
        result["cutoff_edge_ms"] = bounds(*fall)
        result["cutoff_delay_ms"] = bounds(fall[0] - late, fall[1] - early)
        if ends_off and starts == 1 and not uncertain_plateau:
            result["off_span_lower_bound_ms"] = format(max(Decimal(0), previous - skew - fall[1]), "f")

    verdict = "INCONCLUSIVE"
    if starts > 1:
        verdict, reason = "FAIL", "observed_restart"
    elif overdue:
        verdict, reason = "FAIL", "active_after_deadline"
    elif not (begins_off and ends_off and rise and fall):
        reason = "incomplete_pulse"
    elif not (rise[1] < early and late < fall[0]):
        reason = "loss_not_inside_active_interval"
    elif worst_gap > gap:
        reason = "sampling_gap_exceeded"
    elif uncertain_plateau:
        reason = "ambiguous_steady_level"
    elif previous - skew - fall[1] < hold:
        reason = "short_off_observation"
    elif fall[1] - early > deadline:
        reason = "cutoff_uncertainty_crosses_limit"
    else:
        verdict, reason = "PASS", "cutoff_within_limit"
    result.update(electrical_verdict=verdict, reason=reason)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path, help="CSV with time_ms and measured active duty in percent")
    parser.add_argument("--fan", choices=("FAN1", "FAN2"), required=True)
    parser.add_argument("--levels-pct", nargs=3, metavar=("OFF", "ON", "ERROR"), required=True)
    parser.add_argument("--loss-ms", nargs=2, metavar=("EARLIEST", "LATEST"), required=True)
    parser.add_argument("--max-cutoff-ms", required=True, help="Maximum latency from loss to PWM cutoff")
    parser.add_argument("--max-gap-ms", required=True)
    parser.add_argument("--time-uncertainty-ms", required=True, help="Absolute error per duty timestamp")
    parser.add_argument("--min-off-ms", required=True, help="Minimum observed time after PWM cutoff")
    parser.add_argument("--match-run", nargs=4, type=Path, metavar=("RECORD", "BEFORE", "RUNNING", "FAULT"),
                        help="Also match the original status files and capture windows to this trace")
    args = parser.parse_args()
    try:
        with TraceReader(args.trace) as raw, io.TextIOWrapper(io.BufferedReader(raw), encoding="utf-8-sig",
                                                             newline="") as stream:
            report = analyze(stream, args.fan, args.levels_pct, args.loss_ms, args.max_cutoff_ms,
                             args.max_gap_ms, args.time_uncertainty_ms, args.min_off_ms)
            report["trace_sha256"] = raw.digest.hexdigest()
        if args.match_run:
            report.update(match_run(report, *args.match_run))
    except (ValueError, OSError, csv.Error) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report.get("combined_verdict", report["electrical_verdict"])]


if __name__ == "__main__":
    raise SystemExit(main())
