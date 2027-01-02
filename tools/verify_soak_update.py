"""Check a saved pre-OTA backup and post-OTA report against the intended bench application."""

import argparse
import json
from pathlib import Path
from zipfile import BadZipFile
import zlib

from bench_identity import read_status
from check_ota import (RESET_REASONS, boot_nvs, check_founder_target, checked_progress, failure_evidence,
                       idle_counters, local_record_evidence, preflight_evidence, saved_diagnostics)
from configuration_backup import (
    DIGEST_FIELDS, OPTIONAL_SCOPES, SCOPE_FIELDS, check_receipt, match_capture, read_receipt, read_verified_backup,
    validate_climate_inputs,
    validate_climate_targets, validate_display_geometry, validate_hostname_prefix, validate_mqtt_inputs,
    validate_history_limit, validate_rtc_enabled,
)
from firmware_image import (SHA256_SIZE, parse_application_digest, pause_evidence, publisher_evidence,
                            read_ota_image, receipt_chip_revision,
                            running_image_evidence, transfer_size, verify_ota_image, verify_ota_image_data)
from soak_schema import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, OTA_SLOTS, UINT32_MAX, exact_zero_readings,
                         reported_analog_setpoints, reports_all_outputs_off)
from select_ota_release import (CHANNELS, check_plan_reader, check_recovery_application, check_reinstall, check_same_release,
                                release_transition, release_version, verify_release_bundle)


def capture_evidence(receipt, result, *, require_slot_change=False, require_chip_revision=False):
    """Compare only evidence from a receipt already matched to the preflight ZIP."""
    _, evidence = preflight_evidence(receipt, require_slot=require_slot_change)
    revision = receipt_chip_revision(receipt, required=require_chip_revision)
    if revision is not None:
        if result.get("checked_chip_revision") != revision:
            raise ValueError("Postflight chip revision differs from the capture receipt")
        evidence["preflight_chip_revision"] = revision
    evidence["capture_receipt_matched"] = True
    if publisher_evidence(receipt) or not result["boot_changed"]:
        publisher_evidence(receipt, application=result)
    if not result["boot_changed"]:
        # A normal valid SDK boot never enters the pending acceptance path.
        if ((evidence.get("preflight_sdk_state_checked") and result["boot_confirmation"] != "sdk_only") or
                (evidence.get("preflight_acceptance_checked") and result["boot_confirmation"] != "accepted")):
            raise ValueError("OTA confirmation changed within one boot")
    if not result["boot_changed"] and ("idle_counters" in receipt or "idle_counters" in result):
        if idle_counters(receipt) != result.get("idle_counters"):
            raise ValueError("Missing or changed output counters during the paused boot")
        evidence["idle_counters_unchanged"] = True
    if "runtime_diagnostics" in receipt:
        prior = saved_diagnostics(receipt)
        if not result["boot_changed"]:
            current = result.get("runtime_diagnostics")
            if not current or current["reset_reason"] != prior["reset_reason"]:
                raise ValueError("Missing or changed reset reason within one boot")
            if any(current[k] > prior[k] for k in ("minimum_free_heap", "minimum_free_loop_stack")):
                raise ValueError("Archived memory low-water mark increased within one boot")
    if "application_sha256" in receipt:
        previous_file = parse_application_digest(receipt["application_sha256"])
        if not result["boot_changed"] and previous_file != result["application_sha256"]:
            raise ValueError("The selected application changed within one boot")
    if not result["boot_changed"] and "ota_failure_count" in receipt:
        before = receipt["ota_failure_count"]
        after = result.get("ota_failure_count")
        if after is None or after < before:
            raise ValueError("OTA failure count missing or decreased within one boot")
        # At saturation another callback can replace the last failure without incrementing the count.
        if before == after < UINT32_MAX and failure_evidence(receipt) != failure_evidence(result):
            raise ValueError("OTA failure details changed without a new failure")
    if "boot_nvs" in receipt:
        counters = boot_nvs(receipt)
        if not result["boot_changed"] and result.get("boot_nvs") != counters:
            raise ValueError("NVS boot counters changed or missing within a single boot")
        evidence["preflight_boot_nvs"] = counters
    if "oled_language" in evidence:
        if evidence.pop("oled_language") != result.get("oled_language"):
            raise ValueError("OLED language changed or is unavailable after boot")
        evidence["oled_language_matched"] = True
    if "local_records" in evidence:
        previous = evidence.pop("local_records")
        current = result.get("local_records", {})
        # A new firmware can add the first profile checksum. Only grade records present before boot.
        if result["boot_changed"] and "sensor_profiles" not in previous:
            current = {name: pair for name, pair in current.items() if name != "sensor_profiles"}
        if previous != current:
            raise ValueError("Saved local records changed or are unavailable after boot")
        evidence["local_records_matched"] = True
        if "sensor_profiles" in previous:
            evidence["sensor_profiles_matched"] = True
    if "pump_records" in evidence:
        if evidence.pop("pump_records") != result.get("pump_records"):
            raise ValueError("Pump journals or daily budget changed or are unavailable")
        if result["boot_changed"]:
            check_plan_reader(result, receipt)
        evidence["pump_records_matched"] = True
    if "firmware_image_sha256" in receipt:
        previous_digest = running_image_evidence(receipt)["firmware_image_sha256"]
        if not result["boot_changed"] and result.get("firmware_image_sha256") != previous_digest:
            raise ValueError("The running image changed within one boot")
        evidence["preflight_firmware_image_sha256"] = previous_digest
    if "preflight_running_slot" in evidence:
        previous = evidence["preflight_running_slot"]
        changed = previous != result["running_slot"]
        if changed and not result["boot_changed"]:
            raise ValueError("Running slot changed within the same boot session")
        if require_slot_change and not changed:
            raise ValueError("Postflight requires a different running slot")
        evidence["slot_changed"] = changed
    return evidence


