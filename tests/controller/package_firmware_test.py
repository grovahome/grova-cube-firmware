"""Exercise first-flash package verification without building or connecting."""

import hashlib
import json
from pathlib import Path
import subprocess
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
        if name == "firmware.bin":
            data = application_image(9)
        if name == FACTORY_IMAGE:
            data = b"\xff" * int(PARTS["firmware.bin"], 16) + (self.package / "firmware.bin").read_bytes()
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


if __name__ == "__main__":
    unittest.main()
