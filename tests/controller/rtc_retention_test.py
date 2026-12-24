"""Exercise the cross-boot clock comparison using synthetic local Founder status."""
from copy import deepcopy
import json
from pathlib import Path
from random import Random
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS
import check_rtc_retention as retention


START = 1796000000
LIMITS = dict(reference_ms=3613000, uncertainty_ms=100, min_duration_ms=3600000, max_error_ms=1100)


def status(after):
    rtc = dict(type="RV-3032", enabled=True, present=True, valid=True, backup_configured=True,
               used_for_boot=after, last_read_ok=True, last_write_ok=not after, boot_sample=None)
    if after:
        rtc["boot_sample"] = dict(epoch_s=START + 3601, uptime_ms=500, backup_configured=True)
    return dict(deepcopy(STATUS), firmware_image_sha256="b4"*32, chip_revision=1,
                firmware_ota={"running_slot": "ota_1"}, boot_session_id=("ab" if after else "cd")*8,
                schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False,
                settings_ok=True, settings_checks={"clock": True}, healthy=True,
                outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]],
                reset_reason="POWER_ON" if after else "SOFTWARE", uptime_s=12 if after else 10000,
                time_synced=True, time_source="rtc" if after else "ntp", rtc=rtc,
                manual_time_available=after, manual_time_rtc_available=after,
                epoch_s=START + (3613 if after else 0))


