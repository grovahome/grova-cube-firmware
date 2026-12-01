"""Exercise first-flash package verification without building or connecting."""

import hashlib
import json
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
PARTS = {
    "bootloader.bin": "0x0",
    "partitions.bin": "0x8000",
    "boot_app0.bin": "0xe000",
    "firmware.bin": "0x10000",
}
FACTORY_IMAGE = "grova-core-s3-first-flash.bin"
FLASH_BYTES = 16 * 1024 * 1024


def application_image(chip_id):
    header = bytearray(24)
    header[0] = 0xe9
    header[12:14] = chip_id.to_bytes(2, "little")
    return bytes(header)


def bootloader_image(flash_settings, payload=b"boot", with_digest=True):
    header = bytearray(application_image(9))
    header[1] = 1
    header[2:4] = flash_settings
    header[23] = int(with_digest)
    image = bytes(header) + struct.pack("<II", 0x40378000, len(payload)) + payload
    checksum = 0xef
    for byte in payload:
        checksum ^= byte
    image = image.ljust(len(image) | 15, b"\x00") + bytes([checksum])
    return image + hashlib.sha256(image).digest() if with_digest else image


def data_partition(offset, size):
    return struct.pack("<HBBII16sI", 0x50aa, 1, 2, offset, size, b"data", 0)


def partition_table(offset=0x10000, size=0x640000, subtype=0x10, valid_checksum=True, before=(), after=()):
    entry = struct.pack("<HBBII16sI", 0x50aa, 0, subtype, offset, size, b"app0", 0)
    entries = b"".join((*before, entry, *after))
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
        if name == FACTORY_IMAGE:
            data = b""
            for component, component_offset in sorted(PARTS.items(), key=lambda part: int(part[1], 16)):
                data = data.ljust(int(component_offset, 16), b"\xff")
                data += (self.package / component).read_bytes()
        (self.package / name).write_bytes(data)
        return {"file": name, "offset": offset, "sha256": hashlib.sha256(data).hexdigest()}

    def verify(self):
        (self.package / "manifest.json").write_text(json.dumps(self.manifest), encoding="utf-8")
        return subprocess.run(
            [sys.executable, str(ROOT / "tools/package_firmware.py"), "--verify", str(self.package)],
            cwd=self.package, capture_output=True, text=True,
        )

    def test_verifies_package_independently_of_component_order(self):
        self.manifest["components"].reverse()
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Verified", result.stdout)

    def test_rejects_wrong_target(self):
        self.manifest["environment"] = "grova_core_v1"
        result = self.verify()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("environment", result.stderr)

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
            factory.write(merged)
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
        with path.open("r+b") as image:
            image.truncate(FLASH_BYTES)
        self.manifest["factory_image"]["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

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
        size = (self.package / "firmware.bin").stat().st_size
        self.replace_partition_table(partition_table(size=size))
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_incompatible_application_partition(self):
        size = (self.package / "firmware.bin").stat().st_size
        for table, error in (
            (partition_table(size=size - 1), "does not fit"),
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

    def test_accepts_partitions_adjacent_to_ota0(self):
        self.replace_partition_table(partition_table(
            before=(data_partition(0xe000, 0x2000),),
            after=(data_partition(0x650000, 0x1000),)))
        result = self.verify()
        self.assertEqual(result.returncode, 0, result.stderr)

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
            data_partition(0x651000, 0x1000),
            data_partition(0x650000, 0x1000),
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


if __name__ == "__main__":
    unittest.main()