def verify_postflight_image(path, post, *, require_chip_revision=False, require_running_image=False):
    if not isinstance(post, dict):
        raise ValueError("Expected a postflight receipt object")
    revision = receipt_chip_revision(post, required=require_chip_revision)
    data = read_ota_image(path)
    image = verify_ota_image_data(data, path.name, chip_revision=revision)
    publisher_evidence(post, application=image)
    image.update(running_image_evidence(post, expected=data[-SHA256_SIZE:].hex(), required=require_running_image))
    return image


def _verify_boot(manifest, post, image, board, slot, *, expected_reset, require_new_boot, sdk_only):
    if not isinstance(post, dict) or manifest["cube_id"] != board or post.get("cube_id") != board:
        raise ValueError("Preflight and postflight must identify the commissioned board")
    check_founder_target(post, allow_missing_build=True)
    if any(post.get(key) is not True for key in ("ota_ready", "paused", "all_outputs_off", "healthy", "settings_ok")):
        raise ValueError("Postflight lacks a healthy, paused Founder with all outputs off")
    if not exact_zero_readings(post.get("analog_setpoints_v"), FOUNDER_ANALOG_OUTPUT_IDS):
        raise ValueError("Postflight lacks two reported zero analog setpoints")
    pause_evidence(post, require_healthy=True)
    failures = failure_evidence(post)
    ota = post.get("firmware_ota")
    if not isinstance(ota, dict) or slot not in OTA_SLOTS or ota.get("running_slot") != slot or ota.get("state") != "valid":
        raise ValueError("Postflight lacks the expected accepted OTA slot")
    if sdk_only:
        if ota.get("sdk_only") is not True or "acceptance" in ota:
            raise ValueError("Expected the previous valid slot on a normal SDK-only boot")
    elif "sdk_only" in ota or ota.get("acceptance") != "accepted":
        raise ValueError("Postflight lacks the expected accepted OTA slot")
    for key in ("application_sha256", "firmware_elf_sha256", "firmware_version"):
        if not image.get(key) or post.get(key) != image[key]:
            raise ValueError(f"Postflight differs from the selected application at {key}")
    boot = post.get("boot_session_id")
    if not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot):
        raise ValueError("Postflight lacks a valid boot ID")
    new_boot = boot != manifest["boot_session_id"]
    if require_new_boot and not new_boot:
        raise ValueError("Postflight requires a different boot session from preflight")
    if not new_boot and any(post[key] != manifest[key] for key in ("firmware_elf_sha256", "firmware_version")):
        raise ValueError("Changed firmware cannot reuse the preflight boot ID")
    fields = (*SCOPE_FIELDS, *DIGEST_FIELDS)
    if "schedule_timezone" in manifest:
        fields += ("schedule_timezone",)
    if "climate_targets" in manifest:
        if validate_climate_targets(post.get("climate_targets")) != manifest["climate_targets"]:
            raise ValueError("Configuration changed across the update at climate_targets")
    if "history_limit" in manifest:
        if validate_history_limit(post.get("history_limit")) != manifest["history_limit"]:
            raise ValueError("Configuration changed across the update at history_limit")
    if "display_geometry" in manifest:
        if validate_display_geometry(post.get("display_geometry")) != manifest["display_geometry"]:
            raise ValueError("Configuration changed across the update at display_geometry")
    if "saved_ota_hostname_prefix" in manifest:
        if validate_hostname_prefix(post.get("saved_ota_hostname_prefix")) != manifest["saved_ota_hostname_prefix"]:
            raise ValueError("Configuration changed across the update at saved_ota_hostname_prefix")
    if "rtc_enabled" in manifest and validate_rtc_enabled(post.get("rtc_enabled")) != manifest["rtc_enabled"]:
        raise ValueError("Configuration changed across the update at rtc_enabled")
    if "mqtt_inputs" in manifest and validate_mqtt_inputs(post.get("mqtt_inputs")) != manifest["mqtt_inputs"]:
        raise ValueError("Configuration changed across the update at mqtt_inputs")
    if "climate_inputs" in manifest and validate_climate_inputs(post.get("climate_inputs")) != manifest["climate_inputs"]:
        raise ValueError("Configuration changed across the update at climate_inputs")
    for key in fields:
        if type(post.get(key)) is not type(manifest[key]) or post[key] != manifest[key]:
            raise ValueError(f"Configuration changed across the update at {key}")
    result = {"cube_id": board, "boot_session_id": boot, "running_slot": slot,
              "boot_confirmation": "sdk_only" if sdk_only else "accepted",
              "preflight_boot_session_id": manifest["boot_session_id"], "boot_changed": new_boot,
              "firmware_version": image["firmware_version"], "application_sha256": image["application_sha256"],
              "firmware_elf_sha256": image["firmware_elf_sha256"],
            "recording_args": ["--version", image["firmware_version"], "--cube-id", board, "--expect-slot", slot,
                               "--expect-boot-session", boot, "--expect-elf-sha256", image["firmware_elf_sha256"],
                               "--expect-equipment-revision", str(post["equipment_revision"]),
                               "--expect-equipment-sha256", post["equipment_sha256"], "--require-zero-analog-setpoints"]}
    result.update(failures)
    result.update(publisher_evidence(post, application=image))
    if image.get("supports_plan_ledger_v3") is True:
        result["supports_plan_ledger_v3"] = True
    if "idle_counters" in post:
        counters = idle_counters(post)
        result["idle_counters"] = counters
        if new_boot:
            # Zero duty at reconnect cannot exclude an earlier short pulse.
            result["new_boot_counters_zero"] = (
                not counters["timed_digital_cutoff"]["deadline_count"] and
                all(not row["starts"] and not row["on_ms"] for row in counters["output_command_usage"].values()))
    result.update(local_record_evidence(post))
    if "boot_nvs" in post:
        result["boot_nvs"] = boot_nvs(post)
    if "firmware_image_sha256" in post or "firmware_image_sha256" in image:
        if not running_image_evidence(image):
            raise ValueError("Missing local comparison for running image SHA-256")
        result.update(running_image_evidence(post, expected=image["firmware_image_sha256"], required=True))
    if "checked_chip_revision" in image:
        result["checked_chip_revision"] = image["checked_chip_revision"]
    if expected_reset is not None or "runtime_diagnostics" in post:
        result["runtime_diagnostics"] = saved_diagnostics(post, expected_reset)
    return result


