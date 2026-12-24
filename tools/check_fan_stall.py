"""Check saved Founder status around a paused fan output test.

The observations describe tachometer readings and commanded PWM. They do
not measure electrical cutoff, prove mechanical stall or time a fault.
"""
import argparse
import json
from pathlib import Path

from bench_identity import paired_identity, read_status
from check_ota import idle_counters
from compare_actuation_history import CUBE_ID
from firmware_image import pause_evidence
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_OUTPUT_IDS, UINT32_MAX,
                         exact_zero_readings, reported_analog_setpoints, reported_output_duties)

FANS = ("FAN1", "FAN2")
TEST_MS = 10000  # founderOutputTest::DurationMs


def integer(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"Expected {name} as an integer from {low} to {high}")
    return value


def policy(status, key):
    control = status.get("fan_control")
    config = control.get(key) if isinstance(control, dict) else None
    if (not isinstance(config, dict) or control.get("settings_ready") is not True
            or config.get("device_profile") != "STANDARD_PWM_TACHO"):
        raise ValueError("Missing selected fan tachometer policy")
    maximum = integer(config.get("maximum_percent"), 1, 100, "maximum_percent")
    limits = {"stall_minimum_check_percent": (1, maximum), "stall_minimum_rpm": (1, 20000),
              "stall_fault_delay_ms": (1000, TEST_MS - 1)}
    return {"maximum_percent": maximum, **{k: integer(config.get(k), *v, k) for k, v in limits.items()}}


def observation(status, fan, phase):
    running, fault = phase == "running", phase == "fault"
    healthy = not fault
    expected_faults = ["FAN_FAULT"] if fault else []
    rest = status.get("rest_mode")
    if (not isinstance(rest, dict) or rest.get("enabled") is not True
            or len(pause_evidence(status, require_healthy=True)) != 3
            or status.get("settings_ok") is not True or status.get("outputs_ready") is not True
            or status.get("healthy") is not healthy or status.get("active_faults") != expected_faults
            or status.get("warning") != ("FAN_FAULT" if fault else "OK")):
        raise ValueError(f"Expected saved Pause and only the expected faults at {phase}")
    duties = reported_output_duties(status)
    if (not duties or not exact_zero_readings({p: v for p, v in duties.items() if p != fan},
                                             FOUNDER_OUTPUT_IDS - {fan})
            or not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Expected zero duties on other ports and zero analog setpoints")

    limits = policy(status, fan.lower())
    for port in FANS:
        row = status[port.lower()]
        active, stalled = running and port == fan, fault and port == fan
        reason = "OUTPUT TEST" if active else "STALL OFF" if stalled else "REST OFF"
        # enabled is the equipment assignment. A native test also works on an unassigned port.
        if (type(row.get("enabled")) is not bool or row.get("tacho_fault") is not stalled
                or row.get("reason") != reason or row.get("mode") != ("FAULT" if stalled else "REST")):
            raise ValueError(f"Inconsistent {port} diagnostics at {phase}")
        integer(row["current_pct"], int(active), 100 if active else 0, "current_pct")
        # Ramp and boost affect actual PWM. The driver monitors the requested level.
        integer(row.get("target_pct"), limits["stall_minimum_check_percent"] if active else 0,
                limits["maximum_percent"] if active else 0, "target_pct")
        rpm = integer(row.get("rpm"), 0, UINT32_MAX, "rpm")
        if port == fan and ((phase == "before" and rpm != 0) or (rpm >= limits["stall_minimum_rpm"]) != active):
            raise ValueError(f"Inconsistent {port} tachometer reading at {phase}")

    counters = idle_counters(status, live=True)
    usage = counters["output_command_usage"]
    if any(v["on_ms"] > (status["uptime_s"] + 1) * 1000 for v in usage.values()):
        raise ValueError("Commanded time exceeds boot age")
    selected = usage.pop(fan)
    return limits, counters, selected


def compare(before, running, fault, board, fan):
    identity = paired_identity(before, fault)
    paired_identity(before, running)
    if (not isinstance(board, str) or not CUBE_ID.fullmatch(board) or identity["cube_id"] != board
            or not {"hardware_profile", "firmware_build_env", "firmware_image_sha256", "chip_revision",
                    "running_slot", "equipment_revision"} <= identity.keys() or fan not in FANS):
        raise ValueError("Expected the selected Founder board, build, slot, revision and native fan")
    samples = before, running, fault
    times = [s["uptime_s"] for s in samples]
    if not times[0] < times[1] < times[2]:
        raise ValueError("Need three ordered uptime seconds in the same boot")
    limits, idle, first = observation(before, fan, "before")
    live_limits, live_idle, live = observation(running, fan, "running")
    last_limits, last_idle, last = observation(fault, fan, "fault")
    if (limits != live_limits or limits != last_limits or idle != live_idle or idle != last_idle
            or any(s[p.lower()]["enabled"] != before[p.lower()]["enabled"] for s in samples[1:] for p in FANS)):
        raise ValueError("Fan policy, assignment, other output usage or cutoff counters changed")
    if first["starts"] + 1 != live["starts"] or live["starts"] != last["starts"]:
        raise ValueError("Expected one fan start before the running observation and no restart")

    elapsed = live["on_ms"] - first["on_ms"]
    total = last["on_ms"] - first["on_ms"]
    # Uptime is floored to seconds. Spin supervision can begin before
    # positive PWM, so commanded time is not the duration of supervision.
    window = (times[2] - times[0] + 1) * 1000
    if (not 0 < elapsed < total <= TEST_MS or total > window or limits["stall_fault_delay_ms"] >= window
            or elapsed > (times[1] - times[0] + 1) * 1000 or total - elapsed > (times[2] - times[1] + 1) * 1000):
        raise ValueError("Fan command intervals inconsistent with uptime or the output test")
    key = fan.lower()
    return {**identity, "scope": "paused_fan_stall_status", "fan": fan, "uptime_s": times,
            "policy": limits, "running_target_pct": running[key]["target_pct"],
            "running_current_pct": running[key]["current_pct"], "rpm": [s[key]["rpm"] for s in samples],
            "starts_before": first["starts"], "running_on_ms": elapsed, "command_on_ms": total,
            "other_counters_unchanged": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("running", type=Path)
    parser.add_argument("fault", type=Path)
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--fan", choices=FANS, required=True)
    args = parser.parse_args()
    try:
        report = compare(read_status(args.before), read_status(args.running), read_status(args.fault),
                         args.board_id, args.fan)
    except (ValueError, OSError, OverflowError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
