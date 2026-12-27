"""Recompute a Founder bench dossier from local originals. Never grant hardware acceptance."""

import argparse
import csv
from datetime import date
import hashlib
import io
import json
from pathlib import Path
import re
from zipfile import BadZipFile
import zlib

import analyze_fan_trace
import analyze_off_trace
import check_reset_trace
import check_rtc_retention
import check_sensor_recovery
from bench_checklist import inventory
from bench_plan import RAILS, STRAPS, TRACE_FIELDS, check_stage_plan, needs_descriptors, require_text, voltage_bands
from compare_actuation_history import CUBE_ID
from configuration_backup import read_receipt, read_verified_backup
from fan_stall_evidence import match_run, read_capture, window
from firmware_image import SHA256_SIZE, read_ota_image, validate_chip_revision, verify_ota_image_data
from record_soak import FOUNDER_OUTPUT_IDS, UINT32_MAX
from verify_soak_update import interrupted_transfer_evidence, verify_handoff, verify_postflight_image

ARCHIVE_ERRORS = (ValueError, KeyError, TypeError, OSError, csv.Error, BadZipFile, RuntimeError, zlib.error, OverflowError)


def local(path):
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"Expected a regular local file at {path}")
    return path


def verdict(*values):
    if "FAIL" in values:
        return "FAIL"
    return "PASS" if values and all(v == "PASS" for v in values) else "INCONCLUSIVE"


def within(low, high, lower, upper):
    if high < lower or low > upper:
        return "FAIL"
    return "PASS" if lower <= low and high <= upper else "INCONCLUSIVE"


def voltages(limits, measured, pins):
    if not isinstance(measured, dict) or measured.keys() != pins:
        raise ValueError("Expected observations for every measurement point")
    result = {}
    for pin, (low, high) in voltage_bands(limits, pins).items():
        reading = measured[pin]
        if not isinstance(reading, list) or len(reading) != 2:
            raise ValueError("Expected voltage and absolute uncertainty")
        value, error = map(analyze_off_trace.measurement, reading)
        if error < 0:
            raise ValueError("Negative voltage uncertainty")
        result[pin] = {"range_v": [format(value - error, "f"), format(value + error, "f")],
                       "limits_v": limits[pin], "verdict": within(value - error, value + error, low, high)}
    return result


def power(_folder, plan, record):
    require_text(record, "u10_enable_circuit")
    if record.get("h2") != "1-2" or record.get("external_power_connected") is not False:
        raise ValueError("USB-only evidence requires H2 1-2 with external power disconnected")
    readings = voltages(plan["limits_v"], record["measured_v"], RAILS)
    return {"readings": readings, "verdict": verdict(*(row["verdict"] for row in readings.values()))}


def log_bytes(path, expected):
    with local(path).open("rb") as stream:
        raw = stream.read(1024 * 1024 + 1)
    if not raw.strip() or len(raw) > 1024 * 1024 or hashlib.sha256(raw).hexdigest() != expected:
        raise ValueError(f"Missing, oversized or mismatched {path.name}")
    return raw


def manual(folder, plan, record):
    require_text(record, "rtc_int_r58_circuit")
    if record.get("entry") != "manual_boot_reset" or record.get("automatic_reset") is not False:
        raise ValueError("Automatic entry cannot establish manual BOOT/RESET recovery")
    release = window(record["reset_release_ms"])
    observed = window(record["simultaneous_measurement_ms"])
    if not observed[0] <= release[0] <= release[1] <= observed[1]:
        raise ValueError("Both strap measurements must cover reset release")
    readings = voltages(plan["limits_v"], record["measured_v"], STRAPS)
    # Restrict automatic recognition to a single plain ESP32-S3 ROM boot.
    # Selection of the manual entry path still requires independent observation.
    log = log_bytes(folder / "rom.log", record["rom_sha256"]).decode("utf-8-sig")
    download = re.search(r"^rst:[^\r\n]*?,boot:0x[0-9a-fA-F]+ \(DOWNLOAD\(USB/UART0\)\)\s*"
                         r"waiting for download\s*\Z", log, re.MULTILINE)
    recognized = (log.lstrip().startswith("ESP-ROM:esp32s3-") and log.count("ESP-ROM:") == 1
                  and log.count("boot:") == 1 and "USB_RESET" not in log and download is not None)
    grade = "PASS" if recognized else "INCONCLUSIVE"
    return {"readings": readings, "rom_download_recognized": recognized,
            "verdict": verdict(grade, *(row["verdict"] for row in readings.values()))}


