"""Check an archived Founder OTA return or inhibited first boot without device access."""

import argparse
import json
from pathlib import Path
from zipfile import BadZipFile
import zlib

from bench_identity import read_status
from check_ota import (RESET_REASONS, check_founder_target, check_status, failure_evidence,
                       local_record_evidence, preflight_evidence)
from configuration_backup import match_capture, read_receipt, verify as verify_backup
from firmware_image import (SHA256_SIZE, pause_evidence, publisher_evidence, read_ota_image,
                            receipt_chip_revision, running_image_evidence, transfer_size, verify_ota_image_data)
from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, OTA_SLOTS, exact_zero_readings,
                         reported_analog_setpoints, reports_all_outputs_off)
from select_ota_release import check_plan_reader, check_recovery_application, release_transition
from verify_soak_update import verify_handoff


MARKERS = ("returned", "request_failed", "unavailable")
PAUSE_FLAGS = {"schedule_resume_pending", "schedule_run_enabled", "pause_save_failed"}


def baseline(archive, capture, board_id, previous_application):
    manifest = verify_backup(archive)
    before = match_capture(manifest, read_receipt(capture))
    if before["cube_id"] != board_id:
        raise ValueError("Preflight belongs to another Core")
    check_founder_target(before)
    flags, checked = preflight_evidence(before, require_slot=True)
    if (not PAUSE_FLAGS <= flags.keys() or not checked.get("preflight_health_checked")
            or not checked.get("preflight_analog_zero_checked")
            or before["firmware_ota"].get("state") != "valid"):
        raise ValueError("Require a healthy valid preflight slot, saved Pause and zero analog setpoints")
    chip = receipt_chip_revision(before, required=True)
    if "checked_chip_revision" not in before:
        raise ValueError("Require the preflight silicon revision check")
    running_image_evidence(before, required=True)
    previous = check_recovery_application(previous_application, before, chip)
    return manifest, before, previous


