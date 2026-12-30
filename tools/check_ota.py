"""Check a paused Founder bench controller around an OTA update."""

import argparse
from http.client import HTTPConnection, HTTPException, HTTPSConnection
from ipaddress import IPv4Address
import json
from pathlib import Path
import re
from socket import AF_INET, SOCK_STREAM, getaddrinfo
import time
from urllib.parse import urlencode, urlsplit
from zipfile import BadZipFile

from analyze_pump_trace import port_counters
from bench_identity import check_usage_totals
from configuration_backup import (
    DASHBOARD_LAYOUT_MAX_BYTES, dashboard_layout_digest, read_climate_inputs, read_climate_targets,
    read_display_geometry, read_history_limit, read_hostname_prefix, read_mqtt_inputs, read_rtc_enabled, read_schedule_timezone,
    validate_equipment_export, validate_hostname_prefix, virtual_sensor_digest, write_backup,
)
from firmware_image import (FOUNDER_OTA_SLOT_BYTES, FOUNDER_VERSION, SHA256_SIZE, check_image_revision, chip_revision_range,
                            pause_evidence, publisher_evidence, read_ota_image, running_image_evidence, transfer_size,
                            valid_elf_fingerprint, validate_chip_revision, verify_ota_image_data)
from record_soak import (BOOT_SESSION_HEX, OTA_SLOTS, SHA256_HEX, STATUS_MAX_BODY, STATUS_PATH, UINT32_MAX,
                         FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_OUTPUT_IDS, FOUNDER_PROFILE, ResponseBodyError,
                         bounded_chunks, command_usage, cutoff_timing, equipment_digest, exact_zero_readings,
                         json_digest, parse_controller_json, reported_analog_setpoints, reported_output_usage,
                         reports_all_outputs_off)


EQUIPMENT_PATH = "/api/v1/configuration"
VIRTUAL_SENSORS_PATH = "/api/v1/virtual-sensors/configuration"
DASHBOARD_LAYOUT_PATH = "/api/v1/dashboard/layout"
BACKUP_MAX_BYTES = 16 * 1024
OTA_ERRORS = ("AUTH", "BEGIN", "CONNECT", "RECEIVE", "END", "PAUSE", "TARGET", "IMAGE", "UNKNOWN")


RESTORE_PREVIEW_PATH = "/api/v1/configuration/restore/preview"


REDUNDANCY_PREVIEW_PATH = "/api/v1/sensors/redundancy/preview"
SENSOR_DESCRIPTORS_PATH = "/api/v1/sensors/descriptors"
IDENTIFIED_HISTORY_PATH = "/api/v1/history?identity=1"


def controller_origin(origin):
    url = urlsplit(origin)
    if (url.scheme not in ("http", "https") or not url.hostname or
            url.username is not None or url.password is not None or
            url.path not in ("", "/") or url.query or url.fragment):
        raise ValueError("Provide the HTTP origin of the intended controller")
    return url


def local_name_target(origin, board_id, label):
    if not label or not re.fullmatch(r"grova-core-[A-Fa-f0-9]{12}", board_id):
        raise ValueError("--verify-local-name requires --expect-ota-hostname and a Founder ID")
    prefix, _, suffix = label.rpartition("-")
    if not prefix or suffix != board_id[-12:].upper():
        raise ValueError("Expected hostname must end with the board MAC suffix")
    if prefix != "GROVA":
        validate_hostname_prefix(prefix)
    url = controller_origin(origin)
    try:
        address = IPv4Address(url.hostname)
    except ValueError as error:
        raise ValueError("--verify-local-name requires a literal IPv4 origin") from error
    if address.is_unspecified or address.is_multicast or address.is_reserved or url.port == 0:
        raise ValueError("Expected a unicast controller origin")
    return str(address)


def check_local_resolution(label, address):
    # Use only the caller-specified numeric origin for HTTP. Never choose
    # a destination from an ambiguous or cached discovery result.
    answers = getaddrinfo(label + ".local.", None, AF_INET, SOCK_STREAM)
    if {answer[4][0] for answer in answers} != {address}:
        raise ValueError("Expected the local hostname to resolve only to the controller IPv4 address")


