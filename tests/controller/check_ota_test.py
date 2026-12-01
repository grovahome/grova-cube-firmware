"""Test the Founder OTA status check without contacting a controller."""

import hashlib
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_ota
from firmware_image import verify_ota_image


BOARD = "grova-core-001122AABBCC"
ELF_SHA256 = "a1" * 32
STATUS = {
    "cube_id": BOARD,
    "hardware_profile": "grova_founder_s3",
    "firmware_build_env": "grova_founder_s3",
    "ota_ready": True,
    "rest_mode": {"enabled": True},
    "outputs": [{"percent": 0}] * 5,
    "fan1": {"current_pct": 0},
    "fan2": {"current_pct": 0},
    "equipment_revision": 0,
    "firmware_version": "founder-dev.test",
    "firmware_elf_sha256": ELF_SHA256,
    "ip": "192.0.2.1",
}


def ota_image(chip_id=9, descriptor_magic=0xabcd5432, elf=bytes.fromhex(ELF_SHA256)):
    header = bytearray(24)
    header[0:2] = b"\xe9\x02"
    header[12:14] = chip_id.to_bytes(2, "little")
    header[23] = 1
    descriptor = bytearray(256)
    struct.pack_into("<I", descriptor, 0, descriptor_magic)
    descriptor[144:176] = elf
    data = bytes(header)
    checksum = 0xef
    for address, payload in ((0x3c000020, descriptor), (0x40378000, b"code")):
        data += struct.pack("<II", address, len(payload)) + payload
        for byte in payload:
            checksum ^= byte
    data = data.ljust(len(data) | 15, b"\x00") + bytes([checksum])
    return data + hashlib.sha256(data).digest()


class CheckOtaTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.image = Path(directory.name) / "firmware.bin"

    def run_check(self, status, *options, http_status=200, expect_request=True):
        argv = ["check_ota.py", "http://controller.test:8080", "--board-id", BOARD,
                "--revision", "0", *options]
        with (patch.object(sys, "argv", argv),
              patch.object(sys, "stdout", new_callable=io.StringIO) as stdout,
              patch.object(sys, "stderr", new_callable=io.StringIO) as stderr,
              patch.object(check_ota, "HTTPConnection") as connection):
            response = io.StringIO(json.dumps(status))
            response.status = http_status
            client = connection.return_value
            client.getresponse.return_value = response
            try:
                result = check_ota.main()
            except SystemExit as error:
                result = error.code
            if expect_request:
                connection.assert_called_once_with("controller.test", 8080, timeout=5)
                client.request.assert_called_once_with("GET", "/api/v1/status")
                client.close.assert_called_once_with()
            else:
                connection.assert_not_called()
            return result, stdout.getvalue(), stderr.getvalue()

    def test_accepts_ready_paused_board_and_prints_allowed_fields(self):
        result, stdout, stderr = self.run_check(STATUS)
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout), {
            "cube_id": BOARD, "hardware_profile": "grova_founder_s3",
            "firmware_version": "founder-dev.test", "firmware_elf_sha256": ELF_SHA256,
            "equipment_revision": 0, "ota_ready": True, "paused": True, "all_outputs_off": True,
        })

    def test_checks_build_after_ota_even_when_version_is_unchanged(self):
        result, _, stderr = self.run_check(STATUS, "--expect-elf-sha256", ELF_SHA256.upper())
        self.assertEqual(result, 0, stderr)
        result, stdout, stderr = self.run_check(STATUS, "--expect-elf-sha256", "b2" * 32)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_preflight_accepts_older_status_without_elf_fingerprint(self):
        status = {key: value for key, value in STATUS.items() if key != "firmware_elf_sha256"}
        result, stdout, stderr = self.run_check(status)
        self.assertEqual(result, 0, stderr)
        self.assertIsNone(json.loads(stdout)["firmware_elf_sha256"])
        result, _, stderr = self.run_check(status, "--expect-elf-sha256", ELF_SHA256)
        self.assertEqual(result, 2)
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_rejects_unsafe_or_unknown_status(self):
        for changes, message in (
            ({"cube_id": "other"}, "Board ID"),
            ({"hardware_profile": "grova_core_v1"}, "Founder S3"),
            ({"firmware_build_env": "grova_founder_s3_bringup"}, "Founder S3"),
            ({"ota_ready": 1}, "ready for OTA"),
            ({"rest_mode": {"enabled": False}}, "Pause"),
            ({"outputs": [{"percent": 0}] * 4}, "seven reported zero outputs"),
            ({"fan2": {"current_pct": 25}}, "seven reported zero outputs"),
            ({"equipment_revision": False}, "Equipment revision"),
            ({"equipment_revision": 1}, "Equipment revision"),
            ({"firmware_elf_sha256": "a1"}, "Invalid firmware ELF SHA-256"),
        ):
            with self.subTest(changes=changes):
                result, stdout, stderr = self.run_check({**STATUS, **changes})
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(message, stderr)

    def test_matches_verified_application_image_to_running_build(self):
        data = ota_image()
        self.image.write_bytes(data)
        result, stdout, stderr = self.run_check(STATUS, "--application", str(self.image))
        self.assertEqual(result, 0, stderr)
        self.assertEqual(json.loads(stdout)["application_sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(verify_ota_image(self.image)["application_bytes"], len(data))

        different = {**STATUS, "firmware_elf_sha256": "b2" * 32}
        result, stdout, stderr = self.run_check(different, "--application", str(self.image))
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Firmware ELF SHA-256 does not match", stderr)

    def test_rejects_invalid_application_before_contacting_board(self):
        image = ota_image()
        overrun = bytearray(image)
        struct.pack_into("<I", overrun, 28, 0xffffffff)
        bad_checksum = image[:-33] + bytes([image[-33] ^ 1])
        for data, error in (
            (b"", "Invalid ESP32 image header"),
            (ota_image(chip_id=0), "chip ID"),
            (ota_image(descriptor_magic=0), "application descriptor"),
            (ota_image(elf=bytes(32)), "ELF fingerprint unavailable"),
            (overrun, "segment extends"),
            (bad_checksum + hashlib.sha256(bad_checksum).digest(), "image checksum"),
            (image[:-1] + bytes([image[-1] ^ 1]), "image SHA-256"),
            (image + b"\xff", "footer length"),
        ):
            with self.subTest(error=error):
                self.image.write_bytes(data)
                result, stdout, stderr = self.run_check(
                    STATUS, "--application", str(self.image), expect_request=False)
                self.assertEqual(result, 2)
                self.assertEqual(stdout, "")
                self.assertIn(error, stderr)

    def test_rejects_application_larger_than_ota_partition(self):
        with self.image.open("wb") as image:
            image.truncate(0x640001)
        with self.assertRaisesRegex(ValueError, "OTA slot capacity"):
            verify_ota_image(self.image)

    def test_rejects_http_redirect(self):
        result, stdout, stderr = self.run_check(STATUS, http_status=302)
        self.assertEqual(result, 2)
        self.assertEqual(stdout, "")
        self.assertIn("Status returned HTTP 302", stderr)


if __name__ == "__main__":
    unittest.main()
