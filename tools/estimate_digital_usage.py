"""Estimate fixed-rate digital-load use between two Founder status captures."""

import argparse
from contextlib import closing
import hashlib
import json
import math
import re
import sqlite3
from pathlib import Path

from bench_identity import check_usage_totals, fixture_identity
from firmware_image import valid_elf_fingerprint
from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_AUX_OUTPUT_IDS,
                         STATUS_MAX_BODY, UINT32_MAX, command_usage, parse_controller_json)

DIGITAL = sorted(FOUNDER_AUX_OUTPUT_IDS - FOUNDER_ANALOG_OUTPUT_IDS)
# Direct, non-analog profiles from founderEquipment::profiles.
DIRECT_PROFILES = ("switch", "pump", "valve_pulse", "light_switch", "fan_switch")
MAX_UPTIME_S = 2**63 // 1_000_000


def read_status(path):
    with path.open("rb") as source:
        data = source.read(STATUS_MAX_BODY + 1)
    if len(data) > STATUS_MAX_BODY:
        raise ValueError("Status exceeds the recorder size limit")
    return parse_controller_json(data)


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
            or owners[0].get("profile") not in DIRECT_PROFILES
            or owners[0].get("power_output") is not None
            or any(device.get("power_output") == port for device in equipment if isinstance(device, dict))
            or any(other is not row and other.get("device_slot") == slot
                   for other in rows if isinstance(other, dict))):
        raise ValueError("Ambiguous equipment assignment")
    usage = command_usage(row.get("commanded_usage_since_boot"))
    if usage is None or usage["starts"] == UINT32_MAX:
        raise ValueError("Missing, invalid or saturated command counters")
    check_usage_totals(**usage)
    return (device_id, owners[0]["profile"]), usage


def validate_rates(port, watts, millilitres_per_second):
    if port not in DIGITAL or (watts is None and millilitres_per_second is None):
        raise ValueError("Choose a digital port and supply at least one fixed rate")
    for rate in (watts, millilitres_per_second):
        if rate is not None and (type(rate) not in (int, float) or not math.isfinite(rate) or rate <= 0):
            raise ValueError("Fixed rates must be finite and positive")


def boot_context(status):
    context = fixture_identity(status)
    if "firmware_version" in status:
        version = status["firmware_version"]
        if not isinstance(version, str) or not version.strip():
            raise ValueError("Invalid firmware version")
        context["firmware_version"] = version
    return context


def observed_window(before, after, port):
    first_owner, first = observed_port(before, port)
    last_owner, last = observed_port(after, port)
    for field, pattern in (("boot_session_id", BOOT_SESSION_HEX),
                           ("cube_id", re.compile(r"grova-core-[0-9a-fA-F]{12}"))):
        value = before.get(field)
        if not isinstance(value, str) or not pattern.fullmatch(value) or value != after.get(field):
            raise ValueError(f"Missing or changed {field}")
    elf = before.get("firmware_elf_sha256")
    if not valid_elf_fingerprint(elf) or elf != after.get("firmware_elf_sha256"):
        raise ValueError("Missing or changed firmware_elf_sha256")
    if ("equipment_revision" not in before or boot_context(before) != boot_context(after)
            or first_owner != last_owner):
        raise ValueError("Equipment assignment, revision or running firmware context missing or changed")
    times = [status.get("uptime_s") for status in (before, after)]
    if any(type(value) is not int or not 0 <= value <= MAX_UPTIME_S for value in times) or times[1] <= times[0]:
        raise ValueError("Expected advancing boot uptime")
    elapsed = times[1] - times[0]
    on_ms = last["on_ms"] - first["on_ms"]
    starts = last["starts"] - first["starts"]
    if (not 0 <= on_ms <= (elapsed + 1) * 1000 or starts < 0 or
            any(usage["on_ms"] > (uptime + 1) * 1000 for usage, uptime in zip((first, last), times))):
        raise ValueError("Counter change is inconsistent with the observation window")
    return first_owner, first, last, times


def with_estimates(report, watts, millilitres_per_second):
    on_ms = report["commanded_on_ms"]
    if watts is not None:
        report.update(fixed_power_w=watts, estimated_energy_wh=watts * (on_ms / 3_600_000))
    if millilitres_per_second is not None:
        report.update(fixed_flow_ml_per_s=millilitres_per_second,
                      estimated_volume_ml=millilitres_per_second * (on_ms / 1000))
    if any(isinstance(value, float) and not math.isfinite(value) for value in report.values()):
        raise ValueError("Estimate outside numeric range")
    return report



