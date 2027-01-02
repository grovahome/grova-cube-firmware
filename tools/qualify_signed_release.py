"""Stage, review and verify one offline Founder first-flash and OTA release."""

import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

from create_ota_catalog import create_catalog
from firmware_image import FOUNDER_OTA_SLOT_BYTES, OTA_SIGNATURE_BYTES, verify_ota_image
from manifest_signature import (MAX_PUBLIC_KEY_BYTES, MAX_SIGNATURE_BYTES, OTA_SIGNATURE_NAMESPACE,
                                publisher_bytes, verify_manifest_signature)
from package_firmware import (COMPONENT_OFFSETS, FACTORY_NAME, FOUNDER_FLASH_BYTES, MAX_MANIFEST_BYTES,
                              SIGNED_ENV, assemble_package, package_file, parse_manifest,
                              read_manifest_bytes, sha, verify_package)
from select_ota_release import CHANNELS, release_version
from signed_ota import prepare_transfer

SIGNING_INPUTS = ("manifest.json", "releases.json", "firmware.bin")


def authorized_pin(policy, channel):
    rules = parse_manifest(read_manifest_bytes(policy))
    if (not isinstance(rules, dict) or set(rules) != {"format", "version", "channels", "retired"}
            or rules["format"] != "grova-founder-publishers"
            or type(rules["version"]) is not int or rules["version"] != 1):
        raise ValueError("Expected a Founder publisher policy v1")
    active, retired = rules["channels"], rules["retired"]
    if (not isinstance(active, dict) or active.keys() - set(CHANNELS)
            or channel not in active or not isinstance(retired, list)):
        raise ValueError(f"Invalid publisher policy or no authorization for {channel}")
    pins = [*active.values(), *retired]
    if any(not isinstance(pin, str) or not re.fullmatch(r"[a-f0-9]{64}", pin)
           or pin == "0" * 64 for pin in pins):
        raise ValueError("Expected nonzero lowercase Ed25519 public pins")
    if len(set(pins)) != len(pins):
        raise ValueError("Duplicate or retired publisher in policy")
    return active[channel]


def inspect_request(directory, key):
    """Report only values bound to the verified first-flash package."""
    manifest = parse_manifest(read_manifest_bytes(directory / "manifest.json"))
    if (manifest.get("build_profile") != SIGNED_ENV or "application_identity" not in manifest
            or manifest.get("physical_acceptance") != "OPEN"):
        raise ValueError("Expected a signed-profile first-flash qualification manifest")
    commit = manifest.get("source_commit")
    if (not isinstance(commit, str) or not re.fullmatch(r"[a-f0-9]{40}(?:[a-f0-9]{24})?", commit)
            or type(manifest.get("source_dirty")) is not bool):
        raise ValueError("Missing or invalid source checkout information")
    image = verify_ota_image(directory / "firmware.bin")
    if image["application_bytes"] + OTA_SIGNATURE_BYTES > FOUNDER_OTA_SLOT_BYTES:
        raise ValueError("Signed transfer exceeds the Founder S3 OTA slot capacity")
    if image.get("ota_publisher_ed25519") != publisher_bytes(key).hex():
        raise ValueError("Signed-profile image must embed the selected publisher")
    channel, _ = release_version(image.get("firmware_version"))
    return dict(image, channel=channel, manifest_sha256=sha(directory / "manifest.json"),
                factory_sha256=manifest["factory_image"]["sha256"],
                source_commit=commit, source_dirty=manifest["source_dirty"],
                physical_acceptance="OPEN")


@contextmanager
def new_directory(directory):
    if directory.exists() or directory.is_symlink():
        raise ValueError("Use a new request or signing directory")
    directory.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".founder-release-", dir=directory.parent.resolve()) as temp:
        request = Path(temp) / "request"
        request.mkdir(mode=0o700)
        yield request
        request.rename(directory)


def stage(directory, packages, key):
    with new_directory(directory) as request:
        assemble_package(request, packages, signed_profile=True)
        report = inspect_request(request, key)
        create_catalog(request / "releases.json", {report["channel"]: request / "firmware.bin"})
    return dict(report, step="staged", signatures_verified=False)