def verify_update(manifest, post, image, board, slot, *, expected_reset=None, require_new_boot=False):
    return _verify_boot(manifest, post, image, board, slot, expected_reset=expected_reset,
                        require_new_boot=require_new_boot, sdk_only=False)


def verify_failed_transfer(manifest, receipt, post, image, board, slot, candidate_path, *,
                           expected_reset=None, require_chip_revision=False, require_running_image=False):
    """Check one partial write before any restart. The sender log must identify the transfer."""
    match_capture(manifest, receipt)
    prior_slot = receipt.get("firmware_ota")
    if not isinstance(prior_slot, dict) or prior_slot.get("state") != "valid":
        raise ValueError("Expected a valid preflight slot for the failed transfer")
    result = _verify_boot(manifest, post, image, board, slot, expected_reset=expected_reset,
                          require_new_boot=False, sdk_only=prior_slot.get("sdk_only") is True)
    if result["boot_changed"]:
        raise ValueError("Failed transfer comparison requires the preflight boot")
    result.update(capture_evidence(receipt, result, require_chip_revision=require_chip_revision))
    if "local_progress" in receipt or "local_progress" in post:
        if checked_progress(receipt) != checked_progress(post):
            raise ValueError("Local progress changed during the paused transfer")
        result["local_progress_unchanged"] = True
    if not (result.get("preflight_health_checked") and result.get("preflight_analog_zero_checked")):
        raise ValueError("Failed transfer comparison needs healthy preflight and zero analog setpoints")
    if "application_sha256" not in receipt or (require_running_image and "firmware_image_sha256" not in receipt):
        raise ValueError("Missing preflight application fingerprint for the failed transfer")
    before = receipt.get("ota_failure_count")
    if before is None or result.get("ota_failure_count") != before + 1 or before >= UINT32_MAX - 1:
        raise ValueError("Expected exactly one new unsaturated OTA failure")
    if result.get("ota_last_error") not in ("RECEIVE", "END"):
        raise ValueError("Expected a receive or end failure during the transfer")
    # failure_evidence has checked partial progress and the declared size.
    candidate = verify_ota_image(candidate_path, chip_revision=result.get("checked_chip_revision"))
    # Keep sender file metadata independent of the observing board in older receipts.
    if "checked_chip_revision" in candidate:
        result["candidate_checked_chip_revision"] = candidate.pop("checked_chip_revision")
    if post.get("size_matched_local_candidate") != candidate:
        raise ValueError("Missing or mismatched local candidate in the failed transfer receipt")
    result.pop("recording_args")
    result.update(outcome="partial_transfer_size_matched", preflight_ota_failure_count=before,
                  size_matched_local_candidate=candidate)
    return result


