"""Select and verify a Founder OTA application from a trusted local release manifest."""

import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

from firmware_image import verify_ota_image
from package_firmware import TARGET, parse_manifest, read_manifest_bytes

CHANNELS = ("stable", "beta")
SIGNATURE_NAMESPACE = "founder-ota@grovahome"
PUBLISHER_PRINCIPAL = "grova-founder-release"
MAX_PUBLIC_KEY_BYTES = 1024
MAX_SIGNATURE_BYTES = 4096


def release_version(version):
    if isinstance(version, str):
        if stable := re.fullmatch(r"v([0-9]{1,5})\.([0-9]{1,5})\.([0-9]{1,5})", version):
            return "stable", tuple(map(int, stable.groups()))
        if beta := re.fullmatch(r"founder-dev\.([0-9]{8})\.([0-9]{1,10})", version):
            date, revision = beta.groups()
            datetime.strptime(date, "%Y%m%d")
            return "beta", (int(date), int(revision))
    raise ValueError("Invalid Founder release version")


def verify_catalog_signature(payload, signature, publisher_key):
    with publisher_key.open("rb") as source:
        key = source.read(MAX_PUBLIC_KEY_BYTES + 1)
    lines = key.strip().splitlines()
    fields = lines[0].split(maxsplit=2) if len(lines) == 1 else []
    if (len(key) > MAX_PUBLIC_KEY_BYTES or len(fields) < 2 or fields[0] != b"ssh-ed25519" or
            not re.fullmatch(rb"[A-Za-z0-9+/]{68}", fields[1])):
        raise ValueError("Expected a single OpenSSH Ed25519 publisher public key")
    with signature.open("rb") as source:
        signed = source.read(MAX_SIGNATURE_BYTES + 1)
    if not signed or len(signed) > MAX_SIGNATURE_BYTES:
        raise ValueError("Invalid release catalog signature size")
    executable = shutil.which("ssh-keygen")
    if (not executable or not Path(executable).is_absolute() or
            Path(executable).parent.resolve() == Path.cwd().resolve()):
        raise RuntimeError("Install OpenSSH ssh-keygen on the system PATH to verify a catalog signature")
    with TemporaryDirectory(prefix="grova-ota-signature-") as temporary:
        allowed_signers = Path(temporary) / "allowed_signers"
        signature_file = Path(temporary) / "catalog.sig"
        allowed_signers.write_bytes(b" ".join([PUBLISHER_PRINCIPAL.encode("ascii"), *fields[:2]]) + b"\n")
        signature_file.write_bytes(signed)
        try:
            result = subprocess.run(
                [executable, "-Y", "verify", "-f", str(allowed_signers), "-I", PUBLISHER_PRINCIPAL,
                 "-n", SIGNATURE_NAMESPACE, "-s", str(signature_file)],
                input=payload, capture_output=True, cwd=temporary, timeout=10,
            )
        except subprocess.TimeoutExpired as error:
            raise RuntimeError("Catalog signature verification timed out") from error
    if result.returncode != 0:
        raise ValueError("Release catalog signature does not match the trusted publisher key")


def verify_release_manifest(path, channel="stable", installed=None, allow_switch=False, *,
                            require_embedded_version=False, signature=None, publisher_key=None):
    if (signature is None) != (publisher_key is None):
        raise ValueError("Supply both the release signature and the trusted publisher key")
    raw = read_manifest_bytes(path)
    if signature is not None:
        verify_catalog_signature(raw, signature, publisher_key)
    manifest = parse_manifest(raw)
    if (not isinstance(manifest, dict) or set(manifest) != {"format", "version", "target", "channels"} or
            manifest["format"] != "grova-founder-ota-catalog" or type(manifest["version"]) is not int or
            manifest["version"] != 1 or manifest["target"] != TARGET):
        raise ValueError("Invalid Founder OTA manifest format or target")
    entries = manifest["channels"]
    if not isinstance(entries, dict) or not entries or entries.keys() - set(CHANNELS):
        raise ValueError("Manifest requires stable or beta channel entries")
    versions = {}
    for name, entry in entries.items():
        if not isinstance(entry, dict) or set(entry) != {"version", "file", "sha256"}:
            raise ValueError(f"Invalid {name} release entry")
        version_channel, version_key = release_version(entry["version"])
        if version_channel != name:
            raise ValueError(f"Release version does not belong to the {name} channel")
        filename, digest = entry["file"], entry["sha256"]
        if (not isinstance(filename, str) or not re.fullmatch(r"[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,91}\.bin", filename) or
                not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest)):
            raise ValueError(f"Invalid {name} artifact filename or SHA-256")
        versions[name] = version_key
    if channel not in entries:
        raise ValueError(f"No {channel} release in the manifest")

    entry = entries[channel]
    transition = "uncompared"
    if installed is not None:
        installed_channel, installed_key = release_version(installed)
        if installed_channel != channel and not allow_switch:
            raise ValueError("Selecting a different installed channel requires --allow-channel-switch")
        if installed_channel != channel:
            transition = "channel_switch"
        elif versions[channel] < installed_key:
            raise ValueError("Selected release is older than the installed firmware")
        else:
            transition = "current" if versions[channel] == installed_key else "upgrade"

    application = path.parent.resolve() / entry["file"]
    if application.resolve() != application:
        raise ValueError("Release image resolves through a link")
    image = verify_ota_image(application)
    if image["application_sha256"] != entry["sha256"]:
        raise ValueError("Release image SHA-256 does not match the manifest")
    embedded_version = image.get("firmware_version")
    if embedded_version is None and require_embedded_version:
        raise ValueError("Founder firmware version is missing from the release image")
    if embedded_version is not None and embedded_version != entry["version"]:
        raise ValueError("Firmware version in the release image does not match the manifest")
    return {"channel": channel, "version": entry["version"], "file": entry["file"],
            "transition": transition, "catalog_signature_verified": signature is not None, **image}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--channel", choices=CHANNELS, default="stable")
    parser.add_argument("--installed-version")
    parser.add_argument("--allow-channel-switch", action="store_true")
    parser.add_argument("--require-embedded-version", action="store_true")
    parser.add_argument("--signature", type=Path, help="Detached OpenSSH signature for the release catalog")
    parser.add_argument("--publisher-key", type=Path, help="Trusted OpenSSH Ed25519 publisher public key")
    args = parser.parse_args()
    try:
        report = verify_release_manifest(args.manifest, args.channel, args.installed_version, args.allow_channel_switch,
                                         require_embedded_version=args.require_embedded_version,
                                         signature=args.signature, publisher_key=args.publisher_key)
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
