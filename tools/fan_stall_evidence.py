"""Correlate three local fan statuses with one independently recorded PWM trace."""

from decimal import Decimal
import hashlib

from analyze_off_trace import measurement
from check_fan_stall import compare
from record_soak import STATUS_MAX_BODY, parse_controller_json


def read_capture(path):
    # Parse and hash the same bytes. Avoid reopening files between these steps.
    with path.open("rb") as stream:
        raw = stream.read(STATUS_MAX_BODY + 1)
    if len(raw) > STATUS_MAX_BODY:
        raise ValueError("Oversized bench record or status")
    data = parse_controller_json(raw.decode("utf-8-sig"))
    if not isinstance(data, dict):
        raise ValueError("Expected a JSON object for each capture")
    return data, hashlib.sha256(raw).hexdigest()


def window(pair):
    if not isinstance(pair, list) or len(pair) != 2:
        raise ValueError("Expected two fixed-point strings on the trace clock")
    low, high = map(measurement, pair)
    if low > high:
        raise ValueError("Reversed capture window")
    return low, high


def alignment(trace, status, windows):
    if trace["observed_starts"] != 1 or "start_edge_ms" not in trace or "cutoff_edge_ms" not in trace:
        return "missing_single_pulse"
    first, last = map(Decimal, trace["trace_interval_ms"])
    rise_low, rise_high = map(Decimal, trace["start_edge_ms"])
    fall_low, fall_high = map(Decimal, trace["cutoff_edge_ms"])
    skew = Decimal(trace["time_uncertainty_ms"])
    loss_low, loss_high = window(trace["loss_ms"])
    before, running, fault = windows
    if not (first + skew <= before[0] and before[1] < rise_low
            and rise_high < running[0] and running[1] < loss_low
            and loss_high < fall_low and fall_high < fault[0] and fault[1] <= last - skew):
        return "capture_outside_phase"

    # A single boot origin on the scope clock must explain all three
    # whole-second uptimes. Each possible origin interval is open on the left.
    origins = [(low - (uptime + 1) * 1000, high - uptime * 1000)
               for (low, high), uptime in zip(windows, status["uptime_s"])]
    earliest_boot = max(low for low, _ in origins)
    if earliest_boot >= min(high for _, high in origins):
        return "inconsistent_boot_clock"

    # In app.cpp uptime is read before the fan state and its counters.
    # A wide request window cannot move either read before that uptime.
    before_at = max(before[0], earliest_boot + status["uptime_s"][0] * 1000)
    running_at = max(running[0], earliest_boot + status["uptime_s"][1] * 1000)
    # Supervision can precede the first positive PWM step, but cannot
    # precede the idle observation. Allow for millis() flooring.
    grace_end = before_at + status["policy"]["stall_fault_delay_ms"] - 1
    if fall_high <= grace_end:
        return "cutoff_before_grace"

    # The firmware floors cumulative time to milliseconds. The same unknown
    # fraction of a millisecond precedes both deltas. One effective start
    # (true PWM start minus that fraction) must explain both counter reads.
    live, total = status["running_on_ms"], status["command_on_ms"]
    lower = max(rise_low, running_at - live, max(fall_low, grace_end) - total) - 1
    upper = min(rise_high, running[1] - live, fall_high - total)
    # Without a previous start the cumulative counter began at exactly zero.
    if lower >= upper or (not status["starts_before"] and upper < rise_low):
        return "inconsistent_pwm_duration"
    return "consistent"


def match_run(trace, record_path, before, running, fault):
    record, digest = read_capture(record_path)
    if (record.get("fan") != trace["fan"] or record.get("trace_sha256") != trace["trace_sha256"]
            or window(record.get("loss_ms")) != window(trace["loss_ms"])):
        raise ValueError("Fan, trace bytes or loss marker differ from the bench record")
    samples, windows = [], []
    for name, path in (("before", before), ("running", running), ("fault", fault)):
        entry = record.get(name)
        sample, observed = read_capture(path)
        if not isinstance(entry, dict) or entry.get("sha256") != observed:
            raise ValueError(f"{name} status bytes differ from the bench record")
        samples.append(sample)
        windows.append(window(entry.get("capture_ms")))
    status = compare(*samples, record.get("cube_id"), trace["fan"])
    if status["boot_session_id"] != record.get("boot_session_id"):
        raise ValueError("Different boot session in the bench record")
    reason = alignment(trace, status, windows)
    return {"record_sha256": digest, "controller": status, "alignment": reason,
            "combined_verdict": trace["electrical_verdict"] if reason == "consistent" else "INCONCLUSIVE"}
