"""Create a local Founder OTA catalog from verified application images."""

import argparse
import json
from pathlib import Path

from zipfile import ZipFile

from firmware_image import read_ota_image, verify_ota_image_data
from package_firmware import TARGET
from select_ota_release import CHANNELS, RELEASE_FILENAME, release_version


def create_catalog(output, applications, *, bundle=False):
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

    manifest = {"format": "grova-founder-ota-catalog", "version": 1, "target": TARGET, "channels": channels}
    # A new catalog never replaces a prior catalog or invalidates its signature.
    payload = (json.dumps(manifest, indent=2) + "\n").encode("utf-8")
    stream = output.open("xb")
    try:
        with stream:
            if bundle:
                with ZipFile(stream, "w") as archive:
                    archive.writestr("releases.json", payload)
                    for filename, data in images.items():
                        archive.writestr(filename, data)
            else:
                stream.write(payload)
    except OSError:
        output.unlink(missing_ok=True)
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Create a new catalog beside its application images")
    parser.add_argument("--bundle", action="store_true", help="Create a ZIP with the catalog and verified applications")
    parser.add_argument("--stable", type=Path, help="Verify and include the stable application")
    parser.add_argument("--beta", type=Path, help="Verify and include the beta application")
    args = parser.parse_args()
    applications = {channel: getattr(args, channel) for channel in CHANNELS if getattr(args, channel) is not None}
    try:
        create_catalog(args.output, applications, bundle=args.bundle)
    except (OSError, ValueError, RuntimeError) as error:
        parser.error(str(error))
    print(f"Created Founder OTA catalog: {args.output}")


if __name__ == "__main__":
    main()
