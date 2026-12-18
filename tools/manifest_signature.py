"""Verify detached Founder release signatures with a pinned OpenSSH key."""

import base64
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory


OTA_SIGNATURE_NAMESPACE = "founder-ota@grovahome"
FIRST_FLASH_SIGNATURE_NAMESPACE = "founder-first-flash@grovahome"
PUBLISHER_PRINCIPAL = "grova-founder-release"
MAX_PUBLIC_KEY_BYTES = 1024
MAX_SIGNATURE_BYTES = 4096
ED25519_HEADER = b"\x00\x00\x00\x0bssh-ed25519\x00\x00\x00\x20"


def read_signature(signature):
    with signature.open("rb") as source:
        signed = source.read(MAX_SIGNATURE_BYTES + 1)
    if not signed or len(signed) > MAX_SIGNATURE_BYTES:
        raise ValueError("Invalid release manifest signature size")
    return signed


def verify_manifest_signature(payload, signature, publisher_key, namespace):
    if (signature is None) != (publisher_key is None):
        raise ValueError("Supply both the release signature and the trusted publisher key")
    if signature is None:
        return False

    verify_signature_bytes(payload, read_signature(signature), publisher_key, namespace)
    return True


def publisher_bytes(publisher_key):
    with publisher_key.open("rb") as source:
        key = source.read(MAX_PUBLIC_KEY_BYTES + 1)
    lines = key.strip().splitlines()
    fields = lines[0].split(maxsplit=2) if len(lines) == 1 else []
    if (len(key) > MAX_PUBLIC_KEY_BYTES or len(fields) < 2 or fields[0] != b"ssh-ed25519" or
            not re.fullmatch(rb"[A-Za-z0-9+/]{68}", fields[1])):
        raise ValueError("Expected a single OpenSSH Ed25519 publisher public key")
    blob = base64.b64decode(fields[1], validate=True)
    if not blob.startswith(ED25519_HEADER) or not any(blob[len(ED25519_HEADER):]):
        raise ValueError("Invalid OpenSSH Ed25519 publisher public key")
    return blob[len(ED25519_HEADER):]


def write_publisher_header(publisher_key, destination):
    key = publisher_bytes(publisher_key)
    header = ('#pragma once\n#define GROVA_OTA_KEY_HEX "' + key.hex() + '"\n'
              '#define GROVA_OTA_KEY_BYTES {' + ','.join(map(str, key)) + '}\n')
    if not destination.exists() or destination.read_text(encoding="ascii") != header:
        destination.write_text(header, encoding="ascii")


def verify_signature_bytes(payload, signed, publisher_key, namespace):
    key = publisher_bytes(publisher_key)
    executable = shutil.which("ssh-keygen")
    if (not executable or not Path(executable).is_absolute() or
            Path(executable).parent.resolve() == Path.cwd().resolve()):
        raise RuntimeError("Install OpenSSH ssh-keygen on the system PATH to verify a manifest signature")
    with TemporaryDirectory(prefix="grova-manifest-signature-") as temporary:
        allowed_signers = Path(temporary) / "allowed_signers"
        signature_file = Path(temporary) / "manifest.sig"
        allowed_signers.write_bytes(PUBLISHER_PRINCIPAL.encode("ascii") + b" ssh-ed25519 " +
                                    base64.b64encode(ED25519_HEADER + key) + b"\n")
        signature_file.write_bytes(signed)
        try:
            result = subprocess.run(
                [executable, "-Y", "verify", "-f", str(allowed_signers), "-I", PUBLISHER_PRINCIPAL,
                 "-n", namespace, "-s", str(signature_file)],
                input=payload, capture_output=True, cwd=temporary, timeout=10,
            )
        except subprocess.TimeoutExpired as error:
            raise RuntimeError("Manifest signature verification timed out") from error
    if result.returncode != 0:
        raise ValueError("Release manifest signature does not match the trusted publisher key and namespace")
    return key
