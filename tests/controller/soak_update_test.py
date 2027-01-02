"""Check that a bench capture is tied to the selected image and all three configuration scopes."""

import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from configuration_backup import manifest_from_receipt
from firmware_image import FOUNDER_OTA_SLOT_BYTES
from verify_soak_update import capture_evidence, verify_handoff, verify_update, DIGEST_FIELDS, SCOPE_FIELDS


class SoakUpdateTest(unittest.TestCase):
    def setUp(self):
        self.board = "grova-core-001122334455"
        self.image = {"firmware_version": ".318", "firmware_elf_sha256": "a" * 64, "application_sha256": "b" * 64}
        # The verified local file supplies the length, independently of the boot receipts.
        self.handoff_image = dict(self.image, application_bytes=2_000_000, checked_chip_revision=1,
                                  firmware_image_sha256="34"*32)
        self.before = {"cube_id": self.board, "boot_session_id": "11" * 8, "firmware_version": ".317",
                       "firmware_elf_sha256": "c" * 64, **dict.fromkeys(SCOPE_FIELDS, 0),
                       **dict.fromkeys(DIGEST_FIELDS, "d" * 64)}
        self.after = {**self.before, **self.image, "boot_session_id": "22" * 8, "hardware_profile": "grova_founder_s3",
                      "firmware_ota": {"running_slot": "ota_1", "state": "valid", "acceptance": "accepted"},
                      "ota_ready": True, "paused": True, "all_outputs_off": True, "healthy": True, "settings_ok": True,
                      "analog_setpoints_v": {"0_10V_OUT_1": 0.0, "0_10V_OUT_2": 0}}
        self.handoff_post = dict(self.after, firmware_image_sha256=self.handoff_image["firmware_image_sha256"],
                                 chip_revision=1, checked_chip_revision=1, schedule_resume_pending=False,
                                 schedule_run_enabled=False, pause_save_failed=False)

    def check(self, post):
        return verify_update(self.before, post, self.image, self.board, "ota_1")

    def test_running_image_must_be_observed_and_checked_independently(self):
        post = dict(self.after, firmware_image_sha256="cd"*32)
        with self.assertRaisesRegex(ValueError, "running image"):
            self.check(post)
        self.image["firmware_image_sha256"] = "cd"*32
        result = self.check(post)
        self.assertEqual(result["firmware_image_sha256"], "cd"*32)
        for wrong in (self.after, dict(post, firmware_image_sha256="ab"*32), dict(post, firmware_image_sha256=None)):
            with self.assertRaisesRegex(ValueError, "running image"):
                self.check(wrong)
        self.before = dict(post)
        same = self.check(post)
        self.assertEqual(capture_evidence(post, same)["preflight_firmware_image_sha256"], "cd"*32)
        with self.assertRaisesRegex(ValueError, "running image"):
            capture_evidence(dict(post, firmware_image_sha256="ef"*32), same)

    def test_handoff_needs_both_complete_receipts(self):
        previous = dict(self.after, **self.before, schedule_resume_pending=False, schedule_run_enabled=False,
                        pause_save_failed=False, application_sha256="ae"*32, firmware_image_sha256="ab"*32,
                        chip_revision=1, checked_chip_revision=1,
                        firmware_ota={"running_slot": "ota_0", "state": "valid", "sdk_only": True})
        manifest = manifest_from_receipt(previous)
        current = {**previous, **self.after, "firmware_image_sha256": "ef"*32}
        image = dict(self.handoff_image, firmware_image_sha256="ef"*32)
        def grade(a, b):
            return verify_handoff(manifest, a, b, image, self.board, "ota_1")
        self.assertEqual(grade(previous, current)["outcome"], "new_boot_accepted")
        with self.assertRaisesRegex(ValueError, "exceeds the Founder S3 slot"):
            verify_handoff(manifest, previous, dict(current, application_bytes=1),
                           dict(image, application_bytes=FOUNDER_OTA_SLOT_BYTES + 1), self.board, "ota_1")
        # A version 9 manifest may carry only history in addition to its three exports.
        limit_only = dict(previous, history_limit="monthly")
        manifest = manifest_from_receipt(limit_only)
        self.assertEqual(manifest["version"], 9)
        scopes = grade(limit_only, dict(current, history_limit="monthly", rtc_enabled=True))["backup_scopes"]
        self.assertIn("rtc_enabled", scopes["omitted"])
        self.assertEqual(len(scopes["omitted"]), 7)
        self.assertEqual(scopes["matched"], ["equipment", "virtual_sensors", "dashboard_layout", "history_limit"])
        manifest = manifest_from_receipt(previous)
        german = dict(previous, oled_language="de")
        for changed in (current, dict(current, oled_language="en"), dict(current, oled_language="DE")):
            with self.subTest(language=changed.get("oled_language")), self.assertRaisesRegex(ValueError, "language"):
                grade(german, changed)
        self.assertTrue(grade(german, dict(current, oled_language="de"))["oled_language_matched"])
        self.assertNotIn("oled_language_matched", grade(previous, dict(current, oled_language="en")))
        records = {"profile_phase": [1, 7], "usage_meters": [2, 8], "sensor_offsets": [3, 9]}
        pinned = dict(previous, local_records=records)
        for key in records:
            for change in ([0, 0], [records[key][0], 1], None, [True, 7], [2, -1], [3, 2**32]):
                bad = dict(current, local_records={**records, key: change})
                with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, "local record"):
                    grade(pinned, bad)
        with self.assertRaisesRegex(ValueError, "local record"):
            grade(pinned, current)
        self.assertTrue(grade(pinned, dict(current, local_records=records))["local_records_matched"])
        self.assertNotIn("local_records_matched", grade(previous, dict(current, local_records=records)))
        extended = dict(records, sensor_profiles=[1, 27])
        upgraded = dict(current, local_records=extended)
        legacy = grade(pinned, upgraded)
        self.assertTrue(legacy["local_records_matched"])
        self.assertNotIn("sensor_profiles_matched", legacy)
        self.assertEqual(legacy["local_records"], extended)
        new_pin = dict(previous, local_records=extended)
        self.assertTrue(grade(new_pin, upgraded)["sensor_profiles_matched"])
        for bad in (records, dict(extended, sensor_profiles=[1, 26]), dict(extended, sensor_profiles=[2, 27])):
            with self.assertRaisesRegex(ValueError, "local record"):
                grade(new_pin, dict(current, local_records=bad))
        for key in ("schedule_resume_pending", "schedule_run_enabled", "pause_save_failed", "healthy",
                    "settings_ok", "all_outputs_off", "analog_setpoints_v", "application_sha256", "paused",
                    "chip_revision", "checked_chip_revision", "firmware_ota"):
            for side, record in enumerate((previous, current)):
                incomplete = {k: v for k, v in record.items() if k != key}
                pair = (previous, incomplete) if side else (incomplete, current)
                with self.subTest(key=key, side=side), self.assertRaises(ValueError):
                    grade(*pair)
        with self.assertRaises(ValueError):
            grade(dict(previous, firmware_ota={"running_slot": "ota_0"}), current)
        with self.assertRaises(ValueError):
            grade(dict(previous, firmware_ota=current["firmware_ota"]), current)

    def test_same_release_cannot_replace_the_application_without_a_catalog(self):
        image = dict(self.handoff_image, firmware_version="v1.0.3")
        current = dict(self.handoff_post, firmware_version=image["firmware_version"])
        previous = dict(current, boot_session_id=self.before["boot_session_id"],
                        firmware_ota={"running_slot": "ota_0", "state": "valid", "sdk_only": True})

        def reinstall(**changes):
            capture = dict(previous, **changes)
            return verify_handoff(manifest_from_receipt(capture), capture, current, image, self.board, "ota_1")

        for field, changed in (("application_sha256", "78"*32), ("firmware_elf_sha256", "56"*32),
                               ("firmware_image_sha256", "12"*32), ("firmware_version", "v1.00.3")):
            with self.subTest(field=field), self.assertRaises(ValueError):
                reinstall(**{field: changed})
        self.assertTrue(reinstall()["same_release"])
        legacy = {k: v for k, v in previous.items() if k != "firmware_image_sha256"}
        self.assertTrue(verify_handoff(manifest_from_receipt(legacy), legacy, current, image,
                                       self.board, "ota_1")["same_release"])

    def test_archived_release_order_without_catalog(self):
        image = self.handoff_image
        current = self.handoff_post
        previous = dict(current, **self.before, application_sha256="ae"*32, firmware_image_sha256="ab"*32,
                        firmware_ota=dict(running_slot="ota_0", state="valid", sdk_only=True))
        def compare(old, new, **options):
            before = dict(previous, firmware_version=old)
            return verify_handoff(manifest_from_receipt(before), before, dict(current, firmware_version=new),
                                  dict(image, firmware_version=new), self.board, "ota_1", **options)

        beta = "founder-dev.20261217.496"
        for old, new in (("v1.10.0", "v1.9.9"), (beta, "founder-dev.20261217.97"),
                         ("founder-dev.20261216.999", "founder-dev.20261215.9999")):
            with self.subTest(old=old), self.assertRaisesRegex(ValueError, "older"):
                compare(old, new)
        self.assertEqual(compare("v1.9.9", "v1.10.0")["transition"], "upgrade")
        with self.assertRaisesRegex(ValueError, "allow-channel-switch"):
            compare(beta, "v1.10.0")
        self.assertEqual(compare(beta, "v1.10.0", allow_switch=True)["transition"], "channel_switch")
        with self.assertRaises(ValueError):
            compare(beta, "founder-dev.20260229.1")
        with self.assertRaises(ValueError):
            compare("founder-dev.20260229.1", beta)
        self.assertEqual(compare(".317", ".318")["transition"], "uncompared")

    def test_new_boot_does_not_hide_an_invalid_previous_application_digest(self):
        before = dict(self.after, **self.before)
        result = self.check(self.after)
        for digest in (None, "0" * 64, "invalid"):
            with self.subTest(digest=digest), self.assertRaisesRegex(ValueError, "application SHA-256"):
                capture_evidence(dict(before, application_sha256=digest), result)
        del before["application_sha256"]
        self.assertTrue(capture_evidence(before, result)["capture_receipt_matched"])
        other = dict(before, application_sha256="AB" * 32)
        self.assertTrue(capture_evidence(other, result)["capture_receipt_matched"])

    def test_same_boot_cannot_change_the_selected_file(self):
        self.before.update(self.image)
        post = dict(self.after, boot_session_id=self.before["boot_session_id"])
        result = self.check(post)
        with self.assertRaisesRegex(ValueError, "application"):
            capture_evidence(dict(post, application_sha256="f"*64), result)

    def test_health_requires_consistent_storage(self):
        result = self.check(self.after)
        for key in ("equipment", "clock", "fan", "wifi", "sensor_profiles"):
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

    def test_pump_records_must_survive_restart_and_same_boot_comparison(self):
        records = dict(manual_events=[1, 12], scheduled_runs=[3, 17], pump_budget=[1, 4294967295])
        post = dict(self.after, pump_records=records)
        for boot in (self.before["boot_session_id"], post["boot_session_id"]):
            prior = dict(post, boot_session_id=boot)
            self.before = dict(prior)
            result = self.check(post)
            self.assertTrue(capture_evidence(prior, result)["pump_records_matched"])
            self.assertNotIn("pump_records_matched", capture_evidence(self.after, result))
            for changed in (dict(records, manual_events=[0, 0]), dict(records, scheduled_runs=[2, 17]),
                            dict(records, scheduled_runs=[3, 18]), dict(records, pump_budget=[1, 7])):
                with self.subTest(boot=boot, changed=changed), self.assertRaisesRegex(ValueError, "Pump journals"):
                    capture_evidence(prior, self.check(dict(post, pump_records=changed)))
            with self.assertRaisesRegex(ValueError, "Pump journals"):
                capture_evidence(prior, self.check(self.after))
            with self.assertRaisesRegex(ValueError, "pump record"):
                self.check(dict(post, pump_records=dict(records, manual_events=None)))

    def test_postflight_cannot_self_assert_a_schema_three_reader(self):
        records = dict(manual_events=[0, 0], scheduled_runs=[3, 8], pump_budget=[0, 0])
        prior = dict(self.after, **self.before, pump_records=records)
        post = dict(self.after, pump_records=records, supports_plan_ledger_v3=True)
        with self.assertRaisesRegex(ValueError, "pump journal schema 3"):
            capture_evidence(prior, self.check(post))
        self.image["supports_plan_ledger_v3"] = True
        self.assertTrue(capture_evidence(prior, self.check(post))["pump_records_matched"])

    def test_idle_counter_evidence_compares_only_within_the_observed_boot(self):
        usage = {port: dict(starts=7, on_ms=600) for port in
                 ("OUT5_1", "OUT12_1", "OUT12_2", "0_10V_OUT_1", "0_10V_OUT_2", "FAN1", "FAN2")}
        counters = dict(output_command_usage=usage,
                        timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
        prior = dict(self.after, idle_counters=counters)
        changed = dict(counters, output_command_usage=dict(usage, OUT5_1=dict(starts=8, on_ms=600)))
        post = dict(self.after, idle_counters=changed)
        older = dict(prior, **self.before)
        self.assertNotIn("idle_counters_unchanged", capture_evidence(older, self.check(post)))
        self.before = dict(prior)
        self.assertTrue(capture_evidence(prior, self.check(prior))["idle_counters_unchanged"])
        for first, last in ((prior, post), (prior, self.after), (self.after, post)):
            with self.assertRaisesRegex(ValueError, "counters"):
                capture_evidence(first, self.check(last))
        with self.assertRaisesRegex(ValueError, "counters"):
            self.check(dict(prior, idle_counters=dict(counters, output_command_usage=dict(usage, FAN2=None))))

    def test_boot_nvs_snapshots_are_independent_across_boots(self):
        full = dict(used_entries=630, free_entries=0, total_entries=630, namespace_count=10)
        before = dict(self.after, boot_nvs=full)
        changed = dict(before, boot_nvs=dict(full, used_entries=400, free_entries=230))
        result = self.check(changed)
        self.assertEqual(capture_evidence(before, result)["preflight_boot_nvs"], full)
        self.assertEqual(result["boot_nvs"]["free_entries"], 230)
        self.before = before
        with self.assertRaisesRegex(ValueError, "single boot"):
            capture_evidence(before, self.check(changed))
        with self.assertRaisesRegex(ValueError, "NVS"):
            self.check(dict(changed, boot_nvs=None))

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

    def test_failed_transfer_history_within_one_boot(self):
        transfer = dict(written_bytes=40, total_bytes=80)
        before = dict(self.after, ota_failure_count=2, ota_last_error="RECEIVE",
                      ota_last_failed_transfer=transfer)
        self.before = before
        for post in (self.after, dict(before, ota_failure_count=1), dict(before, ota_last_error="END"),
                     dict(before, ota_last_failed_transfer=dict(transfer, written_bytes=41)),
                     {k: v for k, v in before.items() if k != "ota_last_failed_transfer"}):
            with self.subTest(post=post), self.assertRaisesRegex(ValueError, "OTA failure"):
                capture_evidence(before, self.check(post))

        for post in (before, dict(before, ota_failure_count=3, ota_last_error="END"),
                     dict(self.after, boot_session_id="33"*8, ota_failure_count=0)):
            self.assertTrue(capture_evidence(before, self.check(post))["capture_receipt_matched"])
        saturated = dict(before, ota_failure_count=2**32 - 1)
        changed = self.check(dict(saturated, ota_last_error="END"))
        self.assertTrue(capture_evidence(saturated, changed)["capture_receipt_matched"])

    def test_confirmed_boot_cannot_replace_sdk_only_within_one_session(self):
        self.before.update(self.image)
        self.after["boot_session_id"] = self.before["boot_session_id"]
        result = self.check(self.after)
        prior = dict(self.after, firmware_ota=dict(running_slot="ota_1", state="valid", sdk_only=True))
        with self.assertRaisesRegex(ValueError, "confirmation"):
            capture_evidence(prior, result)
        self.assertTrue(capture_evidence(self.after, result)["preflight_acceptance_checked"])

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

    def test_explicit_build_target_must_match_the_founder_profile_on_either_receipt(self):
        valid = dict(self.after, firmware_build_env="grova_founder_s3")
        result = self.check(valid)
        self.assertTrue(capture_evidence(valid, result)["capture_receipt_matched"])
        self.assertTrue(capture_evidence(self.after, self.check(self.after))["capture_receipt_matched"])
        for build in ("grova_core_v1", "grova_founder_s3_bringup", None):
            bad = dict(valid, firmware_build_env=build)
            with self.subTest(build=build, side="before"), self.assertRaisesRegex(ValueError, "Founder S3"):
                capture_evidence(bad, result)
            with self.subTest(build=build, side="after"), self.assertRaisesRegex(ValueError, "Founder S3"):
                self.check(bad)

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

    def test_history_limit_must_survive_update(self):
        for limit in ("live", "daily", "weekly", "monthly"):
            self.before["history_limit"] = limit
            self.check(dict(self.after, history_limit=limit))
            for value in (None, False, "unverified", "live" if limit != "live" else "daily"):
                with self.assertRaises(ValueError):
                    self.check(dict(self.after, history_limit=value))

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
                        {**metrics, "minimum_free_loop_stack": -1}, {**metrics, "free_heap": 174251}):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                checked({**self.after, "runtime_diagnostics": invalid})

    def test_archived_runtime_evidence_stays_bound_to_one_boot(self):
        metrics = dict(reset_reason="SOFTWARE", task_count=11, free_heap=183432, minimum_free_heap=174252,
                       minimum_free_loop_stack=4388)
        post = dict(self.after, runtime_diagnostics=metrics)
        self.before = dict(self.after)
        receipt = dict(post, runtime_diagnostics=dict(metrics, task_count=12, minimum_free_heap=175000))
        capture_evidence(receipt, self.check(post))
        for changed in (dict(reset_reason="POWER_ON"), dict(minimum_free_heap=175001),
                        dict(minimum_free_loop_stack=4389), dict(boot_session_id="11" * 8),
                        dict(firmware_elf_sha256="c" * 64), dict(reset_reason="invented")):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                capture_evidence(receipt, self.check(dict(post, runtime_diagnostics=dict(metrics, **changed))))
        with self.assertRaises(ValueError):
            capture_evidence(receipt, self.check(self.after))
        with self.assertRaises(ValueError):
            capture_evidence(dict(receipt, runtime_diagnostics=dict(metrics, boot_session_id="11" * 8)),
                             self.check(post))
        # A new boot has its own cause and low-water marks.
        self.before["boot_session_id"] = "11" * 8
        changed = dict(post, runtime_diagnostics=dict(metrics, reset_reason="POWER_ON", minimum_free_heap=180000))
        capture_evidence(dict(receipt, boot_session_id="11" * 8), self.check(changed))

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