class RTCComparisonTest(unittest.TestCase):
    def setUp(self):
        self.before, self.after = status(False), status(True)

    def grade(self, **limits):
        return retention.compare(self.before, self.after, BOARD, **{**LIMITS, **limits})

    def test_controller_advance_and_duration_at_exact_limits(self):
        report = self.grade(min_duration_ms=3600400)
        self.assertEqual(report["interval_verdict"], "PASS")
        self.assertEqual(report["before_to_boot_sample_lower_bound_ms"], 3600400)
        self.assertEqual(report["signed_error_ms"], {"min": -1100, "max": 1100})
        self.assertEqual(report["rtc_boot_sample"], self.after["rtc"]["boot_sample"])
        self.assertEqual(self.grade(min_duration_ms=3600401)["interval_verdict"], "INCONCLUSIVE")
        self.assertEqual(self.grade(max_error_ms=1099)["interval_verdict"], "INCONCLUSIVE")
        self.assertEqual(self.grade(uncertainty_ms=0, max_error_ms=999)["interval_verdict"], "INCONCLUSIVE")

    def test_fast_and_slow_clocks_separate_uncertainty_from_failure(self):
        for offset in (-3, 3):
            with self.subTest(offset=offset):
                self.after = status(True)
                self.after["epoch_s"] += offset
                self.after["rtc"]["boot_sample"]["epoch_s"] += offset
                report = self.grade(max_error_ms=1899)
                self.assertEqual(report["interval_verdict"], "FAIL")
                self.assertEqual(report["signed_error_ms"], {"min": offset*1000-1100, "max": offset*1000+1100})
                self.assertEqual(self.grade(max_error_ms=1900)["interval_verdict"], "INCONCLUSIVE")
                self.assertEqual(self.grade(max_error_ms=4100)["interval_verdict"], "PASS")

    def test_delayed_status_does_not_count_toward_minimum_duration(self):
        self.after["uptime_s"] += 3000
        self.after["rtc"]["boot_sample"]["epoch_s"] -= 3000
        report = self.grade()
        self.assertEqual(report["before_to_boot_sample_lower_bound_ms"], 600400)
        self.assertEqual(report["interval_verdict"], "INCONCLUSIVE")
        with self.assertRaisesRegex(ValueError, "reference interval"):
            self.grade(reference_ms=1000000)

    def test_reference_uncertainty_cannot_extend_the_reported_boot_age(self):
        # The clock was set at or after 0.500 s, and status was read before
        # uptime 13 s. It cannot have advanced 13 seconds since the seed.
        self.after["rtc"]["boot_sample"]["epoch_s"] -= 1
        with self.assertRaisesRegex(ValueError, "inconsistent"):
            self.grade(uncertainty_ms=500, max_error_ms=1500)

    def test_separate_epoch_and_uptime_reads_across_a_second_boundary(self):
        sample = self.after["rtc"]["boot_sample"]
        sample["uptime_ms"] = 999
        sample["epoch_s"] += 1
        self.after["uptime_s"] = 13
        # The clock shows 11 s since seeding at uptime 0.999 s. The uptime
        # read crossed into second 13 only 1 ms past that possible range.
        self.assertEqual(self.grade(min_duration_ms=3500000)["interval_verdict"], "PASS")
        with self.assertRaisesRegex(ValueError, "inconsistent"):
            self.grade(uncertainty_ms=0)

    def test_bounds_cover_known_millisecond_timelines(self):
        # Generate the underlying times first, then discard the fractions
        # that a status capture cannot report. Keep the sequence repeatable.
        rng = Random(565)
        verdicts = set()
        for _ in range(10000):
            interval = rng.randint(90000, 172800000)
            uncertainty = rng.randint(0, 1000)
            reference = interval + rng.randint(-uncertainty, uncertainty)
            before_ms = START * 1000 + rng.randrange(1000)
            boot_age = rng.randint(2000, 60000)
            seed_ms = rng.randint(10, 1999)
            span = interval - boot_age + seed_ms
            seed_epoch = (before_ms + span) // 1000 + rng.randint(-5, 5)
            after_ms = seed_epoch * 1000 + boot_age - seed_ms
            self.after.update(uptime_s=boot_age // 1000, epoch_s=after_ms // 1000)
            self.after["rtc"]["boot_sample"].update(epoch_s=seed_epoch, uptime_ms=seed_ms)
            minimum, limit = rng.randint(10000, interval), rng.randint(0, 6000)
            report = self.grade(reference_ms=reference, uncertainty_ms=uncertainty,
                                min_duration_ms=minimum, max_error_ms=limit)
            error = after_ms - before_ms - interval
            self.assertLessEqual(report["signed_error_ms"]["min"], error)
            self.assertGreaterEqual(report["signed_error_ms"]["max"], error)
            self.assertLessEqual(report["before_to_boot_sample_lower_bound_ms"], span)
            verdicts.add(report["interval_verdict"])
            if report["interval_verdict"] == "PASS":
                self.assertLessEqual(abs(error), limit)
                self.assertGreaterEqual(span, minimum)
            elif report["interval_verdict"] == "FAIL":
                self.assertGreater(abs(error), limit)
        self.assertEqual(verdicts, {"PASS", "FAIL", "INCONCLUSIVE"})

    def test_later_probe_or_an_ntp_corrected_clock_is_not_startup_evidence(self):
        for target, changes in (
                (self.after, {"time_source": "ntp", "manual_time_available": False,
                              "manual_time_rtc_available": False, "reset_reason": "SOFTWARE"}),
                (self.after["rtc"], {"used_for_boot": False, "boot_sample": None, "last_write_ok": True}),
                (self.before, {"time_source": "manual", "manual_time_available": True}),
                (self.before["rtc"], {"last_write_ok": False})):
            for key, value in changes.items():
                with self.subTest(key=key), patch.dict(target, {key: value}), self.assertRaises(ValueError):
                    self.grade()

    def test_inconsistent_initial_sample_and_clock_fields(self):
        sample = self.after["rtc"]["boot_sample"]
        for key, value in (("backup_configured", False), ("epoch_s", START + 3614),
                           ("epoch_s", START + 3599), ("epoch_s", retention.FIRST_EPOCH - 1),
                           ("uptime_ms", 13000), ("uptime_ms", -1), ("uptime_ms", True)):
            with self.subTest(key=key, value=value), patch.dict(sample, {key: value}), self.assertRaises(ValueError):
                self.grade()
        for endpoint in (self.before, self.after):
            for key, value in (("time_synced", 1), ("uptime_s", 12.0), ("epoch_s", retention.LAST_EPOCH + 1)):
                with self.subTest(key=key), patch.dict(endpoint, {key: value}), self.assertRaises(ValueError):
                    self.grade()
            for key in ("present", "enabled", "valid", "last_read_ok", "backup_configured"):
                with self.subTest(key=key), patch.dict(endpoint["rtc"], {key: False}), self.assertRaises(ValueError):
                    self.grade()

    def test_same_boot_changed_firmware_hardware_or_pause_do_not_qualify(self):
        for key, value in (("boot_session_id", self.before["boot_session_id"]), ("boot_session_id", "x"*16),
                           ("cube_id", "grova-core-112233445566"), ("chip_revision", 2),
                           ("hardware_profile", "other"), ("firmware_ota", {"running_slot": "ota_0"}),
                           ("firmware_version", "other"), ("equipment_revision", 1),
                           ("firmware_elf_sha256", "ba"*32), ("firmware_image_sha256", "bc"*32),
                           ("settings_checks", {"clock": False}), ("healthy", False),
                           ("schedule_run_enabled", True), ("rest_mode", {"enabled": False}),
                           ("fan2", {"current_pct": 40})):
            with self.subTest(key=key), patch.dict(self.after, {key: value}), self.assertRaises(ValueError):
                self.grade()
        with patch.dict(self.before["outputs"][0], voltage_setpoint=1), self.assertRaises(ValueError):
            self.grade()

    def test_invalid_reference_and_limits(self):
        for key, value in (("uncertainty_ms", -1), ("uncertainty_ms", LIMITS["reference_ms"]),
                           ("reference_ms", 0), ("reference_ms", 3000.0), ("min_duration_ms", False),
                           ("min_duration_ms", 0), ("max_error_ms", -1), ("max_error_ms", float("nan"))):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                self.grade(**{key: value})

    def test_cli_verdict_codes_and_invalid_input(self):
        with tempfile.TemporaryDirectory() as folder:
            paths = [Path(folder) / name for name in ("before.json", "after.json")]
            for path, sample in zip(paths, (self.before, self.after)):
                path.write_text(json.dumps(sample))
            command = [sys.executable, retention.__file__, *paths, "--board-id", BOARD,
                       "--reference-ms", "3613000", "--uncertainty-ms", "100", "--min-duration-ms", "3600000",
                       "--max-error-ms"]
            for limit, verdict, code in (("1100", "PASS", 0), ("1099", "INCONCLUSIVE", 2), ("1100", "FAIL", 1)):
                if verdict == "FAIL":
                    self.before["epoch_s"] += 3
                    paths[0].write_text(json.dumps(self.before))
                result = subprocess.run([*command, limit], capture_output=True, text=True)
                self.assertEqual(result.returncode, code)
                self.assertEqual(json.loads(result.stdout)["interval_verdict"], verdict)
                self.assertNotIn(STATUS["ip"], result.stdout)
            paths[1].write_text('{"rtc": {}, "rtc": {}}')
            invalid = subprocess.run([*command, "1100"], capture_output=True, text=True)
            self.assertEqual((invalid.returncode, invalid.stdout), (2, ""))
            self.assertNotIn("Traceback", invalid.stderr)


if __name__ == "__main__":
    unittest.main()
