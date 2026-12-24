"""Compare synthetic USB observations with a freshly signed test release."""

import json
from pathlib import Path
import subprocess
import sys
import unittest

import signed_release_test
from check_ota_test import BOARD, STATUS
from publisher_rotation_test import snapshot
from check_signed_boot import check_boot


class SignedBootTest(unittest.TestCase):
    def setUp(self):
        fixture = signed_release_test.SignedReleaseTest()
        fixture.setUp()
        self.addCleanup(fixture.doCleanups)
        fixture.sign_all()
        self.release = fixture
        self.options = dict(board_id=BOARD, request=fixture.request, publisher_key=fixture.key,
                            policy=fixture.policy, expect_manifest_sha256=fixture.approved)
        self.status = snapshot((fixture.request / "firmware.bin").read_bytes(), "ab" * 8)
        self.security = dict(cube_id=BOARD, boot_session_id=self.status["boot_session_id"],
                             secure_boot=False, flash_encryption="disabled", encryption_enabled=False)

    def verify(self, **changes):
        return check_boot(changes.pop("status", self.status), changes.pop("security", self.security),
                          **{**self.options, **changes})

    def test_development_board_remains_distinct_from_protected_device(self):
        report = self.verify()
        self.assertTrue(report["signatures_verified"])
        self.assertFalse(report["secure_boot"] or report["encryption_enabled"] or report["protection_required"])
        self.assertEqual(report["physical_acceptance"], "OPEN")
        self.assertEqual(report["manifest_sha256"], self.release.approved)
        self.assertEqual(report["firmware_image_sha256"], self.status["firmware_image_sha256"])
        self.assertNotIn(STATUS["ip"], json.dumps(report))
        for mode, secure in [("disabled", False), ("development", True), ("release", False)]:
            observed = dict(self.security, secure_boot=secure, flash_encryption=mode, encryption_enabled=mode != "disabled")
            with self.subTest(mode=mode), self.assertRaisesRegex(ValueError, "designated device"):
                self.verify(security=observed, require_protection=True)
        observed = dict(self.security, secure_boot=True, flash_encryption="release", encryption_enabled=True)
        checked = self.verify(security=observed, require_protection=True)
        self.assertTrue(checked["protection_required"])
        self.assertEqual(checked["physical_acceptance"], "OPEN")

    def test_incomplete_ambiguous_or_mixed_usb_records(self):
        for change in (dict(secure_boot=1), dict(extra=True), dict(encryption_enabled=0),
                       dict(flash_encryption="unknown"), dict(flash_encryption="release"),
                       dict(cube_id="grova-core-000000000000"), dict(boot_session_id="ef" * 8)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.verify(security=dict(self.security, **change))
        with self.assertRaises(ValueError):
            self.verify(security={})
        with self.assertRaises(ValueError):
            self.verify(board_id="grova-core-000000000000")

    def test_unhealthy_or_different_running_image(self):
        for change in (dict(ota_publisher_ed25519=self.release.other_pin), dict(healthy=False),
                       dict(firmware_image_sha256="ab" * 32), dict(firmware_elf_sha256="ab" * 32),
                       dict(firmware_ota=dict(running_slot="ota_0", state="pending_verify")),
                       dict(equipment_revision=False), dict(schedule_run_enabled=True)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.verify(status=dict(self.status, **change))

    def test_release_approval_and_publisher_must_still_hold(self):
        with self.assertRaises(ValueError):
            self.verify(expect_manifest_sha256="0" * 64)
        self.release.write_policy(retired=[self.release.pin])
        with self.assertRaises(ValueError):
            self.verify()

    def test_cli_with_usb_files_and_duplicate_field(self):
        status, security = (self.release.root / name for name in ("status.json", "security.json"))
        status.write_text(json.dumps(self.status))
        security.write_text(json.dumps(self.security))
        command = [sys.executable, Path(__file__).resolve().parents[2] / "tools/check_signed_boot.py", status, security]
        for name, value in self.options.items():
            command.extend(["--" + name.replace("_", "-"), str(value)])
        result = subprocess.run(command, capture_output=True, check=True)
        self.assertEqual(json.loads(result.stdout)["physical_acceptance"], "OPEN")
        security.write_text('{"secure_boot":true,' + json.dumps(self.security)[1:])
        result = subprocess.run(command, capture_output=True)
        self.assertEqual((result.returncode, result.stdout), (2, b""))


if __name__ == "__main__":
    unittest.main()
