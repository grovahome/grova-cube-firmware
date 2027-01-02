"""Match two local USB records to one approved signed Founder release, offline."""

import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from bench_identity import read_status
from check_publisher_rotation import observation
from compare_actuation_history import CUBE_ID
from firmware_image import OTA_SIGNATURE_BYTES, validate_chip_revision
from qualify_signed_release import qualify
from record_soak import UINT32_MAX

FIELDS = {"cube_id", "boot_session_id", "secure_boot", "flash_encryption", "encryption_enabled"}


def check_boot(status, security, *, board_id, request, publisher_key, policy, expect_manifest_sha256,
               require_protection=False):
    if (not isinstance(status, dict) or not isinstance(board_id, str)
            or not CUBE_ID.fullmatch(board_id) or status.get("cube_id") != board_id):
        raise ValueError("Require the expected Core and one saved USB status")
    if (not isinstance(security, dict) or set(security) != FIELDS or security["cube_id"] != board_id
            or security["boot_session_id"] != status.get("boot_session_id")):
        raise ValueError("Require security and status from the same Core and boot")
    mode = security["flash_encryption"]
    if (type(security["secure_boot"]) is not bool or mode not in ("disabled", "development", "release")
            or security["encryption_enabled"] is not (mode != "disabled")):
        raise ValueError("Invalid Secure Boot or inconsistent flash encryption observations")
    if require_protection and (not security["secure_boot"] or mode != "release"):
        raise ValueError("Expected Secure Boot and release-mode flash encryption on the designated device")
    revision = status.get("equipment_revision")
    if type(revision) is not int or not 0 <= revision <= UINT32_MAX:
        raise ValueError("Expected a numeric equipment revision")
    chip = validate_chip_revision(status.get("chip_revision"))
    with TemporaryDirectory(prefix="founder-boot-") as work:
        transfer = Path(work) / "transfer.bin"
        # Verify all three signatures and consume those exact bytes. Never
        # re-open the mutable request to select an image for comparison.
        release = qualify(request, publisher_key, policy, expect_manifest_sha256,
                          output=transfer, chip_revision=chip)
        running = observation(status, board_id, revision, chip, transfer.read_bytes()[:-OTA_SIGNATURE_BYTES])
    return dict(security, equipment_revision=revision, chip_revision=chip,
                firmware_version=running["firmware_version"], firmware_image_sha256=running["firmware_image_sha256"],
                ota_publisher_ed25519=running["ota_publisher_ed25519"], manifest_sha256=release["manifest_sha256"],
                source_commit=release["source_commit"], source_dirty=release["source_dirty"],
                channel=release["channel"], signatures_verified=release["signatures_verified"],
                protection_required=require_protection, physical_acceptance="OPEN")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("status", type=Path)
    parser.add_argument("security", type=Path)
    parser.add_argument("--board-id", required=True)
    parser.add_argument("--request", type=Path, required=True)
    parser.add_argument("--publisher-key", type=Path, required=True)
    parser.add_argument("--policy", type=Path, required=True)
    parser.add_argument("--expect-manifest-sha256", required=True)
    parser.add_argument("--require-protection", action="store_true",
                        help="Require reported Secure Boot and release-mode flash encryption")
    options = vars(parser.parse_args())
    try:
        report = check_boot(read_status(options.pop("status")), read_status(options.pop("security")), **options)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
