"""Rehearse a Founder publisher change with disposable keys and synthetic captures."""

import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS, ota_image
from check_signed_ota import sign
import check_publisher_rotation as rotation
from create_ota_catalog import create_catalog
from firmware_image import FOUNDER_VERSION_PREFIX, PLAN_LEDGER_TAG, PUBLISHER_TAG, verify_ota_image_data
from manifest_signature import OTA_SIGNATURE_NAMESPACE, publisher_bytes
from signed_ota import prepare_transfer


def make_key(folder, name):
    key = folder / name
    subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", key],
                   check=True, capture_output=True, timeout=10)
    return key


def public(key):
    return key.with_suffix(".pub")


def application(key, version):
    pin = publisher_bytes(public(key))
    identity = FOUNDER_VERSION_PREFIX + version.encode("ascii") + b"\0" + PLAN_LEDGER_TAG
    identity += PUBLISHER_TAG + pin.hex().encode("ascii") + b"\0"
    return ota_image(elf=hashlib.sha256(identity).digest(), identity=identity)


def snapshot(data, boot):
    image = verify_ota_image_data(data, "test.bin")
    return dict(STATUS, chip_revision=103, boot_session_id=boot, healthy=True, settings_ok=True,
                outputs_ready=True, active_faults=[], warning="OK", schedule_resume_pending=False,
                schedule_run_enabled=False, pause_save_failed=False,
                outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]],
                firmware_ota=dict(running_slot="ota_0", state="not_recorded"),
                firmware_version=image["firmware_version"], firmware_elf_sha256=image["firmware_elf_sha256"],
                firmware_image_sha256=data[-32:].hex(), ota_publisher_ed25519=image["ota_publisher_ed25519"])


class PublisherRotationTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.old = make_key(self.root, "old")
        self.new = make_key(self.root, "replacement")
        self.prior = self.root / "prior.bin"
        self.prior.write_bytes(application(self.old, "founder-dev.20261218.538"))
        self.before = snapshot(self.prior.read_bytes(), "ab"*8)
        self.app, self.catalog = self.root / "beta.bin", self.root / "releases.json"
        self.catalog_sig, self.app_sig = self.root / "catalog.sig", self.root / "image.sig"
        self.app.write_bytes(application(self.new, "founder-dev.20261224.565"))
        self.after = snapshot(self.app.read_bytes(), "cd"*8)
        create_catalog(self.catalog, {"beta": self.app})
        self.catalog_sig.write_bytes(sign(self.catalog.read_bytes(), self.new, OTA_SIGNATURE_NAMESPACE))
        self.app_sig.write_bytes(sign(self.app.read_bytes(), self.new))
        self.options = dict(board_id=BOARD, retired_key=[public(self.old)], publisher_key=public(self.new),
                            prior_application=self.prior, catalog=self.catalog, catalog_signature=self.catalog_sig,
                            image_signature=self.app_sig)

    def verify(self, **changes):
        return rotation.check_rotation(self.before, self.after, **{**self.options, **changes})

    def test_change_matches_the_signed_transfer_and_retains_pause(self):
        report = self.verify()
        transfer = prepare_transfer(self.app, self.app_sig, public(self.new), self.root / "transfer.bin")
        self.assertEqual(report["transfer_sha256"], transfer["transfer_sha256"])
        self.assertTrue(report["catalog_signature_verified"] and report["image_signature_verified"])
        self.assertEqual(report["before"]["ota_publisher_ed25519"], self.before["ota_publisher_ed25519"])
        self.assertEqual(report["after"]["ota_publisher_ed25519"], self.after["ota_publisher_ed25519"])
        self.assertNotIn(STATUS["ip"], json.dumps(report))

    def test_retired_list_includes_previous_and_excludes_replacement(self):
        older = make_key(self.root, "older")
        with self.assertRaisesRegex(ValueError, "missing from"):
            self.verify(retired_key=[public(older)])
        with self.assertRaisesRegex(ValueError, "is retired"):
            self.verify(retired_key=[public(self.old), public(self.new)])
        self.assertEqual(self.verify(retired_key=[public(self.old), public(older)])["retired_key_count"], 2)

    def test_retired_signatures_are_refused_even_over_the_right_bytes(self):
        for target, payload, options in ((self.catalog_sig, self.catalog, {"namespace": OTA_SIGNATURE_NAMESPACE}),
                                         (self.app_sig, self.app, {})):
            with self.subTest(target=target.name):
                valid = target.read_bytes()
                target.write_bytes(sign(payload.read_bytes(), self.old, **options))
                with self.assertRaises(ValueError):
                    self.verify()
                target.write_bytes(valid)

    def test_catalog_and_image_each_need_their_own_signature(self):
        for fields in ({"catalog_signature": self.app_sig}, {"image_signature": self.catalog_sig}):
            with self.subTest(fields=fields), self.assertRaises(ValueError):
                self.verify(**fields)
        self.app_sig.write_bytes(sign(self.app.read_bytes(), self.new, digest="sha512"))
        with self.assertRaisesRegex(ValueError, "sha256"):
            self.verify()
        self.catalog.write_bytes(self.catalog.read_bytes() + b" ")
        with self.assertRaisesRegex(ValueError, "signature"):
            self.verify()

    def test_signed_metadata_still_requires_matching_identity_and_pin(self):
        different = make_key(self.root, "other")
        options = dict(publisher_key=public(different))
        self.catalog_sig.write_bytes(sign(self.catalog.read_bytes(), different, OTA_SIGNATURE_NAMESPACE))
        self.app_sig.write_bytes(sign(self.app.read_bytes(), different))
        with self.assertRaisesRegex(ValueError, "receiver differs"):
            self.verify(**options)
        self.app.write_bytes(application(different, self.after["firmware_version"]))
        self.after = snapshot(self.app.read_bytes(), self.after["boot_session_id"])
        self.app_sig.write_bytes(sign(self.app.read_bytes(), different))
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.verify(**options)

    def test_refuse_downgrade(self):
        self.prior.write_bytes(application(self.old, "founder-dev.20261225.566"))
        self.before = snapshot(self.prior.read_bytes(), self.before["boot_session_id"])
        with self.assertRaisesRegex(ValueError, "older"):
            self.verify()

    def test_new_pin_can_be_observed_on_a_separately_rebuilt_same_version(self):
        # This check concerns recovery captures. It never schedules a same-version OTA.
        self.prior.write_bytes(application(self.old, self.after["firmware_version"]))
        self.before = snapshot(self.prior.read_bytes(), self.before["boot_session_id"])
        self.after["firmware_ota"] = dict(running_slot="ota_1", state="valid", acceptance="accepted")
        result = self.verify()
        self.assertNotEqual(result["before"]["application_sha256"], result["after"]["application_sha256"])
        self.assertEqual(result["before"]["firmware_version"], result["after"]["firmware_version"])

    def test_incomplete_or_rollback_boot_is_not_a_completed_change(self):
        for name, value in (("firmware_ota", {"running_slot": "ota_1", "state": "not_recorded",
                                               "acceptance": "accepted"}),
                            ("ota_rollback", "returned"), ("ota_rollback", "request_failed")):
            with self.subTest(field=name), patch.dict(self.after, {name: value}), self.assertRaises(ValueError):
                self.verify()
        for name in ("schedule_run_enabled", "ota_publisher_ed25519", "firmware_image_sha256",
                     "boot_session_id", "chip_revision", "firmware_ota"):
            with self.subTest(missing=name), patch.dict(self.after), self.assertRaises(ValueError):
                del self.after[name]
                self.verify()

    def test_both_statuses_must_be_consistent(self):
        for sample in (self.before, self.after):
            for name, value in (("cube_id", "grova-core-112233445566"), ("chip_revision", 104),
                                ("equipment_revision", 1), ("rest_mode", {"enabled": False}),
                                ("schedule_run_enabled", True), ("pause_save_failed", True),
                                ("outputs_ready", False), ("healthy", False), ("fan1", {"current_pct": 1}),
                                ("firmware_ota", {"running_slot": "ota_0", "state": "pending_verify"}),
                                ("firmware_elf_sha256", "cd"*32), ("firmware_image_sha256", "ab"*32),
                                ("ota_publisher_ed25519", "de"*32), ("firmware_version", "v1.0.0")):
                with self.subTest(field=name), patch.dict(sample, {name: value}), self.assertRaises(ValueError):
                    self.verify()
            with patch.dict(sample["outputs"][0], voltage_setpoint=1), self.assertRaises(ValueError):
                self.verify()
        self.after["boot_session_id"] = self.before["boot_session_id"]
        with self.assertRaisesRegex(ValueError, "preflight boot"):
            self.verify()

    def test_cli_with_duplicate_json_key_and_valid_reprovisioning(self):
        files = [self.root / name for name in ("before.json", "after.json")]
        for path, data in zip(files, (self.before, self.after)):
            path.write_text(json.dumps(data))
        command = [sys.executable, rotation.__file__, *files]
        for name, value in self.options.items():
            command.extend(["--" + name.replace("_", "-"), value[0] if name == "retired_key" else value])
        result = subprocess.run(command, capture_output=True, text=True, check=True)
        self.assertEqual(json.loads(result.stdout), self.verify())
        files[1].write_text('{"chip_revision":103,"chip_revision":104}')
        rejected = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual((rejected.returncode, rejected.stdout), (2, ""))
        self.assertNotIn("Traceback", rejected.stderr)


if __name__ == "__main__":
    unittest.main()