def request_json(origin, path, max_bytes=STATUS_MAX_BODY, *, preview=None, history_series=None):
    url = controller_origin(origin)
    connection_type = HTTPSConnection if url.scheme == "https" else HTTPConnection
    connection = connection_type(url.hostname, url.port, timeout=5)
    source = {STATUS_PATH: "Status", EQUIPMENT_PATH: "Equipment export",
              VIRTUAL_SENSORS_PATH: "Virtual sensor export", DASHBOARD_LAYOUT_PATH: "Dashboard layout",
              RESTORE_PREVIEW_PATH: "Restore preview", REDUNDANCY_PREVIEW_PATH: "Sensor redundancy preview",
              SENSOR_DESCRIPTORS_PATH: "Sensor descriptors", IDENTIFIED_HISTORY_PATH: "Live history"}[path]
    started = time.monotonic()
    try:
        if preview is None:
            if history_series is not None:
                if path != IDENTIFIED_HISTORY_PATH:
                    raise ValueError("Expected the identified history route")
                source_id, signal = history_series
                path += "&" + urlencode({"sample_ages": 1, "source": source_id, "signal": signal})
            connection.request("GET", path)
        else:
            if path not in (RESTORE_PREVIEW_PATH, REDUNDANCY_PREVIEW_PATH):
                raise ValueError("Expected a read-only preview route")
            body = json.dumps(preview, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()
            if len(body) > BACKUP_MAX_BYTES:
                raise ValueError("Preview request exceeds 16 KiB")
            connection.request("POST", path, body, {"Content-Type": "application/json",
                                                    "Origin": origin.rstrip("/")})
        with connection.getresponse() as response:
            if response.status != 200:
                raise ValueError(f"{source} returned HTTP {response.status}")
            try:
                body = b"".join(bounded_chunks(response, max_bytes, started))
            except ResponseBodyError as error:
                if str(error) == "body_limit":
                    raise ValueError(f"{source} exceeds {max_bytes // 1024} KiB") from error
                raise ValueError(f"{source} response failed: {error}") from error
            return parse_controller_json(body.decode("utf-8"))
    finally:
        connection.close()


def get_status(origin):
    return request_json(origin, STATUS_PATH)


def failure_evidence(status, *, expected_ota_error=None, after_ota_failure_count=None,
                     require_partial_ota_transfer=False):
    """Validate optional failure fields in a status snapshot or a saved receipt."""
    report = {}
    error = status.get("ota_last_error")
    if expected_ota_error is not None and error != expected_ota_error:
        raise ValueError("Last OTA error does not match the expected phase")
    if "ota_last_error" in status:
        if error not in OTA_ERRORS:
            raise ValueError("Invalid OTA error phase")
        report["ota_last_error"] = error
    failures = status.get("ota_failure_count")
    valid_failures = type(failures) is int and 0 <= failures < 2**32
    if after_ota_failure_count is not None and (not valid_failures or failures <= after_ota_failure_count):
        raise ValueError("OTA failure count did not increase")
    # Legacy firmware can report the last phase without a counter. Once
    # available, the counter and phase refer to the same boot and callback.
    if "ota_failure_count" in status:
        if not valid_failures or (failures > 0) != ("ota_last_error" in status):
            raise ValueError("Inconsistent OTA failure count and phase")
        report["ota_failure_count"] = failures
    progress = status.get("ota_last_failed_transfer")
    partial = False
    if "ota_last_failed_transfer" in status:
        if not isinstance(progress, dict):
            raise ValueError("Malformed failed OTA transfer")
        written, total = progress.get("written_bytes"), progress.get("total_bytes")
        if (type(written) is not int or type(total) is not int or not 0 < total < 2**32 or not 0 <= written <= total
                or error not in ("CONNECT", "RECEIVE", "END", "IMAGE")
                or (error == "CONNECT" and written != 0)
                or (error == "IMAGE" and written != total) or not valid_failures or failures == 0):
            raise ValueError("Inconsistent failed OTA transfer")
        report["ota_last_failed_transfer"] = {"written_bytes": written, "total_bytes": total}
        partial = 0 < written < total
    if require_partial_ota_transfer and not partial:
        raise ValueError("Expected a failed OTA transfer with partial write progress")
    if "size_matched_local_candidate" in status:
        # Archived size comparisons identify only the local file. Never
        # copy a controller-supplied claim into a newly captured receipt.
        candidate = status["size_matched_local_candidate"]
        if (not partial or failures == UINT32_MAX or not isinstance(candidate, dict)
                or type(candidate.get("application_bytes")) is not int
                or candidate["application_bytes"] <= 0
                or transfer_size(status, candidate) != progress["total_bytes"]
                or not valid_elf_fingerprint(candidate.get("firmware_elf_sha256"))
                or not valid_elf_fingerprint(candidate.get("application_sha256"))):
            raise ValueError("Inconsistent local candidate evidence for a partial OTA transfer")
        version = candidate.get("firmware_version")
        if "firmware_version" in candidate and (
                not isinstance(version, str) or not version.isascii()
                or not FOUNDER_VERSION.fullmatch(version.encode("ascii") + b"\0")):
            raise ValueError("Invalid firmware version in local candidate evidence")
        # The image parser emits this field only for a tag following the
        # version. Dict equality alone would also accept JSON 1 or 1.0.
        if "supports_plan_ledger_v3" in candidate and (
                version is None or candidate["supports_plan_ledger_v3"] is not True):
            raise ValueError("Invalid plan reader tag in local candidate evidence")
        if publisher_evidence(candidate) and candidate.get("supports_plan_ledger_v3") is not True:
            raise ValueError("Missing plan reader in signed candidate evidence")
    return report


def idle_counters(record, *, live=False):
    """Normalize one paused snapshot. Only equal counters within one boot establish continuity."""
    if (not isinstance(record.get("boot_session_id"), str) or not BOOT_SESSION_HEX.fullmatch(record["boot_session_id"])
            or not valid_elf_fingerprint(record.get("firmware_elf_sha256"))):
        raise ValueError("Idle counters require a boot session and ELF fingerprint")
    data = record if live else record.get("idle_counters")
    if not isinstance(data, dict):
        raise ValueError("Missing idle counters")
    usage = reported_output_usage(data) if live else data.get("output_command_usage")
    if not isinstance(usage, dict) or set(usage) != FOUNDER_OUTPUT_IDS:
        raise ValueError("Idle counters require all seven output ports")
    normalized = {}
    for port, entry in usage.items():
        values = command_usage(entry)
        if not values or values["starts"] == UINT32_MAX:
            raise ValueError(f"Invalid or saturated usage counters at {port}")
        check_usage_totals(**values)
        normalized[port] = values
    ports = port_counters(data)
    timing = cutoff_timing(data["timed_digital_cutoff"])
    if ports:
        if any(row["deadline_count"] > normalized[name]["starts"] for name, row in ports.items()):
            raise ValueError("Timed expirations exceed recorded starts")
        timing["outputs"] = ports
    return {"output_command_usage": normalized, "timed_digital_cutoff": timing}


def local_record_evidence(record):
    """Keep optional storage checks separate from restorable backup scopes."""
    evidence = {}
    if "pump_records" in record:
        records = record["pump_records"]
        schemas = {"manual_events": (0, 1), "scheduled_runs": (0, 2, 3), "pump_budget": (0, 1)}
        checks = record.get("equipment_storage_checks", {})
        if (not isinstance(records, dict) or records.keys() != schemas.keys() or not isinstance(checks, dict)
                or not isinstance(record.get("boot_session_id"), str)
                or not BOOT_SESSION_HEX.fullmatch(record["boot_session_id"])
                or not valid_elf_fingerprint(record.get("firmware_elf_sha256"))):
            raise ValueError("Incomplete pump record or boot identity evidence")
        for name, allowed in schemas.items():
            pair = records[name]
            if (not isinstance(pair, list) or len(pair) != 2 or type(pair[0]) is not int or pair[0] not in allowed
                    or type(pair[1]) is not int or not 0 <= pair[1] <= UINT32_MAX or (not pair[0] and pair[1])
                    or checks.get(name, True) is not True or checks.get("storage", True) is not True):
                raise ValueError(f"Unverified pump record at {name}")
        evidence["pump_records"] = records
    if "oled_language" in record:
        if record["oled_language"] not in ("de", "en"):
            raise ValueError("Invalid OLED language")
        evidence["oled_language"] = record["oled_language"]
    checks = record.get("settings_checks", {})
    has_profiles = isinstance(checks, dict) and "sensor_profiles" in checks
    if "local_records" not in record and not has_profiles:
        return evidence
    saved = record.get("local_records")
    required = {"profile_phase", "usage_meters", "sensor_offsets"}
    # Receipts retain the pairs without the detailed settings checks. Legacy devices report three.
    if has_profiles or (isinstance(saved, dict) and "sensor_profiles" in saved):
        required.add("sensor_profiles")
    if not isinstance(saved, dict) or saved.keys() != required:
        raise ValueError("Incomplete local record evidence")
    for name, pair in saved.items():
        if (not isinstance(pair, list) or len(pair) != 2 or
                any(type(n) is not int or not 0 <= n < 2**32 for n in pair) or
                (pair[0] == 0 and pair[1] != 0)):
            raise ValueError(f"Unverified local record at {name}")
    return {**evidence, "local_records": saved}


def saved_progress(status):
    """Summarize the paused RAM state separately from durable record checksums."""
    records = local_record_evidence(status).get("local_records")
    if not records:
        raise ValueError("Missing local records for saved progress")
    phase, meters = status.get("profile_phase"), status.get("usage_meters")
    for name, section in (("profile_phase", phase), ("usage_meters", meters)):
        if (not isinstance(section, dict) or section.get("settings_ok") is not True or
                type(section.get("revision")) is not int or section["revision"] != records[name][0]):
            raise ValueError(f"Missing or inconsistent local progress at {name}")
    count = phase.get("count")
    if type(count) is not int or not 0 <= count <= 16 or (count and not phase["revision"]):
        raise ValueError("Invalid phase count")
    phase_fields = ("revision", "settings_ok", "count")
    if count:
        seconds = phase.get("saved_active_s")
        if (type(seconds) is not int or not 0 <= seconds < 2**32 or
                type(phase.get("active_s")) is not int or phase["active_s"] != seconds or
                phase.get("unsaved") is not False or phase.get("counting") is not False or
                type(phase.get("armed")) is not bool):
            raise ValueError("Phase time is running, unsaved or unavailable")
        phase_fields += ("armed", "counting", "unsaved", "active_s", "saved_active_s")
    elif any(key in phase for key in ("armed", "counting", "unsaved", "active_s", "saved_active_s")):
        raise ValueError("Unexpected progress without a phase plan")
    items = meters.get("items")
    if not isinstance(items, list) or len(items) > 3 or (items and not meters["revision"]):
        raise ValueError("Invalid meter list")
    ports = {}
    for item in items:
        port = item.get("output") if isinstance(item, dict) else None
        if (port not in ("OUT12_1", "OUT5_1", "OUT12_2") or port in ports or
                item.get("state") not in ("counting", "saved")):
            raise ValueError("Unverified usage meter")
        for field, limit in (("on_ms", 2**53), ("starts", 2**32 - 1)):
            current = item.get(field)
            saved = item.get("saved_" + field)
            if type(current) is not int or type(saved) is not int or not 0 <= current < limit or current != saved:
                raise ValueError("Meter totals are unsaved or unavailable")
        check_usage_totals(starts=item["starts"], on_ms=item["on_ms"])
        ports[port] = {key: item[key] for key in ("output", "state", "on_ms", "saved_on_ms", "starts", "saved_starts")}
    return {"profile_phase": {key: phase[key] for key in phase_fields},
            "usage_meters": {"revision": meters["revision"], "settings_ok": True,
                             "items": [ports[port] for port in sorted(ports)]}}


def checked_progress(receipt):
    progress = receipt.get("local_progress")
    if not isinstance(progress, dict) or set(progress) != {"profile_phase", "usage_meters"}:
        raise ValueError("Missing local progress evidence")
    return saved_progress({**progress, "local_records": receipt.get("local_records")})


def check_founder_target(record, *, allow_missing_build=False):
    # Older receipts kept only the hardware profile. Live status must
    # always supply the build target as well.
    check_build = not allow_missing_build or "firmware_build_env" in record
    if (record.get("hardware_profile") != FOUNDER_PROFILE or
            (check_build and record.get("firmware_build_env") != FOUNDER_PROFILE)):
        raise ValueError("Expected the Founder S3 hardware profile and build environment")


def preflight_evidence(receipt, *, require_slot=False):
    """Validate the optional safety observations shared by both offline consumers."""
    check_founder_target(receipt, allow_missing_build=True)
    if any(receipt.get(key) is not True for key in ("ota_ready", "paused", "all_outputs_off")):
        raise ValueError("Capture lacks a paused Founder ready for OTA with all outputs off")
    flags = pause_evidence(receipt, require_healthy="healthy" in receipt or "settings_ok" in receipt)
    running_image_evidence(receipt)
    failure_evidence(receipt)
    if "idle_counters" in receipt:
        idle_counters(receipt)
    evidence = local_record_evidence(receipt)
    evidence.update(publisher_evidence(receipt))
    # check_ota emits the health pair together and analog evidence separately.
    # Neither optional check can be inferred from the seven duty readings.
    if "healthy" in receipt or "settings_ok" in receipt:
        if receipt.get("healthy") is not True or receipt.get("settings_ok") is not True:
            raise ValueError("Capture receipt has incomplete or unsuccessful health checks")
        evidence["preflight_health_checked"] = True
    if "analog_setpoints_v" in receipt:
        if not exact_zero_readings(receipt["analog_setpoints_v"], FOUNDER_ANALOG_OUTPUT_IDS):
            raise ValueError("Capture receipt lacks two reported zero analog setpoints")
        evidence["preflight_analog_zero_checked"] = True
    if "firmware_ota" in receipt or require_slot:
        ota = receipt.get("firmware_ota")
        if not isinstance(ota, dict) or ota.get("running_slot") not in OTA_SLOTS:
            raise ValueError("Capture receipt lacks a valid running slot")
        if "sdk_only" in ota:
            if ota["sdk_only"] is not True or ota.get("state") != "valid" or "acceptance" in ota:
                raise ValueError("Inconsistent SDK-only preflight evidence")
            evidence["preflight_sdk_state_checked"] = True
        elif "state" in ota or "acceptance" in ota:
            if ota.get("state") != "valid" or ota.get("acceptance") != "accepted":
                raise ValueError("Capture receipt has inconsistent OTA acceptance evidence")
            evidence["preflight_acceptance_checked"] = True
        evidence["preflight_running_slot"] = ota["running_slot"]
    return flags, evidence


def check_status(status, board_id, revision, expected_elf, *, expected_slot=None,
                 expected_boot_session=None, previous_boot_session=None, require_accepted=False, require_valid_slot=False,
                 require_healthy=False, require_virtual_settings=False, expected_ota_error=None,
                 after_ota_failure_count=None, require_zero_analog_setpoints=False, require_partial_ota_transfer=False,
                 expected_ota_hostname=None, expected_image=None, require_running_image=False):
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    if status.get("cube_id") != board_id:
        raise ValueError("Board ID does not match")
    check_founder_target(status)
    if status.get("ota_ready") is not True:
        raise ValueError("Controller is not ready for OTA")
    if require_healthy and (status.get("healthy") is not True or status.get("settings_ok") is not True):
        raise ValueError("Controller must report healthy operation and valid settings")
    rest = status.get("rest_mode")
    if not isinstance(rest, dict) or rest.get("enabled") is not True or not reports_all_outputs_off(status):
        raise ValueError("Expected Pause and seven reported zero outputs")
    actual_revision = status.get("equipment_revision")
    if type(actual_revision) is not int or actual_revision != revision:
        raise ValueError("Equipment revision does not match")
    version = status.get("firmware_version")
    if not isinstance(version, str) or not version.strip():
        raise ValueError("Firmware version unavailable")
    fingerprint = status.get("firmware_elf_sha256")
    if "firmware_elf_sha256" in status:
        if not valid_elf_fingerprint(fingerprint):
            raise ValueError("Invalid firmware ELF SHA-256")
        fingerprint = fingerprint.lower()
    if expected_elf is not None and fingerprint != expected_elf:
        raise ValueError("Firmware ELF SHA-256 does not match")
    boot_session = status.get("boot_session_id")
    if "boot_session_id" in status and (not isinstance(boot_session, str) or
                                        not BOOT_SESSION_HEX.fullmatch(boot_session)):
        raise ValueError("Invalid boot session ID")
    if expected_boot_session is not None and expected_boot_session != boot_session:
        raise ValueError("Boot session ID does not match")
    if previous_boot_session is not None:
        if boot_session is None:
            raise ValueError("Boot session ID unavailable to prove a new boot")
        if boot_session == previous_boot_session:
            raise ValueError("Controller is still in the preflight boot session")
    report = {
        "cube_id": board_id,
        "hardware_profile": FOUNDER_PROFILE,
        "firmware_build_env": status["firmware_build_env"],
        "firmware_version": version,
        "firmware_elf_sha256": fingerprint,
        "equipment_revision": revision,
        "ota_ready": True,
        "paused": True,
        "all_outputs_off": True,
        **pause_evidence(status, require_healthy=require_healthy),
        **local_record_evidence(status),
        **publisher_evidence(status),
        **running_image_evidence(status, expected=expected_image, required=require_running_image),
    }
    if "chip_revision" in status:
        report["chip_revision"] = validate_chip_revision(status["chip_revision"])
    if expected_ota_hostname is not None:
        prefix = read_hostname_prefix(status)
        if not re.fullmatch(r"grova-core-[A-Fa-f0-9]{12}", board_id):
            raise ValueError("Verified saved OTA hostname prefix and Founder identity required")
        label = (prefix or "GROVA") + "-" + board_id[-12:].upper()
        if label != expected_ota_hostname or status.get("ota_hostname") != label:
            raise ValueError("Saved and active OTA hostname must match the expected board label")
        report.update(ota_hostname=label, ota_hostname_prefix=prefix, ota_hostname_settings_ok=True)
    if require_zero_analog_setpoints:
        setpoints = reported_analog_setpoints(status)
        if not exact_zero_readings(setpoints, FOUNDER_ANALOG_OUTPUT_IDS):
            raise ValueError("Expected zero setpoints for both analog outputs")
        report["analog_setpoints_v"] = setpoints
    if boot_session is not None:
        report["boot_session_id"] = boot_session
    if require_healthy:
        report.update(healthy=True, settings_ok=True)
    report.update(failure_evidence(status, expected_ota_error=expected_ota_error,
                                   after_ota_failure_count=after_ota_failure_count,
                                   require_partial_ota_transfer=require_partial_ota_transfer))
    if require_virtual_settings:
        virtual = status.get("virtual_sensors")
        virtual_revision = virtual.get("revision") if isinstance(virtual, dict) else None
        if (type(virtual_revision) is not int or not 0 <= virtual_revision < 2**32 or
                virtual.get("settings_ok") is not True):
            raise ValueError("Valid virtual sensor settings and revision are required")
        report["virtual_sensors_revision"] = virtual_revision
    ota = status.get("firmware_ota")
    slot = ota.get("running_slot") if isinstance(ota, dict) else None
    if slot in OTA_SLOTS:
        if expected_slot is not None and slot != expected_slot:
            raise ValueError(f"Running OTA slot does not match: expected {expected_slot}, got {slot}")
        boot = {"running_slot": slot}
        if require_accepted or require_valid_slot:
            if "sdk_only" in ota:
                raise ValueError("sdk_only belongs to the saved receipt, not the board status")
            if (require_accepted or "acceptance" in ota) and ota.get("acceptance") != "accepted":
                raise ValueError("Running application has not reported OTA acceptance")
            if ota.get("state") != "valid":
                raise ValueError("SDK OTA boot state is not valid")
            boot["state"] = ota["state"]
            if "acceptance" in ota:
                boot["acceptance"] = ota["acceptance"]
            else:
                boot["sdk_only"] = True
        report["firmware_ota"] = boot
    elif expected_slot is not None or require_accepted or require_valid_slot:
        raise ValueError("Running OTA slot unavailable or invalid")
    return report


RESET_REASONS = ("POWER_ON", "EXTERNAL", "SOFTWARE", "PANIC", "INTERRUPT_WATCHDOG",
                 "TASK_WATCHDOG", "WATCHDOG", "DEEP_SLEEP", "BROWNOUT", "SDIO", "UNKNOWN")


def boot_nvs(snapshot):
    counters = snapshot.get("boot_nvs")
    if (not isinstance(counters, dict) or
            set(counters) != {"used_entries", "free_entries", "total_entries", "namespace_count"} or
            any(type(n) is not int or not 0 <= n < 2**32 for n in counters.values()) or
            not counters["total_entries"] or counters["namespace_count"] > counters["used_entries"] or
            counters["used_entries"] + counters["free_entries"] > counters["total_entries"]):
        raise ValueError("Missing or inconsistent NVS boot counters")
    return counters


def runtime_diagnostics(snapshot, expected_reset):
    if snapshot.get("reset_reason") != expected_reset:
        raise ValueError("Reset reason does not match the expected cause")
    if not snapshot.get("boot_session_id") or not snapshot.get("firmware_elf_sha256"):
        raise ValueError("Runtime diagnostics require a boot session and ELF fingerprint")
    measured = {"reset_reason": expected_reset}
    for key in ("task_count", "free_heap", "minimum_free_heap", "minimum_free_loop_stack"):
        value = snapshot.get(key)
        if type(value) is not int or not 0 <= value < 2**32 or (key == "task_count" and value == 0):
            raise ValueError(f"Invalid runtime diagnostic: {key}")
        measured[key] = value
    if measured["minimum_free_heap"] > measured["free_heap"]:
        raise ValueError("Minimum free heap exceeds current free heap")
    return measured


def saved_diagnostics(receipt, expected_reset=None):
    metrics = receipt.get("runtime_diagnostics")
    if not isinstance(metrics, dict) or metrics.get("reset_reason") not in RESET_REASONS:
        raise ValueError("Missing or invalid archived runtime diagnostics")
    # Older receipts keep these identities only at the top level. Never
    # overwrite a conflicting identity supplied alongside the measurements.
    identity = {key: receipt.get(key) for key in ("boot_session_id", "firmware_elf_sha256")}
    if any(key in metrics and metrics[key] != value for key, value in identity.items()):
        raise ValueError("Archived runtime diagnostics belong to another boot or image")
    return runtime_diagnostics({**identity, **metrics}, expected_reset or metrics["reset_reason"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", help="Controller HTTP origin")
    parser.add_argument("--board-id", required=True, help="Expected board ID")
    parser.add_argument("--revision", type=int, required=True, help="Expected equipment revision")
    expected_build = parser.add_mutually_exclusive_group()
    expected_build.add_argument("--expect-elf-sha256", help="Expected running ELF fingerprint after OTA")
    expected_build.add_argument("--application", type=Path, help="Compare ELF, embedded version and available image digest")
    parser.add_argument("--require-running-image", action="store_true",
                        help="Require the running app content digest and match it to --application")
    parser.add_argument("--expect-ota-hostname", metavar="LABEL",
                        help="Require the checksummed saved prefix and the active local status label to match (.358+)")
    parser.add_argument("--verify-local-name", action="store_true",
                        help="Verify --expect-ota-hostname via the host resolver against a literal IPv4 origin twice")
    parser.add_argument("--expect-slot", choices=OTA_SLOTS, help="Expected running OTA slot")
    boot_session = parser.add_mutually_exclusive_group()
    boot_session.add_argument("--expect-boot-session", help="Expected running boot session ID from status")
    boot_session.add_argument("--previous-boot-session", help="Require a new boot ID relative to the preflight")
    parser.add_argument("--require-zero-analog-setpoints", action="store_true",
                        help="Verify both analog ports report zero volts in every status check")
    parser.add_argument("--require-healthy", action="store_true",
                        help="Require healthy operation and valid settings in status")
    parser.add_argument("--require-saved-progress", action="store_true",
                        help="Require saved phase time and meter totals and capture their current arming states")
    parser.add_argument("--require-boot-nvs", action="store_true",
                        help="Require the aggregate NVS snapshot taken at startup")
    parser.add_argument("--require-pump-records", action="store_true",
                        help="Require verified schemas and checksums for both pump journals and the daily budget")
    parser.add_argument("--require-idle-counters", action="store_true",
                        help="Compare output usage and timer counters across two paused status reads")
    parser.add_argument("--expect-reset-reason", choices=RESET_REASONS,
                        help="Verify the reset cause and record task count, heap and loop stack for this boot")
    parser.add_argument("--require-valid-slot", action="store_true",
                        help="For later boots require a valid SDK slot and reject any unsuccessful acceptance")
    parser.add_argument("--require-accepted", action="store_true",
                        help="Require application acceptance and valid SDK boot state")
    parser.add_argument("--expect-ota-error", choices=OTA_ERRORS, help="Require the reported last OTA error phase")
    parser.add_argument("--after-ota-failure-count", type=int, metavar="COUNT",
                        help="Require more OTA failures than in the preflight of the same boot")
    parser.add_argument("--configuration-backup", type=Path, metavar="FILE.zip",
                        help="Atomically save the checked configuration scopes as a local ZIP")
    parser.add_argument("--all-backup-scopes", action="store_true",
                        help="Check the three exports and all eight optional settings, even without a ZIP")
    equipment = parser.add_mutually_exclusive_group()
    equipment.add_argument("--equipment", action="store_true", help="Read and hash the equipment export")
    equipment.add_argument("--expect-equipment-sha256", help="Compare the equipment export to a prior check")
    equipment.add_argument("--expect-equipment-content-sha256",
                           help="Compare restored settings after a revision change, checking the current revision separately")
    virtual = parser.add_mutually_exclusive_group()
    virtual.add_argument("--virtual-sensors", action="store_true", help="Read and hash the named virtual sensor export")
    virtual.add_argument("--expect-virtual-sensors-sha256", help="Compare the virtual sensor export to a prior check")
    dashboard = parser.add_mutually_exclusive_group()
    dashboard.add_argument("--dashboard-layout", action="store_true", help="Read and hash the shared dashboard layout")
    dashboard.add_argument("--expect-dashboard-layout-sha256", help="Compare the shared dashboard layout to a prior check")
    parser.add_argument("--schedule-timezone", action="store_true",
                        help="Check the active schedule timezone and include it in any configuration backup")
    parser.add_argument("--climate-targets", action="store_true", help="Check and include the two active climate targets")
    parser.add_argument("--display-geometry", action="store_true",
                        help="Include the active OLED controller, rotation and row offset")
    parser.add_argument("--history-limit", action="store_true", help="Include the saved aggregate history limit")
    parser.add_argument("--hostname-setting", action="store_true", help="Include the saved OTA hostname prefix for the next boot")
    parser.add_argument("--rtc-setting", action="store_true", help="Check and include the saved RTC calendar enable setting")
    parser.add_argument("--mqtt-inputs", action="store_true", help="Check and include saved MQTT sensor bindings")
    parser.add_argument("--failed-transfer-image", type=Path,
                        help="Compare a verified candidate image size with one new partial transfer in the preflight boot")
    parser.add_argument("--require-partial-ota-transfer", action="store_true",
                        help="Require positive write progress below the declared size of the last failed transfer")
    parser.add_argument("--climate-inputs", action="store_true", help="Check and include automatic or fixed climate input selection")
    args = parser.parse_args()
    if args.all_backup_scopes:
        args.equipment = args.virtual_sensors = args.dashboard_layout = True
        args.schedule_timezone = args.climate_targets = args.climate_inputs = args.mqtt_inputs = True
        args.rtc_setting = args.hostname_setting = args.display_geometry = args.history_limit = True
    if args.require_running_image and not args.application:
        parser.error("--require-running-image requires --application")
    if not args.board_id.strip():
        parser.error("--board-id must be nonempty")
    if not 0 <= args.revision < 2**32:
        parser.error("--revision must be an unsigned 32-bit integer")
    if args.after_ota_failure_count is not None and (
            not args.expect_boot_session or not 0 <= args.after_ota_failure_count < 2**32 - 1):
        parser.error("--after-ota-failure-count requires --expect-boot-session and a count below saturation")
    if args.failed_transfer_image is not None and args.after_ota_failure_count is None:
        parser.error("--failed-transfer-image requires --after-ota-failure-count and --expect-boot-session")
    for option, session_id in (("--expect-boot-session", args.expect_boot_session),
                               ("--previous-boot-session", args.previous_boot_session)):
        if session_id is not None and not BOOT_SESSION_HEX.fullmatch(session_id):
            parser.error(f"{option} must be 16 lowercase hexadecimal digits")
    expected_elf = args.expect_elf_sha256
    if expected_elf is not None:
        if not valid_elf_fingerprint(expected_elf):
            parser.error("--expect-elf-sha256 must be 64 hexadecimal digits and not all zeros")
        expected_elf = expected_elf.lower()
    expected_equipment = args.expect_equipment_sha256
    if expected_equipment is not None:
        if not SHA256_HEX.fullmatch(expected_equipment):
            parser.error("--expect-equipment-sha256 must be 64 hexadecimal digits")
        expected_equipment = expected_equipment.lower()
    expected_content = args.expect_equipment_content_sha256
    if expected_content is not None:
        if not SHA256_HEX.fullmatch(expected_content):
            parser.error("--expect-equipment-content-sha256 must be 64 hexadecimal digits")
        expected_content = expected_content.lower()
    expected_virtual = args.expect_virtual_sensors_sha256
    if expected_virtual is not None:
        if not SHA256_HEX.fullmatch(expected_virtual):
            parser.error("--expect-virtual-sensors-sha256 must be 64 hexadecimal digits")
        expected_virtual = expected_virtual.lower()
    expected_dashboard = args.expect_dashboard_layout_sha256
    if expected_dashboard is not None:
        if not SHA256_HEX.fullmatch(expected_dashboard):
            parser.error("--expect-dashboard-layout-sha256 must be 64 hexadecimal digits")
        expected_dashboard = expected_dashboard.lower()
    read_virtual = args.virtual_sensors or expected_virtual is not None or args.configuration_backup is not None
    try:
        failed_candidate = candidate_bounds = None
        if args.failed_transfer_image:
            data = read_ota_image(args.failed_transfer_image)
            failed_candidate = verify_ota_image_data(data, args.failed_transfer_image.name)
            candidate_bounds = chip_revision_range(data)
            del data
        application = revision_bounds = expected_image = None
        if args.application:
            data = read_ota_image(args.application)
            application = verify_ota_image_data(data, args.application.name)
            expected_image = data[-SHA256_SIZE:].hex()
            revision_bounds = chip_revision_range(data)
            del data
            expected_elf = application["firmware_elf_sha256"]
        embedded_version = application.get("firmware_version") if application else None

        if args.verify_local_name:
            address = local_name_target(args.origin, args.board_id, args.expect_ota_hostname)
            check_local_resolution(args.expect_ota_hostname, address)

        def checkpoint():
            snapshot = get_status(args.origin)
            status = check_status(snapshot, args.board_id, args.revision, expected_elf,
                                  expected_slot=args.expect_slot, expected_boot_session=args.expect_boot_session,
                                  expected_ota_hostname=args.expect_ota_hostname,
                                  expected_image=expected_image, require_running_image=args.require_running_image,
                                  previous_boot_session=args.previous_boot_session,
                                  require_accepted=args.require_accepted, require_healthy=args.require_healthy,
                                  require_valid_slot=args.require_valid_slot,
                                  require_virtual_settings=read_virtual, expected_ota_error=args.expect_ota_error,
                                  after_ota_failure_count=args.after_ota_failure_count,
                                  require_partial_ota_transfer=args.require_partial_ota_transfer or failed_candidate is not None,
                                  require_zero_analog_setpoints=args.require_zero_analog_setpoints)
            if args.verify_local_name and (
                    snapshot.get("wifi_connected") is not True or snapshot.get("wifi_direct") is not False
                    or snapshot.get("ip") != address):
                raise ValueError("Controller station address must match the verified origin")
            if failed_candidate is not None:
                if "chip_revision" in status:
                    check_image_revision(candidate_bounds, status["chip_revision"])
                failures = status["ota_failure_count"]
                if failures != args.after_ota_failure_count + 1 or failures == 2**32 - 1:
                    raise ValueError("Partial transfer comparison requires one unambiguous new failure")
                if status["ota_last_failed_transfer"]["total_bytes"] != transfer_size(status, failed_candidate):
                    raise ValueError("Declared transfer size differs from the local candidate image")
                status["size_matched_local_candidate"] = failed_candidate
            if revision_bounds is not None and "chip_revision" in status:
                check_image_revision(revision_bounds, status["chip_revision"])
                status["checked_chip_revision"] = status["chip_revision"]
            if args.require_saved_progress:
                status["local_progress"] = saved_progress(snapshot)
            if args.require_idle_counters:
                status["idle_counters"] = idle_counters(snapshot, live=True)
            if args.require_pump_records and "pump_records" not in status:
                raise ValueError("Missing pump records")
            if args.require_boot_nvs:
                if not status.get("boot_session_id") or not status.get("firmware_elf_sha256"):
                    raise ValueError("NVS boot counters require a boot session and ELF fingerprint")
                status["boot_nvs"] = boot_nvs(snapshot)
            if args.climate_targets:
                status["climate_targets"] = read_climate_targets(snapshot)
            if args.display_geometry:
                status["display_geometry"] = read_display_geometry(snapshot)
            if args.history_limit:
                status["history_limit"] = read_history_limit(snapshot)
            if args.hostname_setting:
                status["saved_ota_hostname_prefix"] = read_hostname_prefix(snapshot)
            if args.rtc_setting:
                status["rtc_enabled"] = read_rtc_enabled(snapshot)
            if args.mqtt_inputs:
                status["mqtt_inputs"] = read_mqtt_inputs(snapshot)
            if args.climate_inputs:
                status["climate_inputs"] = read_climate_inputs(snapshot)
            if args.schedule_timezone:
                status["schedule_timezone"] = read_schedule_timezone(snapshot)
            if embedded_version is not None and status["firmware_version"] != embedded_version:
                raise ValueError("Running firmware version does not match the OTA image")
            publisher_evidence(status, application=application)
            metrics = runtime_diagnostics(snapshot, args.expect_reset_reason) if args.expect_reset_reason else None
            return status, metrics

        report, metrics = checkpoint()
        digests = {}
        if args.configuration_backup and args.configuration_backup.suffix.lower() != ".zip":
            raise ValueError("Configuration backup destination must end in .zip")
        if args.configuration_backup or args.equipment or expected_equipment or expected_content:
            backup = request_json(args.origin, EQUIPMENT_PATH, BACKUP_MAX_BYTES)
            if args.configuration_backup:
                validate_equipment_export(backup)
            digest = equipment_digest(backup, args.revision, report["firmware_version"])
            if expected_equipment and digest != expected_equipment:
                raise ValueError("Equipment configuration SHA-256 does not match")
            content = {key: value for key, value in backup["configuration"].items() if key != "revision"}
            content_digest = json_digest(content)
            if expected_content and content_digest != expected_content:
                raise ValueError("Restored equipment content SHA-256 does not match")
            digests.update(equipment_sha256=digest, equipment_content_sha256=content_digest)
        if read_virtual:
            virtual_backup = request_json(args.origin, VIRTUAL_SENSORS_PATH, BACKUP_MAX_BYTES)
            digest = virtual_sensor_digest(virtual_backup, args.board_id)
            if expected_virtual and digest != expected_virtual:
                raise ValueError("Virtual sensor configuration SHA-256 does not match")
            digests["virtual_sensors_sha256"] = digest
        if args.configuration_backup or args.dashboard_layout or expected_dashboard:
            layout = request_json(args.origin, DASHBOARD_LAYOUT_PATH, DASHBOARD_LAYOUT_MAX_BYTES)
            digest = dashboard_layout_digest(layout)
            if expected_dashboard and digest != expected_dashboard:
                raise ValueError("Dashboard layout SHA-256 does not match")
            digests.update(dashboard_layout_revision=layout["revision"], dashboard_layout_sha256=digest)
        if digests or args.require_idle_counters:
            initial_metrics = metrics
            final, metrics = checkpoint()
            if final.get("idle_counters") != report.get("idle_counters"):
                raise ValueError("Output usage or timer counters changed between paused checks")
            if final != report:
                raise ValueError("Controller identity, configuration or boot session changed while reading the exports")
            if initial_metrics is not None and any(metrics[key] > initial_metrics[key]
                                                   for key in ("minimum_free_heap", "minimum_free_loop_stack")):
                raise ValueError("Memory low-water mark increased within one boot")
        if metrics is not None:
            report["runtime_diagnostics"] = metrics
        report.update(digests)
        if args.verify_local_name:
            check_local_resolution(args.expect_ota_hostname, address)
            report["ota_hostname_ipv4_verified"] = True
        if args.configuration_backup:
            write_backup(args.configuration_backup, report, backup, virtual_backup, layout)
        if application:
            report["application_sha256"] = application["application_sha256"]
    except (ValueError, OSError, HTTPException, BadZipFile) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
