"""Create a local Founder OTA catalog from verified application images."""

import argparse
import json
from pathlib import Path

from firmware_image import verify_ota_image
from package_firmware import TARGET
from select_ota_release import CHANNELS, RELEASE_FILENAME, release_version


def create_catalog(output, applications):
    if not applications or applications.keys() - set(CHANNELS):
        raise ValueError("Provide a stable or beta application")
    directory = output.parent.resolve()
    channels = {}
    for channel, application in applications.items():
        if application.parent.resolve() != directory or not RELEASE_FILENAME.fullmatch(application.name):
            raise ValueError("Use application .bin files alongside the output catalog")
        path = directory / application.name
        if path.resolve() != path:
            raise ValueError("Release image resolves through a link")
        report = verify_ota_image(path)
        version = report.get("firmware_version")
        if version is None:
            raise ValueError(f"{application.name} has no embedded Founder firmware version")
        if release_version(version)[0] != channel:
            raise ValueError(f"{application.name} does not belong to the {channel} channel")
        channels[channel] = {"version": version, "file": application.name, "sha256": report["application_sha256"]}

    manifest = {"format": "grova-founder-ota-catalog", "version": 1, "target": TARGET, "channels": channels}
    # A new catalog never replaces a prior catalog or invalidates its signature.
    stream = output.open("x", encoding="utf-8", newline="\n")
    try:
        with stream:
            stream.write(json.dumps(manifest, indent=2) + "\n")
    except OSError:
        output.unlink(missing_ok=True)
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Create a new catalog beside its application images")
    parser.add_argument("--stable", type=Path, help="Verify and include the stable application")
    parser.add_argument("--beta", type=Path, help="Verify and include the beta application")
    args = parser.parse_args()
    applications = {channel: getattr(args, channel) for channel in CHANNELS if getattr(args, channel) is not None}
    try:
        create_catalog(args.output, applications)
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))
    print(f"Created Founder OTA catalog: {args.output}")


if __name__ == "__main__":
    main()
