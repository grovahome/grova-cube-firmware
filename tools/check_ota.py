"""Check a paused Founder bench controller with one read-only status request."""

import argparse
from http.client import HTTPConnection, HTTPException, HTTPSConnection
import json
from pathlib import Path
import re
from urllib.parse import urlsplit

from firmware_image import verify_ota_image
from record_soak import reports_all_outputs_off


STATUS_PATH = "/api/v1/status"
FOUNDER_PROFILE = "grova_founder_s3"
ELF_SHA256 = re.compile(r"[0-9a-fA-F]{64}")


def get_status(origin):
    url = urlsplit(origin)
    if (url.scheme not in ("http", "https") or not url.hostname or
            url.username is not None or url.password is not None or
            url.path not in ("", "/") or url.query or url.fragment):
        raise ValueError("Provide the HTTP origin of the intended controller")

    connection_type = HTTPSConnection if url.scheme == "https" else HTTPConnection
    connection = connection_type(url.hostname, url.port, timeout=5)
    try:
        connection.request("GET", STATUS_PATH)
        with connection.getresponse() as response:
            if response.status != 200:
                raise ValueError(f"Status returned HTTP {response.status}")
            return json.load(response)
    finally:
        connection.close()


def check_status(status, board_id, revision, expected_elf):
    if not isinstance(status, dict):
        raise ValueError("Expected a status object")
    if status.get("cube_id") != board_id:
        raise ValueError("Board ID does not match")
    if (status.get("hardware_profile") != FOUNDER_PROFILE or
            status.get("firmware_build_env") != FOUNDER_PROFILE):
        raise ValueError("Expected the Founder S3 hardware profile and build environment")
    if status.get("ota_ready") is not True:
        raise ValueError("Controller is not ready for OTA")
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
        if not isinstance(fingerprint, str) or not ELF_SHA256.fullmatch(fingerprint):
            raise ValueError("Invalid firmware ELF SHA-256")
        fingerprint = fingerprint.lower()
    if expected_elf is not None and fingerprint != expected_elf:
        raise ValueError("Firmware ELF SHA-256 does not match")
    return {
        "cube_id": board_id,
        "hardware_profile": FOUNDER_PROFILE,
        "firmware_version": version,
        "firmware_elf_sha256": fingerprint,
        "equipment_revision": revision,
        "ota_ready": True,
        "paused": True,
        "all_outputs_off": True,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin", help="Controller HTTP origin")
    parser.add_argument("--board-id", required=True, help="Expected board ID")
    parser.add_argument("--revision", type=int, required=True, help="Expected equipment revision")
    expected_build = parser.add_mutually_exclusive_group()
    expected_build.add_argument("--expect-elf-sha256", help="Expected running ELF fingerprint after OTA")
    expected_build.add_argument("--application", type=Path, help="Verify this image and match its ELF fingerprint after OTA")
    args = parser.parse_args()
    if not args.board_id.strip():
        parser.error("--board-id must be nonempty")
    if not 0 <= args.revision < 2**32:
        parser.error("--revision must be an unsigned 32-bit integer")
    expected_elf = args.expect_elf_sha256
    if expected_elf is not None:
        if not ELF_SHA256.fullmatch(expected_elf):
            parser.error("--expect-elf-sha256 must be 64 hexadecimal digits")
        expected_elf = expected_elf.lower()
    try:
        application = verify_ota_image(args.application) if args.application else None
        if application:
            expected_elf = application["firmware_elf_sha256"]
        status = get_status(args.origin)
        report = check_status(status, args.board_id, args.revision, expected_elf)
        if application:
            report["application_sha256"] = application["application_sha256"]
    except (ValueError, OSError, HTTPException) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