def snapshot(source, destination, limit):
    with package_file(source.parent, source.name).open("rb") as stream:
        data = stream.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f"Oversized release input: {source.name}")
    destination.write_bytes(data)


def qualify(directory, key, policy, expected_manifest_sha256, *, output=None, chip_revision=None, signing_dir=None):
    """Recheck the approval on each side of the offline signing step."""
    for trusted in (key, policy):
        if trusted.resolve().is_relative_to(directory.resolve()):
            raise ValueError("Obtain the trusted publisher key and policy outside the request")
    signed = output is not None
    if signing_dir is not None and (signed or signing_dir.resolve().is_relative_to(directory.resolve())):
        raise ValueError("Only review can export signing inputs to a separate directory")
    with TemporaryDirectory(prefix="founder-verify-") as temp:
        # Bind every verification and the final transfer to the same bounded copies.
        work = Path(temp)
        publisher = work / "publisher.pub"
        snapshot(key, publisher, MAX_PUBLIC_KEY_BYTES)
        snapshot(policy, work / "policy.json", MAX_MANIFEST_BYTES)
        snapshot(directory / "manifest.json", work / "manifest.json", MAX_MANIFEST_BYTES)
        if sha(work / "manifest.json") != expected_manifest_sha256:
            raise ValueError("First-flash manifest differs from the independent approval")
        snapshot(directory / "releases.json", work / "releases.json", MAX_MANIFEST_BYTES)
        for name in (*COMPONENT_OFFSETS, FACTORY_NAME):
            snapshot(directory / name, work / name, FOUNDER_FLASH_BYTES)
        if signed:
            for name in SIGNING_INPUTS:
                snapshot(directory / (name + ".sig"), work / (name + ".sig"), MAX_SIGNATURE_BYTES)
        verify_package(work, chip_revision=chip_revision,
                       signature=work / "manifest.json.sig" if signed else None,
                       publisher_key=publisher if signed else None)
        report = inspect_request(work, publisher)
        if authorized_pin(work / "policy.json", report["channel"]) != report["ota_publisher_ed25519"]:
            raise ValueError("Publisher is not authorized for this channel")
        # Only the canonical single-channel catalog for the approved image can be signed.
        create_catalog(work / "expected.json", {report["channel"]: work / "firmware.bin"})
        catalog = read_manifest_bytes(work / "releases.json")
        if catalog != read_manifest_bytes(work / "expected.json"):
            raise ValueError("OTA catalog differs from the approved release")
        report.update(catalog_sha256=sha(work / "releases.json"), chip_revision=chip_revision)
        if signing_dir is not None:
            with new_directory(signing_dir) as export:
                for name in SIGNING_INPUTS:
                    shutil.copyfile(work / name, export / name)
        if signed:
            verify_manifest_signature(catalog, work / "releases.json.sig", publisher, OTA_SIGNATURE_NAMESPACE)
            report.update(prepare_transfer(work / "firmware.bin", work / "firmware.bin.sig", publisher, output))
    return dict(report, step="verified" if signed else "reviewed", signatures_verified=signed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    steps = parser.add_subparsers(dest="step", required=True)
    for step in ("stage", "review", "verify"):
        command = steps.add_parser(step)
        command.add_argument("request", type=Path)
        command.add_argument("--publisher-key", type=Path, required=True, help="Trusted OpenSSH Ed25519 public key")
        if step == "stage":
            command.add_argument("--platformio-home", type=Path, default=Path.home() / ".platformio")
        else:
            command.add_argument("--policy", type=Path, required=True, help="Independent publisher policy")
            command.add_argument("--expect-manifest-sha256", required=True, help="Independently approved manifest digest")
            command.add_argument("--chip-revision", type=int)
            if step == "verify":
                command.add_argument("--output", type=Path, required=True, help="New signed transfer file")
            else:
                command.add_argument("--signing-dir", type=Path, help="Export the reviewed bytes to a trusted new directory")
    args = parser.parse_args()
    try:
        if args.step == "stage":
            report = stage(args.request, args.platformio_home.resolve() / "packages", args.publisher_key)
        else:
            report = qualify(args.request, args.publisher_key, args.policy, args.expect_manifest_sha256,
                             output=getattr(args, "output", None), chip_revision=args.chip_revision,
                             signing_dir=getattr(args, "signing_dir", None))
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
