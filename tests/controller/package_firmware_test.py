"""Exercise first-flash package verification without building or connecting."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile
import unittest
import zlib
from unittest.mock import patch
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import configuration_backup as backups
import package_firmware
import select_ota_release
from create_ota_catalog import create_catalog
from firmware_image import FOUNDER_VERSION_PREFIX, verify_ota_image_data
from manifest_signature import FIRST_FLASH_SIGNATURE_NAMESPACE, OTA_SIGNATURE_NAMESPACE
from select_ota_release import verify_release_bundle, verify_release_manifest

PARTS = {
    "bootloader.bin": "0x0",
    "partitions.bin": "0x8000",
    "boot_app0.bin": "0xe000",
    "firmware.bin": "0x10000",
}
FACTORY_IMAGE = "grova-core-s3-first-flash.bin"
FLASH_BYTES = 16 * 1024 * 1024


def image_header(chip_id):
    header = bytearray(24)
    header[0] = 0xe9
    header[12:14] = chip_id.to_bytes(2, "little")
    return bytes(header)


def image(chip_id, flash_settings, payload, with_digest=True):
    header = bytearray(image_header(chip_id))
    header[1] = 1
    struct.pack_into("<I", header, 4, 0x40378000)
    header[2:4] = flash_settings
    header[23] = int(with_digest)
    payload += bytes(-len(payload) % 4)
    image = bytes(header) + struct.pack("<II", 0x40378000, len(payload)) + payload
    checksum = 0xef
    for byte in payload:
        checksum ^= byte
    image = image.ljust(len(image) | 15, b"\x00") + bytes([checksum])
    return image + hashlib.sha256(image).digest() if with_digest else image


def application_image(chip_id, identity=b""):
    descriptor = bytearray(256)
    descriptor[:4] = b"\x32\x54\xcd\xab"
    descriptor[144:176] = hashlib.sha256(b"test ELF").digest()
    return image(chip_id, b"\x00\x20", descriptor + identity)


def bootloader_image(flash_settings, payload=b"boot", with_digest=True):
    return image(9, flash_settings, payload, with_digest)


def data_partition(offset, size, subtype=2, label=b"data"):
    return struct.pack("<HBBII16sI", 0x50aa, 1, subtype, offset, size, label, 0)


def app_partition(offset, size, subtype):
    return struct.pack("<HBBII16sI", 0x50aa, 0, subtype, offset, size, b"app", 0)


OTA_DATA = (data_partition(0xe000, 0x2000, subtype=0),)
NVS = (data_partition(0x9000, 0x5000, label=b"nvs"),)
OTA1 = (app_partition(0x650000, 0x640000, subtype=0x11),)


def partition_table(offset=0x10000, size=0x640000, subtype=0x10, valid_checksum=True,
                    before=(), after=(), ota_data=OTA_DATA, ota1=OTA1, nvs=NVS):
    entry = app_partition(offset, size, subtype)
    entries = b"".join((*ota_data, *before, entry, *ota1, *after, *nvs))
    checksum = hashlib.md5(entries, usedforsecurity=False).digest() if valid_checksum else bytes(16)
    return (entries + b"\xeb\xeb" + b"\xff" * 14 + checksum).ljust(0xc00, b"\xff")


class PackageFirmwareTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.package = Path(temporary.name)
        self.manifest = {
            "environment": "grova_founder_s3",
            "chip": "esp32s3",
            "module": "ESP32-S3-WROOM-1-N16R8",
            "components": [self.artifact(name, offset) for name, offset in PARTS.items()],
            "factory_image": self.artifact(FACTORY_IMAGE, "0x0"),
        }

    def artifact(self, name, offset):
        data = name.encode("ascii")
        if name == "bootloader.bin":
            data = bootloader_image(b"\x02\x4f")
        if name == "firmware.bin":
            data = application_image(9)
        if name == "partitions.bin":
            data = partition_table()
        if name == "boot_app0.bin":
            selector = (1).to_bytes(4, "little")
            record = selector.ljust(28, b"\xff") + struct.pack("<I", zlib.crc32(selector, 0xffffffff))
            data = record.ljust(4096, b"\xff") + bytes(4).ljust(4096, b"\xff")
        if name == FACTORY_IMAGE:
            data = b""
            for component, component_offset in sorted(PARTS.items(), key=lambda part: int(part[1], 16)):
                data = data.ljust(int(component_offset, 16), b"\xff")
                data += (self.package / component).read_bytes()
        (self.package / name).write_bytes(data)
        return {"file": name, "offset": offset, "sha256": hashlib.sha256(data).hexdigest()}

    def verify(self):
        return self.verify_manifest(json.dumps(self.manifest))

    def verify_manifest(self, raw, *options):
        (self.package / "manifest.json").write_text(raw, encoding="utf-8")
        return subprocess.run(
            [sys.executable, str(ROOT / "tools/package_firmware.py"), "--verify", str(self.package), *options],
            cwd=self.package, capture_output=True, text=True,
        )

    def test_first_flash_requires_common_bootloader_and_application_revision(self):
        def update(name, low, high):
            path = self.package / name
            data = bytearray(path.read_bytes())
            struct.pack_into("<BHH", data, 14, 0, low, high)
            data[-32:] = hashlib.sha256(data[:-32]).digest()
            path.write_bytes(data)
            entry = next(item for item in self.manifest["components"] if item["file"] == name)
            entry["sha256"] = hashlib.sha256(data).hexdigest()
            self.manifest["factory_image"] = self.artifact(FACTORY_IMAGE, "0x0")

        update("bootloader.bin", 100, 202)
        update("firmware.bin", 102, 205)
        for revision in (101, 102, 202, 203):
            result = self.verify_manifest(json.dumps(self.manifest), "--chip-revision", str(revision))
            if 102 <= revision <= 202:
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"chip revision {revision}", result.stdout)
            else:
                self.assertIn("outside image range", result.stderr)
                self.assertNotEqual(result.returncode, 0)
        update("firmware.bin", 203, 205)
        self.assertIn("no common", self.verify().stderr)

        # The open upper bound is not itself an observable chip revision.
        for component in ("bootloader.bin", "firmware.bin"):
            with self.subTest(component=component):
                update("bootloader.bin", 0, 65535)
                update("firmware.bin", 0, 65535)
                update(component, 65535, 65535)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("chip revision", result.stderr)

    def test_verifies_package_independently_of_component_order(self):
        self.manifest["components"].reverse()
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Verified", result.stdout)

    def test_manifest_identity_matches_embedded_application(self):
        digest = hashlib.sha256(b"test ELF").hexdigest()
        for version in (None, "v1.2.0"):
            marker = b"" if version is None else FOUNDER_VERSION_PREFIX + version.encode() + b"\x00"
            data = application_image(9, marker)
            identity = {"firmware_elf_sha256": digest}
            if version is not None:
                identity["firmware_version"] = version
            self.assertEqual(package_firmware.application_identity(data), identity)
        self.manifest["application_identity"] = {"firmware_elf_sha256": digest}
        self.assertEqual(self.verify().returncode, 0)
        for invalid in (None, {}, {"firmware_elf_sha256": "aa" * 32},
                        {"firmware_elf_sha256": digest, "firmware_version": "v1.2.0"}):
            self.manifest["application_identity"] = invalid
            result = self.verify()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("application identity", result.stderr)

    @unittest.skipUnless(shutil.which("ssh-keygen"), "OpenSSH is needed for the optional manifest signature")
    def test_first_flash_verification_requires_its_own_signature_namespace(self):
        key = self.package / "publisher"
        signature = self.package / "manifest.sig"
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(key)],
                       check=True, capture_output=True, timeout=10)
        raw = json.dumps(self.manifest)
        options = ("--signature", str(signature), "--publisher-key", str(key.with_suffix(".pub")))
        for namespace in (OTA_SIGNATURE_NAMESPACE, FIRST_FLASH_SIGNATURE_NAMESPACE):
            with self.subTest(namespace=namespace):
                signature.write_bytes(subprocess.run(
                    ["ssh-keygen", "-Y", "sign", "-f", str(key), "-n", namespace],
                    input=raw.encode("utf-8"), check=True, capture_output=True, timeout=10,
                ).stdout)
                result = self.verify_manifest(raw, *options)
                if namespace == FIRST_FLASH_SIGNATURE_NAMESPACE:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("Verified package manifest signature", result.stdout)
                else:
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("does not match the trusted publisher", result.stderr)
        result = self.verify_manifest(raw + " ", *options)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("does not match the trusted publisher", result.stderr)

    def test_assembly_uses_the_build_root_selected_by_platformio(self):
        root = self.package / "project"
        packages = self.package / "packages"
        vendor = packages / "framework-arduinoespressif32/tools/partitions"
        vendor.mkdir(parents=True)
        shutil.copyfile(self.package / "boot_app0.bin", vendor / "boot_app0.bin")
        for directory in (root / ".pio/build", root / "isolated build"):
            (directory / package_firmware.ENV).mkdir(parents=True)
            for name in PARTS.keys() - {"boot_app0.bin"}:
                shutil.copyfile(self.package / name, directory / package_firmware.ENV / name)
        (root / ".pio/build" / package_firmware.ENV / "firmware.bin").write_bytes(b"stale")
        selected_elf = root / "isolated build" / package_firmware.ENV / "firmware.elf"
        selected_elf.write_bytes(b"test ELF")
        for index, selected in enumerate(("isolated build", str(root / "isolated build"), "missing build", "")):
            with self.subTest(selected=selected):
                stage = self.package / f"staged-{index}"
                stage.mkdir()
                with (patch.object(package_firmware, "ROOT", root),
                      patch.dict(package_firmware.os.environ, {"PLATFORMIO_BUILD_DIR": selected}),
                      patch.object(package_firmware.subprocess, "check_output", return_value=""),
                      patch.object(package_firmware.subprocess, "run",
                                   side_effect=lambda *args, **kwargs: shutil.copyfile(self.package / FACTORY_IMAGE, stage / FACTORY_IMAGE))):
                    if selected == "missing build":
                        with self.assertRaisesRegex(ValueError, "Missing build component"):
                            package_firmware.assemble_package(stage, packages)
                    elif not selected:
                        with self.assertRaisesRegex(ValueError, "image header"):
                            package_firmware.assemble_package(stage, packages)
                    else:
                        package_firmware.assemble_package(stage, packages)
                        self.assertIn(package_firmware.SENSOR_NOTICE.read_text(encoding="utf-8"),
                                      (stage / "README.txt").read_text(encoding="utf-8"))
                        self.assertEqual((stage / "firmware.bin").read_bytes(), (self.package / "firmware.bin").read_bytes())
                        manifest = json.loads((stage / "manifest.json").read_text(encoding="utf-8"))
                        self.assertEqual(manifest["application_identity"], {"firmware_elf_sha256": hashlib.sha256(b"test ELF").hexdigest()})
                        selected_elf.write_bytes(b"another build")
                        with self.assertRaisesRegex(ValueError, "ELF fingerprint"):
                            package_firmware.assemble_package(stage, packages)
                        selected_elf.unlink()  # Component-only builds remain supported.

    def test_private_application_never_enters_package_staging(self):
        vendor = self.package / "framework-arduinoespressif32/tools/partitions"
        vendor.mkdir(parents=True)
        shutil.copyfile(self.package / "boot_app0.bin", vendor / "boot_app0.bin")
        stage = self.package / "staged"
        stage.mkdir()
        for name in (package_firmware.ENV, package_firmware.SIGNED_ENV):
            build = self.package / name
            build.mkdir()
            for part in ("bootloader.bin", "partitions.bin"):
                shutil.copyfile(self.package / part, build / part)
            private = application_image(9, FOUNDER_VERSION_PREFIX + b"access-lab.test\0")
            (build / "firmware.bin").write_bytes(private)
            with (self.subTest(profile=name),
                  patch.dict(package_firmware.os.environ, {"PLATFORMIO_BUILD_DIR": str(self.package)}),
                  patch.object(package_firmware.subprocess, "check_output", return_value="")):
                with self.assertRaisesRegex(ValueError, "local USB"):
                    package_firmware.assemble_package(stage, self.package, signed_profile=name == package_firmware.SIGNED_ENV)
                self.assertEqual(list(stage.iterdir()), [])

    def test_rejected_staging_preserves_the_existing_package(self):
        marker = b"existing package"
        path = self.package / "manifest.json"
        path.write_bytes(marker)

        def rejected(staged, _packages):
            (staged / "manifest.json").write_bytes(b"rejected package")
            self.assertEqual(staged.parent.parent, self.package.parent)
            raise ValueError("Rejected staging")

        with patch.object(package_firmware, "assemble_package", side_effect=rejected):
            with self.assertRaisesRegex(ValueError, "Rejected staging"):
                package_firmware.create_package(self.package, self.package)
        self.assertEqual(path.read_bytes(), marker)

    def stage_replacement(self, staged, _packages):
        manifest = {**self.manifest, "components": [dict(entry) for entry in self.manifest["components"]]}
        replacements = {"bootloader.bin": bootloader_image(b"\x02\x4f", b"new-boot"),
                        "firmware.bin": application_image(9, b"new-build")}
        with patch.object(self, "package", staged):
            for entry in manifest["components"]:
                name = entry["file"]
                if name in replacements:
                    (staged / name).write_bytes(replacements[name])
                    entry["sha256"] = package_firmware.sha(staged / name)
                else:
                    self.artifact(name, entry["offset"])
            manifest["factory_image"] = self.artifact(FACTORY_IMAGE, "0x0")
        (staged / "README.txt").write_text("new instructions")
        (staged / "manifest.json").write_text(json.dumps(manifest))
        package_firmware.verify_package(staged)
        return manifest["factory_image"]["sha256"]

    def test_publication_rejects_late_conflicts_before_replacing_any_file(self):
        (self.package / "manifest.json").write_text(json.dumps(self.manifest))
        readme = self.package / "README.txt"
        readme.mkdir()
        (readme / "notes").write_text("keep")
        with patch.object(package_firmware, "assemble_package", self.stage_replacement):
            with self.assertRaisesRegex(OSError, "README.txt"):
                package_firmware.create_package(self.package, None)
        self.assertEqual((readme / "notes").read_text(), "keep")
        package_firmware.verify_package(self.package)

    def test_publication_restores_previous_package_on_replace_error(self):
        (self.package / "manifest.json").write_text(json.dumps(self.manifest))
        (self.package / "notes").write_text("keep")
        previous = {file.name: file.read_bytes() for file in self.package.iterdir()}
        replace = Path.replace
        for failure, after in (("partitions.bin", False), ("manifest.json", False), ("manifest.json", True)):
            def interrupted(source, target):
                if source.name == failure:
                    if after:
                        replace(source, target)
                    raise OSError("publication interrupted")
                return replace(source, target)

            with (self.subTest(failure=failure, after=after), patch.object(Path, "replace", interrupted),
                  patch.object(package_firmware, "assemble_package", self.stage_replacement)):
                with self.assertRaisesRegex(OSError, "publication interrupted"):
                    package_firmware.create_package(self.package, None)
                self.assertEqual(previous, {file.name: file.read_bytes() for file in self.package.iterdir()})
                package_firmware.verify_package(self.package)

    def test_failed_rollback_retains_the_unrestored_original(self):
        (self.package / "manifest.json").write_text(json.dumps(self.manifest))
        previous = self.package / "backup"
        previous.mkdir()
        replace = package_firmware.os.replace

        def interrupted(source, target):
            if source.name == "manifest.json" or source == previous / "firmware.bin":
                raise OSError("filesystem error")
            return replace(source, target)

        with (patch.object(package_firmware, "assemble_package", self.stage_replacement),
              patch.object(package_firmware, "mkdtemp", return_value=previous),
              patch.object(package_firmware.os, "replace", interrupted)):
            with self.assertRaisesRegex(RuntimeError, "rollback failed") as error:
                package_firmware.create_package(self.package, None)
        self.assertIn(str(previous), str(error.exception))
        (previous / "firmware.bin").replace(self.package / "firmware.bin")
        package_firmware.verify_package(self.package)

    def test_publication_supports_new_and_existing_directories_and_keeps_unrelated_files(self):
        (self.package / "notes").write_text("keep")
        with patch.object(package_firmware, "assemble_package", self.stage_replacement):
            for folder in (self.package, self.package / "new"):
                digest = package_firmware.create_package(folder, None)
                self.assertEqual(package_firmware.sha(folder / FACTORY_IMAGE), digest)
                self.assertNotEqual(self.manifest["factory_image"]["sha256"], digest)
                package_firmware.verify_package(folder)
        self.assertEqual((self.package / "notes").read_text(), "keep")

    def test_package_can_be_pinned_to_an_independent_application_digest(self):
        raw = json.dumps(self.manifest)
        digest = hashlib.sha256((self.package / "firmware.bin").read_bytes()).hexdigest()
        correct = self.verify_manifest(raw, "--expect-application-sha256", digest.upper())
        self.assertEqual(correct.returncode, 0, correct.stderr)
        for expected, error in (("ab" * 32, "differs from the expected"), (digest[:-1], "64-digit"),
                                ("x" * 64, "64-digit"), (digest + " ", "64-digit")):
            rejected = self.verify_manifest(raw, "--expect-application-sha256", expected)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn(error, rejected.stderr)
            self.assertEqual(rejected.stdout, "")

    def test_rejects_wrong_target(self):
        self.manifest["environment"] = "grova_core_v1"
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("environment", result.stderr)

    def test_rejects_a_directory_instead_of_a_component(self):
        firmware = self.package / "firmware.bin"
        firmware.unlink()
        firmware.mkdir()
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Expected a regular package file for firmware.bin", result.stderr)

    def test_rejects_a_linked_component_even_when_its_digest_matches(self):
        firmware = self.package / "firmware.bin"
        original = firmware.rename(self.package / "original.bin")
        try:
            firmware.symlink_to(original)
        except OSError as error:
            self.skipTest(f"Symbolic links are unavailable: {error}")
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Expected a regular package file for firmware.bin", result.stderr)

    def test_rejects_ambiguous_or_oversized_manifest(self):
        valid = json.dumps(self.manifest)
        at_limit = self.verify_manifest(valid.ljust(16 * 1024))
        self.assertEqual(at_limit.returncode, 0, at_limit.stderr)
        invalid = (
            (valid.replace('{"environment":', '{"environment":"grova_core_v1","environment":', 1),
             "Duplicate manifest field: environment"),
            (valid.replace('"offset":', '"offset":"0x1000","offset":', 1), "Duplicate manifest field: offset"),
            (valid.replace('{"environment":', '{"source_dirty":NaN,"environment":', 1), "Non-finite"),
            (valid.replace('"offset":', '"metadata":{"size":1e400},"offset":', 1), "Non-finite"),
            (valid.ljust(16 * 1024 + 1), "Manifest exceeds 16 KiB"),
        )
        for raw, error in invalid:
            with self.subTest(error=error):
                result = self.verify_manifest(raw)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_rejects_wrong_offset(self):
        self.manifest["components"][0]["offset"] = "0x1000"
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("offset", result.stderr)

    def test_rejects_incompatible_application_with_matching_hash(self):
        for data, expected in (
            (application_image(0), "chip ID"),
            (application_image(9)[:23], "image header"),
            (bytes(24), "image header"),
        ):
            with self.subTest(data=data):
                (self.package / "firmware.bin").write_bytes(data)
                entry = next(row for row in self.manifest["components"] if row["file"] == "firmware.bin")
                entry["sha256"] = hashlib.sha256(data).hexdigest()
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(expected, result.stderr)

    def test_rejects_corrupt_application_even_when_both_artifacts_match_the_manifest(self):
        original = application_image(9)
        offset = int(PARTS["firmware.bin"], 16)
        factory = self.package / FACTORY_IMAGE
        prefix = factory.read_bytes()[:offset]
        for data, error in (
            (image_header(9), "Invalid OTA segment count"),
            (original[:-33] + bytes([original[-33] ^ 1]) + original[-32:], "Invalid OTA image checksum"),
            (original[:-1] + bytes([original[-1] ^ 1]), "Invalid OTA image SHA-256"),
        ):
            with self.subTest(error=error):
                (self.package / "firmware.bin").write_bytes(data)
                factory.write_bytes(prefix + data)
                entry = next(row for row in self.manifest["components"] if row["file"] == "firmware.bin")
                entry["sha256"] = hashlib.sha256(data).hexdigest()
                self.manifest["factory_image"]["sha256"] = hashlib.sha256(prefix + data).hexdigest()
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_rejects_missing_or_duplicate_component(self):
        original = list(self.manifest["components"])
        for rows in (original[:-1], original[:-1] + [original[0]]):
            with self.subTest(rows=rows):
                self.manifest["components"] = rows
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("components", result.stderr)

    def test_rejects_changed_artifact(self):
        for name in ("firmware.bin", FACTORY_IMAGE):
            with self.subTest(name=name):
                path = self.package / name
                original = path.read_bytes()
                path.write_bytes(original + b"changed")
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"SHA-256 mismatch for {name}", result.stderr)
                path.write_bytes(original)

    def test_rejects_missing_artifact(self):
        (self.package / "partitions.bin").unlink()
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("partitions.bin", result.stderr)

    def test_rejects_different_merged_application_with_matching_hash(self):
        path = self.package / FACTORY_IMAGE
        merged = path.read_bytes()
        for data in (merged[:-1], merged[:-1] + b"\x01", b"\x00" + merged):
            with self.subTest(size=len(data)):
                path.write_bytes(data)
                self.manifest["factory_image"]["sha256"] = hashlib.sha256(data).hexdigest()
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Merged application differs from firmware.bin", result.stderr)

    def replace_bootloaders(self, standalone, merged):
        (self.package / "bootloader.bin").write_bytes(standalone)
        self.manifest["components"][0]["sha256"] = hashlib.sha256(standalone).hexdigest()
        path = self.package / FACTORY_IMAGE
        with path.open("r+b") as factory:
            factory.write(merged.ljust(int(PARTS["partitions.bin"], 16), b"\xff"))
        self.manifest["factory_image"]["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()

    def test_accepts_merged_bootloader_flash_header_update(self):
        for with_digest in (True, False):
            with self.subTest(with_digest=with_digest):
                self.replace_bootloaders(
                    bootloader_image(b"\x00\x20", with_digest=with_digest),
                    bootloader_image(b"\x02\x4f", with_digest=with_digest),
                )
                result = self.verify()
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_different_merged_bootloader_with_matching_hash(self):
        standalone = bootloader_image(b"\x02\x4f")
        for merged in (
            bootloader_image(b"\x00\x4f"),
            bootloader_image(b"\x02\x4f", payload=b"diff"),
            standalone[:-1] + bytes([standalone[-1] ^ 1]),
        ):
            with self.subTest(merged=merged):
                self.replace_bootloaders(standalone, merged)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Merged bootloader", result.stderr)

    def test_rejects_bootloader_with_invalid_embedded_digest(self):
        original = bootloader_image(b"\x02\x4f")
        corrupted = original[:-1] + bytes([original[-1] ^ 1])
        self.replace_bootloaders(corrupted, original)
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Invalid bootloader.bin embedded SHA-256", result.stderr)

    def test_rejects_corrupt_bootloader_with_a_matching_embedded_digest(self):
        template = bootloader_image(b"\x02\x4f")
        payload = template[:-32]
        for offset, value, expected in (
            (1, 0, "Invalid bootloader segment count"),
            (4, 4, "bootloader entry"),
            (27, 0x20, "bootloader load range"),
            (28, 0xff, "bootloader segment extends beyond the image data"),
            (28, 5, "bootloader segment length"),
            (len(payload) - 2, 0xff, "bootloader checksum padding"),
            (len(payload) - 1, payload[-1] ^ 1, "Invalid bootloader image checksum"),
        ):
            with self.subTest(expected=expected):
                damaged = payload[:offset] + bytes([value]) + payload[offset + 1:]
                corrupted = damaged + hashlib.sha256(damaged).digest()
                self.replace_bootloaders(corrupted, corrupted)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(expected, result.stderr)

    def test_rejects_different_merged_boot_app0_with_matching_hash(self):
        path = self.package / FACTORY_IMAGE
        offset = int(PARTS["boot_app0.bin"], 16)
        merged = bytearray(path.read_bytes())
        merged[offset] ^= 1
        path.write_bytes(merged)
        self.manifest["factory_image"]["sha256"] = hashlib.sha256(merged).hexdigest()
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Merged boot_app0.bin differs", result.stderr)

    def test_rejects_binary_larger_than_target_flash_with_matching_hash(self):
        for name in ("bootloader.bin", FACTORY_IMAGE):
            with self.subTest(name=name):
                path = self.package / name
                original = path.read_bytes()
                entry = (self.manifest["factory_image"] if name == FACTORY_IMAGE else
                         next(row for row in self.manifest["components"] if row["file"] == name))
                original_sha = entry["sha256"]
                with path.open("r+b") as image:
                    image.truncate(FLASH_BYTES + 1)
                entry["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
                result = self.verify()
                path.write_bytes(original)
                entry["sha256"] = original_sha
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"{name} exceeds the Founder S3 flash capacity", result.stderr)

    def test_allows_merged_image_at_the_flash_size_limit(self):
        path = self.package / FACTORY_IMAGE
        with path.open("ab") as image:
            image.write(b"\xff" * (FLASH_BYTES - image.tell()))
        self.manifest["factory_image"]["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_non_erased_bytes_outside_components_with_matching_hash(self):
        path = self.package / FACTORY_IMAGE
        original = path.read_bytes()
        for data, detail in (
            (original[:0x9000] + b"\x00" + original[0x9001:], "before boot_app0.bin"),
            (original + b"\xff\x00", "after firmware.bin"),
        ):
            with self.subTest(detail=detail):
                path.write_bytes(data)
                self.manifest["factory_image"]["sha256"] = hashlib.sha256(data).hexdigest()
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(detail, result.stderr)

    def replace_partition_table(self, table, update_merged=True):
        (self.package / "partitions.bin").write_bytes(table)
        entry = next(row for row in self.manifest["components"] if row["file"] == "partitions.bin")
        entry["sha256"] = hashlib.sha256(table).hexdigest()
        if update_merged:
            path = self.package / FACTORY_IMAGE
            merged = bytearray(path.read_bytes())
            offset = int(PARTS["partitions.bin"], 16)
            merged[offset:offset + len(table)] = table
            path.write_bytes(merged)
            self.manifest["factory_image"]["sha256"] = hashlib.sha256(merged).hexdigest()

    def test_accepts_application_that_exactly_fills_partition(self):
        size = 0x1000
        data = application_image(9, bytes(size - len(application_image(9))))
        self.assertEqual(len(data), size)
        (self.package / "firmware.bin").write_bytes(data)
        entry = next(row for row in self.manifest["components"] if row["file"] == "firmware.bin")
        entry["sha256"] = hashlib.sha256(data).hexdigest()
        self.manifest["factory_image"] = self.artifact(FACTORY_IMAGE, "0x0")
        self.replace_partition_table(partition_table(size=size))
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_incompatible_application_partition(self):
        size = (self.package / "firmware.bin").stat().st_size
        for table, error in (
            (partition_table(size=size - 1), "does not fit"),
            (partition_table(size=0x1001), "ota_0 size must cover whole flash sectors"),
            (partition_table(size=FLASH_BYTES), "Invalid partition range"),
            (partition_table(offset=0x20000), "at the declared offset"),
            (partition_table(subtype=0x11), "at the declared offset"),
            (partition_table(valid_checksum=False), "partition table checksum"),
        ):
            with self.subTest(error=error):
                self.replace_partition_table(table)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_rejects_mismatched_merged_partition_table(self):
        self.replace_partition_table(partition_table(size=0x630000), update_merged=False)
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Merged partition table differs", result.stderr)

    def test_rejects_missing_partition_checksum_and_data_after_the_end_marker(self):
        valid = partition_table()
        marker = valid.index(b"\xeb\xeb" + b"\xff" * 14)
        for table, expected in (
            (valid[:marker].ljust(len(valid), b"\xff"), "Missing partition table checksum"),
            (valid[:-1] + b"\x00", "Partition table padding after the end marker is not erased"),
        ):
            with self.subTest(expected=expected):
                self.replace_partition_table(table)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(expected, result.stderr)

    def test_accepts_partitions_adjacent_to_ota0(self):
        self.replace_partition_table(partition_table())
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_partition_in_reserved_flash_area(self):
        for offset in (0x1000, 0x8000):
            with self.subTest(offset=offset):
                self.replace_partition_table(partition_table(before=(data_partition(offset, 0x1000),)))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("overlaps the bootloader or partition table area", result.stderr)

    def test_rejects_additional_applications_in_the_dual_slot_package(self):
        for subtype in (0x00, 0x12, 0x1f, 0x20):
            with self.subTest(subtype=subtype):
                table = partition_table(after=(app_partition(0xc90000, 0x10000, subtype),))
                self.replace_partition_table(table)
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("exactly the ota_0 and ota_1", result.stderr)

    def test_rejects_invalid_secondary_ota_slot(self):
        for slots, error in (
            ((), "one secondary ota_1"),
            ((*OTA1, app_partition(0xc90000, 0x1000, subtype=0x11)), "one secondary ota_1"),
            ((app_partition(0x650001, 0x640000, subtype=0x11),), "64 KiB boundary"),
            ((app_partition(0x650000, 0x100, subtype=0x11),), "does not fit the ota_1"),
            ((app_partition(0x650000, 0x1001, subtype=0x11),), "whole flash sectors"),
        ):
            with self.subTest(error=error):
                self.replace_partition_table(partition_table(ota1=slots))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_rejects_invalid_ota_data_partition(self):
        for entries in (
            (),
            (data_partition(0xe000, 0x2000),),
            (data_partition(0xc000, 0x2000, subtype=0),),
            (data_partition(0xe000, 0x1000, subtype=0),),
            (*OTA_DATA, data_partition(0xb000, 0x2000, subtype=0)),
        ):
            with self.subTest(entries=entries):
                self.replace_partition_table(partition_table(ota_data=entries))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("OTA data partition", result.stderr)

    def test_checks_optional_history_partition_before_first_flash(self):
        def history(offset=0xc90000, size=0x360000, subtype=0x82):
            return data_partition(offset, size, subtype=subtype, label=b"spiffs")

        self.replace_partition_table(partition_table(after=(history(),)))
        good = self.verify()
        self.assertEqual(good.returncode, 0, good.stderr)
        for partitions in ((history(subtype=0x81),), (history(size=0x350000),),
                           (history(offset=0xca0000),), (history(), history(0xff0000, 0x1000))):
            with self.subTest(partitions=partitions):
                self.replace_partition_table(partition_table(after=partitions))
                bad = self.verify()
                self.assertNotEqual(bad.returncode, 0)
                self.assertIn("Founder spiffs", bad.stderr)

    def test_requires_the_named_founder_settings_partition(self):
        for nvs in (
            (),
            (data_partition(0x9000, 0x5000, label=b"other"),),
            (data_partition(0x9000, 0x5000, subtype=1, label=b"nvs"),),
            (data_partition(0xa000, 0x4000, label=b"nvs"),),
            (data_partition(0x9000, 0x4000, label=b"nvs"),),
            (*NVS, data_partition(0xc90000, 0x5000, label=b"nvs")),
        ):
            with self.subTest(nvs=nvs):
                self.replace_partition_table(partition_table(nvs=nvs))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Founder nvs settings partition", result.stderr)

    def test_rejects_changed_initial_ota_selection_even_with_matching_artifacts(self):
        component = self.package / "boot_app0.bin"
        original = component.read_bytes()
        entry = next(row for row in self.manifest["components"] if row["file"] == component.name)
        factory = self.package / FACTORY_IMAGE
        offset = int(PARTS[component.name], 16)
        for index in (0, 28, 4096, 4096 + 28, len(original) - 1):
            data = bytearray(original)
            data[index] ^= 1
            component.write_bytes(data)
            entry["sha256"] = hashlib.sha256(data).hexdigest()
            merged = bytearray(factory.read_bytes())
            merged[offset:offset + len(data)] = data
            factory.write_bytes(merged)
            self.manifest["factory_image"]["sha256"] = hashlib.sha256(merged).hexdigest()
            result = self.verify()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("initial Founder OTA boot selection", result.stderr)

    def test_rejects_truncated_ota_data_component(self):
        boot_file = self.package / "boot_app0.bin"
        data = boot_file.read_bytes()[:-1]
        boot_file.write_bytes(data)
        entry = next(row for row in self.manifest["components"] if row["file"] == boot_file.name)
        entry["sha256"] = hashlib.sha256(data).hexdigest()
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("must occupy exactly two OTA data sectors", result.stderr)

    def test_rejects_unaligned_data_offsets_and_unqualified_partition_flags(self):
        def flagged(entry, flags):
            return entry[:-4] + struct.pack("<I", flags)

        for options, error in (
            ({"after": (data_partition(0xc90001, 0x1000),)}, "data partition offset"),
            ({"nvs": (flagged(NVS[0], 1),)}, "partition flags"),
            ({"ota_data": (flagged(OTA_DATA[0], 2),)}, "partition flags"),
            ({"ota1": (flagged(OTA1[0], 0x80000000),)}, "partition flags"),
        ):
            with self.subTest(options=options):
                self.replace_partition_table(partition_table(**options))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_accepts_partition_ending_at_flash_limit(self):
        self.replace_partition_table(partition_table(
            after=(data_partition(FLASH_BYTES - 0x1000, 0x1000),)))
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_empty_or_out_of_flash_partitions(self):
        for offset, size in (
            (FLASH_BYTES - 0x1000, 0x1001),
            (FLASH_BYTES, 1),
            (0x650000, 0),
        ):
            with self.subTest(offset=offset, size=size):
                self.replace_partition_table(partition_table(
                    after=(data_partition(offset, size),)))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Invalid partition range", result.stderr)

    def test_accepts_adjacent_non_ota0_partitions_in_reverse_order(self):
        self.replace_partition_table(partition_table(after=(
            data_partition(0xc91000, 0x1000),
            data_partition(0xc90000, 0x1000),
        )))
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_overlapping_non_ota0_partitions(self):
        for start in (0x650000, 0x650800, 0x650fff):
            with self.subTest(start=start):
                self.replace_partition_table(partition_table(after=(
                    data_partition(start, 0x800),
                    data_partition(0x650000, 0x1000),
                )))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Partitions overlap", result.stderr)

    def test_rejects_partitions_overlapping_ota0(self):
        for before, after in (
            ((data_partition(0xe000, 0x2001),), ()),
            ((), (data_partition(0x64ffff, 0x1000),)),
            ((data_partition(0x20000, 0x1000),), ()),
        ):
            with self.subTest(before=before, after=after):
                self.replace_partition_table(partition_table(before=before, after=after))
                result = self.verify()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("ota_0 overlaps another partition", result.stderr)


class OtaReleaseManifestTest(unittest.TestCase):
    def test_s3_image_revision_limits(self):
        for legacy, minimum, maximum, accepted, rejected in (
                (2, 0, 0, [200, 305], [199]), (2, 0, 65535, [200], [199]),
                (1, 105, 203, [105, 203], [104, 204]),
                (0, 65534, 65535, [65534], [65533, 65535]),
                (0, 1, 65535, [1, 300], [0]), (0, 0, 0, [0, 1], [-1, 65535, True])):
            data = bytearray(application_image(9))
            struct.pack_into("<BHH", data, 14, legacy, minimum, maximum)
            data[-32:] = hashlib.sha256(data[:-32]).digest()
            for revision in accepted:
                with self.subTest(header=(legacy, minimum, maximum), revision=revision):
                    report = verify_ota_image_data(data, "app.bin", chip_revision=revision)
                    self.assertEqual(report["checked_chip_revision"], revision)
            for revision in rejected:
                with self.assertRaisesRegex(ValueError, "chip revision"):
                    verify_ota_image_data(data, "app.bin", chip_revision=revision)

        data = bytearray(application_image(9))
        struct.pack_into("<BHH", data, 14, 0, 65535, 65535)
        data[-32:] = hashlib.sha256(data[:-32]).digest()
        with self.assertRaisesRegex(ValueError, "chip revision"):
            verify_ota_image_data(data, "app.bin")

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        directory = Path(temporary.name)
        self.manifest_path = directory / "releases.json"
        channels = {}
        for channel, version in (("stable", "v1.2.0"), ("beta", "founder-dev.20261205.230")):
            filename = f"{channel}.bin"
            image = application_image(9, channel.encode())
            digest = hashlib.sha256(image).hexdigest()
            (directory / filename).write_bytes(image)
            channels[channel] = {"version": version, "file": filename, "sha256": digest}
        self.manifest = {"format": "grova-founder-ota-catalog", "version": 1,
                         "target": package_firmware.TARGET, "channels": channels}

    def verify(self, *args, **kwargs):
        self.manifest_path.write_text(json.dumps(self.manifest), encoding="utf-8")
        return verify_release_manifest(self.manifest_path, *args, **kwargs)

    def test_rejects_ambiguous_channel_artifacts(self):
        entries = self.manifest["channels"]
        beta = entries["beta"]
        for field, value in (("file", "stable.bin"), ("file", "STABLE.bin"),
                             ("sha256", entries["stable"]["sha256"])):
            entries["beta"] = {**beta, field: value}
            for channel in ("stable", "beta"):
                with self.subTest(field=field, value=value, channel=channel):
                    with self.assertRaisesRegex(ValueError, "distinct"):
                        self.verify(channel, installed="v1.1.0", allow_switch=True)

    def test_bundle_rejects_one_application_listed_in_both_channels(self):
        bundle = self.manifest_path.with_suffix(".zip")
        stable = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.2.0\x00")
        for entry in self.manifest["channels"].values():
            entry["sha256"] = hashlib.sha256(stable).hexdigest()
        with ZipFile(bundle, "w") as archive:
            archive.writestr("releases.json", json.dumps(self.manifest))
            archive.writestr("stable.bin", stable)
            archive.writestr("beta.bin", stable)
        with self.assertRaisesRegex(ValueError, "distinct"):
            verify_release_bundle(bundle)

    def test_exports_verified_bytes_without_reopening_a_changed_source(self):
        folder = self.manifest_path.parent
        image = folder / "stable.bin"
        data = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.2.0\x00")
        image.write_bytes(data)
        create_catalog(self.manifest_path, {"stable": image})
        destination = folder / "new.bin"

        def change_source(*args, **kwargs):
            result = verify_ota_image_data(*args, **kwargs)
            image.write_bytes(b"replacement")
            return result

        cli = ["selector", str(self.manifest_path), "--export-application", str(destination)]
        with patch.object(select_ota_release, "verify_ota_image_data", side_effect=change_source) as verify, \
                patch.object(sys, "argv", cli), patch("builtins.print"):
            select_ota_release.main()
        verify.assert_called_once()
        self.assertEqual(image.read_bytes(), b"replacement")
        self.assertEqual(destination.read_bytes(), data)

    def test_export_requires_embedded_version_and_never_replaces_an_artifact(self):
        folder = self.manifest_path.parent
        destination = folder / "checked.bin"
        self.verify()  # The existing legacy manifest permits inspection only.
        cli = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(self.manifest_path),
               "--export-application", str(destination)]
        result = subprocess.run(cli, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("missing", result.stderr)
        self.assertFalse(destination.exists())
        data = (folder / "stable.bin").read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            select_ota_release.export_application(destination, data, "0" * 64)
        self.assertFalse(destination.exists())
        with self.assertRaisesRegex(ValueError, "bin destination"):
            select_ota_release.export_application(folder / "target.json", data, digest)
        destination.write_bytes(b"other image")
        with self.assertRaises(FileExistsError):
            select_ota_release.export_application(destination, data, digest)
        self.assertEqual(destination.read_bytes(), b"other image")
        self.assertFalse(list(folder.glob(".grova-application-*")))

    def test_stable_default_and_explicit_beta(self):
        self.assertEqual(self.verify()["version"], "v1.2.0")
        self.assertFalse(self.verify()["catalog_signature_verified"])
        self.assertEqual(self.verify("beta")["version"], "founder-dev.20261205.230")
        self.manifest["channels"].pop("stable")
        with self.assertRaisesRegex(ValueError, "No stable release"):
            self.verify()

    def test_pump_schema_three_needs_a_version_bound_reader_before_export(self):
        folder = self.manifest_path.parent
        installed = folder / "installed.json"
        board = "grova-core-001122AABBCC"
        candidate = folder / "candidate.bin"
        old = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.1.0\x00")
        receipt = dict(verify_ota_image_data(old, candidate.name), cube_id=board, boot_session_id="ab" * 8,
                       hardware_profile="grova_founder_s3", ota_ready=True, paused=True, all_outputs_off=True)
        def select(index, version, suffix, allowed, *, schema=3, bundle=False, include_digest=True):
            mark = FOUNDER_VERSION_PREFIX + version.encode() + b"\x00"
            candidate.write_bytes(application_image(9, mark + suffix))
            channel = "stable" if version.startswith("v") else "beta"
            source = folder / (f"releases-{index}.zip" if bundle else f"releases-{index}.json")
            output = folder / f"selected-{index}.bin"
            create_catalog(source, {channel: candidate}, bundle=bundle)
            record = dict(receipt, pump_records=dict(manual_events=[0, 0], scheduled_runs=[schema, 5],
                                                     pump_budget=[0, 0]))
            if not include_digest:
                del record["application_sha256"]
            installed.write_text(json.dumps(record), encoding="utf-8")
            cmd = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(source),
                   "--installed-receipt", str(installed), "--board-id", board, "--export-application", str(output),
                   "--allow-channel-switch", "--channel", channel]
            if bundle:
                cmd.append("--bundle")
            result = subprocess.run(cmd, capture_output=True, text=True)
            if allowed:
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(output.read_bytes(), candidate.read_bytes())
                if schema == 3 and version != "v1.1.0":
                    self.assertIs(json.loads(result.stdout)["supports_plan_ledger_v3"], True)
            else:
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("pump journal schema 3", result.stderr)
                self.assertEqual(result.stdout, "")
                self.assertFalse(output.exists())

        tag = b"GROVA-PLAN:3\x00"
        select(0, "v1.2.0", b"", False)
        select(1, "v1.2.0", b"unrelated" + tag, False)
        select(2, "v1.2.0", tag, True)
        select(3, "v1.2.0", b"", True, schema=2)
        select(4, "founder-dev.20261217.485", b"GROVA-PLAN:30\x00", False, bundle=True)
        select(5, "founder-dev.20261217.485", tag, True, bundle=True)
        select(6, "v1.1.0", b"", True)
        select(7, "v1.1.0", b"", False, include_digest=False)

    def test_strict_pump_selection_needs_the_installed_records(self):
        folder = self.manifest_path.parent
        installed, selected = folder / "installed.json", folder / "selected.bin"
        current = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.1.0\x00")
        receipt = dict(verify_ota_image_data(current, "current.bin"), boot_session_id="ab"*8,
                       cube_id="grova-core-" + "01"*6, hardware_profile=package_firmware.ENV,
                       ota_ready=True, paused=True, all_outputs_off=True)
        candidate = folder / "next.bin"
        candidate.write_bytes(application_image(9, FOUNDER_VERSION_PREFIX + b"v1.2.0\x00"))
        records = dict(manual_events=[1, 5], scheduled_runs=[0, 0], pump_budget=[1, 6])
        for bundle in (False, True):
            source = folder / ("strict.zip" if bundle else "strict.json")
            create_catalog(source, {"stable": candidate}, bundle=bundle)
            cmd = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(source),
                   "--require-pump-records", "--export-application", str(selected)]
            if bundle:
                cmd.append("--bundle")
            use_receipt = ["--installed-receipt", str(installed), "--board-id", receipt["cube_id"]]
            for args, extra, reason in ((["--installed-version", "v1.1.0"], {}, "--installed-receipt"),
                                        (use_receipt, {}, "Missing pump records"),
                                        (use_receipt, dict(pump_records=dict(records, pump_budget=None)), "pump_budget"),
                                        (use_receipt, dict(pump_records=dict(records, scheduled_runs=[3, 7])), "schema 3")):
                installed.write_text(json.dumps({**receipt, **extra}), encoding="utf-8")
                result = subprocess.run(cmd + args, capture_output=True, text=True)
                self.assertEqual((result.returncode, result.stdout), (2, ""))
                self.assertIn(reason, result.stderr)
                self.assertFalse(selected.exists())
            installed.write_text(json.dumps(dict(receipt, pump_records=records)), encoding="utf-8")
            result = subprocess.run(cmd + use_receipt, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(json.loads(result.stdout)["installed_observation"]["pump_records"], records)
            self.assertEqual(selected.read_bytes(), candidate.read_bytes())
            selected.unlink()

    def test_recovery_material_checked_before_selected_application_export(self):
        folder = self.manifest_path.parent
        board = "grova-core-001122AABBCC"
        old = folder / "original.bin"
        blob = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.1.0\x00")
        old.write_bytes(blob)
        candidate = folder / "next.bin"
        candidate.write_bytes(application_image(9, FOUNDER_VERSION_PREFIX + b"v1.2.0\x00"))
        observed = verify_ota_image_data(blob, old.name)
        installed = folder / "installed.json"
        archive = folder / "before.zip"
        equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": "grova_founder_s3",
                     "firmware_version": "v1.1.0", "configuration": {"revision": 2, "equipment": [], "fan_ports": []}}
        registry = {"format": "grova-virtual-climate", "controller": board.removeprefix("grova-core-"),
                    "version": 1, "items": [], "next_id": 2}
        layout = {"version": 1, "revision": 0, "layout": None}
        receipt = dict(observed, cube_id=board, hardware_profile="grova_founder_s3", boot_session_id="ab"*8,
                       ota_ready=True, paused=True, all_outputs_off=True, chip_revision=103, unrelated="private",
                       equipment_revision=2, virtual_sensors_revision=3, dashboard_layout_revision=0,
                       equipment_sha256=backups.json_digest(equipment["configuration"]),
                       virtual_sensors_sha256=backups.json_digest(registry),
                       dashboard_layout_sha256=backups.dashboard_layout_digest(layout))
        backups.write_backup(archive, receipt, equipment, registry, layout)
        original = archive.read_bytes()
        output = folder / "selected.bin"
        recovery = ["--recovery-application", str(old)]
        config = ["--recovery-backup", str(archive)]
        cli = [sys.executable, str(ROOT / "tools/select_ota_release.py")]

        def reject(options, record=receipt, *, raw=None, destination=output):
            installed.write_bytes(json.dumps(record).encode() if raw is None else raw)
            result = subprocess.run([*cli, str(self.manifest_path), "--board-id", board,
                                     "--installed-receipt", str(installed), *options, "--export-application", str(destination)],
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn("Traceback", result.stderr)
            self.assertEqual(result.stdout, "")
            self.assertFalse(destination.exists())
            return result.stderr

        counters = dict(used_entries=400, free_entries=230, total_entries=630, namespace_count=10)
        records = dict(profile_phase=[0, 0], usage_meters=[1, 7], sensor_offsets=[0, 0])
        phase = dict(settings_ok=True, revision=0, count=0)
        meters = dict(settings_ok=True, revision=1, items=[
            dict(output="OUT5_1", state="saved", starts=1, saved_starts=1, on_ms=180, saved_on_ms=180)])
        progress = dict(profile_phase=phase, usage_meters=meters)
        metrics = dict(reset_reason="SOFTWARE", task_count=11, free_heap=183432,
                       minimum_free_heap=174252, minimum_free_loop_stack=4388)
        extended = dict(receipt, boot_nvs=counters, local_records=records, local_progress=progress,
                        runtime_diagnostics=metrics)
        padded = json.dumps(extended).encode("utf-8-sig").ljust(16 * 1024, b" ")
        for bundle in (False, True):
            source = self.manifest_path.with_suffix(".zip") if bundle else self.manifest_path
            create_catalog(source, {"stable": candidate}, bundle=bundle)
            installed.write_bytes(padded)
            for options in (recovery, config, recovery + config):
                with self.subTest(bundle=bundle, options=options):
                    target = folder / f"stage-{bundle}-{len(options)}-{options[0]}.bin"
                    result = subprocess.run([*cli, str(source), *(["--bundle"] if bundle else []),
                                             "--board-id", board, "--installed-receipt", str(installed),
                                             *options, "--export-application", str(target)], capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    report = json.loads(result.stdout)
                    self.assertNotIn("private", result.stdout)
                    self.assertEqual(report["transition"], "upgrade")
                    self.assertNotIn("runtime_diagnostics", report["installed_observation"])
                    self.assertEqual(target.read_bytes(), candidate.read_bytes())
                    if recovery[0] in options:
                        self.assertEqual(report["recovery_application"], dict(observed, checked_chip_revision=103))
                    else:
                        self.assertNotIn("recovery_application", report)
                    self.assertEqual(report["installed_observation"].get("recovery_backup_version"),
                                     1 if config[0] in options else None)
            self.assertEqual(old.read_bytes(), blob)
            self.assertEqual(archive.read_bytes(), original)
        self.assertIn("16 KiB", reject(recovery + config, raw=padded + b" "))
        unsaved = dict(meters, items=[dict(meters["items"][0], on_ms=181)])
        for change, error in ((dict(boot_nvs=dict(counters, free_entries=231)), "NVS"),
                              (dict(runtime_diagnostics=dict(metrics, boot_session_id="01"*8)), "another boot"),
                              (dict(runtime_diagnostics=dict(metrics, firmware_elf_sha256="a1"*32)), "another boot"),
                              (dict(runtime_diagnostics=dict(metrics, minimum_free_heap=183433)), "heap"),
                              (dict(runtime_diagnostics=dict(metrics, reset_reason="invalid")), "diagnostics"),
                              (dict(local_records=dict(records, usage_meters=[2, 7])), "progress"),
                              (dict(local_progress=dict(progress, usage_meters=unsaved)), "unsaved"),
                              (dict(local_progress={}), "Missing local progress")):
            with self.subTest(change=change):
                self.assertIn(error, reject(recovery + config, {**extended, **change},
                                            destination=folder / f"rejected-{error}.bin"))
        for wrong in (None, "0" * 64, "bad", observed["application_sha256"], candidate.read_bytes()[-32:].hex()):
            self.assertIn("running image", reject(recovery, dict(receipt, firmware_image_sha256=wrong)))
        # A current release can also be checked without a recovery application.
        current = dict(receipt, **verify_ota_image_data(candidate.read_bytes(), candidate.name),
                       firmware_image_sha256=blob[-32:].hex())
        self.assertIn("running image", reject([], current))
        for extra, error in (('"paused":false', "Duplicate"), ('"metric":NaN', "Non-finite"),
                             ('"metric":1e400', "Non-finite")):
            raw = ('{' + extra + ',' + json.dumps(receipt)[1:]).encode()
            with self.subTest(extra=extra):
                self.assertIn(error, reject(recovery + config, raw=raw))
        for options in (recovery, config):
            result = subprocess.run([*cli, str(self.manifest_path), "--installed-version", "v1.1.0", *options,
                                     "--export-application", str(output)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("--installed-receipt", result.stderr)
            self.assertFalse(output.exists())
        for field, value in (("equipment_revision", 3), ("virtual_sensors_sha256", "ef"*32),
                             ("boot_session_id", "12"*8), ("firmware_elf_sha256", "de"*32)):
            self.assertIn(field, reject(recovery + config, {**receipt, field: value}))
        self.assertIn("application SHA-256", reject(recovery, {k: v for k, v in receipt.items() if k != "application_sha256"}))
        self.assertIn("firmware_elf_sha256", reject(recovery, dict(receipt, firmware_elf_sha256="cd"*32)))
        self.assertIn("firmware_version", reject(recovery, dict(receipt, firmware_version="v1.0.0")))
        changed = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.1.0\x00changed")
        old.write_bytes(changed)
        self.assertIn("application_sha256", reject(recovery + config))
        newer_chip = bytearray(blob)
        struct.pack_into("<HH", newer_chip, 15, 104, 200)
        newer_chip[-32:] = hashlib.sha256(newer_chip[:-32]).digest()
        old.write_bytes(newer_chip)
        self.assertIn("chip revision", reject(recovery))
        for damaged in (b"", blob[:-1], application_image(0), application_image(9)):
            old.write_bytes(damaged)
            reject(recovery + config)
        old.write_bytes(blob)
        archive.write_bytes(original[:-16])
        reject(recovery + config)

    def test_offline_cli_uses_the_pinned_controller_receipt(self):
        folder = self.manifest_path.parent
        board = "grova-core-001122AABBCC"
        image = folder / "stable.bin"
        image.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        create_catalog(self.manifest_path, {"stable": image})
        bundle = folder / "release.zip"
        create_catalog(bundle, {"stable": image}, bundle=True)
        receipt = folder / "installed.json"
        destination = folder / "rejected.bin"
        observation = {"cube_id": board, "hardware_profile": "grova_founder_s3", "boot_session_id": "12" * 8,
                       "firmware_elf_sha256": verify_ota_image_data(image.read_bytes(), image.name)["firmware_elf_sha256"],
                       "firmware_version": "v1.2.0", "paused": True, "ota_ready": True, "all_outputs_off": True,
                       "unrelated": "private"}
        def select(record, *options, zipped=False):
            receipt.write_text(json.dumps(record), encoding="utf-8")
            location = [str(bundle), "--bundle"] if zipped else [str(self.manifest_path)]
            return subprocess.run([sys.executable, str(ROOT / "tools/select_ota_release.py"), *location,
                                   "--installed-receipt", str(receipt), *options], capture_output=True, text=True)
        for zipped in (False, True):
            result = select(observation, "--board-id", board, zipped=zipped)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn("private", result.stdout)
            report = json.loads(result.stdout)
            self.assertEqual(report["transition"], "current")
            self.assertEqual(report["installed_observation"]["boot_session_id"], "12" * 8)
            flags = dict(schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False)
            self.assertFalse(flags.keys() & report["installed_observation"].keys())
            for field, invalid in (("schedule_resume_pending", True), ("schedule_run_enabled", True),
                                   ("pause_save_failed", True), ("pause_save_failed", 0),
                                   ("settings_checks", {"pause": False}), ("settings_checks", {"application": False})):
                with self.subTest(zipped=zipped, field=field, invalid=invalid):
                    bad = select({**observation, **flags, field: invalid}, "--board-id", board, zipped=zipped)
                    self.assertNotEqual(bad.returncode, 0)
                    self.assertEqual(bad.stdout, "")
                    self.assertIn(field, bad.stderr)
            paused = select({**observation, **flags}, "--board-id", board, zipped=zipped)
            self.assertEqual(paused.returncode, 0, paused.stderr)
            evidence = json.loads(paused.stdout)["installed_observation"]
            self.assertEqual({field: evidence[field] for field in flags}, flags)
            for inconsistent in ({"checked_chip_revision": 103},
                                 {"chip_revision": 103, "checked_chip_revision": 104},
                                 {"chip_revision": 1, "checked_chip_revision": True}):
                bad = select({**observation, **inconsistent}, "--board-id", board, zipped=zipped)
                self.assertNotEqual(bad.returncode, 0)
                self.assertEqual(bad.stdout, "")
                self.assertIn("chip revision", bad.stderr)
            valid_slot = dict(running_slot="ota_0", state="valid", sdk_only=True)
            zero = {"0_10V_OUT_1": 0, "0_10V_OUT_2": 0.0}
            complete = dict(observation, firmware_ota=valid_slot, healthy=True, settings_ok=True,
                            analog_setpoints_v=zero, ota_failure_count=0)
            current = select(complete, "--board-id", board, zipped=zipped)
            self.assertEqual(current.returncode, 0, current.stderr)
            checked = json.loads(current.stdout)["installed_observation"]
            self.assertTrue(checked["preflight_health_checked"])
            self.assertTrue(checked["preflight_analog_zero_checked"])
            self.assertTrue(checked["preflight_sdk_state_checked"])
            self.assertNotIn("preflight_acceptance_checked", checked)
            self.assertEqual(checked["preflight_running_slot"], "ota_0")
            self.assertNotIn("private", current.stdout)
            for change in (dict(healthy=False), dict(settings_ok=1), dict(settings_checks={"wifi": False}),
                           dict(analog_setpoints_v={**zero, "0_10V_OUT_2": 0.1}),
                           dict(analog_setpoints_v={"0_10V_OUT_1": 0}), dict(ota_last_error="BEGIN"),
                           dict(firmware_ota=dict(valid_slot, acceptance="accepted")),
                           dict(firmware_ota=dict(valid_slot, state="pending_verify")),
                           dict(firmware_ota={"running_slot": "ota_0", "state": "valid"}),
                           dict(firmware_ota={"running_slot": "factory"})):
                with self.subTest(zipped=zipped, change=change):
                    bad = select({**complete, **change}, "--board-id", board, zipped=zipped)
                    self.assertNotEqual(bad.returncode, 0)
                    self.assertEqual(bad.stdout, "")
            recorded = {**observation, "chip_revision": 103, "checked_chip_revision": 103}
            confirmed = select(recorded, "--board-id", board, zipped=zipped)
            self.assertEqual(json.loads(confirmed.stdout)["checked_chip_revision"], 103)
            mismatch = select(recorded, "--board-id", board, "--chip-revision", "104", zipped=zipped)
            self.assertNotEqual(mismatch.returncode, 0)
            self.assertIn("differs from the installed receipt", mismatch.stderr)
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            pinned = select({**observation, "application_sha256": digest.upper()}, "--board-id", board, zipped=zipped)
            self.assertEqual(json.loads(pinned.stdout)["installed_observation"]["application_sha256"], digest)
            other_image = application_image(9, FOUNDER_VERSION_PREFIX + b"v1.2.0\x00different payload")
            other = verify_ota_image_data(other_image, "other.bin")
            self.assertEqual(other["firmware_elf_sha256"], observation["firmware_elf_sha256"])
            for invalid in (other["application_sha256"], True, None, "abc"):
                rejected = select({**observation, "application_sha256": invalid}, "--board-id", board,
                                  "--export-application", str(destination), zipped=zipped)
                self.assertFalse(destination.exists())
                self.assertNotEqual(rejected.returncode, 0)
                self.assertEqual(rejected.stdout, "")
                self.assertIn("application SHA-256", rejected.stderr)
            for changed in ({"firmware_elf_sha256": "ab"*32}, {"boot_session_id": None}, {"paused": 1},
                            {"firmware_version": "v1.2.1"}, {"firmware_version": "founder-dev.20261209.334"},
                            {"cube_id": "grova-core-111111111111"}):
                bad = select({**observation, **changed}, "--board-id", board, zipped=zipped)
                self.assertNotEqual(bad.returncode, 0)
                self.assertEqual(bad.stdout, "")
        self.assertNotEqual(select(observation).returncode, 0)
        self.assertNotEqual(select(observation, "--board-id", board, "--installed-version", "v1.1.0").returncode, 0)
        older = dict(observation, firmware_version="v1.1.0", application_sha256="ab" * 32)
        upgrade = select(older, "--board-id", board)
        self.assertEqual(json.loads(upgrade.stdout)["transition"], "upgrade")
        for zipped in (False, True):
            rejected = select(dict(older, application_sha256="0" * 64), "--board-id", board,
                              "--export-application", str(destination), zipped=zipped)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn("application SHA-256", rejected.stderr)
            self.assertFalse(destination.exists())

    def test_selection_pins_only_the_requested_channel_in_both_formats(self):
        applications = {}
        for channel, version in (("stable", "v1.2.0"), ("beta", "founder-dev.20261210.344")):
            path = self.manifest_path.parent / (channel + ".bin")
            path.write_bytes(application_image(9, FOUNDER_VERSION_PREFIX + version.encode() + b"\x00"))
            applications[channel] = path
        digest = hashlib.sha256(applications["beta"].read_bytes()).hexdigest().upper()
        bundle = self.manifest_path.with_suffix(".zip")
        for path, options in ((self.manifest_path, []), (bundle, ["--bundle"])):
            create_catalog(path, applications, bundle=bool(options))
            destination = path.with_suffix(path.suffix + ".selected.bin")
            for channel, pin, error in (("stable", digest, "differs from the expected"), ("beta", digest, None),
                                        ("beta", digest[:-1], "64-digit")):
                result = subprocess.run([sys.executable, str(ROOT / "tools/select_ota_release.py"), str(path),
                                         *options, "--channel", channel, "--expect-application-sha256", pin,
                                         "--export-application", str(destination)],
                                        capture_output=True, text=True)
                if error:
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(error, result.stderr)
                    self.assertEqual(result.stdout, "")
                else:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(json.loads(result.stdout)["application_sha256"], digest.lower())
                    self.assertEqual(json.loads(result.stdout)["exported_application"], str(destination))
                    self.assertEqual(destination.read_bytes(), applications["beta"].read_bytes())
                    destination.unlink()
                self.assertFalse(destination.exists())

    def test_channel_consent_and_downgrade_matrix_before_export(self):
        stable, beta = "v1.10.0", "founder-dev.20261216.452"
        folder = self.manifest_path.parent
        images = {}
        for channel, version in (("stable", stable), ("beta", beta)):
            images[channel] = folder / (channel + ".bin")
            images[channel].write_bytes(application_image(9, FOUNDER_VERSION_PREFIX + version.encode() + b"\0"))

        for bundle in (False, True):
            source = folder / ("matrix.zip" if bundle else "matrix.json")
            create_catalog(source, images, bundle=bundle)
            for installed, channel, consent, expected in (
                ("v1.9.99999", None, False, "upgrade"),
                (stable, "stable", False, "current"),
                ("v1.010.0", "stable", False, None),
                (stable, "beta", False, None),
                (stable, "beta", True, "channel_switch"),
                (beta, None, False, None),
                (beta, None, True, "channel_switch"),
                ("founder-dev.20261215.9999999999", "beta", False, "upgrade"),
                (beta, "beta", False, "current"),
                ("founder-dev.20261216.0452", "beta", True, None),
                ("founder-dev.20261216.453", "beta", True, None),
                ("v2.0.0", "stable", True, None),
            ):
                with self.subTest(bundle=bundle, installed=installed, channel=channel, consent=consent):
                    target = folder / f"chosen-{bundle}-{installed}-{channel}-{consent}.bin"
                    args = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(source),
                            "--installed-version", installed, "--export-application", str(target)]
                    if bundle:
                        args.append("--bundle")
                    if channel:
                        args.extend(["--channel", channel])
                    if consent:
                        args.append("--allow-channel-switch")
                    result = subprocess.run(args, text=True, capture_output=True)
                    if expected is None:
                        self.assertEqual((result.returncode, result.stdout, target.exists()), (2, "", False))
                    else:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertEqual(json.loads(result.stdout)["transition"], expected)
                        self.assertEqual(target.read_bytes(), images[channel or "stable"].read_bytes())
                        target.unlink()

    def test_cross_channel_and_older_selection_policy(self):
        self.assertEqual(self.verify(installed="v1.1.9")["transition"], "upgrade")
        self.assertEqual(self.verify(installed="v1.2.0")["transition"], "current")
        for installed in ("v1.2.1", "v1.10.0"):
            with self.assertRaisesRegex(ValueError, "older"):
                self.verify(installed=installed)
        with self.assertRaisesRegex(ValueError, "allow-channel-switch"):
            self.verify("beta", installed="v1.2.0")
        self.assertEqual(self.verify("beta", installed="v1.2.0", allow_switch=True)["transition"], "channel_switch")
        with self.assertRaisesRegex(ValueError, "older"):
            self.verify("beta", installed="founder-dev.20261205.231")

    def test_checks_embedded_version_against_catalog_when_available(self):
        self.assertNotIn("firmware_version", self.verify())
        with self.assertRaisesRegex(ValueError, "version is missing"):
            self.verify(require_embedded_version=True)
        artifact = self.manifest_path.parent / "stable.bin"
        data = application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00")
        artifact.write_bytes(data)
        entry = self.manifest["channels"]["stable"]
        entry["sha256"] = hashlib.sha256(data).hexdigest()
        self.assertEqual(self.verify(require_embedded_version=True)["firmware_version"], "v1.2.0")
        entry["version"] = "v1.2.1"
        with self.assertRaisesRegex(ValueError, "version in the release image does not match"):
            self.verify()

    def test_builds_and_reopens_catalog_from_images_of_both_channels(self):
        folder = self.manifest_path.parent
        stable, beta = folder / "stable.bin", folder / "beta.bin"
        stable.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        beta.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:founder-dev.20261205.239\x00"))
        images = {"stable": stable, "beta": beta}
        create_catalog(self.manifest_path, images)
        self.assertEqual(verify_release_manifest(self.manifest_path)["version"], "v1.2.0")
        self.assertEqual(verify_release_manifest(self.manifest_path, "beta")["version"], "founder-dev.20261205.239")
        existing = self.manifest_path.read_bytes()
        with self.assertRaises(FileExistsError):
            create_catalog(self.manifest_path, images)
        self.assertEqual(self.manifest_path.read_bytes(), existing)

    def test_interrupted_catalog_writer_leaves_final_name_available(self):
        folder = self.manifest_path.parent
        image = folder / "app.bin"
        image.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        bundle = folder / "interrupted.zip"
        child = """
