"""Analyze a saved loaded-output trace for the Board 1 CORE-003 worksheet."""

import argparse
import csv
from contextlib import ExitStack
from decimal import Decimal, InvalidOperation
import json
import re
from pathlib import Path

from record_soak import BOOT_SESSION_HEX, SHA256_HEX, UINT32_MAX, cutoff_timing, parse_controller_json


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
    bracketed = starts == 1 and begins_off and ends_off and rise is not None and fall is not None and max_seen <= max_gap
    if water_stop is not None:
        start, stop = map(number, water_stop)
        if start > stop:
            raise ValueError("Water-stop observation bounds must be in chronological order")
        water = {"observed_stop_window_ms": [float(start), float(stop)]}
        if bracketed:
            water["delay_from_electrical_cutoff_ms"] = [float(start - fall[1] - uncertainty),
                                                        float(stop - fall[0] + uncertainty)]
        result["water_observation"] = water
    if events is not None:
        result["load_observation"] = load_events(events, rise if bracketed else None,
                                                 fall if bracketed else None, uncertainty)
    return result


PORTS = ("OUT12_1", "OUT5_1", "OUT12_2")


def port_counters(status):
    raw = status.get("timed_digital_cutoff")
    total = cutoff_timing(raw)
    if not total or total["deadline_count"] == UINT32_MAX:
        raise ValueError("Missing, invalid or saturated cutoff counter")
    outputs = raw.get("outputs", {})
    if not isinstance(outputs, dict) or set(outputs) - set(PORTS):
        raise ValueError("Invalid local port counters")
    rows = {port: cutoff_timing(row) for port, row in outputs.items()}
    if any(not row or not row["deadline_count"] for row in rows.values()):
        raise ValueError("Invalid local port timing")
    if sum(row["deadline_count"] for row in rows.values()) != total["deadline_count"]:
        raise ValueError("Local per-port counts do not account for the global count")
    if max((row["max_lag_us"] for row in rows.values()), default=0) != total["max_lag_us"]:
        raise ValueError("Local peak lag does not agree with the global peak")
    if any(row["deadline_count"] == 1 and row["last_lag_us"] != row["max_lag_us"] for row in rows.values()):
        raise ValueError("A first deadline must set both the latest and peak lag")
    if rows and total["last_lag_us"] not in {row["last_lag_us"] for row in rows.values()}:
        raise ValueError("No local port accounts for the global latest lag")
    return rows


def fixture_identity(status):
    # Legacy extracts may omit these fields. When present on either side
    # require valid, identical values before comparing the two snapshots.
    fields = {}
    if "hardware_profile" in status:
        if status["hardware_profile"] != "grova_founder_s3":
            raise ValueError("Expected Founder S3 hardware profile")
        fields["hardware_profile"] = status["hardware_profile"]
    if "equipment_revision" in status:
        revision = status["equipment_revision"]
        if type(revision) is not int or not 0 <= revision <= UINT32_MAX:
            raise ValueError("Invalid equipment revision")
        fields["equipment_revision"] = revision
    if "firmware_ota" in status:
        ota = status["firmware_ota"]
        if not isinstance(ota, dict) or ota.get("running_slot") not in ("ota_0", "ota_1"):
            raise ValueError("Invalid running OTA slot")
        fields["running_slot"] = ota["running_slot"]
    return fields


def cutoff_observation(before, after, port):
    result = {"port": port}
    try:
        if not all(isinstance(status, dict) for status in (before, after)):
            raise ValueError("Expected two local status objects")
        identity = {k: before.get(k) for k in ("cube_id", "firmware_version", "firmware_elf_sha256", "boot_session_id")}
        if not all(isinstance(v, str) and v.strip() and after.get(k) == v for k, v in identity.items()):
            raise ValueError("Board, firmware, ELF or boot identity missing or changed")
        if not SHA256_HEX.fullmatch(identity["firmware_elf_sha256"]) or not BOOT_SESSION_HEX.fullmatch(identity["boot_session_id"]):
            raise ValueError("Invalid ELF or boot identifier")
        build = re.fullmatch(r"founder-dev\.[0-9]{8}\.([0-9]{1,9})", identity["firmware_version"])
        if not build or int(build[1]) < 352:
            raise ValueError("Firmware with known per-port counter support required")
        times = [s.get("uptime_s") for s in (before, after)]
        if any(type(t) is not int or not 0 <= t <= UINT32_MAX for t in times) or times[1] < times[0]:
            raise ValueError("Missing or reversed uptime")
        fixture = fixture_identity(before)
        if fixture != fixture_identity(after):
            raise ValueError("Hardware profile, equipment revision or OTA slot missing or changed")
        identity.update(fixture, uptime_s=times)
        first, last = map(port_counters, (before, after))
        deltas = {}
        for name in PORTS:
            old, new = first.get(name, {}), last.get(name, {})
            delta = new.get("deadline_count", 0) - old.get("deadline_count", 0)
            if delta < 0 or new.get("max_lag_us", 0) < old.get("max_lag_us", 0) or (not delta and old != new):
                raise ValueError("Port counters regressed or timing changed without a deadline")
            if delta == 1 and new["max_lag_us"] != max(old.get("max_lag_us", 0), new["last_lag_us"]):
                raise ValueError("One deadline cannot account for the new peak lag")
            deltas[name] = delta
        # The last ISR reports the worst lag among its expiring ports.
        changed = {last[name]["last_lag_us"] for name, delta in deltas.items() if delta}
        latest = after["timed_digital_cutoff"]["last_lag_us"]
        if changed and latest not in changed:
            raise ValueError("Global latest lag does not match a new port deadline")
        if not changed and latest != before["timed_digital_cutoff"]["last_lag_us"]:
            raise ValueError("Global latest lag changed without a new deadline")
        result.update(identity, count_delta=deltas[port], other_port_delta=sum(deltas.values()) - deltas[port],
                      latest_lag_us=last[port]["last_lag_us"] if deltas[port] else None)
    except ValueError as error:
        result["unavailable"] = str(error)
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
    parser.add_argument("--local-status", nargs=2, type=Path, metavar=("BEFORE", "AFTER"),
                        help="Archived local status JSON from before and after the pulse")
    parser.add_argument("--port", choices=PORTS, help="Commissioned port for the local status comparison")
    args = parser.parse_args()
    if bool(args.port) != bool(args.local_status):
        parser.error("--local-status and --port must be supplied together")
    try:
        with ExitStack() as stack:
            def open_csv(path):
                return stack.enter_context(path.open(encoding="utf-8-sig", newline=""))
            stream = open_csv(args.trace)
            events = open_csv(args.load_events) if args.load_events else None
            report = analyze(stream, args.command_ms, args.early_ms, args.late_ms, args.on_level,
                             args.off_level, args.max_gap_ms, args.edge_uncertainty_ms, args.water_stop_ms, events)
            if args.local_status:
                before, after = (parse_controller_json(path.read_text(encoding="utf-8-sig")) for path in args.local_status)
                report["cutoff_observation"] = cutoff_observation(before, after, args.port)
    except (ValueError, OSError, csv.Error) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2, allow_nan=False))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["electrical_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
