"""Check that a bench capture is tied to the selected image and all three configuration scopes."""

import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from verify_soak_update import capture_evidence, verify_update, DIGEST_FIELDS, SCOPE_FIELDS


class SoakUpdateTest(unittest.TestCase):
    def setUp(self):
        self.board = "grova-core-001122334455"
        self.image = {"firmware_version": ".318", "firmware_elf_sha256": "a" * 64, "application_sha256": "b" * 64}
        self.before = {"cube_id": self.board, "boot_session_id": "11" * 8, "firmware_version": ".317",
                       "firmware_elf_sha256": "c" * 64, **dict.fromkeys(SCOPE_FIELDS, 0),
                       **dict.fromkeys(DIGEST_FIELDS, "d" * 64)}
        self.after = {**self.before, **self.image, "boot_session_id": "22" * 8, "hardware_profile": "grova_founder_s3",
                      "firmware_ota": {"running_slot": "ota_1", "state": "valid", "acceptance": "accepted"},
                      "ota_ready": True, "paused": True, "all_outputs_off": True, "healthy": True, "settings_ok": True,
                      "analog_setpoints_v": {"0_10V_OUT_1": 0.0, "0_10V_OUT_2": 0}}

    def check(self, post):
        return verify_update(self.before, post, self.image, self.board, "ota_1")

    def test_health_requires_consistent_storage(self):
        result = self.check(self.after)
        for key in ("equipment", "clock", "fan", "wifi"):
            for value in (False, 1, None, "true"):
                bad = dict(self.after, settings_checks={key: value})
                with self.subTest(key=key, value=value):
                    with self.assertRaisesRegex(ValueError, "settings_checks." + key):
                        self.check(bad)
                    with self.assertRaisesRegex(ValueError, "settings_checks." + key):
                        capture_evidence(bad, result)

    def test_detailed_equipment_storage_evidence(self):
        result = self.check(self.after)
        for value in (False, 1, None, "true"):
            bad = dict(self.after, equipment_settings_ok=value, settings_checks={"equipment": True})
            with self.subTest(value=value):
                with self.assertRaisesRegex(ValueError, "equipment_settings_ok"):
                    self.check(bad)
                with self.assertRaisesRegex(ValueError, "equipment_settings_ok"):
                    capture_evidence(bad, result)
        for key in ("storage", "configuration", "manual_events", "scheduled_runs"):
            for value in (False, 1, None, "true"):
                bad = dict(self.after, equipment_storage_checks={key: value})
                with self.subTest(key=key, value=value):
                    with self.assertRaisesRegex(ValueError, "equipment_storage_checks." + key):
                        self.check(bad)
                    with self.assertRaisesRegex(ValueError, "equipment_storage_checks." + key):
                        capture_evidence(bad, result)
        self.check(dict(self.after, equipment_storage_checks={"pump_budget": False}))

    def test_updated_and_already_current_images(self):
        self.assertIn(self.after["firmware_elf_sha256"], self.check(self.after)["recording_args"])
        self.before = dict(self.after)
        self.assertEqual(self.check(self.after)["boot_session_id"], self.after["boot_session_id"])

    def test_capture_and_postflight_reject_contradictory_pause_flags(self):
        flags = dict(schedule_run_enabled=False, schedule_resume_pending=False, pause_save_failed=False)
        paused = {**self.after, **flags}
        result = self.check(paused)
        self.assertTrue(capture_evidence(paused, result)["capture_receipt_matched"])
        for field in flags:
            for bad in (True, 0, "false", None):
                changed = {**paused, field: bad}
                with self.subTest(field=field, bad=bad, phase="preflight"), self.assertRaisesRegex(ValueError, field):
                    capture_evidence(changed, result)
                with self.subTest(field=field, bad=bad, phase="postflight"), self.assertRaisesRegex(ValueError, field):
                    self.check(changed)

        for key in ("pause", "application"):
            changed = dict(paused, settings_checks={key: False})
            with self.assertRaisesRegex(ValueError, "settings_checks"):
                capture_evidence(changed, result)
            with self.assertRaisesRegex(ValueError, "settings_checks"):
                self.check(changed)

    def test_optional_ota_evidence_on_each_side_of_the_update(self):
        valid = dict(self.after, ota_failure_count=2, ota_last_error="RECEIVE",
                     ota_last_failed_transfer={"written_bytes": 40, "total_bytes": 80})
        result = self.check(valid)
        self.assertTrue(capture_evidence(valid, result)["preflight_acceptance_checked"])
        slot_only = {"running_slot": "ota_0"}
        self.assertNotIn("preflight_acceptance_checked",
                         capture_evidence(dict(valid, firmware_ota=slot_only), result))
        for ota in (dict(slot_only, state="valid"), dict(slot_only, acceptance="accepted"),
                    dict(slot_only, state="aborted", acceptance="accepted")):
            with self.assertRaisesRegex(ValueError, "acceptance"):
                capture_evidence(dict(valid, firmware_ota=ota), result)
        for change in (dict(ota_failure_count=0), dict(ota_last_error="AUTH"),
                       dict(ota_last_failed_transfer={"written_bytes": 81, "total_bytes": 80})):
            damaged = {**valid, **change}
            with self.assertRaisesRegex(ValueError, "OTA"):
                self.check(damaged)
            with self.assertRaisesRegex(ValueError, "OTA"):
                capture_evidence(damaged, result)

    def test_sdk_only_is_explicit_and_preflight_only(self):
        result = self.check(self.after)
        ota = dict(running_slot="ota_1", state="valid", sdk_only=True)
        checks = capture_evidence(dict(self.after, firmware_ota=ota), result)
        self.assertTrue(checks["preflight_sdk_state_checked"])
        self.assertNotIn("preflight_acceptance_checked", checks)
        for bad in (dict(ota, sdk_only=1), dict(ota, state="aborted"), dict(ota, acceptance="accepted")):
            with self.assertRaises(ValueError):
                capture_evidence(dict(self.after, firmware_ota=bad), result)
        for post in (ota, dict(ota, acceptance="accepted")):
            with self.assertRaises(ValueError):
                self.check(dict(self.after, firmware_ota=post))

    def test_new_boot_gate_for_same_image_receipts(self):
        self.before.update(self.image)
        def checked(post):
            return verify_update(self.before, post, self.image, self.board, "ota_1", require_new_boot=True)
        new = checked(self.after)
        self.assertTrue(new["boot_changed"])
        self.assertEqual(new["preflight_boot_session_id"], self.before["boot_session_id"])
        reused = {**self.after, "boot_session_id": self.before["boot_session_id"]}
        self.assertFalse(self.check(reused)["boot_changed"])
        with self.assertRaisesRegex(ValueError, "different boot session"):
            checked(reused)

    def test_capture_slot_and_silicon_evidence_cannot_be_inferred(self):
        receipt = dict(self.after)
        result = self.check(self.after)
        self.assertFalse(capture_evidence(receipt, result)["slot_changed"])
        receipt.pop("firmware_ota")
        self.assertNotIn("slot_changed", capture_evidence(receipt, result))
        with self.assertRaisesRegex(ValueError, "running slot"):
            capture_evidence(receipt, result, require_slot_change=True)
        with self.assertRaisesRegex(ValueError, "observed chip revision"):
            capture_evidence(receipt, result, require_chip_revision=True)
        with self.assertRaisesRegex(ValueError, "chip revision"):
            capture_evidence({**receipt, "chip_revision": 0}, result)
        receipt["firmware_ota"] = {"running_slot": "ota_0"}
        with self.assertRaisesRegex(ValueError, "same boot"):
            capture_evidence(receipt, {**result, "boot_changed": False})

    def test_optional_capture_checks_cannot_contradict_the_reported_preflight(self):
        result = self.check(self.after)
        receipt = {**self.after, "boot_session_id": self.before["boot_session_id"]}
        checked = capture_evidence(receipt, result)
        self.assertTrue(checked["preflight_health_checked"])
        self.assertTrue(checked["preflight_analog_zero_checked"])
        for change in (dict(healthy=False), dict(settings_ok=1), dict(analog_setpoints_v=None),
                       dict(analog_setpoints_v={"0_10V_OUT_1": 0}),
                       dict(analog_setpoints_v={"0_10V_OUT_1": False, "0_10V_OUT_2": 0}),
                       dict(analog_setpoints_v={"0_10V_OUT_1": 0, "0_10V_OUT_2": 1})):
            with self.subTest(change=change), self.assertRaises(ValueError):
                capture_evidence(dict(receipt, **change), result)
        del receipt["healthy"]
        with self.assertRaisesRegex(ValueError, "health"):
            capture_evidence(receipt, result)
        del receipt["settings_ok"], receipt["analog_setpoints_v"]
        legacy = capture_evidence(receipt, result)
        self.assertNotIn("preflight_health_checked", legacy)
        self.assertNotIn("preflight_analog_zero_checked", legacy)

    def test_rtc_setting_requires_matching_boolean_in_postflight(self):
        for saved in (True, False):
            self.before["rtc_enabled"] = saved
            self.check({**self.after, "rtc_enabled": saved})
            for wrong in (None, not saved, int(saved)):
                with self.assertRaises(ValueError):
                    self.check({**self.after, "rtc_enabled": wrong})

    def test_optional_display_geometry_requires_matching_postflight(self):
        geometry = dict(controller="SSD1306", rotation=1, offset=63)
        self.before["display_geometry"] = geometry
        self.check(dict(self.after, display_geometry=geometry))
        for value in (None, dict(geometry, offset=0), dict(geometry, rotation=True), dict(geometry, extra=True)):
            with self.assertRaises(ValueError):
                self.check(dict(self.after, display_geometry=value))

    def test_saved_hostname_prefix_in_postflight(self):
        for prefix in ("", "pending-2"):
            self.before["saved_ota_hostname_prefix"] = prefix
            self.check({**self.after, "saved_ota_hostname_prefix": prefix})
            for wrong in (None, "other", 0):
                with self.assertRaises(ValueError):
                    self.check({**self.after, "saved_ota_hostname_prefix": wrong})

    def test_extended_backup_requires_timezone_evidence(self):
        self.before["schedule_timezone"] = "UTC"
        for post in (self.after, {**self.after, "schedule_timezone": "Europe/Berlin"}):
            with self.assertRaisesRegex(ValueError, "schedule_timezone"):
                self.check(post)
        self.check({**self.after, "schedule_timezone": "UTC"})

    def test_optional_runtime_evidence_in_verified_postflight(self):
        metrics = dict(reset_reason="SOFTWARE", task_count=11, free_heap=183432, minimum_free_heap=174252,
                       minimum_free_loop_stack=4388)
        def checked(post):
            return verify_update(self.before, post, self.image, self.board, "ota_1", expected_reset="SOFTWARE")
        self.assertNotIn("runtime_diagnostics", self.check(self.after))
        result = checked({**self.after, "runtime_diagnostics": {**metrics, "unrelated": "omit"}})
        self.assertEqual(result["runtime_diagnostics"], metrics)
        for invalid in (None, [], {**metrics, "reset_reason": "BROWNOUT"}, {**metrics, "task_count": False},
                        {**metrics, "minimum_free_loop_stack": -1}):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                checked({**self.after, "runtime_diagnostics": invalid})

    def test_optional_climate_targets_must_survive_update(self):
        targets = {"temperature_c": 25, "humidity_pct": 0}
        self.before["climate_targets"] = targets
        self.check({**self.after, "climate_targets": targets})
        for bad in (None, {**targets, "humidity_pct": False}, {**targets, "temperature_c": 24}):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.check({**self.after, "climate_targets": bad})

    def test_mqtt_bindings_must_survive_update(self):
        row = {"id": "leaf", "signal": "light.lux"}
        self.before["mqtt_inputs"] = [row]
        self.check({**self.after, "mqtt_inputs": [row]})
        for invalid in (None, [], [row, row], [{**row, "id": "leaf2"}], [{**row, "host": "private"}]):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                self.check({**self.after, "mqtt_inputs": invalid})

    def test_optional_climate_input_assignments_must_survive_update(self):
        fixed = {"mode": "fixed", "temperature_source": "SHT4x@ch1/0x44", "humidity_source": "SCD41@ch2/0x62"}
        for selection in (fixed, {"mode": "auto"}):
            self.before["climate_inputs"] = selection
            self.check({**self.after, "climate_inputs": selection})
            for invalid in (None, {**fixed, "humidity_source": fixed["temperature_source"]},
                            {"mode": "auto", "temperature_source": fixed["temperature_source"]}):
                with self.subTest(selection=selection, invalid=invalid), self.assertRaises(ValueError):
                    self.check({**self.after, "climate_inputs": invalid})

    def test_partial_or_mismatched_update_is_rejected(self):
        for field, value in [
                *((key, "0" * 64) for key in DIGEST_FIELDS), *((key, False) for key in SCOPE_FIELDS),
                *((key, False) for key in ("paused", "healthy", "all_outputs_off", "ota_ready", "settings_ok")),
                *((key, "different") for key in self.image),
                ("analog_setpoints_v", {"0_10V_OUT_1": 0}), ("cube_id", "other"), ("firmware_ota", {}),
                ("boot_session_id", self.before["boot_session_id"])]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.check({**self.after, field: value})


if __name__ == "__main__":
    unittest.main()