def snapshots(folder, record, names, *, descriptors=False):
    result = []
    hashes = record.get("descriptor_sha256" if descriptors else "status_sha256")
    if not isinstance(hashes, dict) or hashes.keys() != set(names):
        raise ValueError("Expected original capture hashes for this run")
    for name in names:
        filename = name + ("-descriptors.json" if descriptors else ".json")
        sample, digest = read_capture(local(folder / filename))
        if hashes[name] != digest:
            raise ValueError(f"Different {filename} bytes")
        result.append(sample)
    return result


def rtc(folder, plan, record):
    require_text(record, "reference_clock")
    status = snapshots(folder, record, ("before", "after"))
    duration = plan["min_duration_ms"]
    report = check_rtc_retention.compare(*status, record["cube_id"], reference_ms=record["reference_ms"],
                                         uncertainty_ms=record["uncertainty_ms"], min_duration_ms=duration,
                                         max_error_ms=plan["max_error_ms"])
    # The external interruption is a different interval from the controller clock comparison.
    off, error = record["power_off_ms"], record["power_off_uncertainty_ms"]
    if type(off) is not int or type(error) is not int or not 0 <= error < off:
        raise ValueError("Expected measured power-off interval and absolute uncertainty in ms")
    latest = report["reference_ms"] + report["uncertainty_ms"] - status[1]["uptime_s"] * 1000
    if off - error > latest:
        raise ValueError("Power-off time cannot fit before the new boot")
    grade = within(off - error, off + error, duration, latest)
    return {**report, "power_off_range_ms": [off - error, off + error],
            "verdict": verdict(grade, report["interval_verdict"])}


def recovered_uptime_ms(report):
    # The upper bound starts at the loss second. Adding it back avoids millis() wrap.
    return report["uptime_s"][1] * 1000 + report["loss_to_sample_ms"]["max"]


def interruption(folder, plan, record):
    require_text(record, "intervention", "sensor_id")
    limit, recovery_limit = plan["max_loss_to_sample_ms"], plan["max_reconnect_to_sample_ms"]
    samples = snapshots(folder, record, ("before", "lost", "after"))
    descriptors = None
    if needs_descriptors(plan["source"]):
        descriptors = snapshots(folder, record, ("before", "after"), descriptors=True)
    # Request the full valid interval so a limit crossing is distinct from missing evidence.
    report = check_sensor_recovery.compare(*samples, record["cube_id"], plan["source"], plan["signal"],
                                           descriptors=descriptors, max_loss_to_sample_ms=UINT32_MAX)
    span = report["loss_to_sample_ms"]
    span["limit"] = limit
    loss_second = samples[1]["uptime_s"] * 1000
    recovered_at = recovered_uptime_ms(report)
    reconnect = record["reconnect_uptime_ms"]
    if (not isinstance(reconnect, list) or len(reconnect) != 2 or any(type(t) is not int for t in reconnect)
            or not loss_second + 1000 <= reconnect[0] <= reconnect[1] < recovered_at):
        raise ValueError("Need a reconnect window after the loss second and before the new reading")
    low, high = recovered_at - reconnect[1], recovered_at - reconnect[0]
    report["reconnect_to_sample_ms"] = {"min": low, "max": high, "limit": recovery_limit}
    grade = verdict(within(span["min"], span["max"], 0, limit), within(low, high, 0, recovery_limit))
    if folder.name == "bus":
        before, lost, after = report["i2c_root_scan"]
        fault = (lost["transport_failure_count"] > before["transport_failure_count"]
                 or (before["mux_state"] == "available" and lost["mux_state"] in ("absent", "isolation_required")))
        recovered = (after["completed_count"] > lost["completed_count"]
                     and after["mux_state"] == before["mux_state"])
        report.update(bus_change_observed=fault, new_scan_after_loss=recovered)
        if not (fault and recovered):
            grade = verdict(grade, "INCONCLUSIVE")
    return {**report, "verdict": grade}


