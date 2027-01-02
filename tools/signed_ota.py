"""Prepare an OTA transfer for a Founder S3 signed qualification build, offline."""

import argparse
import base64
import hashlib
import json
from pathlib import Path
import struct

from firmware_image import FOUNDER_OTA_SLOT_BYTES, OTA_SIGNATURE_BYTES, read_ota_image, verify_ota_image_data
from manifest_signature import ED25519_HEADER, read_signature, verify_signature_bytes
from ota_artifact import new_artifact
from select_ota_release import release_version

IMAGE_NAMESPACE = "founder-ota-image@grovahome"


def ssh_string(data):
    return struct.pack(">I", len(data)) + data


def raw_signature(signed, key):
    # Only the single SSHSIG encoding reproduced by the controller is supported.
    lines = signed.splitlines()
    if (len(lines) < 3 or lines[0] != b"-----BEGIN SSH SIGNATURE-----" or
            lines[-1] != b"-----END SSH SIGNATURE-----"):
        raise ValueError("Expected a detached OpenSSH image signature")
    blob = base64.b64decode(b"".join(lines[1:-1]), validate=True)
    prefix = (b"SSHSIG\x00\x00\x00\x01" + ssh_string(ED25519_HEADER + key) +
              ssh_string(IMAGE_NAMESPACE.encode("ascii")) + ssh_string(b"") +
              ssh_string(b"sha256"))
    raw = blob[-OTA_SIGNATURE_BYTES:]
    if len(raw) != OTA_SIGNATURE_BYTES or blob != prefix + ssh_string(ssh_string(b"ssh-ed25519") + ssh_string(raw)):
        raise ValueError("Expected an Ed25519 SSHSIG v1 image signature with -O hashalg=sha256")
    return raw


def prepare_transfer(application, signature, publisher_key, output):
    data = read_ota_image(application)
    if len(data) + OTA_SIGNATURE_BYTES > FOUNDER_OTA_SLOT_BYTES:
        raise ValueError("Signed transfer exceeds the Founder S3 OTA slot capacity")
    report = verify_ota_image_data(data, application.name)
    release_version(report.get("firmware_version"))
    signed = read_signature(signature)
    key = verify_signature_bytes(data, signed, publisher_key, IMAGE_NAMESPACE)
    if report.get("ota_publisher_ed25519") != key.hex():
        raise ValueError("Candidate must retain the trusted OTA publisher")
    transfer = data + raw_signature(signed, key)
    with new_artifact(output, "grova-signed-ota-") as stream:
        stream.write(transfer)
    return dict(report, transfer_bytes=len(transfer), transfer_sha256=hashlib.sha256(transfer).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("application", type=Path)
    parser.add_argument("--signature", type=Path, required=True)
    parser.add_argument("--publisher-key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="New transfer file, including the 64-byte trailer")
    args = parser.parse_args()
    try:
        print(json.dumps(prepare_transfer(**vars(args)), indent=2))
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
