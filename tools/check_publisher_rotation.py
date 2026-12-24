"""Check archived Founder evidence after a separately authorized publisher replacement.

This offline check reads public keys, two local status captures and signed
release files. It cannot change a device's trust anchor or revoke a key.
"""

import argparse
import hashlib
import json
from pathlib import Path

from bench_identity import read_status
from check_ota import check_status
from compare_actuation_history import CUBE_ID
from firmware_image import (SHA256_SIZE, pause_evidence, read_ota_image, transfer_size,
                            validate_chip_revision, verify_ota_image_data)
from manifest_signature import (OTA_SIGNATURE_NAMESPACE, publisher_bytes, read_signature,
                                verify_signature_bytes)
from package_firmware import package_file, read_manifest_bytes
from record_soak import UINT32_MAX
from select_ota_release import release_report, release_version, select_entry
from signed_ota import IMAGE_NAMESPACE, raw_signature


def observation(status, board, revision, chip, application, previous_boot=None):
    image = verify_ota_image_data(application, "firmware.bin", chip_revision=chip)
    report = check_status(status, board, revision, image["firmware_elf_sha256"],
                          previous_boot_session=previous_boot, require_healthy=True,
                          require_zero_analog_setpoints=True, require_running_image=True,
                          expected_image=application[-SHA256_SIZE:].hex())
    if (report.get("chip_revision") != chip or not report.get("boot_session_id")
            or status.get("outputs_ready") is not True or status.get("active_faults") != []
            or status.get("warning") != "OK" or len(pause_evidence(status, require_healthy=True)) != 3):
        raise ValueError("Require one healthy board, known boot and saved Pause at each observation")
    # USB recovery can leave no SDK OTA record. A pending or failed boot
    # must never qualify as evidence of a completed change.
    ota = status.get("firmware_ota")
    if ("firmware_ota" not in report or "ota_rollback" in status
            or ota.get("state") not in ("valid", "not_recorded")
            or ("acceptance" in ota and (ota["state"] != "valid" or ota["acceptance"] != "accepted"))):
        raise ValueError("Require known running slot, resolved boot state and no rollback")
    if (report["firmware_version"] != image.get("firmware_version")
            or "ota_publisher_ed25519" not in report):
        raise ValueError("Require signed-profile status matching the archived application version")
    transfer_size(report, image)  # Match the reported pin to the embedded pin.
    return {"boot_session_id": report["boot_session_id"], "running_slot": ota["running_slot"],
            "sdk_state": ota["state"], "firmware_image_sha256": report["firmware_image_sha256"], **image}


def check_rotation(before, after, *, board_id, retired_key, publisher_key, prior_application,
                   catalog, catalog_signature, image_signature):
    if not isinstance(board_id, str) or not CUBE_ID.fullmatch(board_id) or not isinstance(before, dict):
        raise ValueError("Supply the expected Founder board ID and a local status")
    chip = validate_chip_revision(before.get("chip_revision"))
    revision = before.get("equipment_revision")
    if type(revision) is not int or not 0 <= revision <= UINT32_MAX:
        raise ValueError("Missing or invalid equipment revision")
    old = observation(before, board_id, revision, chip, read_ota_image(prior_application))
    retired = {publisher_bytes(path) for path in retired_key}
    if bytes.fromhex(old["ota_publisher_ed25519"]) not in retired:
        raise ValueError("Previous receiver pin missing from the retired publisher list")

    # Verify both signatures against the same independently supplied
    # replacement pin. The catalog binds target, channel, version and bytes.
    payload = read_manifest_bytes(catalog)
    pin = verify_signature_bytes(payload, read_signature(catalog_signature), publisher_key, OTA_SIGNATURE_NAMESPACE)
    if pin in retired:
        raise ValueError("Replacement publisher is retired")
    channel, _ = release_version(old["firmware_version"])
    entries, transition = select_entry(payload, channel, old["firmware_version"], False)
    entry = entries[channel]
    candidate = read_ota_image(package_file(catalog.parent, entry["file"]))
    new = observation(after, board_id, revision, chip, candidate, old["boot_session_id"])
    release_report(new, channel, entry, transition, True, True)
    if new["ota_publisher_ed25519"] != pin.hex():
        raise ValueError("Replacement receiver differs from the authorized catalog publisher")
    signed = read_signature(image_signature)
    if verify_signature_bytes(candidate, signed, publisher_key, IMAGE_NAMESPACE) != pin:
        raise ValueError("Image and catalog publishers differ")
    trailer = raw_signature(signed, pin)
    return {"scope": "archived_publisher_replacement", "cube_id": board_id,
            "equipment_revision": revision, "channel": channel, "retired_key_count": len(retired),
            "before": old, "after": new, "catalog_sha256": hashlib.sha256(payload).hexdigest(),
            "transfer_sha256": hashlib.sha256(candidate + trailer).hexdigest(),
            "catalog_signature_verified": True, "image_signature_verified": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--retired-key", type=Path, action="append", required=True,
                        help="Retired public key, repeat for the full retired list")
    parser.add_argument("--publisher-key", type=Path, required=True, help="Trusted replacement public key")
    parser.add_argument("--prior-application", type=Path, required=True, help="Previous standalone firmware.bin")
    parser.add_argument("--catalog", type=Path, required=True, help="Replacement catalog beside its application")
    parser.add_argument("--catalog-signature", type=Path, required=True)
    parser.add_argument("--image-signature", type=Path, required=True)
    args = parser.parse_args()
    try:
        args.before = read_status(args.before)
        args.after = read_status(args.after)
        result = check_rotation(**vars(args))
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
