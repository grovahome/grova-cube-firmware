"""Select and verify a Founder OTA application from a trusted local release manifest."""

import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile
import zlib

from check_ota import boot_nvs, checked_progress, preflight_evidence, saved_diagnostics
from configuration_backup import match_capture, read_receipt, verify as verify_backup
from firmware_image import (FOUNDER_OTA_SLOT_BYTES, SHA256_SIZE, parse_application_digest,
                            publisher_evidence, read_ota_image, receipt_chip_revision, running_image_evidence,
                            transfer_size, verify_ota_image_data)
from manifest_signature import MAX_SIGNATURE_BYTES, OTA_SIGNATURE_NAMESPACE, verify_manifest_signature, verify_signature_bytes
from ota_artifact import new_artifact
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


def installed_from_receipt(path, board_id, *, recovery_backup=None):
    if not board_id or not re.fullmatch(r"grova-core-[0-9A-Fa-f]{12}", board_id):
        raise ValueError("A Founder --board-id is required with the installed receipt")
    record = read_receipt(path)
    if not isinstance(record, dict) or record.get("cube_id") != board_id:
        raise ValueError("Expected an OTA preflight receipt for the selected Founder")
    boot, elf = record.get("boot_session_id"), record.get("firmware_elf_sha256")
    if (not isinstance(boot, str) or not re.fullmatch(r"[0-9a-f]{16}", boot) or
            not isinstance(elf, str) or not re.fullmatch(r"[0-9a-f]{64}", elf) or elf == "0" * 64):
        raise ValueError("Preflight receipt requires a boot ID and ELF fingerprint")
    version = record.get("firmware_version")
    release_version(version)
    observation = {"cube_id": board_id, "boot_session_id": boot, "firmware_version": version, "firmware_elf_sha256": elf}
    flags, checks = preflight_evidence(record)
    if "boot_nvs" in record:
        boot_nvs(record)
    if "local_progress" in record:
        checked_progress(record)
    if "runtime_diagnostics" in record:
        saved_diagnostics(record)
    observation.update(flags)
    observation.update(checks)
    observation.update(running_image_evidence(record))
    revision = receipt_chip_revision(record)
    if revision is not None:
        observation["chip_revision"] = revision
    if "application_sha256" in record:
        observation["application_sha256"] = parse_application_digest(record["application_sha256"])
    if recovery_backup is not None:
        manifest = verify_backup(recovery_backup)
        match_capture(manifest, record)
        observation["recovery_backup_version"] = manifest["version"]
    return observation


def check_recovery_application(path, observation, chip_revision):
    if "application_sha256" not in observation:
        raise ValueError("Recovery check needs the installed application SHA-256 from check_ota.py --application")
    data = read_ota_image(path)
    image = verify_ota_image_data(data, path.name, chip_revision=chip_revision)
    publisher_evidence(observation, application=image)
    image.update(running_image_evidence(observation, expected=data[-SHA256_SIZE:].hex()))
    for field in ("firmware_version", "firmware_elf_sha256", "application_sha256"):
        if image.get(field) != observation[field]:
            raise ValueError(f"Recovery application differs from the installed receipt at {field}")
    return image


def check_channel_artifacts(entries):
    # Legacy applications have no embedded version to disambiguate channels.
    if (len({entry["file"].lower() for entry in entries.values()}) != len(entries) or
            len({entry["sha256"] for entry in entries.values()}) != len(entries)):
        raise ValueError("Release channels require distinct filenames and application digests")


def release_transition(installed, candidate, allow_switch=False):
    channel, target = release_version(candidate)
    if installed is None:
        return "uncompared"
    previous_channel, current = release_version(installed)
    if previous_channel != channel:
        if not allow_switch:
            raise ValueError("Selecting a different installed channel requires --allow-channel-switch")
        return "channel_switch"
    if target < current:
        raise ValueError("Selected release is older than the installed firmware")
    if target == current and candidate != installed:
        raise ValueError("Same release number with a different version label")
    return "current" if target == current else "upgrade"