def ledger_totals(db):
    """Validate every endpoint contributing to the sum, including earlier boots."""
    windows = boots = seconds = gaps = on_ms = starts = 0
    previous_boot = previous = None
    for boot, start, end, first_ms, first_count, last_ms, last_count in db.execute("""
            SELECT boot,start_s,end_s,first_ms,first_starts,last_ms,last_starts
            FROM windows ORDER BY boot,start_s"""):
        if (not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot)
                or any(type(n) is not int for n in (start, end, first_ms, first_count, last_ms, last_count))
                or not 0 <= start < end <= MAX_UPTIME_S or not 0 <= first_count <= last_count < UINT32_MAX
                or not 0 <= first_ms <= last_ms):
            raise ValueError("Invalid stored usage window")
        check_usage_totals(first_count, first_ms)
        check_usage_totals(last_count, last_ms)
        if boot != previous_boot:
            boots += 1
            previous_boot, previous, max_off_ms = boot, None, 0
        if previous is not None:
            gap = start - previous[0]
            if (gap < 0 or first_ms < previous[1] or first_count < previous[2]
                    or (gap == 0 and (first_ms, first_count) != previous[1:])):
                raise ValueError("Overlapping windows or inconsistent counter boundaries")
            gaps += gap
        # Uptime is rounded down to seconds. Off time cannot go backwards
        # by more than that precision relative to ANY earlier observation.
        for uptime, counter in ((start, first_ms), (end, last_ms)):
            off_ms = uptime * 1000 - counter
            if off_ms < max_off_ms - 1000:
                raise ValueError("Cumulative commanded time exceeds elapsed uptime")
            max_off_ms = max(max_off_ms, off_ms)
        previous = (end, last_ms, last_count)
        windows += 1
        seconds += end - start
        on_ms += last_ms - first_ms
        starts += last_count - first_count
    return dict(windows=windows, observed_boots=boots, observed_uptime_s=seconds, gap_uptime_s=gaps,
                commanded_on_ms=on_ms, commanded_starts=starts)


def record_window(path, before, port, owner, first, last, times, watts, flow):
    # A ledger describes one unchanged assignment. Uptime is comparable only within one boot.
    binding = (before["cube_id"], port, *owner, before["firmware_elf_sha256"], before["equipment_revision"])
    boot = before["boot_session_id"]
    start, end = times
    values = (end, first["on_ms"], first["starts"], last["on_ms"], last["starts"])
    with closing(sqlite3.connect(path)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        ledger_id = 0x47525531
        actual_id = db.execute("PRAGMA application_id").fetchone()[0]
        if actual_id != ledger_id:
            if actual_id or db.execute("SELECT 1 FROM sqlite_master LIMIT 1").fetchone():
                raise ValueError("Expected a Founder output usage ledger")
            db.execute(f"PRAGMA application_id={ledger_id}")
            db.execute("CREATE TABLE binding(cube TEXT, port TEXT, device TEXT, profile TEXT, elf TEXT, revision INTEGER)")
            db.execute("INSERT INTO binding VALUES(?,?,?,?,?,?)", binding)
            db.execute("""CREATE TABLE windows(boot TEXT, start_s INTEGER, end_s INTEGER,
                first_ms INTEGER, first_starts INTEGER, last_ms INTEGER, last_starts INTEGER,
                PRIMARY KEY(boot,start_s))""")
        if db.execute("SELECT * FROM binding").fetchmany(2) != [binding]:
            raise ValueError("The output assignment, controller, firmware or equipment revision differs")
        # Old ledgers have no optional identity evidence. Pin it starting
        # with the first validated pair per boot under this checker.
        db.execute("CREATE TABLE IF NOT EXISTS boot_context(boot TEXT PRIMARY KEY, digest BLOB NOT NULL)")
        digest = hashlib.sha256(json.dumps(boot_context(before), sort_keys=True, separators=(",", ":")).encode()).digest()
        db.execute("INSERT OR IGNORE INTO boot_context VALUES(?,?)", (boot, digest))
        if db.execute("SELECT digest FROM boot_context WHERE boot=?", (boot,)).fetchone() != (digest,):
            raise ValueError("Inconsistent controller or running firmware evidence within one boot")
        prior = db.execute("""SELECT end_s,first_ms,first_starts,last_ms,last_starts FROM windows
            WHERE boot=? AND start_s=?""", (boot, start)).fetchone()
        if prior is not None and prior != values:
            raise ValueError("Different observations for a previously recorded window")
        if prior is None:
            db.execute("INSERT INTO windows VALUES(?,?,?,?,?,?,?)", (boot, start, *values))
        return with_estimates(ledger_totals(db), watts, flow)


def estimate(before, after, port, watts=None, millilitres_per_second=None, *, ledger=None):
    validate_rates(port, watts, millilitres_per_second)
    owner, first, last, times = observed_window(before, after, port)
    report = with_estimates(dict(output=port, device_id=owner[0], elapsed_uptime_s=times[1] - times[0],
                                 commanded_on_ms=last["on_ms"] - first["on_ms"],
                                 commanded_starts=last["starts"] - first["starts"]), watts, millilitres_per_second)
    if ledger is not None:
        report["recorded_windows"] = record_window(ledger, before, port, owner, first, last, times,
                                                  watts, millilitres_per_second)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--output", required=True, choices=DIGITAL)
    parser.add_argument("--watts", type=float)
    parser.add_argument("--ml-per-second", type=float)
    parser.add_argument("--ledger", type=Path, help="Accumulate observed, nonoverlapping windows in a local SQLite file")
    args = parser.parse_args()
    try:
        report = estimate(read_status(args.before), read_status(args.after), args.output, args.watts, args.ml_per_second, ledger=args.ledger)
    except (OSError, ValueError, RecursionError, OverflowError, sqlite3.Error) as error:
        parser.exit(1, f"{error}\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