def fan(folder, plan, record):
    require_text(record, "load", "intervention")
    levels = plan["levels_pct"]
    window(record["loss_ms"])
    with analyze_off_trace.TraceReader(local(folder / "trace.csv")) as raw, io.TextIOWrapper(
            io.BufferedReader(raw), encoding="utf-8-sig", newline="") as stream:
        report = analyze_fan_trace.analyze(stream, folder.name, levels, record["loss_ms"], plan["max_cutoff_ms"],
                                           plan["max_gap_ms"], plan["time_uncertainty_ms"], plan["min_off_ms"])
        report["trace_sha256"] = raw.digest.hexdigest()
    paths = [local(folder / (name + ".json")) for name in ("record", "before", "running", "fault")]
    report.update(match_run(report, *paths))
    return {**report, "verdict": verdict(report["combined_verdict"], report["electrical_verdict"])}


def reset(folder, plan, record):
    if any(record[key] != plan[key] for key in TRACE_FIELDS):
        raise ValueError("Reset thresholds differ from the test plan")
    paths = [local(folder / name) for name in ("record.json", "before.json", "after.json", "outputs.csv")]
    report = check_reset_trace.check(*paths)
    return {**report, "verdict": report["combined_verdict"]}


def ota(folder, plan, record):
    for name in ("before", "failed", "recovered"):
        log_bytes(folder / (name + ".json"), record["receipt_sha256"][name])
    manifest, *_ = read_verified_backup(local(folder / "backup.zip"))
    before = read_receipt(local(folder / "before.json"))
    post = read_receipt(local(folder / "recovered.json"))
    image = verify_postflight_image(local(folder.parent / "firmware.bin"), post,
                                    require_chip_revision=True, require_running_image=True)
    recovery = verify_handoff(manifest, before, post, image, record["cube_id"], plan["slot"], recovery=True)
    transfer = interrupted_transfer_evidence(manifest, before, recovery, image, local(folder / "failed.json"),
                                              local(folder / "candidate.bin"))
    log_bytes(folder / "sender.log", record["sender_sha256"])
    if record["candidate_sha256"] != transfer["size_matched_local_candidate"]["application_sha256"]:
        raise ValueError("Recorded sender file differs from local OTA candidate")
    moments = [window(record[name]) for name in ("before_ms", "interrupt_ms", "failed_ms", "recovered_ms")]
    if any(a[1] >= b[0] for a, b in zip(moments, moments[1:])):
        raise ValueError("Expected separate capture windows in OTA attempt order")
    channels = plan["channels"]
    with analyze_off_trace.TraceReader(local(folder / "outputs.csv")) as raw, io.TextIOWrapper(
            io.BufferedReader(raw), encoding="utf-8-sig", newline="") as stream:
        cover = [record["before_ms"][0], record["recovered_ms"][1]]
        trace = analyze_off_trace.analyze(stream, [(port, *levels) for port, levels in channels.items()], cover,
                                          plan["max_gap_ms"], plan["time_uncertainty_ms"],
                                          require_all_outputs=True, min_pulse_ms=plan["min_pulse_ms"])
        if raw.digest.hexdigest() != record["trace_sha256"]:
            raise ValueError("OTA trace bytes differ from the archive record")
    return {**recovery, "chip_revision": recovery["checked_chip_revision"],
            "interrupted_transfer": transfer, "trace": trace, "trace_sha256": record["trace_sha256"],
            "sender_log_requires_review": True, "verdict": trace["electrical_verdict"]}


STAGES = {"power": power, "manual": manual, "reset": reset, "rtc": rtc, "sensor": interruption,
          "bus": interruption, "FAN1": fan, "FAN2": fan, "ota": ota}