def select_entry(raw, channel, installed, allow_switch):
    manifest = parse_manifest(raw)
    if (not isinstance(manifest, dict) or set(manifest) != {"format", "version", "target", "channels"} or
            manifest["format"] != "grova-founder-ota-catalog" or type(manifest["version"]) is not int or
            manifest["version"] != 1 or manifest["target"] != TARGET):
        raise ValueError("Invalid Founder OTA manifest format or target")
    entries = manifest["channels"]
    if not isinstance(entries, dict) or not entries or entries.keys() - set(CHANNELS):
        raise ValueError("Manifest requires stable or beta channel entries")
    for name, entry in entries.items():
        if not isinstance(entry, dict) or set(entry) != {"version", "file", "sha256"}:
            raise ValueError(f"Invalid {name} release entry")
        version_channel, _ = release_version(entry["version"])
        if version_channel != name:
            raise ValueError(f"Release version does not belong to the {name} channel")
        filename, digest = entry["file"], entry["sha256"]
        if (not isinstance(filename, str) or not RELEASE_FILENAME.fullmatch(filename) or
                not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest)):
            raise ValueError(f"Invalid {name} artifact filename or SHA-256")
    check_channel_artifacts(entries)
    if channel not in entries:
        raise ValueError(f"No {channel} release in the manifest")

    return entries, release_transition(installed, entries[channel]["version"], allow_switch)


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


def _read_manifest(path, channel="stable", installed=None, allow_switch=False, *,
                   require_embedded_version=False, signature=None, publisher_key=None, chip_revision=None):
    raw = read_manifest_bytes(path)
    verified = verify_manifest_signature(raw, signature, publisher_key, OTA_SIGNATURE_NAMESPACE)
    entries, transition = select_entry(raw, channel, installed, allow_switch)
    entry = entries[channel]
    application = path.parent.resolve() / entry["file"]
    if application.resolve() != application:
        raise ValueError("Release image resolves through a link")
    data = read_ota_image(application)
    image = verify_ota_image_data(data, application.name, chip_revision=chip_revision)
    return release_report(image, channel, entry, transition, verified, require_embedded_version), data


def _read_bundle(path, channel="stable", installed=None, allow_switch=False, *, publisher_key=None, chip_revision=None):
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
            data = archive.read(entry["file"])
            image = verify_ota_image_data(data, entry["file"], chip_revision=chip_revision)
            return release_report(image, channel, entry, transition, signed, True), data


def verify_release_manifest(*args, **kwargs):
    return _read_manifest(*args, **kwargs)[0]


def verify_release_bundle(*args, **kwargs):
    return _read_bundle(*args, **kwargs)[0]


def check_reinstall(report, observed, image_digest):
    if publisher_evidence(observed):
        transfer_size(observed, report)
    if report["transition"] == "current":
        check_same_release(report, observed, image_digest)
    check_plan_reader(report, observed)


def check_plan_reader(report, observed):
    # A known schema 3 journal cannot be restored from the configuration
    # ZIP. Require an explicit reader capability even on channel changes.
    journals = observed.get("pump_records")
    if journals and journals["scheduled_runs"][0] == 3 and report.get("supports_plan_ledger_v3") is not True:
        # A byte-identical copy of the installed application can already
        # read that journal, including a build predating the capability tag.
        if any(observed.get(key) != report[key] for key in
               ("application_sha256", "firmware_version", "firmware_elf_sha256")):
            raise ValueError("Selected application lacks support evidence for pump journal schema 3")


def check_same_release(report, observed, image_digest):
    if report["firmware_version"] != observed["firmware_version"]:
        raise ValueError("Same release number with a different version label")
    running_image_evidence(observed, expected=image_digest)
    if report["firmware_elf_sha256"] != observed["firmware_elf_sha256"]:
        raise ValueError("Same release version has a different ELF fingerprint from the installed receipt")
    if "application_sha256" in observed and report["application_sha256"] != observed["application_sha256"]:
        raise ValueError("Same release version differs from the application SHA-256 in the installed receipt")