def verify_handoff(manifest, receipt, post, image, board, slot, *, expected_reset=None, recovery=False,
                   allow_switch=False):
    """Grade a first accepted boot or a return to the original slot. Never infer why a boot occurred."""
    match_capture(manifest, receipt)
    result = _verify_boot(manifest, post, image, board, slot, expected_reset=expected_reset,
                          require_new_boot=True, sdk_only=recovery)
    evidence = capture_evidence(receipt, result, require_slot_change=not recovery, require_chip_revision=True)
    if not (evidence.get("preflight_sdk_state_checked") or evidence.get("preflight_acceptance_checked")):
        raise ValueError("Handoff requires a valid preflight OTA slot")
    for record in (receipt, post):
        preflight_evidence(record, require_slot=True)
        if record.get("healthy") is not True or not exact_zero_readings(
                record.get("analog_setpoints_v"), FOUNDER_ANALOG_OUTPUT_IDS):
            raise ValueError("Handoff requires health and both zero analog setpoints on both boots")
        if any(record.get(key) is not False for key in
               ("schedule_resume_pending", "schedule_run_enabled", "pause_save_failed")):
            raise ValueError("Handoff requires explicit saved Pause evidence on both boots")
        if (receipt_chip_revision(record, required=True) != result["checked_chip_revision"] or
                "checked_chip_revision" not in record):
            raise ValueError("Handoff requires observed and checked chip revisions on both boots")
        parse_application_digest(record.get("application_sha256"))
    running_image_evidence(result, required=True)
    result.update(evidence)
    result["backup_scopes"] = {
        "matched": ["equipment", "virtual_sensors", "dashboard_layout", *(k for k in OPTIONAL_SCOPES if k in manifest)],
        "omitted": [k for k in OPTIONAL_SCOPES if k not in manifest],
    }
    if "local_progress" in receipt or "local_progress" in post:
        expected = checked_progress(receipt)
        if expected["profile_phase"]["count"]:
            expected["profile_phase"]["armed"] = False
        for item in expected["usage_meters"]["items"]:
            item["state"] = "saved"
        if checked_progress(post) != expected:
            raise ValueError("Local progress changed or restarted after boot")
        result["local_progress_matched_disarmed"] = True
    if recovery:
        if evidence.get("slot_changed") is not False:
            raise ValueError("Recovery must be on the original running slot")
        for key in ("application_sha256", "firmware_image_sha256", "firmware_version", "firmware_elf_sha256"):
            if receipt.get(key) != post[key]:
                raise ValueError(f"Recovery differs from the previous image at {key}")
        result.pop("recording_args")
        result["outcome"] = "previous_image_running"
    else:
        # Only the incoming application had to fit with the receiver's
        # signature trailer. Recovery reuses the already installed slot.
        transfer_size(receipt, image)
        # A pre-channel label establishes literal equality only. Once the
        # source has a channel, enforce the selector's numeric order.
        before, after = receipt["firmware_version"], image["firmware_version"]
        try:
            release_version(before)
        except ValueError:
            if before.startswith(("founder-dev.", "v")):
                raise
            transition = "current" if before == after else "uncompared"
        else:
            transition = release_transition(before, after, allow_switch)
        same = transition == "current"
        if same:
            check_same_release(image, receipt, image["firmware_image_sha256"])
        result["transition"] = transition
        result["same_release"] = same
        result["outcome"] = "new_boot_accepted"
    return result


