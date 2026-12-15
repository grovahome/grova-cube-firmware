"""Create a local Founder OTA catalog from verified application images."""

import argparse
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from firmware_image import read_ota_image, verify_ota_image_data
from manifest_signature import OTA_SIGNATURE_NAMESPACE, read_signature, verify_signature_bytes
from package_firmware import TARGET
from select_ota_release import CHANNELS, RELEASE_FILENAME, check_channel_artifacts, release_version


def create_catalog(output, applications, *, bundle=False, signature=None, publisher_key=None):
    if (signature is None) != (publisher_key is None):
        raise ValueError("Supply both the catalog signature and trusted publisher key")
    if signature is not None and not bundle:
        raise ValueError("Use --bundle to package a signed catalog")
    if not applications or applications.keys() - set(CHANNELS):
        raise ValueError("Provide a stable or beta application")
    directory = output.parent.resolve()
    channels = {}
    images = {}
    for channel, application in applications.items():
        if not bundle and (application.parent.resolve() != directory or not RELEASE_FILENAME.fullmatch(application.name)):
            raise ValueError("Use application .bin files alongside the output catalog")
        path = application.parent.resolve() / application.name
        if path.resolve() != path:
            raise ValueError("Release image resolves through a link")
        data = read_ota_image(path)
        report = verify_ota_image_data(data, path.name)
        version = report.get("firmware_version")
        if version is None:
            raise ValueError(f"{application.name} has no embedded Founder firmware version")
        if release_version(version)[0] != channel:
            raise ValueError(f"{application.name} does not belong to the {channel} channel")
        filename = f"{channel}.bin" if bundle else application.name
        channels[channel] = {"version": version, "file": filename, "sha256": report["application_sha256"]}
        if bundle:
            images[filename] = data

    check_channel_artifacts(channels)
    manifest = {"format": "grova-founder-ota-catalog", "version": 1, "target": TARGET, "channels": channels}
    # A new catalog never replaces a prior catalog or invalidates its signature.
    payload = (json.dumps(manifest, indent=2) + "\n").encode("utf-8")
    signed = None
    if signature is not None:
        signed = read_signature(signature)
        verify_signature_bytes(payload, signed, publisher_key, OTA_SIGNATURE_NAMESPACE)
    with TemporaryDirectory(prefix=".grova-catalog-", dir=directory) as temporary:
        staged = Path(temporary) / "catalog"
        with staged.open("xb") as stream:
            if bundle:
                with ZipFile(stream, "w") as archive:
                    archive.writestr("releases.json", payload)
                    if signed is not None:
                        archive.writestr("releases.json.sig", signed)
                    for filename, data in images.items():
                        archive.writestr(filename, data)
            else:
                stream.write(payload)
        # Both operations publish a complete file and fail if a competing producer won.
        if os.name == "nt":
            staged.rename(output)
        else:
            os.link(staged, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Create a new catalog beside its application images")
    parser.add_argument("--bundle", action="store_true", help="Create a ZIP with the catalog and verified applications")
    parser.add_argument("--stable", type=Path, help="Verify and include the stable application")
    parser.add_argument("--beta", type=Path, help="Verify and include the beta application")
    parser.add_argument("--signature", type=Path, help="Detached signature of the exact bundle catalog")
    parser.add_argument("--publisher-key", type=Path, help="Trusted OpenSSH Ed25519 publisher public key")
    args = parser.parse_args()
    applications = {channel: getattr(args, channel) for channel in CHANNELS if getattr(args, channel) is not None}
    try:
        create_catalog(args.output, applications, bundle=args.bundle, signature=args.signature,
                       publisher_key=args.publisher_key)
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))
    print(f"Created Founder OTA catalog: {args.output}")


if __name__ == "__main__":
    main()
