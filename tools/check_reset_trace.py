"""Correlate an independently marked hardware reset with two Founder statuses and an OFF trace."""

import argparse
import csv
import io
import json
from pathlib import Path

from analyze_off_trace import TraceReader, analyze
from bench_identity import fixture_identity
from check_ota import idle_counters
from compare_actuation_history import CUBE_ID
from fan_stall_evidence import read_capture, window
from firmware_image import pause_evidence
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_OUTPUT_IDS, UINT32_MAX,
                         exact_zero_readings, reported_analog_setpoints, reports_all_outputs_off)


def endpoint(record, name, path):
    status, digest = read_capture(path)
    entry = record.get(name)
    if (not isinstance(entry, dict) or entry.get("sha256") != digest
            or entry.get("boot_session_id") != status.get("boot_session_id")
            or status.get("cube_id") != record["cube_id"]):
        raise ValueError(f"{name} status bytes, boot or board differ from the reset record")
    capture = window(entry.get("capture_ms"))
    identity = fixture_identity(status)
    version = status.get("firmware_version")
    if (not {"hardware_profile", "firmware_build_env", "chip_revision", "running_slot",
             "equipment_revision", "firmware_image_sha256"} <= identity.keys()
            or not isinstance(version, str) or not version.strip()):
        raise ValueError("Missing Founder firmware, hardware, slot or equipment revision")
    identity.update(firmware_version=version, firmware_elf_sha256=status.get("firmware_elf_sha256"))
    rest = status.get("rest_mode")
    if (not isinstance(rest, dict) or rest.get("enabled") is not True
            or len(pause_evidence(status, require_healthy=True)) != 3 or status.get("healthy") is not True
            or status.get("settings_ok") is not True or status.get("outputs_ready") is not True
            or not reports_all_outputs_off(status)
            or not exact_zero_readings({key: status[key].get("target_pct") for key in ("fan1", "fan2")},
                                       {"fan1", "fan2"})
            or not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError(f"Expected healthy saved Pause and seven outputs off at {name}")
    uptime = status.get("uptime_s")
    # idle_counters validates the boot ID, ELF, digital cutoff counters and all seven usage pairs.
    usage = idle_counters(status, live=True)["output_command_usage"]
    if (type(uptime) is not int or not 0 <= uptime <= UINT32_MAX
            or any(row["on_ms"] > (uptime + 1) * 1000 for row in usage.values())):
        raise ValueError("Invalid uptime or impossible commanded time")
    return identity, status, capture, usage


def check(record_path, before_path, after_path, trace_path):
    record, digest = read_capture(record_path)
    if not isinstance(record.get("cube_id"), str) or not CUBE_ID.fullmatch(record["cube_id"]):
        raise ValueError("Expected the Founder board ID")
    identity, before, first, _ = endpoint(record, "before", before_path)
    current, after, last, usage = endpoint(record, "after", after_path)
    boots = [before["boot_session_id"], after["boot_session_id"]]
    if current != identity or boots[0] == boots[1]:
        raise ValueError("Need distinct boots of the same board, build, slot and equipment revision")
    reason = after.get("reset_reason")
    if reason not in ("POWER_ON", "EXTERNAL") or reason != record.get("reset_reason"):
        raise ValueError("Expected the recorded power-on or external reset")
    release = window(record.get("reset_release_ms"))
    if not first[1] < release[0] <= release[1] < last[0]:
        raise ValueError("The reset release must be strictly between the two capture windows")
    # The boot timer cannot have started before reset release. Its value
    # is floored to whole seconds and includes no time spent in reset.
    age = after["uptime_s"] * 1000
    if age > last[1] - release[0]:
        raise ValueError("Post-reset uptime exceeds the available time since release")

    channels = record.get("channels")
    if (not isinstance(channels, dict) or channels.keys() != FOUNDER_OUTPUT_IDS
            or any(not isinstance(limits, list) or len(limits) != 3 for limits in channels.values())
            or record.get("min_pulse_ms") is None):
        raise ValueError("Specify seven OFF, ON and error triples and a minimum pulse width")
    cover = [record["before"]["capture_ms"][0], record["after"]["capture_ms"][1]]
    with TraceReader(trace_path) as raw, io.TextIOWrapper(io.BufferedReader(raw), encoding="utf-8-sig",
                                                         newline="") as stream:
        trace = analyze(stream, [(port, *levels) for port, levels in channels.items()], cover,
                        record.get("max_gap_ms"), record.get("time_uncertainty_ms"),
                        require_all_outputs=True, min_pulse_ms=record["min_pulse_ms"])
        if raw.digest.hexdigest() != record.get("trace_sha256"):
            raise ValueError("Trace bytes differ from the reset record")

    # Activity in the new boot counts even if it ended before the status
    # read and fell between electrical samples. Do not compare across boots.
    active = sorted(port for port, values in usage.items() if values["starts"])
    timing = "consistent" if age <= last[0] - release[1] else "uncertain_uptime"
    verdict = trace["electrical_verdict"]
    if active:
        verdict = "FAIL"
    elif verdict == "PASS" and timing != "consistent":
        verdict = "INCONCLUSIVE"
    return {"scope": "paused_hardware_reset", "record_sha256": digest, "trace_sha256": record["trace_sha256"],
            "cube_id": record["cube_id"], **identity, "boot_session_id": boots, "reset_reason": reason,
            "reset_release_ms": record["reset_release_ms"], "uptime_s": [before["uptime_s"], after["uptime_s"]],
            "post_reset_commands": active, "timing": timing, "trace": trace, "combined_verdict": verdict}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("record", "before", "after", "trace"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    try:
        report = check(args.record, args.before, args.after, args.trace)
    except (ValueError, OSError, csv.Error, OverflowError) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["combined_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
