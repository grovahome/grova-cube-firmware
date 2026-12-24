"""Compare saved Founder clock readings across a power-on boot against an independent interval.

This checks controller timestamps. It cannot establish how long power was off,
battery switchover, or the drift of the isolated RTC.
"""
import argparse
import json
from pathlib import Path

from bench_identity import fixture_identity, read_status
from compare_actuation_history import CUBE_ID
from firmware_image import pause_evidence, valid_elf_fingerprint
from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, UINT32_MAX,
                         exact_zero_readings, reported_analog_setpoints, reports_all_outputs_off)

# Calendar supported by src/controller/rtc_codec.h, 2024 through 2099 UTC.
FIRST_EPOCH, LAST_EPOCH = 1704067200, 4102444799
MAX_INTERVAL_MS = (LAST_EPOCH - FIRST_EPOCH + 1) * 1000


def integer(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"Expected {name} as an integer from {low} to {high}")
    return value


def snapshot(status, board):
    if not isinstance(status, dict) or status.get("cube_id") != board:
        raise ValueError("Expected a local status from the selected board")
    boot = status.get("boot_session_id")
    version = status.get("firmware_version")
    identity = fixture_identity(status)
    if (not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot)
            or not isinstance(version, str) or not version.strip()
            or not valid_elf_fingerprint(status.get("firmware_elf_sha256"))
            or not {"hardware_profile", "firmware_build_env", "chip_revision", "running_slot",
                    "equipment_revision", "firmware_image_sha256"} <= identity.keys()):
        raise ValueError("Incomplete Founder hardware, firmware or boot identity")
    identity.update(firmware_version=version, firmware_elf_sha256=status["firmware_elf_sha256"])
    rest = status.get("rest_mode")
    if (status.get("healthy") is not True or status.get("settings_ok") is not True
            or len(pause_evidence(status, require_healthy=True)) != 3
            or not isinstance(rest, dict) or rest.get("enabled") is not True
            or not reports_all_outputs_off(status)
            or not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Expected healthy saved Pause and zero outputs in both snapshots")
    rtc = status.get("rtc")
    if (not isinstance(rtc, dict) or rtc.get("type") != "RV-3032"
            or any(rtc.get(key) is not True for key in ("enabled", "present", "valid", "last_read_ok",
                                                      "backup_configured"))
            or type(rtc.get("used_for_boot")) is not bool or status.get("time_synced") is not True):
        raise ValueError("Expected valid time and a readable RV-3032 with backup configured")
    integer(status.get("uptime_s"), 0, UINT32_MAX, "uptime_s")
    integer(status.get("epoch_s"), FIRST_EPOCH, LAST_EPOCH, "epoch_s")
    return identity


def boot_reading(after, uncertainty_ms):
    rtc = after["rtc"]
    # A later retry can set used_for_boot. Only the initialization record
    # identifies the original seed. manual_time_available also checks pending SNTP.
    if (after.get("reset_reason") != "POWER_ON" or after.get("time_source") != "rtc"
            or rtc["used_for_boot"] is not True or rtc.get("last_write_ok") is not False
            or after.get("manual_time_available") is not True
            or after.get("manual_time_rtc_available") is not True):
        raise ValueError("Expected a power-on RTC boot still reporting RTC time before NTP")
    sample = rtc.get("boot_sample")
    if not isinstance(sample, dict) or sample.get("backup_configured") is not True:
        raise ValueError("Missing initial RTC boot sample with backup configured")
    stamp = integer(sample.get("epoch_s"), FIRST_EPOCH, LAST_EPOCH, "boot epoch_s")
    uptime_ms = after["uptime_s"] * 1000
    seed_ms = integer(sample.get("uptime_ms"), 0, min(UINT32_MAX, uptime_ms + 999), "boot uptime_ms")
    # The RTC seeds the system clock at a whole second. Status reads the
    # calendar first and uptime separately, possibly over a second boundary.
    advance = (after["epoch_s"] - stamp) * 1000
    # The seed timestamp precedes settimeofday. The later uptime read
    # sets a hard upper bound independent of external reference precision.
    elapsed = uptime_ms - seed_ms
    if advance < 0 or advance >= elapsed + 1000 or advance < elapsed - 1000 - uncertainty_ms:
        raise ValueError("Clock advance since RTC boot is inconsistent with uptime")
    return {"epoch_s": stamp, "uptime_ms": seed_ms, "backup_configured": True}


def compare(before, after, board, *, reference_ms, uncertainty_ms, min_duration_ms, max_error_ms):
    if not isinstance(board, str) or not CUBE_ID.fullmatch(board):
        raise ValueError("Expected a Founder board ID")
    integer(reference_ms, 1, MAX_INTERVAL_MS, "reference-ms")
    integer(uncertainty_ms, 0, reference_ms - 1, "uncertainty-ms")
    integer(min_duration_ms, 1, MAX_INTERVAL_MS, "min-duration-ms")
    integer(max_error_ms, 0, MAX_INTERVAL_MS, "max-error-ms")
    identity = snapshot(before, board)
    if snapshot(after, board) != identity:
        raise ValueError("Founder hardware, firmware, slot or equipment revision changed")
    if before["boot_session_id"] == after["boot_session_id"]:
        raise ValueError("Expected two different boot sessions")
    if (before.get("time_source") != "ntp" or before["rtc"].get("last_write_ok") is not True
            or before.get("manual_time_available") is not False
            or before.get("manual_time_rtc_available") is not False):
        raise ValueError("Expected initial NTP time and a successful RTC write")
    seed = boot_reading(after, uncertainty_ms)
    # Do not credit time spent collecting the second status after RTC seeding.
    # Round up the second boot's age and down the measured reference interval.
    after_age_ms = after["uptime_s"] * 1000
    if after_age_ms >= reference_ms + uncertainty_ms:
        raise ValueError("Second boot uptime cannot fit inside the reference interval")
    minimum_span = max(0, reference_ms - uncertainty_ms - (after_age_ms + 1000 - seed["uptime_ms"]))
    # The two status epochs are floored to whole seconds. Their difference
    # can err by up to one second in either direction. Reference uncertainty
    # also covers the combined skew between the captures and their readings.
    advance_ms = (after["epoch_s"] - before["epoch_s"]) * 1000
    error = advance_ms - reference_ms
    margin = 1000 + uncertainty_ms
    if abs(error) - margin > max_error_ms:
        verdict = "FAIL"
    elif minimum_span >= min_duration_ms and abs(error) + margin <= max_error_ms:
        verdict = "PASS"
    else:
        verdict = "INCONCLUSIVE"
    return {
        "scope": "controller_clock_between_status_snapshots", "interval_verdict": verdict,
        "cube_id": board, **identity, "paused_zero_endpoints": True,
        "boot_session_id": [before["boot_session_id"], after["boot_session_id"]],
        "uptime_s": [before["uptime_s"], after["uptime_s"]],
        "epoch_s": [before["epoch_s"], after["epoch_s"]], "time_source": ["ntp", "rtc"],
        "reset_reason_after": after["reset_reason"], "rtc_boot_sample": seed,
        "reference_ms": reference_ms, "uncertainty_ms": uncertainty_ms,
        "before_to_boot_sample_lower_bound_ms": minimum_span, "min_duration_ms": min_duration_ms,
        "controller_advance_ms": advance_ms, "epoch_resolution_ms": 1000,
        "signed_error_ms": {"min": error - margin, "max": error + margin}, "max_error_ms": max_error_ms,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path, help="Local status on NTP after a successful RTC write")
    parser.add_argument("after", type=Path, help="Local status on a new power-on boot while still on RTC time")
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--reference-ms", required=True, type=int,
                        help="Independently measured time between the two status captures")
    parser.add_argument("--uncertainty-ms", required=True, type=int,
                        help="Total uncertainty of that interval including both readings and capture skew")
    parser.add_argument("--min-duration-ms", required=True, type=int,
                        help="Minimum span from the first status to the RTC boot sample, including powered time")
    parser.add_argument("--max-error-ms", required=True, type=int,
                        help="Maximum absolute difference between controller advance and reference interval")
    args = parser.parse_args()
    try:
        report = compare(read_status(args.before), read_status(args.after), args.board_id,
                         reference_ms=args.reference_ms, uncertainty_ms=args.uncertainty_ms,
                         min_duration_ms=args.min_duration_ms, max_error_ms=args.max_error_ms)
    except (ValueError, OSError, OverflowError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["interval_verdict"]]


if __name__ == "__main__":
    raise SystemExit(main())
