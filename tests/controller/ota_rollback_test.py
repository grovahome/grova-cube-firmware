"""Offline rollback marker checks with synthetic Founder .567 and .568 captures."""

import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from check_ota_test import BOARD, STATUS, ota_image
from check_ota import check_status, runtime_diagnostics
from check_ota_rollback import check_rollback
from configuration_backup import dashboard_layout_digest, equipment_digest, virtual_sensor_digest, write_backup
from firmware_image import FOUNDER_VERSION_PREFIX, PLAN_LEDGER_TAG, PUBLISHER_TAG, verify_ota_image_data


OLD = "founder-dev.20261224.567"
NEW = "founder-dev.20261224.568"


def application(version, pin=None):
    identity = FOUNDER_VERSION_PREFIX + version.encode() + b"\0" + PLAN_LEDGER_TAG
    if pin:
        identity += PUBLISHER_TAG + pin.encode() + b"\0"
    return ota_image(elf=hashlib.sha256(identity).digest(), identity=identity)


def save(path, record):
    path.write_text(json.dumps(record), encoding="utf-8")
    return path


class RollbackTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.old = self.root / "previous.bin"
        self.new = self.root / "candidate.bin"
        self.archive = self.root / "backup.zip"
        self.capture = self.root / "before.json"
        self.observation = self.root / "status.json"
        self.receipt = self.root / "recovered.json"
        self.setup_pair()

    def setup_pair(self, slot="ota_0", pin=None):
        previous, candidate = application(OLD, pin), application(NEW, pin)
        self.old.write_bytes(previous)
        self.new.write_bytes(candidate)
        prior = dict(STATUS, chip_revision=103, firmware_version=OLD, equipment_revision=13,
                     firmware_elf_sha256=verify_ota_image_data(previous, self.old.name)["firmware_elf_sha256"],
                     firmware_image_sha256=previous[-32:].hex(),
                     firmware_ota=dict(running_slot=slot, state="valid"), boot_session_id="01" * 8,
                     outputs=[dict(item, voltage_setpoint=0) for item in STATUS["outputs"]],
                     schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False,
                     rapid_restart_pause=False, schedule_resume_error=False, virtual_sensors=dict(settings_ok=True, revision=4),
                     healthy=True, settings_ok=True, outputs_ready=True, warning="OK", active_faults=[])
        if pin:
            prior["ota_publisher_ed25519"] = pin
        equipment = dict(format="grova-core-equipment", version=1, hardware_profile=prior["hardware_profile"],
                         firmware_version=OLD, configuration=dict(revision=13, equipment=[], fan_ports=[]))
        virtual = dict(format="grova-virtual-climate", version=1, controller=BOARD.removeprefix("grova-core-"),
                       next_id=1, items=[])
        layout = dict(version=1, revision=0, layout=None)
        self.pre = check_status(prior, BOARD, 13, prior["firmware_elf_sha256"], require_valid_slot=True,
                                require_healthy=True, require_virtual_settings=True, require_running_image=True,
                                require_zero_analog_setpoints=True)
        self.pre.update(equipment_sha256=equipment_digest(equipment, 13, OLD), dashboard_layout_revision=0,
                        dashboard_layout_sha256=dashboard_layout_digest(layout), virtual_sensors_sha256=virtual_sensor_digest(virtual, BOARD),
                        application_sha256=hashlib.sha256(previous).hexdigest(), checked_chip_revision=103)
        write_backup(self.archive, self.pre, equipment, virtual, layout)
        save(self.capture, self.pre)
        self.back = dict(prior, boot_session_id="03" * 8, ota_rollback="returned", reset_reason="SOFTWARE",
                         task_count=7, free_heap=20000, minimum_free_heap=19000, minimum_free_loop_stack=1600)
        self.post = dict(self.pre, boot_session_id=self.back["boot_session_id"],
                         runtime_diagnostics=runtime_diagnostics(self.back, "SOFTWARE"))
        save(self.receipt, self.post)
        other = "ota_1" if slot == "ota_0" else "ota_0"
        self.failed = dict(self.back, boot_session_id="02" * 8, firmware_version=NEW, ota_rollback="request_failed",
                           firmware_elf_sha256=verify_ota_image_data(candidate, self.new.name)["firmware_elf_sha256"],
                           firmware_image_sha256=candidate[-32:].hex(),
                           firmware_ota=dict(running_slot=other, state="pending_verify", acceptance="safety_failed"),
                           ota_ready=False, healthy=False, active_faults=["OTA_BOOT"], warning="OTA_BOOT")

    def grade(self, observed, marker="returned", **changes):
        options = dict(board_id=BOARD, previous_application=self.old, candidate=self.new, expect=marker,
                       return_receipt=self.receipt if marker == "returned" else None)
        save(self.observation, observed)
        return check_rollback(self.archive, self.capture, self.observation, **{**options, **changes})

    def test_return_in_both_directions_keeps_candidate_unconfirmed(self):
        for slot in ("ota_0", "ota_1"):
            self.setup_pair(slot)
            report = self.grade(self.back)
            self.assertEqual(report["preflight_slot"], slot)
            self.assertEqual(report["candidate_identity"], "local_file_only")
            self.assertEqual(report["physical_acceptance"], "OPEN")
            self.assertEqual(report["equipment_revision"], 13)
            self.assertEqual(report["running_application"], "previous")
            self.assertEqual(report["backup_scopes"]["matched"],
                             ["equipment", "virtual_sensors", "dashboard_layout"])
            self.assertEqual(report["previous"]["firmware_image_sha256"], self.back["firmware_image_sha256"])
            self.assertEqual(self.grade(self.failed, "request_failed")["candidate_identity"], "running_digest_matched")

    def test_failed_request_and_no_eligible_fallback_are_distinct(self):
        report = self.grade(self.failed, "request_failed")
        self.assertEqual(report["candidate"]["firmware_version"], NEW)
        self.assertIsNone(report["backup_scopes"])
        self.assertEqual(report["running_application"], "candidate")
        self.assertEqual(report["physical_acceptance"], "OPEN")
        with self.assertRaises(ValueError):
            self.grade(self.failed, "unavailable")
        unavailable = dict(self.failed, ota_rollback="unavailable", reset_reason="POWER_ON")
        unavailable["firmware_ota"] = dict(self.failed["firmware_ota"], state="valid", acceptance="confirmation_failed")
        report = self.grade(unavailable, "unavailable")
        self.assertEqual(report["reset_reason"], "POWER_ON")
        self.assertEqual(report["candidate_identity"], "running_digest_matched")

    def test_unverified_return_is_never_an_accepted_boot(self):
        unverified = dict(self.failed, ota_rollback="unavailable", firmware_version=OLD,
                          firmware_elf_sha256=self.pre["firmware_elf_sha256"],
                          firmware_image_sha256=self.pre["firmware_image_sha256"],
                          firmware_ota=dict(running_slot="ota_0", state="valid", acceptance="state_unavailable"))
        report = self.grade(unverified, "unavailable")
        self.assertEqual(report["candidate_identity"], "local_file_only")
        self.assertIsNone(report["backup_scopes"])
        with self.assertRaises(ValueError):
            self.grade(dict(unverified, ota_rollback="returned"))

    def test_operator_must_choose_the_observed_outcome(self):
        with self.assertRaises(ValueError):
            self.grade({key: value for key, value in self.back.items() if key != "ota_rollback"})
        for missing in (None, "request_failed", "unavailable", "unknown"):
            with self.assertRaises(ValueError):
                self.grade(dict(self.back, ota_rollback=missing))
        with self.assertRaises(ValueError):
            self.grade(self.back, return_receipt=None)
        with self.assertRaises(ValueError):
            self.grade(self.failed, "request_failed", return_receipt=self.receipt)

    def test_board_identity_boot_slot_and_running_content_are_required(self):
        for record in (self.back, self.failed):
            for change in (dict(cube_id="grova-core-000000000000"), dict(hardware_profile="invalid"),
                           dict(boot_session_id=self.pre["boot_session_id"]), dict(firmware_build_env="other"),
                           dict(chip_revision=104), dict(equipment_revision=True), dict(equipment_revision=12),
                           dict(firmware_image_sha256="b" * 64), dict(firmware_version="v1.0.0"),
                           dict(firmware_elf_sha256="c" * 64), dict(reset_reason="BROWNOUT"),
                           dict(firmware_ota=dict(record["firmware_ota"], running_slot="ota_2"))):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    self.grade(dict(record, **change), record["ota_rollback"])
        with self.assertRaises(ValueError):
            self.grade(self.back, board_id="grova-core-000000000000")

    def test_saved_pause_and_all_output_reports_are_mandatory(self):
        for record in (self.back, self.failed):
            for change in (dict(schedule_resume_pending=True), dict(schedule_run_enabled=0), dict(pause_save_failed=True),
                           dict(rest_mode={"enabled": False}), dict(fan2={"current_pct": 1}),
                           dict(outputs=record["outputs"][1:]), dict(ota_last_error="RECEIVE"),
                           dict(outputs=[dict(record["outputs"][0], voltage_setpoint=0.1), *record["outputs"][1:]])):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    self.grade(dict(record, **change), record["ota_rollback"])
            with self.assertRaises(ValueError):
                self.grade({key: value for key, value in record.items() if key != "schedule_run_enabled"},
                           record["ota_rollback"])

    def test_blocked_candidate_cannot_be_healthy_accepted_or_ota_ready(self):
        for change in (dict(healthy=True), dict(ota_ready=True), dict(warning="OK"), dict(active_faults=[]),
                       dict(rapid_restart_pause=True), dict(schedule_resume_error=True),
                       dict(firmware_ota=dict(self.failed["firmware_ota"], acceptance="accepted")),
                       dict(firmware_ota=dict(self.failed["firmware_ota"], state="valid")),
                       dict(firmware_ota=dict(self.failed["firmware_ota"], sdk_only=True))):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.grade(dict(self.failed, **change), "request_failed")

    def test_receipt_must_be_for_this_return_and_saved_configuration(self):
        for change in (dict(boot_session_id="04" * 8), dict(equipment_revision=14),
                       dict(equipment_sha256="a" * 64), dict(application_sha256="b" * 64),
                       dict(ota_last_error="RECEIVE", ota_failure_count=1),
                       dict(schedule_run_enabled=True), dict(virtual_sensors_revision=5),
                       dict(runtime_diagnostics=dict(self.post["runtime_diagnostics"], reset_reason="POWER_ON"))):
            with self.subTest(change=change), self.assertRaises(ValueError):
                save(self.receipt, dict(self.post, **change))
                self.grade(self.back)

    def test_preflight_is_bound_to_zip_image_and_safety_evidence(self):
        for change in (dict(equipment_revision=11), dict(virtual_sensors_sha256="c" * 64),
                       dict(firmware_image_sha256="a" * 64), dict(checked_chip_revision=None),
                       dict(healthy=False), dict(schedule_run_enabled=True), dict(analog_setpoints_v={}),
                       dict(firmware_ota={"running_slot": "ota_0"})):
            with self.subTest(change=change), self.assertRaises(ValueError):
                save(self.capture, dict(self.pre, **change))
                self.grade(self.failed, "request_failed")

    def test_bad_image_same_release_and_downgrade_are_rejected(self):
        for data in (b"not an image", self.old.read_bytes(), application("founder-dev.20261224.566")):
            with self.assertRaises(ValueError):
                self.new.write_bytes(data)
                self.grade(self.back)
        self.new.write_bytes(application("v1.0.1"))
        with self.assertRaises(ValueError):
            self.grade(self.back)
        self.assertEqual(self.grade(self.back, allow_channel_switch=True)["transition"], "channel_switch")
        self.old.write_bytes(self.new.read_bytes())
        with self.assertRaises(ValueError):
            self.grade(self.back, allow_channel_switch=True)

    def test_matching_publisher_is_required_for_retained_handoff(self):
        pin = "41" * 32
        self.setup_pair(pin=pin)
        self.assertEqual(self.grade(self.back)["candidate"]["ota_publisher_ed25519"], pin)
        with self.assertRaises(ValueError):
            self.grade(dict(self.back, ota_publisher_ed25519="22" * 32))
        for changed in (None, "22" * 32):
            with self.assertRaises(ValueError):
                self.new.write_bytes(application(NEW, changed))
                self.grade(self.back)

    def test_cli_is_local_and_emits_no_receipt_for_bad_inputs(self):
        command = [sys.executable, Path(__file__).resolve().parents[2] / "tools/check_ota_rollback.py",
                   self.archive, self.capture, self.observation, "--board-id", BOARD, "--previous-application",
                   self.old, "--candidate", self.new, "--expect", "returned", "--return-receipt", self.receipt]
        save(self.observation, self.back)
        result = subprocess.run(command, capture_output=True, check=True, timeout=10)
        self.assertEqual(json.loads(result.stdout)["candidate_identity"], "local_file_only")
        self.observation.write_text('{"ota_rollback":"returned","ota_rollback":"unavailable"}', encoding="utf-8")
        failed = subprocess.run(command, capture_output=True, timeout=10)
        self.assertEqual((failed.returncode, failed.stdout), (2, b""))


if __name__ == "__main__":
    unittest.main()
