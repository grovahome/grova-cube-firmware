"""Estimate fixed-rate digital-load use between two Founder status captures."""

import argparse
import json
import math
import re
from pathlib import Path

from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_AUX_OUTPUT_IDS,
                         SHA256_HEX, STATUS_MAX_BODY, UINT32_MAX, command_usage)

DIGITAL = sorted(FOUNDER_AUX_OUTPUT_IDS - FOUNDER_ANALOG_OUTPUT_IDS)


def read_status(path):
    with path.open("rb") as source:
        data = source.read(STATUS_MAX_BODY + 1)
    if len(data) > STATUS_MAX_BODY:
        raise ValueError("Status exceeds the recorder size limit")
    return json.loads(data)


def observed_port(status, port):
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    rows = status.get("outputs")
    matches = [row for row in rows if isinstance(row, dict) and row.get("id") == port] if isinstance(rows, list) else []
    if len(matches) != 1:
        raise ValueError("Missing or ambiguous port")
    row = matches[0]
    slot = row.get("device_slot")
    if (row.get("kind") != "switch" or row.get("assigned") is not True or
            type(slot) is not int or not 0 <= slot < 5):
        raise ValueError("Expected an assigned digital switch")
    device_id = f"dev{slot + 1}"
    equipment = status.get("equipment")
    if not isinstance(equipment, list):
        raise ValueError("Missing equipment inventory")
    owners = [device for device in equipment if isinstance(device, dict)
              and (device.get("id") == device_id or device.get("output") == port)]
    if (len(owners) != 1 or owners[0].get("id") != device_id or owners[0].get("output") != port
            or not isinstance(owners[0].get("profile"), str) or not owners[0]["profile"]):
        raise ValueError("Ambiguous equipment assignment")
    usage = command_usage(row.get("commanded_usage_since_boot"))
    if usage is None or usage["starts"] == UINT32_MAX:
        raise ValueError("Missing, invalid or saturated command counters")
    return (device_id, owners[0]["profile"]), usage


def estimate(before, after, port, watts=None, millilitres_per_second=None):
    if port not in DIGITAL or (watts is None and millilitres_per_second is None):
        raise ValueError("Choose a digital port and supply at least one fixed rate")
    for rate in (watts, millilitres_per_second):
        if rate is not None and (type(rate) not in (int, float) or not math.isfinite(rate) or rate <= 0):
            raise ValueError("Fixed rates must be finite and positive")
    first_owner, first = observed_port(before, port)
    last_owner, last = observed_port(after, port)
    for field, pattern in (("boot_session_id", BOOT_SESSION_HEX), ("firmware_elf_sha256", SHA256_HEX),
                           ("cube_id", re.compile(r"grova-core-[0-9a-fA-F]{12}"))):
        value = before.get(field)
        if not isinstance(value, str) or not pattern.fullmatch(value) or value != after.get(field):
            raise ValueError(f"Missing or changed {field}")
    revisions = [status.get("equipment_revision") for status in (before, after)]
    if (any(type(value) is not int or not 0 <= value <= UINT32_MAX for value in revisions)
            or revisions[0] != revisions[1] or first_owner != last_owner):
        raise ValueError("Equipment revision or assignment changed")
    times = [status.get("uptime_s") for status in (before, after)]
    if any(type(value) is not int or not 0 <= value <= 2**63 // 1_000_000 for value in times) or times[1] <= times[0]:
        raise ValueError("Expected advancing boot uptime")
    elapsed = times[1] - times[0]
    on_ms = last["on_ms"] - first["on_ms"]
    starts = last["starts"] - first["starts"]
    if (not 0 <= on_ms <= (elapsed + 1) * 1000 or starts < 0 or
            any(usage["on_ms"] > (uptime + 1) * 1000 for usage, uptime in zip((first, last), times))):
        raise ValueError("Counter change is inconsistent with the observation window")
    report = {"output": port, "device_id": first_owner[0], "elapsed_uptime_s": elapsed,
              "commanded_on_ms": on_ms, "commanded_starts": starts}
    if watts is not None:
        report.update(fixed_power_w=watts, estimated_energy_wh=watts * (on_ms / 3_600_000))
    if millilitres_per_second is not None:
        report.update(fixed_flow_ml_per_s=millilitres_per_second,
                      estimated_volume_ml=millilitres_per_second * (on_ms / 1000))
    if any(isinstance(value, float) and not math.isfinite(value) for value in report.values()):
        raise ValueError("Estimate outside numeric range")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--output", required=True, choices=DIGITAL)
    parser.add_argument("--watts", type=float)
    parser.add_argument("--ml-per-second", type=float)
    args = parser.parse_args()
    try:
        report = estimate(read_status(args.before), read_status(args.after), args.output, args.watts, args.ml_per_second)
    except (OSError, ValueError, RecursionError, OverflowError) as error:
        parser.exit(1, f"{error}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