def check_stage(folder, plan, digest, expected):
    if folder.is_symlink():
        raise ValueError("Expected local stage directories")
    if not folder.exists():
        return {"verdict": "MISSING"}
    name = folder.name
    record, fingerprint = read_capture(local(folder / "record.json"))
    if record.get("cube_id") != expected["cube_id"] or record.get("plan_sha256") != digest:
        raise ValueError("Expected the same board and test plan")
    # A missing stage can still be a draft. Every submitted stage must meet preflight rules.
    check_stage_plan(name, plan.get(name))
    require_text(record, "instrument", "date")
    if date.fromisoformat(record["date"]).isoformat() != record["date"]:
        raise ValueError("Expected the observation date as YYYY-MM-DD")
    report = STAGES[name](folder, plan[name], record)
    if name not in ("power", "manual"):
        identity = report.get("controller", report)
        if any(identity.get(key) != value for key, value in expected.items()):
            raise ValueError("Different board, chip or running application")
    if report.get("record_sha256", fingerprint) != fingerprint:
        raise ValueError("Bench record changed while reading")
    return {**report, "record_sha256": fingerprint, "date": record["date"]}


def load_plan(root, board, *, expected_plan_sha256=None, allow_draft=False):
    plan, digest = read_capture(local(root / "plan.json"))
    if expected_plan_sha256 is not None and digest != expected_plan_sha256:
        raise ValueError("plan.json does not match the independently recorded SHA-256")
    if not allow_draft:
        require_text(plan, "fixture")
    if not CUBE_ID.fullmatch(board) or plan.get("cube_id") != board:
        raise ValueError("Select the commissioned Founder board")
    data = read_ota_image(local(root / "firmware.bin"))
    revision = validate_chip_revision(plan["chip_revision"])
    image = verify_ota_image_data(data, "firmware.bin", chip_revision=revision)
    if not image.get("firmware_version") or image["application_sha256"] != plan.get("application_sha256"):
        raise ValueError("Expected the Founder application declared in the plan")
    expected = dict(cube_id=board, chip_revision=revision, firmware_image_sha256=data[-SHA256_SIZE:].hex(),
                    firmware_elf_sha256=image["firmware_elf_sha256"], firmware_version=image["firmware_version"])
    return plan, digest, image, expected


def checklist(root, board, *, expected_plan_sha256=None):
    plan, digest, image, expected = load_plan(root, board, expected_plan_sha256=expected_plan_sha256,
                                              allow_draft=True)
    return {**expected, "application_sha256": image["application_sha256"], "plan_sha256": digest,
            "scope": "local_founder_bench_checklist", "physical_acceptance": "OPEN",
            **inventory(root, plan, STAGES)}


def independent_runs(stages):
    """Flag ambiguous ordering and report each pair of conflicting originals."""
    conflicts = []
    sensor, bus = stages["sensor"], stages["bus"]
    if "uptime_s" in sensor and "uptime_s" in bus and sensor["boot_session_id"] == bus["boot_session_id"]:
        earlier, later = sorted((sensor, bus), key=lambda run: run["uptime_s"][1])
        recovery = recovered_uptime_ms(earlier)
        next_loss = later["uptime_s"][1] * 1000
        if recovery >= next_loss + 999:
            conflicts.append((("sensor", "bus"), "Sensor and bus runs need distinct loss observations separated by recovery"))
        elif recovery >= next_loss:
            # The second loss could precede recovery within this uptime second.
            later.update(prior_recovery_order_uncertain=True, verdict=verdict(later["verdict"], "INCONCLUSIVE"))
    if "trace_sha256" in stages["ota"] and stages["ota"]["trace_sha256"] == stages["reset"].get("trace_sha256"):
        conflicts.append((("reset", "ota"), "Reset and OTA need independent traces"))
    first, second = [stages[key].get("controller") for key in ("FAN1", "FAN2")]
    if (first and second and first["boot_session_id"] == second["boot_session_id"]
            and max(first["uptime_s"][0], second["uptime_s"][0]) < min(first["uptime_s"][-1], second["uptime_s"][-1])):
        conflicts.append((("FAN1", "FAN2"), "Two simultaneous fan runs cannot establish separate stall responses"))
    return conflicts


