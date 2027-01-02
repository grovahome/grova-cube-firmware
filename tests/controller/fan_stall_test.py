"""Synthetic local snapshots of a Founder OLED fan test during saved Pause."""
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS
import check_fan_stall as stall


def snapshots(fan="FAN1"):
    inactive = dict(enabled=False, mode="REST", reason="REST OFF", tacho_fault=False, current_pct=0,
                    target_pct=0, rpm=0, commanded_usage_since_boot=dict(starts=0, on_ms=0))
    policy = dict(device_profile="STANDARD_PWM_TACHO", maximum_percent=100, stall_minimum_check_percent=30,
                  stall_minimum_rpm=100, stall_fault_delay_ms=8000)
    before = dict(deepcopy(STATUS), firmware_image_sha256="b4"*32, boot_session_id="ab"*8,
                  chip_revision=1, firmware_ota={"running_slot": "ota_1"}, uptime_s=100,
                  schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False,
                  healthy=True, active_faults=[], warning="OK", settings_ok=True, outputs_ready=True,
                  settings_checks={"fan": True, "pause": True}, fan1=inactive, fan2=deepcopy(inactive),
                  fan_control=dict(settings_ready=True, fan1=policy, fan2=deepcopy(policy)),
                  timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
    for row in before["outputs"]:
        row.update(commanded_usage_since_boot=dict(starts=0, on_ms=0),
                   voltage_setpoint=0 if row["id"].startswith("0_10V") else None)
    running = dict(deepcopy(before), uptime_s=105)
    running[fan.lower()].update(reason="OUTPUT TEST", current_pct=12, target_pct=40, rpm=1200,
                                commanded_usage_since_boot=dict(starts=1, on_ms=4000))
    fault = dict(deepcopy(before), uptime_s=110, healthy=False, active_faults=["FAN_FAULT"], warning="FAN_FAULT")
    fault[fan.lower()].update(mode="FAULT", reason="STALL OFF", tacho_fault=True,
                              commanded_usage_since_boot=dict(starts=1, on_ms=8000))
    return before, running, fault


class StallTest(unittest.TestCase):
    def setUp(self):
        self.before, self.running, self.fault = self.samples = snapshots()

    def compare(self):
        return stall.compare(*self.samples, BOARD, "FAN1")

    def rejected(self, row, **fields):
        for key, value in fields.items():
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(ValueError):
                self.compare()

    def test_both_channels_with_and_without_assignment_and_prior_usage(self):
        for fan in ("FAN1", "FAN2"):
            for assigned in (False, True):
                samples = snapshots(fan)
                for sample in samples:
                    selected = sample[fan.lower()]
                    selected["enabled"] = assigned
                    selected["commanded_usage_since_boot"]["starts"] += 2
                    selected["commanded_usage_since_boot"]["on_ms"] += 36000
                    sample["outputs"].reverse()
                report = stall.compare(*samples, BOARD, fan)
                self.assertEqual(report["uptime_s"], [100, 105, 110])
                self.assertEqual(report["rpm"], [0, 1200, 0])
                self.assertEqual(report["fan"], fan)
                self.assertEqual((report["running_on_ms"], report["command_on_ms"]), (4000, 8000))
                self.assertNotIn(STATUS["ip"], json.dumps(report))

    def test_selected_policy_uses_target_and_measured_rpm(self):
        for sample in self.samples:
            sample["fan_control"]["fan1"].update(stall_minimum_rpm=1200, stall_minimum_check_percent=40)
        self.running["fan1"]["current_pct"] = 1  # PWM still ramping below the check threshold.
        self.fault["fan1"]["rpm"] = 1199
        self.assertEqual(self.compare()["rpm"], [0, 1200, 1199])
        self.rejected(self.running["fan1"], target_pct=39, rpm=1199)
        self.rejected(self.fault["fan1"], rpm=1200)

    def test_identity_boot_and_observation_order(self):
        for item in (self.running, self.fault):
            self.rejected(item, cube_id="grova-core-112233445566", boot_session_id="cd"*8,
                          firmware_version="other", firmware_elf_sha256="11"*32, firmware_image_sha256="22"*32,
                          hardware_profile="other", chip_revision=2, equipment_revision=4,
                          firmware_ota={"running_slot": "ota_0"}, uptime_s=100)
        self.rejected(self.running, uptime_s=110)
        for board, fan in ((BOARD, "FAN2"), (BOARD, "FAN3"), ("grova-core-112233445566", "FAN1")):
            with self.assertRaises(ValueError):
                stall.compare(*self.samples, board, fan)
        for sample in self.samples:
            del sample["firmware_image_sha256"]
        with self.assertRaises(ValueError):
            self.compare()

    def test_saved_pause_and_only_one_new_fault(self):
        for sample in self.samples:
            self.rejected(sample, schedule_resume_pending=True, schedule_run_enabled=True, pause_save_failed=True,
                          rest_mode={"enabled": False}, settings_ok=False, outputs_ready=False,
                          settings_checks={"fan": False}, healthy=not sample["healthy"], warning="OTA_BOOT",
                          active_faults=["FAN_FAULT", "OTA_BOOT"])
        self.rejected(self.fault, active_faults=[], warning="OK")

    def test_require_the_named_test_and_latched_cutoff(self):
        self.rejected(self.before["fan1"], rpm=10, current_pct=2, tacho_fault=True, target_pct=1)
        self.rejected(self.running["fan1"], current_pct=0, target_pct=0, reason="MANUAL", tacho_fault=True,
                      mode="MANUAL", rpm=0, enabled=True)
        self.rejected(self.fault["fan1"], mode="REST", reason="REST OFF", tacho_fault=False,
                      current_pct=1, target_pct=40, rpm=900)
        for sample in self.samples:
            self.rejected(sample["fan2"], reason="OUTPUT TEST", tacho_fault=True, current_pct=1, target_pct=1)
            self.rejected(sample["fan1"], rpm=True, tacho_fault=0, current_pct=False, target_pct=0.0)

    def test_policy_must_be_present_consistent_and_allow_supervision(self):
        self.rejected(self.running["fan_control"], settings_ready=False, fan1=None)
        self.rejected(self.running["fan_control"]["fan1"], stall_minimum_rpm=101, stall_minimum_check_percent=35,
                      stall_fault_delay_ms=7999, maximum_percent=99)
        for key, value in (("stall_minimum_rpm", 0), ("stall_fault_delay_ms", 10000),
                           ("maximum_percent", 39), ("stall_minimum_check_percent", True)):
            items = snapshots()
            for item in items:
                item["fan_control"]["fan1"][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                stall.compare(*items, BOARD, "FAN1")

    def test_other_channels_and_cutoff_counters_unchanged(self):
        for sample in self.samples:
            self.rejected(sample, outputs=sample["outputs"][:-1], timed_digital_cutoff=None)
            self.rejected(sample["outputs"][0], percent=1, commanded_usage_since_boot={"starts": 1, "on_ms": 1})
            self.rejected(sample["outputs"][0], voltage_setpoint=0.1)
            self.rejected(sample["fan2"]["commanded_usage_since_boot"], starts=1)
        self.fault["timed_digital_cutoff"].update(deadline_count=1)
        with self.assertRaises(ValueError):
            self.compare()

    def test_reject_restart_missing_saturated_and_impossible_counters(self):
        first, live, last = (s["fan1"]["commanded_usage_since_boot"] for s in self.samples)
        self.rejected(first, starts=1, on_ms=1)
        self.rejected(live, starts=2, on_ms=0)
        self.rejected(last, starts=2, on_ms=4000)
        self.rejected(last, starts=2**32-1, on_ms=10001)
        self.rejected(live, on_ms=6001)
        self.rejected(live, on_ms=1999)  # More than six seconds from running to fault.
        self.rejected(self.running["fan1"], commanded_usage_since_boot=None)
        for sample in self.samples:
            sample["fan2"]["commanded_usage_since_boot"].update(starts=1, on_ms=120000)
        with self.assertRaises(ValueError):
            self.compare()

    def test_shorter_pwm_than_grace_and_delayed_fault_capture(self):
        self.fault["fan1"]["commanded_usage_since_boot"]["on_ms"] = 7800
        self.fault["uptime_s"] = 119
        self.assertEqual(self.compare()["command_on_ms"], 7800)
        # Positive PWM alone fits this interval but the 8 s grace cannot.
        self.fault["fan1"]["commanded_usage_since_boot"]["on_ms"] = 6500
        self.fault["uptime_s"] = 107
        with self.assertRaises(ValueError):
            self.compare()

    def test_cli_and_invalid_json(self):
        with tempfile.TemporaryDirectory() as folder:
            paths = [Path(folder) / f"{i}.json" for i in range(3)]
            for path, sample in zip(paths, self.samples):
                path.write_text(json.dumps(sample))
            command = [sys.executable, stall.__file__, *paths, "--board-id", BOARD, "--fan", "FAN1"]
            result = subprocess.run(command, capture_output=True, text=True, check=True)
            self.assertEqual(json.loads(result.stdout), self.compare())
            paths[1].write_text('{"fan1": {}, "fan1": {}}')
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual((result.returncode, result.stdout), (2, ""))
            self.assertNotIn("Traceback", result.stderr)


if __name__ == "__main__":
    unittest.main()