def interrupted_transfer_evidence(manifest, before, recovery, image, failed_path, candidate_path):
    """Tie an original-boot partial write to a separately verified return to that image."""
    if not recovery.get("new_boot_counters_zero") or recovery.get("ota_failure_count") != 0:
        raise ValueError("Recovery requires zero output counters and zero OTA failures in the new boot")
    failed = read_receipt(failed_path)
    # Reuse the verified original application only on the same observed silicon.
    # verify_failed_transfer checks this receipt's running digest against that image.
    if (not isinstance(failed, dict) or "checked_chip_revision" not in failed or
            receipt_chip_revision(failed, required=True) != image["checked_chip_revision"]):
        raise ValueError("Interrupted transfer requires matching observed and checked chip revisions")
    if any(failed.get(key) is not False for key in
           ("schedule_resume_pending", "schedule_run_enabled", "pause_save_failed")):
        raise ValueError("Interrupted transfer requires explicit saved Pause evidence")
    transfer = verify_failed_transfer(manifest, before, failed, image, recovery["cube_id"],
                                      recovery["running_slot"], candidate_path,
                                      require_chip_revision=True, require_running_image=True)
    if not transfer.get("idle_counters_unchanged"):
        raise ValueError("Interrupted transfer requires unchanged output counters in the original boot")
    return transfer


