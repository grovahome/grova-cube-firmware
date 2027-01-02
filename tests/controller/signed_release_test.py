"""Offline release qualification with generated test keys and synthetic S3 images."""

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import unittest
from unittest.mock import patch

import package_firmware_test as fixtures
from check_signed_ota import sign
from publisher_rotation_test import make_key, public
from firmware_image import FOUNDER_VERSION_PREFIX, PLAN_LEDGER_TAG, PUBLISHER_TAG
from manifest_signature import FIRST_FLASH_SIGNATURE_NAMESPACE, OTA_SIGNATURE_NAMESPACE, publisher_bytes
from package_firmware import FACTORY_NAME, SIGNED_ENV, sha, verify_package
import qualify_signed_release as release
from select_ota_release import verify_release_manifest
from signed_ota import IMAGE_NAMESPACE


SIGNATURES = {"manifest.json": FIRST_FLASH_SIGNATURE_NAMESPACE,
              "releases.json": OTA_SIGNATURE_NAMESPACE, "firmware.bin": IMAGE_NAMESPACE}


class SignedReleaseTest(unittest.TestCase):
    def setUp(self):
        fixture = fixtures.PackageFirmwareTest()
        fixture.setUp()
        self.addCleanup(fixture.doCleanups)
        self.root = fixture.package
        self.signer = make_key(self.root, "publisher")
        self.key = public(self.signer)
        self.pin = publisher_bytes(self.key).hex()
        self.other = make_key(self.root, "other")
        self.other_pin = publisher_bytes(public(self.other)).hex()
        self.policy = self.root / "policy.json"
        self.rules = {"format": "grova-founder-publishers", "version": 1,
                      "channels": {"beta": self.pin}, "retired": [self.other_pin]}
        self.write_policy()
        self.request = self.root / "request"
        self.transfer = self.root / "transfer.bin"
        self.packages = self.root / "packages"
        vendor = self.packages / "framework-arduinoespressif32/tools/partitions"
        vendor.mkdir(parents=True)
        shutil.copyfile(self.root / "boot_app0.bin", vendor / "boot_app0.bin")
        self.build = self.root / "build" / SIGNED_ENV
        self.build.mkdir(parents=True)
        for name in ("bootloader.bin", "partitions.bin"):
            shutil.copyfile(self.root / name, self.build / name)
        (self.build / "firmware.elf").write_bytes(b"test ELF")
        self.application("founder-dev.20261224.567")
        self.approved = self.stage()["manifest_sha256"]

    def write_policy(self, **overrides):
        self.policy.write_text(json.dumps({**self.rules, **overrides}), encoding="utf-8")

    def application(self, version):
        tag = FOUNDER_VERSION_PREFIX + version.encode("ascii") + b"\0" + PLAN_LEDGER_TAG
        tag += PUBLISHER_TAG + self.pin.encode("ascii") + b"\0"
        (self.build / "firmware.bin").write_bytes(fixtures.application_image(9, tag))

    def stage(self):
        def merge(command, **kwargs):
            destination = Path(command[command.index("-o") + 1])
            merged = b""
            for name, offset in fixtures.PARTS.items():
                merged = merged.ljust(int(offset, 16), b"\xff") + (destination.parent / name).read_bytes()
            destination.write_bytes(merged)

        with (patch.dict(os.environ, {"PLATFORMIO_BUILD_DIR": str(self.build.parent)}),
              patch("package_firmware.subprocess.check_output", side_effect=["a" * 40, ""]),
              patch("package_firmware.subprocess.run", side_effect=merge)):
            return release.stage(self.request, self.packages, self.key)

    def sign_all(self):
        for name, namespace in SIGNATURES.items():
            payload = (self.request / name).read_bytes()
            (self.request / (name + ".sig")).write_bytes(sign(payload, self.signer, namespace))

    def qualify(self, *, signed=True, key=None, policy=None, digest=None):
        return release.qualify(self.request, key or self.key, policy or self.policy, digest or self.approved,
                               output=self.transfer if signed else None, chip_revision=103)

    def test_round_trip_and_existing_verifiers(self):
        report = self.qualify(signed=False)
        self.assertEqual(report["step"], "reviewed")
        self.assertFalse(report["signatures_verified"])
        self.assertEqual(report["channel"], "beta")
        self.assertEqual(report["physical_acceptance"], "OPEN")
        self.assertFalse(self.transfer.exists())
        self.sign_all()
        result = self.qualify()
        self.assertTrue(result["signatures_verified"])
        self.assertEqual(result["transfer_sha256"], sha(self.transfer))
        self.assertEqual(self.transfer.read_bytes()[:-64], (self.request / "firmware.bin").read_bytes())
        self.assertTrue(verify_package(self.request, signature=self.request / "manifest.json.sig", publisher_key=self.key))
        catalog = verify_release_manifest(self.request / "releases.json", "beta", publisher_key=self.key,
                                          signature=self.request / "releases.json.sig", require_embedded_version=True)
        self.assertEqual(catalog["application_sha256"], result["application_sha256"])
        with self.assertRaises(FileExistsError):
            self.qualify()
        self.assertEqual(result["transfer_sha256"], sha(self.transfer))

    def test_signing_export_is_a_separate_copy_of_only_the_approved_bytes(self):
        destination = self.root / "protected"
        args = (self.request, self.key, self.policy, self.approved)
        with self.assertRaisesRegex(ValueError, "separate directory"):
            release.qualify(*args, signing_dir=self.request / "embedded")
        release.qualify(*args, signing_dir=destination)
        self.assertEqual({path.name for path in destination.iterdir()}, set(SIGNATURES))
        with self.assertRaisesRegex(ValueError, "new request"):
            release.qualify(*args, signing_dir=destination)
        for name in SIGNATURES:
            expected = (self.request / name).read_bytes()
            (self.request / name).write_bytes(b"changed")
            self.assertEqual((destination / name).read_bytes(), expected)

    def test_bad_checkout_metadata_cannot_be_exported_for_signing(self):
        manifest = self.request / "manifest.json"
        metadata = json.loads(manifest.read_bytes())
        destination = self.root / "protected"
        for invalid in (dict(source_dirty=1), dict(source_commit="invalid")):
            manifest.write_text(json.dumps({**metadata, **invalid}), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "checkout information"):
                release.qualify(self.request, self.key, self.policy, sha(manifest), signing_dir=destination)
            self.assertFalse(destination.exists())

    def test_stable_requires_its_own_approval(self):
        self.application("v1.0.4")
        self.request = self.root / "stable"
        self.approved = self.stage()["manifest_sha256"]
        self.sign_all()
        with self.assertRaisesRegex(ValueError, "no authorization"):
            self.qualify()
        self.write_policy(channels={"beta": self.other_pin, "stable": self.pin}, retired=[])
        self.assertEqual(self.qualify()["channel"], "stable")

    def test_stage_rejects_reuse_missing_or_mismatched_elf_and_unsigned_firmware(self):
        with self.assertRaisesRegex(ValueError, "new request"):
            self.stage()
        self.request = self.root / "failed"
        elf = self.build / "firmware.elf"
        elf.unlink()
        with self.assertRaisesRegex(ValueError, "firmware.elf"):
            self.stage()
        elf.write_bytes(b"stale")
        with self.assertRaisesRegex(ValueError, "ELF fingerprint"):
            self.stage()
        elf.write_bytes(b"test ELF")
        (self.build / "firmware.bin").write_bytes(fixtures.application_image(9))
        with self.assertRaisesRegex(ValueError, "embed"):
            self.stage()
        self.assertFalse(self.request.exists())

    def test_wrong_publisher_or_stale_approval(self):
        with self.assertRaisesRegex(ValueError, "embed"):
            self.qualify(key=public(self.other), signed=False)
        with self.assertRaisesRegex(ValueError, "independent approval"):
            self.qualify(digest="a" * 64, signed=False)
        self.sign_all()
        self.write_policy(channels={"beta": self.other_pin}, retired=[self.pin])
        with self.assertRaisesRegex(ValueError, "not authorized"):
            self.qualify()
        self.assertFalse(self.transfer.exists())

    def test_policy_requires_distinct_active_and_retired_pins_and_strict_schema(self):
        for invalid in (dict(version=True), dict(extra=1), dict(retired=[self.pin]), dict(retired=None),
                        dict(retired=[self.other_pin, self.other_pin]), dict(retired=["0" * 64]),
                        dict(channels={"stable": self.pin, "beta": self.pin}),
                        dict(channels={"beta": "bad"}), dict(channels={"beta": self.pin, "lab": self.other_pin})):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                self.write_policy(**invalid)
                self.qualify(signed=False)
        for invalid in ('{"retired":[],"retired":[]}', " " * 16385):
            self.policy.write_text(invalid, encoding="utf-8")
            with self.assertRaises(ValueError):
                self.qualify(signed=False)

    def test_request_cannot_supply_trusted_inputs(self):
        for field, path in (("key", self.key), ("policy", self.policy)):
            candidate = self.request / path.name
            shutil.copyfile(path, candidate)
            with self.assertRaisesRegex(ValueError, "outside"):
                self.qualify(signed=False, **{field: candidate})

    def test_every_detached_signature_is_required_and_domain_separated(self):
        self.sign_all()
        for name, namespace in SIGNATURES.items():
            signature = self.request / (name + ".sig")
            good = signature.read_bytes()
            payload = (self.request / name).read_bytes()
            signature.unlink()
            with self.assertRaises(FileNotFoundError):
                self.qualify()
            for wrong in (sign(payload, self.other, namespace), sign(payload, self.signer, "other"),
                          sign(payload + b" ", self.signer, namespace), b"x" * 4097):
                with self.subTest(name=name), self.assertRaises(ValueError):
                    signature.write_bytes(wrong)
                    self.qualify()
            signature.write_bytes(good)
        self.assertFalse(self.transfer.exists())

    def test_image_requires_receiver_compatible_hash_algorithm(self):
        self.sign_all()
        payload = (self.request / "firmware.bin").read_bytes()
        (self.request / "firmware.bin.sig").write_bytes(sign(payload, self.signer, digest="sha512"))
        with self.assertRaisesRegex(ValueError, "hashalg=sha256"):
            self.qualify()
        self.assertFalse(self.transfer.exists())

    def test_even_correct_signatures_cannot_substitute_catalog_or_package_profile(self):
        path = self.request / "releases.json"
        catalog = path.read_bytes()
        path.write_bytes(catalog.replace(b"firmware.bin", b"alternate.bin"))
        self.sign_all()
        with self.assertRaisesRegex(ValueError, "catalog differs"):
            self.qualify()
        path.write_bytes(catalog)
        path = self.request / "manifest.json"
        path.write_bytes(path.read_bytes().replace(SIGNED_ENV.encode(), b"grova_founder_s3"))
        self.sign_all()
        with self.assertRaisesRegex(ValueError, "signed-profile"):
            self.qualify(digest=sha(path))
        self.assertFalse(self.transfer.exists())

    def test_rejects_changed_first_flash_image_or_linked_file(self):
        self.sign_all()
        path = self.request / FACTORY_NAME
        path.write_bytes(path.read_bytes() + b"x")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            self.qualify()
        path.unlink()
        path.symlink_to(self.root / FACTORY_NAME)
        with self.assertRaisesRegex(ValueError, "regular package file"):
            self.qualify()
        self.assertFalse(self.transfer.exists())

    def test_cli_prints_a_receipt_only_after_all_checks_pass(self):
        args = [sys.executable, fixtures.ROOT / "tools/qualify_signed_release.py", "verify", self.request,
                "--publisher-key", self.key, "--policy", self.policy, "--expect-manifest-sha256", self.approved,
                "--output", self.transfer]
        failure = subprocess.run(args, capture_output=True, timeout=10)
        self.assertEqual((failure.returncode, failure.stdout), (2, b""))
        self.sign_all()
        result = subprocess.run(args, check=True, capture_output=True, timeout=10)
        self.assertEqual(json.loads(result.stdout)["transfer_sha256"], hashlib.sha256(self.transfer.read_bytes()).hexdigest())


if __name__ == "__main__":
    unittest.main()