def blocked(status, on_candidate):
    """Check a rejected start or an unverified return which remains in maintenance."""
    ota = status["firmware_ota"]
    marker = status["ota_rollback"]
    acceptance, state = ota.get("acceptance"), ota.get("state")
    if on_candidate:
        # A later SDK read can say valid after an ambiguous confirmation.
        if not ((acceptance == "safety_failed" and state == "pending_verify") or
                (acceptance == "confirmation_failed" and state in
                 ("pending_verify", "valid", "unavailable", "not_recorded"))):
            raise ValueError("Expected failed first-boot safety or confirmation on the candidate")
        if marker == "request_failed" and (
                state != "pending_verify" or status.get("rapid_restart_pause") is not False
                or status.get("schedule_resume_error") is not False):
            raise ValueError("Inconsistent evidence for the failed SDK rollback request")
    elif marker != "unavailable" or acceptance != "state_unavailable" or state != "valid":
        raise ValueError("Expected an unverified return on the previous valid slot")
    faults = status.get("active_faults")
    if (status.get("healthy") is not False or status.get("ota_ready") is not False
            or status.get("warning") != "OTA_BOOT" or not isinstance(faults, list) or faults[:1] != ["OTA_BOOT"]):
        raise ValueError("Require an OTA_BOOT fault and closed OTA listener")
    rest = status.get("rest_mode")
    if (not isinstance(rest, dict) or rest.get("enabled") is not True or not reports_all_outputs_off(status)
            or not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Require Pause, seven zero duties and both zero analog setpoints")


def returned(status, return_receipt, manifest, before, previous):
    # A successful SDK rollback never returns to the rejected application's
    # status handler. The bootloader can also abort it before setup.
    post = read_receipt(return_receipt)
    board, slot = before["cube_id"], before["firmware_ota"]["running_slot"]
    result = verify_handoff(manifest, before, post, previous, board, slot,
                            expected_reset="SOFTWARE", recovery=True)
    check_founder_target(post)
    raw = check_status(status, board, before["equipment_revision"], previous["firmware_elf_sha256"],
                       expected_slot=slot, expected_boot_session=result["boot_session_id"],
                       require_valid_slot=True, require_healthy=True, require_zero_analog_setpoints=True,
                       require_virtual_settings=True)
    if (raw["firmware_ota"] != post["firmware_ota"]
            or raw["virtual_sensors_revision"] != post["virtual_sensors_revision"]
            or failure_evidence(raw) != failure_evidence(post)
            or status.get("outputs_ready") is not True or status.get("warning") != "OK"
            or status.get("active_faults") != [] or status.get("schedule_resume_error") is not False):
        raise ValueError("Require a healthy, normal SDK boot matching the return receipt")
    if local_record_evidence(status) != local_record_evidence(post):
        raise ValueError("Local records differ from the return receipt")
    return result["backup_scopes"]


def check_rollback(archive, capture, observation, *, board_id, previous_application, candidate,
                   expect, return_receipt=None, allow_channel_switch=False):
    if expect not in MARKERS or (expect == "returned") != (return_receipt is not None):
        raise ValueError("Supply --return-receipt exactly when expecting returned")
    manifest, before, previous = baseline(archive, capture, board_id, previous_application)
    chip = previous["checked_chip_revision"]
    data = read_ota_image(candidate)
    intended = verify_ota_image_data(data, candidate.name, chip_revision=chip)
    transition = release_transition(previous["firmware_version"], intended.get("firmware_version"), allow_channel_switch)
    if transition == "current" or previous["firmware_image_sha256"] == data[-SHA256_SIZE:].hex():
        raise ValueError("A retained return requires a different candidate release")
    # Both sides must read the same publisher field in the retained RTC record.
    publisher_evidence(previous, application=intended)
    transfer_size(previous, intended)
    check_plan_reader(intended, before)

    status = read_status(observation)
    if not isinstance(status, dict) or status.get("cube_id") != board_id or status.get("ota_rollback") != expect:
        raise ValueError("Expected the selected Core and explicit OTA rollback marker")
    check_founder_target(status)
    boot, ota = status.get("boot_session_id"), status.get("firmware_ota")
    if (not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot) or boot == before["boot_session_id"]
            or not isinstance(ota, dict) or ota.get("running_slot") not in OTA_SLOTS or "sdk_only" in ota):
        raise ValueError("Expected a new boot and a known raw running slot")
    slot = before["firmware_ota"]["running_slot"]
    on_candidate = ota["running_slot"] != slot
    reason = status.get("reset_reason")
    if reason not in RESET_REASONS or (reason != "SOFTWARE" and not (on_candidate and expect == "unavailable")):
        raise ValueError("The retained handoff requires a SOFTWARE reset")
    if (receipt_chip_revision(status, required=True) != chip or type(status.get("equipment_revision")) is not int
            or status["equipment_revision"] != before["equipment_revision"]):
        raise ValueError("Silicon or equipment revision changed")
    current = intended if on_candidate else previous
    digest = data[-SHA256_SIZE:].hex() if on_candidate else previous["firmware_image_sha256"]
    running_image_evidence(status, expected=digest, required=True)
    publisher_evidence(status, application=current)
    if any(status.get(key) != current[key] for key in ("firmware_version", "firmware_elf_sha256")):
        raise ValueError("Observed firmware version or ELF differs from the running slot's file")
    if not PAUSE_FLAGS <= pause_evidence(status, require_healthy=expect == "returned").keys():
        raise ValueError("Require all three saved Pause flags")
    if "ota_last_error" in failure_evidence(status):
        raise ValueError("A transfer failure is separate from the first-boot comparison")

    scopes = None
    if expect == "returned":
        scopes = returned(status, return_receipt, manifest, before, previous)
    else:
        blocked(status, on_candidate)
    return {"scope": "archived_ota_rollback", "physical_acceptance": "OPEN", "cube_id": board_id,
            "ota_rollback": expect, "reset_reason": reason, "equipment_revision": before["equipment_revision"],
            "preflight_boot_session_id": before["boot_session_id"], "preflight_slot": slot,
            "boot_session_id": boot, "saved_pause": True, "all_outputs_off": True,
            "firmware_ota": {key: ota[key] for key in ("running_slot", "state", "acceptance") if key in ota},
            "previous": previous, "candidate": intended, "transition": transition,
            "running_application": "candidate" if on_candidate else "previous",
            "candidate_identity": "running_digest_matched" if on_candidate else "local_file_only",
            "firmware_image_sha256": digest, "backup_scopes": scopes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="Preflight configuration ZIP")
    parser.add_argument("capture", type=Path, help="Corresponding check_ota.py receipt")
    parser.add_argument("observation", type=Path, help="Raw saved local status from the later boot")
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--previous-application", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True, help="Intended standalone application")
    parser.add_argument("--expect", choices=MARKERS, required=True)
    parser.add_argument("--return-receipt", type=Path, help="Matching check_ota.py receipt on the previous valid slot")
    parser.add_argument("--allow-channel-switch", action="store_true")
    args = parser.parse_args()
    try:
        report = check_rollback(**vars(args))
    except (OSError, ValueError, RuntimeError, BadZipFile, zlib.error) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