def findings(stage):
    """Point to the measurements behind a negative or uncertain local verdict."""
    review = {}
    for pin, reading in stage.get("readings", {}).items():
        if reading["verdict"] != "PASS":
            review[pin] = reading
    for key in ("rom_download_recognized", "bus_change_observed", "new_scan_after_loss"):
        if stage.get(key) is False:
            review[key] = False
    for key in ("loss_to_sample_ms", "reconnect_to_sample_ms"):
        if key in stage and stage[key]["max"] > stage[key]["limit"]:
            review[key] = stage[key]
    if "interval_verdict" in stage and stage["verdict"] != "PASS":
        for key in ("interval_verdict", "signed_error_ms", "max_error_ms", "power_off_range_ms", "min_duration_ms",
                    "before_to_boot_sample_lower_bound_ms"):
            review[key] = stage[key]
    for key in ("prior_recovery_order_uncertain", "post_reset_commands", "timing", "alignment"):
        if stage.get(key) and stage[key] != "consistent":
            review[key] = stage[key]
    trace = stage.get("trace", stage)
    if trace.get("electrical_verdict") in ("FAIL", "INCONCLUSIVE"):
        review["trace_reason"] = trace["reason"]
        if "channels" in trace:
            review["channels"] = {port: row for port, row in trace["channels"].items()
                                  if row["confirmed_on_samples"] or row["ambiguous_samples"]}
    return review


def check(root, board, *, expected_plan_sha256=None, diagnose=False):
    plan, digest, image, expected = load_plan(root, board, expected_plan_sha256=expected_plan_sha256)
    stages = {}
    for name in STAGES:
        try:
            stages[name] = check_stage(root / name, plan, digest, expected)
        except ARCHIVE_ERRORS as error:
            if not diagnose:
                raise ValueError(f"{name}: {error}") from error
            stages[name] = {"verdict": "INVALID", "error": str(error)}
    conflicts = independent_runs(stages)
    if diagnose:
        affected = {stage: reason for pair, reason in conflicts for stage in pair}
        details = {}
        for name, stage in stages.items():
            row = {"verdict": stage["verdict"]}
            if name in affected:
                row.update(verdict="CONFLICT", individual_verdict=stage["verdict"], error=affected[name])
            if "error" in stage:
                row["error"] = stage["error"]
            if review := findings(stage):
                row["review"] = review
            details[name] = row
        return {**expected, "plan_sha256": digest, "scope": "local_founder_bench_diagnostics",
                "stages": details, "physical_acceptance": "OPEN",
                "unresolved": [name for name, row in details.items() if row["verdict"] != "PASS"]}
    if conflicts:
        raise ValueError(conflicts[0][1])
    grades = [row["verdict"] for row in stages.values()]
    outcome = ("FAIL" if "FAIL" in grades else "INCOMPLETE" if "MISSING" in grades
               else "READY_FOR_REVIEW" if verdict(*grades) == "PASS" else "INCONCLUSIVE")
    return {**expected, "application_sha256": image["application_sha256"], "plan_sha256": digest,
            "scope": "local_founder_bench_files", "stages": stages, "evidence_verdict": outcome,
            "physical_acceptance": "OPEN"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--expect-plan-sha256", help="Require the exact plan digest saved at preflight")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--checklist", action="store_true",
                      help="List unfinished plan fields and missing files only. Do not grade evidence.")
    mode.add_argument("--diagnose", action="store_true",
                      help="Collect issues across all submitted stages without granting a dossier verdict.")
    args = parser.parse_args()
    try:
        if args.checklist:
            report = checklist(args.folder, args.board_id, expected_plan_sha256=args.expect_plan_sha256)
        else:
            report = check(args.folder, args.board_id, expected_plan_sha256=args.expect_plan_sha256,
                           diagnose=args.diagnose)
    except ARCHIVE_ERRORS as error:
        parser.exit(2, f"Invalid bench archive: {error}\n")
    print(json.dumps(report, indent=2))
    if args.checklist:
        return 0 if report["checklist_status"] == "FILES_PRESENT" else 2
    if args.diagnose:
        return 2 if report["unresolved"] else 0
    return {"READY_FOR_REVIEW": 0, "FAIL": 1}.get(report["evidence_verdict"], 2)


if __name__ == "__main__":
    raise SystemExit(main())