def failed_boot_evidence(recovery, status_path, application):
    """Tie a rejected candidate to a recovery comparison without inferring boot order or cause."""
    status = read_status(status_path)
    if not isinstance(status, dict) or status.get("cube_id") != recovery["cube_id"]:
        raise ValueError("Failed boot must identify the recovered Core")
    check_founder_target(status)
    boot = status.get("boot_session_id")
    if (not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot) or
            boot in (recovery["preflight_boot_session_id"], recovery["boot_session_id"])):
        raise ValueError("Failed boot needs a third distinct boot ID")
    ota = status.get("firmware_ota")
    if (not isinstance(ota, dict) or "sdk_only" in ota or ota.get("running_slot") not in OTA_SLOTS or
            ota["running_slot"] == recovery["running_slot"]):
        raise ValueError("Failed boot must run from the other application slot")
    # Confirmation may fail even when a later status read reports a valid SDK slot.
    if not ((ota.get("acceptance") == "safety_failed" and ota.get("state") == "pending_verify") or
            (ota.get("acceptance") == "confirmation_failed" and
             ota.get("state") in ("pending_verify", "valid", "unavailable", "not_recorded"))):
        raise ValueError("Expected a rejected pending boot or failed confirmation")
    faults = status.get("active_faults")
    if (status.get("healthy") is not False or status.get("ota_ready") is not False or
            status.get("warning") != "OTA_BOOT" or not isinstance(faults, list) or faults[:1] != ["OTA_BOOT"]):
        raise ValueError("Missing OTA boot fault or OTA listener still available")
    rest = status.get("rest_mode")
    pause = pause_evidence(status)
    if (not isinstance(rest, dict) or rest.get("enabled") is not True or
            not {"schedule_resume_pending", "schedule_run_enabled", "pause_save_failed"} <= pause.keys() or
            not reports_all_outputs_off(status) or
            not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Failed boot lacks saved Pause, seven zero duties or both zero analog setpoints")
    image = verify_postflight_image(application, status, require_chip_revision=True, require_running_image=True)
    transfer_size(recovery, image)
    if (image["checked_chip_revision"] != recovery["checked_chip_revision"] or
            not image.get("firmware_version") or status.get("firmware_version") != image["firmware_version"] or
            status.get("firmware_elf_sha256") != image["firmware_elf_sha256"]):
        raise ValueError("Failed boot silicon, version or ELF differs from the expected candidate")
    return {**image, "boot_session_id": boot, "running_slot": ota["running_slot"], "state": ota["state"],
            "acceptance": ota["acceptance"], "paused": True, "all_outputs_off": True, "ota_ready": False}


def signed_release_evidence(bundle, publisher_key, channel, before, image, *, allow_switch=False):
    """Recheck the signed bytes and channel policy against the two locally verified inputs."""
    if publisher_key is None:
        raise ValueError("Signed handoff requires a trusted publisher key")
    report = verify_release_bundle(bundle, channel, before["firmware_version"], allow_switch,
                                   publisher_key=publisher_key, chip_revision=image["checked_chip_revision"])
    for field in ("application_sha256", "firmware_version", "firmware_elf_sha256"):
        if report[field] != image[field]:
            raise ValueError(f"Selected signed release differs from the application at {field}")
    check_reinstall(report, before, image["firmware_image_sha256"])
    return {key: report[key] for key in ("channel", "transition", "catalog_signature_verified")}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("backup", type=Path, help="Three-scope ZIP saved before OTA")
    parser.add_argument("postflight", type=Path, help="JSON from check_ota.py after OTA")
    parser.add_argument("application", type=Path, help="Qualified standalone firmware.bin for this run")
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--expect-slot", choices=OTA_SLOTS, required=True)
    parser.add_argument("--require-running-image", action="store_true",
                        help="Require the postflight running app content digest to match the selected image")
    parser.add_argument("--require-chip-revision", action="store_true",
                        help="Require observed silicon revision and match it against the local application header")
    parser.add_argument("--require-new-boot", action="store_true",
                        help="Require a different boot from the verified preflight backup, even for the same image")
    parser.add_argument("--expect-reset-reason", choices=RESET_REASONS,
                        help="Require the postflight receipt's runtime measurements for the expected reset cause")
    parser.add_argument("--capture-receipt", type=Path,
                        help="Match the original check_ota.py receipt to the backup and compare boot evidence")
    parser.add_argument("--require-slot-change", action="store_true",
                        help="Require a new boot on the other OTA slot relative to --capture-receipt")
    parser.add_argument("--require-pump-records", action="store_true",
                        help="Require unchanged pump journal and daily budget evidence in both receipts")
    parser.add_argument("--require-idle-counters", action="store_true",
                        help="Require paired unchanged output usage and timer counters within the original boot")
    parser.add_argument("--require-idle-since-boot", action="store_true",
                        help="Require a new boot with zero starts, on-time and timer expirations at postflight")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--require-handoff", action="store_true",
                      help="Require both paused receipts, changed boot and slot, accepted image and verified running digest")
    mode.add_argument("--verify-recovery", action="store_true",
                      help="Verify a new normal boot with the original slot, application and configuration")
    mode.add_argument("--failed-transfer-image", type=Path, metavar="CANDIDATE.bin",
                      help="Compare one partial transfer on the original boot. The positional application stays current.")
    incident = parser.add_mutually_exclusive_group()
    incident.add_argument("--failed-boot", nargs=2, type=Path, metavar=("STATUS.json", "CANDIDATE.bin"),
                          help="With --verify-recovery, check a separate failed boot from saved local status and image")
    incident.add_argument("--interrupted-transfer", nargs=2, type=Path, metavar=("FAILED.json", "CANDIDATE.bin"),
                          help="With --verify-recovery, check a partial transfer and idle counters across three receipts")
    parser.add_argument("--release-bundle", type=Path, help="Recheck a signed OTA ZIP against the accepted application")
    parser.add_argument("--publisher-key", type=Path, help="Independently trusted OpenSSH Ed25519 public key")
    parser.add_argument("--channel", choices=CHANNELS, help="Intended channel in the signed bundle")
    parser.add_argument("--allow-channel-switch", action="store_true", help="Permit a deliberate channel change on handoff")
    parser.add_argument("--require-local-settings", action="store_true",
                        help="Require matching records, saved progress, disarmed restart and OLED language on both boots")
    parser.add_argument("--require-all-backup-scopes", action="store_true",
                        help="Require all eleven backup scopes on the two boots and in the archive")
    parser.add_argument("--recovery-application", type=Path, metavar="CURRENT.bin",
                        help="Recheck the original local binary against the preflight receipt on a handoff")
    args = parser.parse_args()
    release = (args.release_bundle, args.publisher_key, args.channel)
    if args.allow_channel_switch and not args.require_handoff:
        parser.error("Channel changes require --require-handoff")
    if any(release) and not (args.require_handoff and all(release)):
        parser.error("Signed release checks require --require-handoff, --release-bundle, --publisher-key and --channel")
    strict = args.require_handoff or args.verify_recovery
    if args.failed_boot and not args.verify_recovery:
        parser.error("--failed-boot requires --verify-recovery")
    if args.interrupted_transfer and not args.verify_recovery:
        parser.error("--interrupted-transfer requires --verify-recovery")
    if args.failed_transfer_image and (not args.capture_receipt or args.require_new_boot or args.require_slot_change):
        parser.error("--failed-transfer-image requires --capture-receipt and the same boot and slot")
    if args.recovery_application and not args.require_handoff:
        parser.error("--recovery-application requires --require-handoff")
    if args.require_all_backup_scopes and not strict:
        parser.error("--require-all-backup-scopes requires --require-handoff or --verify-recovery")
    if args.require_local_settings and not strict:
        parser.error("--require-local-settings requires --require-handoff or --verify-recovery")
    if strict and not args.capture_receipt:
        parser.error("Handoff and recovery checks require --capture-receipt")
    if args.verify_recovery and args.require_slot_change:
        parser.error("--verify-recovery conflicts with --require-slot-change")
    if args.require_slot_change and not args.capture_receipt:
        parser.error("--require-slot-change requires --capture-receipt")
    if args.require_pump_records and not args.capture_receipt:
        parser.error("--require-pump-records requires --capture-receipt")
    if args.require_idle_counters and (not args.capture_receipt or strict or args.require_new_boot or args.require_slot_change):
        parser.error("--require-idle-counters requires --capture-receipt and the same boot and slot")
    if args.require_idle_since_boot and (args.require_idle_counters or args.failed_transfer_image):
        parser.error("--require-idle-since-boot is incompatible with original-boot checks")
    try:
        manifest, *_ = read_verified_backup(args.backup)
        post = read_receipt(args.postflight)
        image = verify_postflight_image(args.application, post, require_chip_revision=strict or args.require_chip_revision,
                                        require_running_image=strict or args.require_running_image)
        if args.failed_transfer_image:
            result = verify_failed_transfer(manifest, read_receipt(args.capture_receipt), post, image,
                                            args.board_id, args.expect_slot, args.failed_transfer_image,
                                            expected_reset=args.expect_reset_reason,
                                            require_chip_revision=args.require_chip_revision,
                                            require_running_image=args.require_running_image)
        elif strict:
            before = read_receipt(args.capture_receipt)
            result = verify_handoff(manifest, before, post, image, args.board_id,
                                    args.expect_slot, expected_reset=args.expect_reset_reason, recovery=args.verify_recovery,
                                    allow_switch=args.allow_channel_switch)
            if args.failed_boot:
                result["failed_boot"] = failed_boot_evidence(result, *args.failed_boot)
            if args.interrupted_transfer:
                result["interrupted_transfer"] = interrupted_transfer_evidence(
                    manifest, before, result, image, *args.interrupted_transfer)
            omitted = result["backup_scopes"]["omitted"]
            if args.require_all_backup_scopes and omitted:
                raise ValueError("Missing backup scopes: " + ", ".join(omitted))
            if args.recovery_application:
                result["recovery_application"] = check_recovery_application(
                    args.recovery_application, before, result["checked_chip_revision"])
            if args.require_local_settings and not (result.get("local_records_matched") and
                                                    result.get("oled_language_matched") and
                                                    result.get("local_progress_matched_disarmed")):
                raise ValueError("Missing local record or OLED language evidence on one or both boots")
            if args.release_bundle:
                result["signed_release"] = signed_release_evidence(*release, before, image,
                                                                  allow_switch=args.allow_channel_switch)
        else:
            result = verify_update(manifest, post, image, args.board_id, args.expect_slot,
                                   expected_reset=args.expect_reset_reason, require_new_boot=args.require_new_boot)
            if args.capture_receipt:
                receipt = check_receipt(manifest, args.capture_receipt)
                result.update(capture_evidence(receipt, result, require_slot_change=args.require_slot_change,
                                               require_chip_revision=args.require_chip_revision))
        if args.require_pump_records and not result.get("pump_records_matched"):
            raise ValueError("Missing paired pump record evidence")
        if args.require_idle_counters and not result.get("idle_counters_unchanged"):
            raise ValueError("Missing paired idle counters within the original boot")
        if args.require_idle_since_boot and not result.get("new_boot_counters_zero"):
            raise ValueError("Expected a new boot with complete zero output counters")
    except (ValueError, OSError, BadZipFile, RuntimeError, zlib.error) as error:
        parser.exit(1, f"{error}\n")
    print(json.dumps(result, indent=2))