def export_application(output, data, digest):
    if output.suffix.lower() != ".bin":
        raise ValueError("Use a new .bin destination for the OTA application")
    with new_artifact(output, ".grova-application-") as staged:
        if staged.write(data) != len(data):
            raise OSError("Incomplete OTA application write")
        staged.seek(0)
        if hashlib.sha256(staged.read(len(data) + 1)).hexdigest() != digest:
            raise ValueError("Staged OTA application SHA-256 mismatch")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--bundle", action="store_true", help="Read a distribution ZIP directly")
    parser.add_argument("--channel", choices=CHANNELS, default="stable")
    installed = parser.add_mutually_exclusive_group()
    installed.add_argument("--installed-version")
    installed.add_argument("--installed-receipt", type=Path, help="Use the installed version and ELF from a saved check_ota.py receipt")
    parser.add_argument("--board-id", help="Expected Founder ID for --installed-receipt")
    parser.add_argument("--recovery-application", type=Path, metavar="CURRENT.bin",
                        help="Check a local recovery application against --installed-receipt before exporting")
    parser.add_argument("--recovery-backup", type=Path, metavar="BEFORE.zip",
                        help="Verify a configuration ZIP against the same --installed-receipt before exporting")
    parser.add_argument("--allow-channel-switch", action="store_true")
    parser.add_argument("--require-embedded-version", action="store_true")
    parser.add_argument("--require-pump-records", action="store_true",
                        help="Require a verified pump journal and budget snapshot in --installed-receipt")
    parser.add_argument("--expect-application-sha256", metavar="HEX",
                        help="Require the selected channel to match an independently measured application digest")
    parser.add_argument("--signature", type=Path, help="Detached OpenSSH signature for the release catalog")
    parser.add_argument("--publisher-key", type=Path, help="Trusted OpenSSH Ed25519 publisher public key")
    parser.add_argument("--chip-revision", type=int, help="Check an observed ESP32-S3 revision (major * 100 + minor)")
    parser.add_argument("--export-application", type=Path, metavar="FILE.bin",
                        help="Copy the verified application to a new file after all selection checks")
    args = parser.parse_args()
    if args.require_pump_records and not args.installed_receipt:
        parser.error("--require-pump-records requires --installed-receipt")
    try:
        expected = parse_application_digest(args.expect_application_sha256) if args.expect_application_sha256 is not None else None
        observed = None
        chip_revision = args.chip_revision
        version = args.installed_version
        if args.installed_receipt:
            observed = installed_from_receipt(args.installed_receipt, args.board_id, recovery_backup=args.recovery_backup)
            if args.require_pump_records and "pump_records" not in observed:
                raise ValueError("Missing pump records in the installed receipt")
            version = observed["firmware_version"]
            if "chip_revision" in observed:
                if chip_revision is not None and chip_revision != observed["chip_revision"]:
                    raise ValueError("Requested chip revision differs from the installed receipt")
                chip_revision = observed["chip_revision"]
        elif args.board_id is not None or args.recovery_application or args.recovery_backup:
            raise ValueError("--board-id and recovery checks require --installed-receipt")
        if args.bundle:
            if args.signature:
                raise ValueError("Use the signature inside the distribution ZIP with --publisher-key")
            report, data = _read_bundle(args.manifest, args.channel, version, args.allow_channel_switch,
                                        publisher_key=args.publisher_key, chip_revision=chip_revision)
        else:
            require_version = args.require_embedded_version or observed is not None or args.export_application is not None
            report, data = _read_manifest(args.manifest, args.channel, version, args.allow_channel_switch,
                                          require_embedded_version=require_version, signature=args.signature,
                                          publisher_key=args.publisher_key, chip_revision=chip_revision)
        if expected is not None and report["application_sha256"] != expected:
            raise ValueError("Selected release differs from the expected application SHA-256")
        if observed:
            check_reinstall(report, observed, data[-SHA256_SIZE:].hex())
            if args.recovery_application:
                report["recovery_application"] = check_recovery_application(args.recovery_application, observed, chip_revision)
            report["installed_observation"] = observed
        if args.export_application:
            # The verified bytes are retained through the final receipt checks.
            # Reopening a catalog or ZIP member could return different bytes.
            export_application(args.export_application, data, report["application_sha256"])
            report["exported_application"] = str(args.export_application)
    except (BadZipFile, OSError, ValueError, RuntimeError, zlib.error) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
