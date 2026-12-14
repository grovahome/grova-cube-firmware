"""Check a saved pre-OTA backup and post-OTA report against the intended bench application."""

import argparse
import json
from pathlib import Path
from zipfile import BadZipFile

from check_ota import RESET_REASONS, runtime_diagnostics
from configuration_backup import DIGEST_FIELDS, SCOPE_FIELDS, read_verified_backup, validate_hostname_prefix, validate_rtc_enabled, validate_mqtt_inputs, validate_climate_inputs, validate_climate_targets
from firmware_image import validate_chip_revision, verify_ota_image
from record_soak import (BOOT_SESSION_HEX, FOUNDER_ANALOG_OUTPUT_IDS, FOUNDER_PROFILE,
                         OTA_SLOTS, exact_zero_readings, parse_controller_json)


def verify_postflight_image(path, post, *, require_chip_revision=False):
    if not isinstance(post, dict):
        raise ValueError("Expected a postflight receipt object")
    revision = None
    if "chip_revision" in post:
        revision = validate_chip_revision(post["chip_revision"])
    elif require_chip_revision:
        raise ValueError("Postflight lacks an observed chip revision")
    if "checked_chip_revision" in post and validate_chip_revision(post["checked_chip_revision"]) != revision:
        raise ValueError("Receipt chip revision check differs from its observation")
    return verify_ota_image(path, chip_revision=revision)


def verify_update(manifest, post, image, board, slot, *, expected_reset=None, require_new_boot=False):
    if not isinstance(post, dict) or manifest["cube_id"] != board or post.get("cube_id") != board:
        raise ValueError("Preflight and postflight must identify the commissioned board")
    if post.get("hardware_profile") != FOUNDER_PROFILE or any(post.get(key) is not True for key in
            ("ota_ready", "paused", "all_outputs_off", "healthy", "settings_ok")):
        raise ValueError("Postflight lacks a healthy, paused Founder with all outputs off")
    if not exact_zero_readings(post.get("analog_setpoints_v"), FOUNDER_ANALOG_OUTPUT_IDS):
        raise ValueError("Postflight lacks two measured zero analog setpoints")
    ota = post.get("firmware_ota")
    if (not isinstance(ota, dict) or slot not in OTA_SLOTS or ota.get("running_slot") != slot or
            ota.get("state") != "valid" or ota.get("acceptance") != "accepted"):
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
              "preflight_boot_session_id": manifest["boot_session_id"], "boot_changed": new_boot,
            "firmware_version": image["firmware_version"], "application_sha256": image["application_sha256"],
            "recording_args": ["--version", image["firmware_version"], "--cube-id", board, "--expect-slot", slot,
                               "--expect-boot-session", boot, "--expect-elf-sha256", image["firmware_elf_sha256"],
                               "--expect-equipment-revision", str(post["equipment_revision"]),
                               "--expect-equipment-sha256", post["equipment_sha256"], "--require-zero-analog-setpoints"]}
    if "checked_chip_revision" in image:
        result["checked_chip_revision"] = image["checked_chip_revision"]
    if expected_reset is not None:
        diagnostics = post.get("runtime_diagnostics")
        if not isinstance(diagnostics, dict):
            raise ValueError("Postflight lacks runtime diagnostics")
        result["runtime_diagnostics"] = runtime_diagnostics(
            {**diagnostics, "boot_session_id": boot, "firmware_elf_sha256": image["firmware_elf_sha256"]}, expected_reset)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("backup", type=Path, help="Three-scope ZIP saved before OTA")
    parser.add_argument("postflight", type=Path, help="JSON from check_ota.py after OTA")
    parser.add_argument("application", type=Path, help="Qualified standalone firmware.bin for this run")
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--expect-slot", choices=OTA_SLOTS, required=True)
    parser.add_argument("--require-chip-revision", action="store_true",
                        help="Require observed silicon revision and match it against the local application header")
    parser.add_argument("--require-new-boot", action="store_true",
                        help="Require a different boot from the verified preflight backup, even for the same image")
    parser.add_argument("--expect-reset-reason", choices=RESET_REASONS,
                        help="Require the postflight receipt's runtime measurements for the expected reset cause")
    args = parser.parse_args()
    try:
        manifest, *_ = read_verified_backup(args.backup)
        post = parse_controller_json(args.postflight.read_text(encoding="utf-8-sig"))
        image = verify_postflight_image(args.application, post, require_chip_revision=args.require_chip_revision)
        result = verify_update(manifest, post, image, args.board_id, args.expect_slot,
                               expected_reset=args.expect_reset_reason, require_new_boot=args.require_new_boot)
    except (ValueError, OSError, BadZipFile) as error:
        parser.exit(1, f"{error}\n")
    print(json.dumps(result, indent=2))
