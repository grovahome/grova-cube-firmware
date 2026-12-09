"""Select and verify a Founder OTA application from a trusted local release manifest."""

import argparse
from datetime import datetime
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile
import zlib

from firmware_image import FOUNDER_OTA_SLOT_BYTES, verify_ota_image, verify_ota_image_data
from manifest_signature import MAX_SIGNATURE_BYTES, OTA_SIGNATURE_NAMESPACE, verify_manifest_signature, verify_signature_bytes
from package_firmware import MAX_MANIFEST_BYTES, TARGET, parse_manifest, read_manifest_bytes

CHANNELS = ("stable", "beta")
RELEASE_FILENAME = re.compile(r"[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,91}\.bin")


def release_version(version):
    if isinstance(version, str):
        if stable := re.fullmatch(r"v([0-9]{1,5})\.([0-9]{1,5})\.([0-9]{1,5})", version):
            return "stable", tuple(map(int, stable.groups()))
        if beta := re.fullmatch(r"founder-dev\.([0-9]{8})\.([0-9]{1,10})", version):
            date, revision = beta.groups()
            datetime.strptime(date, "%Y%m%d")
            return "beta", (int(date), int(revision))
    raise ValueError("Invalid Founder release version")


def select_entry(raw, channel, installed, allow_switch):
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
        if (not isinstance(filename, str) or not RELEASE_FILENAME.fullmatch(filename) or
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

    return entries, transition


def release_report(image, channel, entry, transition, verified, require_embedded_version):
    if image["application_sha256"] != entry["sha256"]:
        raise ValueError("Release image SHA-256 does not match the manifest")
    embedded_version = image.get("firmware_version")
    if embedded_version is None and require_embedded_version:
        raise ValueError("Founder firmware version is missing from the release image")
    if embedded_version is not None and embedded_version != entry["version"]:
        raise ValueError("Firmware version in the release image does not match the manifest")
    return {"channel": channel, "version": entry["version"], "file": entry["file"],
            "transition": transition, "catalog_signature_verified": verified, **image}


def verify_release_manifest(path, channel="stable", installed=None, allow_switch=False, *,
                            require_embedded_version=False, signature=None, publisher_key=None):
    raw = read_manifest_bytes(path)
    verified = verify_manifest_signature(raw, signature, publisher_key, OTA_SIGNATURE_NAMESPACE)
    entries, transition = select_entry(raw, channel, installed, allow_switch)
    entry = entries[channel]
    application = path.parent.resolve() / entry["file"]
    if application.resolve() != application:
        raise ValueError("Release image resolves through a link")
    image = verify_ota_image(application)
    return release_report(image, channel, entry, transition, verified, require_embedded_version)


def verify_release_bundle(path, channel="stable", installed=None, allow_switch=False, *, publisher_key=None):
    limits = {"releases.json": MAX_MANIFEST_BYTES, "releases.json.sig": MAX_SIGNATURE_BYTES,
              "stable.bin": FOUNDER_OTA_SLOT_BYTES, "beta.bin": FOUNDER_OTA_SLOT_BYTES}
    # Bound the complete input, including the ZIP central directory, before opening it.
    with path.open("rb") as source:
        if source.seek(0, 2) > sum(limits.values()) + 65536:
            raise ValueError("OTA bundle exceeds the two-channel package size")
        with ZipFile(source) as archive:
            names = set()
            for member in archive.infolist():
                name = member.filename
                if name in names or name not in limits or not 0 < member.file_size <= limits[name]:
                    raise ValueError("Invalid or duplicate OTA bundle member")
                names.add(name)
            if "releases.json" not in names:
                raise ValueError("Catalog missing from OTA bundle")
            raw = archive.read("releases.json")
            signed = "releases.json.sig" in names
            if signed != (publisher_key is not None):
                raise ValueError("A signed bundle and trusted publisher key are required together")
            if signed:
                verify_signature_bytes(raw, archive.read("releases.json.sig"), publisher_key, OTA_SIGNATURE_NAMESPACE)
            entries, transition = select_entry(raw, channel, installed, allow_switch)
            files = {key + ".bin" for key in entries}
            catalog_names_match = all(value["file"] == key + ".bin" for key, value in entries.items())
            if not catalog_names_match or files != names - {"releases.json", "releases.json.sig"}:
                raise ValueError("Bundle applications do not match the catalog channels")
            entry = entries[channel]
            image = verify_ota_image_data(archive.read(entry["file"]), entry["file"])
            return release_report(image, channel, entry, transition, signed, True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--bundle", action="store_true", help="Read a distribution ZIP directly")
    parser.add_argument("--channel", choices=CHANNELS, default="stable")
    parser.add_argument("--installed-version")
    parser.add_argument("--allow-channel-switch", action="store_true")
    parser.add_argument("--require-embedded-version", action="store_true")
    parser.add_argument("--signature", type=Path, help="Detached OpenSSH signature for the release catalog")
    parser.add_argument("--publisher-key", type=Path, help="Trusted OpenSSH Ed25519 publisher public key")
    args = parser.parse_args()
    try:
        if args.bundle:
            if args.signature:
                raise ValueError("Use the signature inside the distribution ZIP with --publisher-key")
            report = verify_release_bundle(args.manifest, args.channel, args.installed_version, args.allow_channel_switch,
                                           publisher_key=args.publisher_key)
        else:
            report = verify_release_manifest(args.manifest, args.channel, args.installed_version, args.allow_channel_switch,
                                             require_embedded_version=args.require_embedded_version,
                                             signature=args.signature, publisher_key=args.publisher_key)
    except (BadZipFile, OSError, ValueError, RuntimeError, zlib.error) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
