"""SEC-004 signed-only callback test with a temporary publisher and no device access."""

import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
from unittest import TestCase

from package_firmware_test import application_image, ROOT

sys.path.insert(0, str(ROOT / "tests"))
from host_build import build_directory
from firmware_image import FOUNDER_VERSION_PREFIX, PLAN_LEDGER_TAG, PUBLISHER_TAG
from manifest_signature import OTA_SIGNATURE_NAMESPACE, publisher_bytes, write_publisher_header
from signed_ota import IMAGE_NAMESPACE, prepare_transfer, raw_signature


def sign(data, key, namespace=IMAGE_NAMESPACE, digest="sha256"):
    return subprocess.run(["ssh-keygen", "-Y", "sign", "-f", key, "-n", namespace,
                           "-O", "hashalg=" + digest], input=data, check=True,
                          capture_output=True, timeout=10).stdout


def exercise(directory, args):
    check = TestCase()
    key, other = directory / "publisher", directory / "other"
    public = key.with_suffix(".pub")
    for secret in (key, other):
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", secret],
                       check=True, capture_output=True, timeout=10)
    with check.assertRaises(ValueError):
        publisher_bytes(key)
    pin = publisher_bytes(public).hex().encode("ascii")
    identity = FOUNDER_VERSION_PREFIX + b"founder-dev.20261218.538\0" + PLAN_LEDGER_TAG

    def fixture(capability):
        return application_image(9, identity + capability + bytes(320))

    data = fixture(PUBLISHER_TAG + pin + b"\0")
    if args.platformio:
        # Exercise a new public key even when an older build directory exists.
        subprocess.run([args.platformio, "run", "-e", "grova_founder_s3_signed"], cwd=ROOT,
                       env=dict(os.environ, GROVA_OTA_PUBLISHER_KEY=str(public)), check=True)
        build = ROOT / os.environ.get("PLATFORMIO_BUILD_DIR", ".pio/build") / "grova_founder_s3_signed"
        data = (build / "firmware.bin").read_bytes()

    image, detached = directory / "app.bin", directory / "app.sig"
    output = directory / "transfer.bin"
    image.write_bytes(data)
    detached.write_bytes(sign(data, key))
    report = prepare_transfer(image, detached, public, output)
    transfer = output.read_bytes()
    check.assertEqual(transfer[:-64], data)
    check.assertEqual(report["transfer_sha256"], hashlib.sha256(transfer).hexdigest())
    check.assertEqual(report["ota_publisher_ed25519"], pin.decode("ascii"))
    with check.assertRaises(FileExistsError):
        prepare_transfer(image, detached, public, output)
    check.assertEqual(output.read_bytes(), transfer)

    refused = directory / "refused.bin"
    for invalid in (sign(data, other), sign(data, key, OTA_SIGNATURE_NAMESPACE),
                    sign(data, key, digest="sha512"), sign(data + b"x", key)):
        detached.write_bytes(invalid)
        with check.assertRaises(ValueError):
            prepare_transfer(image, detached, public, refused)
        check.assertFalse(refused.exists())

    # A signature and intact digest cannot make a wrong entry point safe.
    # Preserve every other field, including the valid publisher capability.
    wrong_entry = data[:4] + bytes(4) + data[8:-32]
    wrong_entry += hashlib.sha256(wrong_entry).digest()
    rejected = []
    for payload, signer in ((wrong_entry, key),
                            (fixture(b""), key),
                            (fixture(PUBLISHER_TAG + b"1" * 64 + b"\0"), key),
                            (data, other)):
        image.write_bytes(payload)
        signed = sign(payload, signer)
        detached.write_bytes(signed)
        with check.assertRaises(ValueError):
            prepare_transfer(image, detached, public, refused)
        check.assertFalse(refused.exists())
        dest = directory / f"invalid-{len(rejected)}.bin"
        dest.write_bytes(payload + raw_signature(signed, publisher_bytes(signer.with_suffix(".pub"))))
        rejected.append(dest)

    write_publisher_header(public, directory / "ota_publisher.h")
    binary = directory / "signed-tests.exe"
    compiler = [args.compiler] + (["c++"] if args.zig else [])
    sodium = (["-DSODIUM_STATIC", "-I" + str(args.sodium_root / "include"),
               str(args.sodium_root / "lib" / "libsodium.a")] if args.sodium_root else ["-lsodium"])
    subprocess.run(compiler + [
        "-std=c++17", "-Wall", "-Wextra", "-DGROVA_FOUNDER_APP=1", "-DGROVA_SIGNED_OTA=1",
        '-DGROVA_FIRMWARE_VERSION="founder-dev.20260101.0"', "-I" + str(directory),
        "-Itests/host/wifi_include", "-Itests/host/include", "-Isrc", "-Iinclude",
        "tests/controller/signed_ota_test.cpp", "tests/controller/wifi_glue.cpp",
        "src/modules/wifi_ota.cpp", "src/modules/rest_mode.cpp", "-o", binary, *sodium,
    ], cwd=ROOT, check=True)
    subprocess.run([binary, output, *rejected], check=True)
    print(f"Signed transfer verified with a temporary key, {len(data)} application bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--zig", action="store_true")
    parser.add_argument("--sodium-root", type=Path, help="Use this static libsodium instead of -lsodium")
    parser.add_argument("--platformio", help="Build a real signed-profile S3 app with the temporary public key")
    with build_directory("grova-signed-ota-") as temporary:
        exercise(temporary, parser.parse_args())