import os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
import create_ota_catalog as catalog
original = catalog.ZipFile.writestr
def stop_after_first_member(archive, *args, **kwargs):
    original(archive, *args, **kwargs)
    archive.fp.flush()
    os._exit(17)
catalog.ZipFile.writestr = stop_after_first_member
catalog.create_catalog(Path(sys.argv[2]), {"stable": Path(sys.argv[3])}, bundle=True)
"""
        result = subprocess.run([sys.executable, "-c", child, str(ROOT / "tools"), str(bundle), str(image)])
        self.assertEqual(result.returncode, 17)
        self.assertFalse(bundle.exists())
        create_catalog(bundle, {"stable": image}, bundle=True)
        self.assertEqual(verify_release_bundle(bundle)["version"], "v1.2.0")

    def test_competing_catalog_writer_preserves_the_first_publication(self):
        folder = self.manifest_path.parent
        image = folder / "app.bin"
        image.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        bundle = folder / "release.zip"
        original = ZipFile.writestr
        def competing_write(archive, name, data):
            if name == "stable.bin":
                self.assertFalse(bundle.exists())
                bundle.write_bytes(b"first publication")
            original(archive, name, data)
        with patch.object(ZipFile, "writestr", competing_write), self.assertRaises(FileExistsError):
            create_catalog(bundle, {"stable": image}, bundle=True)
        self.assertEqual(bundle.read_bytes(), b"first publication")
        self.assertFalse(list(folder.glob(".grova-catalog-*")))

    def test_distribution_cli_round_trip_for_each_workflow_channel(self):
        folder = self.manifest_path.parent
        image = folder / "firmware.bin"
        for channel, other, version in (("stable", "beta", "v1.2.0"), ("beta", "stable", "founder-dev.20261209.335")):
            with self.subTest(channel=channel):
                image.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:" + version.encode() + b"\x00"))
                bundle = folder / f"{channel}.zip"
                subprocess.run([sys.executable, str(ROOT / "tools/create_ota_catalog.py"), str(bundle), "--bundle",
                                "--" + channel, str(image)], capture_output=True, check=True)
                select = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(bundle), "--bundle", "--channel"]
                verified = subprocess.run([*select, channel], capture_output=True, text=True, check=True)
                self.assertEqual(json.loads(verified.stdout)["application_sha256"], hashlib.sha256(image.read_bytes()).hexdigest())
                self.assertNotEqual(subprocess.run([*select, other], capture_output=True).returncode, 0)

    def test_channel_bundle_round_trip_from_separate_builds(self):
        folder = self.manifest_path.parent
        bundle = folder / "channels.zip"
        images = {}
        for name, version in (("stable", "v1.2.3"), ("beta", "founder-dev.20261209.327")):
            build = folder / ("build-" + name)
            build.mkdir()
            image = build / "firmware.bin"
            image.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:" + version.encode() + b"\x00"))
            images[name] = image
        with self.assertRaisesRegex(ValueError, "stable channel"):
            create_catalog(bundle, {"stable": images["beta"]}, bundle=True)
        self.assertFalse(bundle.exists())
        create_catalog(bundle, images, bundle=True)
        with self.assertRaises(FileExistsError):
            create_catalog(bundle, images, bundle=True)
        with ZipFile(bundle) as archive:
            self.assertCountEqual(archive.namelist(), ["releases.json", "stable.bin", "beta.bin"])
            unpacked = folder / "unpacked"
            archive.extractall(unpacked)
        for name, image in images.items():
            report = verify_release_manifest(unpacked / "releases.json", name, require_embedded_version=True)
            self.assertEqual(report["application_sha256"], hashlib.sha256(image.read_bytes()).hexdigest())
            self.assertEqual(verify_release_bundle(bundle, name), report)
        with self.assertRaisesRegex(ValueError, "older"):
            verify_release_bundle(bundle, installed="v1.2.4")
        with self.assertRaisesRegex(ValueError, "channel-switch"):
            verify_release_bundle(bundle, "beta", installed="v1.2.3")
        self.assertEqual(verify_release_bundle(bundle, "beta", "v1.2.3", True)["transition"], "channel_switch")
        with self.assertRaisesRegex(ValueError, "trusted publisher key"):
            verify_release_bundle(bundle, publisher_key=folder / "unused.pub")

    def test_catalog_writer_rejects_unknown_versions_and_artifacts_outside_catalog_directory(self):
        folder = self.manifest_path.parent
        stable = folder / "stable.bin"
        with self.assertRaisesRegex(ValueError, "no embedded Founder"):
            create_catalog(self.manifest_path, {"stable": stable})
        stable.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:founder-dev.20261205.239\x00"))
        with self.assertRaisesRegex(ValueError, "does not belong to the stable channel"):
            create_catalog(self.manifest_path, {"stable": stable})
        with self.assertRaisesRegex(ValueError, "alongside the output"):
            create_catalog(self.manifest_path, {"beta": folder / "other" / "beta.bin"})
        self.assertFalse(self.manifest_path.exists())

    def test_bundle_rejects_missing_extra_oversized_and_mismatched_members(self):
        import warnings
        folder = self.manifest_path.parent
        path = folder / "repacked.zip"
        data = application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00")
        stable = folder / "stable.bin"
        stable.write_bytes(data)
        create_catalog(self.manifest_path, {"stable": stable})
        manifest = ("releases.json", self.manifest_path.read_bytes())
        binary = ("stable.bin", data)
        for members, reason in [
            ([binary], "Catalog missing"), ([manifest], "channels"),
            ([manifest, binary, ("beta.bin", data)], "channels"),
            ([manifest, binary, ("nested/file", b"x")], "member"),
            ([manifest, manifest, binary], "duplicate"),
            ([("releases.json", b"x" * 16385), binary], "member"),
            ([manifest, ("stable.bin", application_image(9))], "SHA-256")]:
            with self.subTest(reason=reason), warnings.catch_warnings():
                warnings.filterwarnings("ignore", message="Duplicate name", category=UserWarning)
                with ZipFile(path, "w") as archive:
                    for name, payload in members:
                        archive.writestr(name, payload)
                with self.assertRaisesRegex(ValueError, reason):
                    verify_release_bundle(path)

    def test_rejects_invalid_or_repeated_embedded_versions(self):
        prefix = b"\x1eGROVA-FOUNDER-S3:"
        for identity in (prefix + b"v1.2.0/extra\x00", prefix + b"x" * 32,
                         prefix + b"v1.2.0\x00" + prefix + b"v1.2.0\x00"):
            with self.subTest(identity=identity):
                with self.assertRaisesRegex(ValueError, "Invalid or duplicate"):
                    verify_ota_image_data(application_image(9, identity), "founder.bin")

    @unittest.skipUnless(shutil.which("ssh-keygen"), "OpenSSH is needed for the optional catalog signature")
    def test_verifies_catalog_signature_with_only_the_pinned_publisher_key(self):
        directory = self.manifest_path.parent
        publisher, other = directory / "publisher", directory / "other"
        for key in (publisher, other):
            subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(key)],
                           check=True, capture_output=True, timeout=10)
        self.verify()
        payload = self.manifest_path.read_bytes()
        signature = directory / "release.sig"
        signature.write_bytes(subprocess.run(
            ["ssh-keygen", "-Y", "sign", "-f", str(publisher), "-n", OTA_SIGNATURE_NAMESPACE],
            input=payload, check=True, capture_output=True, timeout=10,
        ).stdout)
        options = {"signature": signature, "publisher_key": publisher.with_suffix(".pub")}
        self.assertTrue(self.verify(**options)["catalog_signature_verified"])
        with self.assertRaisesRegex(ValueError, "does not match"):
            self.verify(signature=signature, publisher_key=other.with_suffix(".pub"))
        self.manifest["channels"]["beta"]["version"] = "founder-dev.20261205.231"
        with (patch("select_ota_release.read_ota_image") as read_image,
              self.assertRaisesRegex(ValueError, "does not match")):
            self.verify(**options)
        read_image.assert_not_called()
        with self.assertRaisesRegex(ValueError, "Supply both"):
            self.verify(signature=signature)

    @unittest.skipUnless(shutil.which("ssh-keygen"), "OpenSSH needed to test a signed release bundle")
    def test_bundle_carries_the_verified_signature_and_matching_bytes(self):
        folder = self.manifest_path.parent
        publisher = folder / "publisher"
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(publisher)], check=True)
        key = publisher.with_suffix(".pub")
        stable = folder / "stable.bin"
        stable.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.0\x00"))
        images = {"stable": stable}
        create_catalog(self.manifest_path, images)
        signature = folder / "releases.json.sig"
        signed = subprocess.check_output(["ssh-keygen", "-Y", "sign", "-f", str(publisher),
                                          "-n", OTA_SIGNATURE_NAMESPACE], input=self.manifest_path.read_bytes())
        signature.write_bytes(signed)
        output = folder / "signed.zip"
        create_catalog(output, images, bundle=True, signature=signature, publisher_key=key)
        unpacked = folder / "unpacked"
        with ZipFile(output) as archive:
            self.assertCountEqual(archive.namelist(), ["releases.json", "releases.json.sig", "stable.bin"])
            archive.extractall(unpacked)
        self.assertEqual((unpacked / "releases.json.sig").read_bytes(), signed)
        report = verify_release_manifest(unpacked / "releases.json", signature=unpacked / "releases.json.sig",
                                         publisher_key=key, require_embedded_version=True)
        self.assertTrue(report["catalog_signature_verified"])
        self.assertEqual(verify_release_bundle(output, publisher_key=key), report)
        target = folder / "verified.bin"
        command = [sys.executable, str(ROOT / "tools/select_ota_release.py"), str(output), "--bundle",
                   "--export-application", str(target)]
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
        self.assertFalse(target.exists())
        exported = subprocess.run([*command, "--publisher-key", str(key)], check=True, capture_output=True)
        self.assertTrue(json.loads(exported.stdout)["catalog_signature_verified"])
        self.assertEqual(target.read_bytes(), stable.read_bytes())
        with self.assertRaisesRegex(ValueError, "trusted publisher key"):
            verify_release_bundle(output)
        stable.write_bytes(application_image(9, b"\x1eGROVA-FOUNDER-S3:v1.2.1\x00"))
        with self.assertRaisesRegex(ValueError, "does not match"):
            create_catalog(folder / "changed.zip", images, bundle=True, signature=signature, publisher_key=key)
        self.assertFalse((folder / "changed.zip").exists())

    def test_rejects_wrong_target_version_artifact_and_digest(self):
        target = self.manifest["target"]
        self.manifest["target"] = {**target, "chip": "esp32"}
        with self.assertRaisesRegex(ValueError, "target"):
            self.verify()
        self.manifest["target"] = target
        stable = self.manifest["channels"]["stable"]
        for update, error in (
            ({"version": "founder-dev.20261205.230"}, "stable channel"),
            ({"file": "../stable.bin"}, "filename"),
            ({"sha256": "0" * 64}, "does not match"),
        ):
            with self.subTest(update=update):
                self.manifest["channels"]["stable"] = {**stable, **update}
                with self.assertRaisesRegex(ValueError, error):
                    self.verify()
        self.manifest["channels"]["stable"] = stable
        (self.manifest_path.parent / "stable.bin").unlink()
        with self.assertRaises(FileNotFoundError):
            self.verify()
        (self.manifest_path.parent / "stable.bin").mkdir()
        with self.assertRaisesRegex(ValueError, "regular OTA image file"):
            self.verify()


if __name__ == "__main__":
    unittest.main()
