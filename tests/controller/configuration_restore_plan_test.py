"""Exercise the read-only restore planner against local Founder fixtures."""

from copy import deepcopy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS, VIRTUAL_ITEM, endpoint
import check_ota as api
import configuration_backup as bundles
import configuration_restore_plan as planner
import preview_configuration as preview


class RestorePlanTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.archive = Path(work.name) / "config.zip"
        self.boot = "1a" * 8
        self.status = deepcopy(STATUS)
        self.status.update(boot_session_id=self.boot, equipment_revision=7, equipment_settings_ok=True,
                           virtual_sensors={"settings_ok": True, "revision": 4}, schedule_run_enabled=False,
                           schedule_resume_pending=False, pause_save_failed=False, ota_ready=False,
                           schedule_timezone="UTC", schedule_timezones=["UTC", "Europe/Berlin"],
                           mqtt={"inputs_ok": True, "inputs": []})
        for output in self.status["outputs"]:
            if output["id"].startswith("0_10V"):
                output["voltage_setpoint"] = 0
        self.item = {**VIRTUAL_ITEM, "temperature_source": "mqtt/room"}
        self.registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                         "next_id": 2, "items": [self.item]}
        rule = {"source": self.item["source"], "signal": "climate.air_vpd_kpa", "direction": "lower",
                "target": 1.5, "band": 1, "delay_s": 0}
        self.config = {"revision": 3, "equipment": [], "fan_ports": [{"enabled": False, "name": "Unused"},
                       {"enabled": True, "name": "Outlet", "mode": "automatic",
                        "automation": {"fallback_percent": 25, "rules": [rule]}}]}
        self.equipment = {"format": "grova-core-equipment", "version": 1, "hardware_profile": STATUS["hardware_profile"],
                          "firmware_version": "founder-dev.old", "configuration": self.config}
        self.layout = {"version": 1, "revision": 1, "layout": {"hidden": ["humidity"], "wide": [], "order": [],
                                                              "sources": [], "sourceCards": []}}
        self.binding = {"id": "room", "signal": "climate.temperature_c"}
        self.live_binding = {**self.binding, "source": "mqtt/room"}
        self.routes = {api.STATUS_PATH: self.status,
                       api.DASHBOARD_LAYOUT_PATH: {"version": 1, "revision": 0, "layout": None},
                       api.EQUIPMENT_PATH: {**self.equipment, "firmware_version": STATUS["firmware_version"],
                                            "configuration": {"revision": 7, "equipment": [], "fan_ports": []}},
                       api.VIRTUAL_SENSORS_PATH: {**self.registry, "next_id": 8, "items": []}}

    def save(self, **options):
        receipt = dict(cube_id=BOARD, boot_session_id="ab"*8, firmware_version=self.equipment["firmware_version"],
                       firmware_elf_sha256="be"*32, equipment_revision=3, virtual_sensors_revision=1,
                       dashboard_layout_revision=self.layout["revision"], equipment_sha256=bundles.json_digest(self.config),
                       virtual_sensors_sha256=bundles.json_digest(self.registry),
                       dashboard_layout_sha256=bundles.dashboard_layout_digest(self.layout), **options)
        bundles.write_backup(self.archive, receipt, self.equipment, self.registry, self.layout)

    def test_cli_follows_one_scope_at_a_time_without_replaying_commands(self):
        self.save(mqtt_inputs=[self.binding], schedule_timezone="Europe/Berlin")
        original = self.archive.read_bytes()
        steps = [("mqtt_inputs", bundles.MANIFEST), ("virtual_sensors", bundles.VIRTUAL),
                 ("schedule_timezone", bundles.MANIFEST), ("equipment", bundles.EQUIPMENT),
                 ("dashboard_layout", bundles.DASHBOARD)]
        with endpoint(self.routes, self.boot) as (origin, requests):
            for index in range(len(steps) + 1):
                result = subprocess.run([sys.executable, preview.__file__, str(self.archive), origin, "--restore-plan"],
                                        capture_output=True, text=True, timeout=15)
                self.assertEqual(result.returncode, int(index < 2), result.stderr)
                report = json.loads(result.stdout)
                plan = report["restore_plan"]
                self.assertTrue(plan["read_only"])
                self.assertEqual(plan["blockers"], [])
                self.assertEqual(plan["differences"], [scope for scope, _ in steps[index:]])
                self.assertEqual(report["compatible"], index >= 2)
                self.assertEqual([r[1] for r in requests if r[0] == "GET"],
                                 [api.STATUS_PATH, api.DASHBOARD_LAYOUT_PATH, api.EQUIPMENT_PATH,
                                  api.VIRTUAL_SENSORS_PATH, api.DASHBOARD_LAYOUT_PATH, api.STATUS_PATH])
                self.assertEqual([r[1] for r in requests if r[0] == "POST"],
                                 [api.RESTORE_PREVIEW_PATH] * (2 if index < 2 else 3))
                requests.clear()
                if index == len(steps):
                    self.assertEqual(plan["status"], "matches")
                    self.assertIsNone(plan["review_next"])
                    break
                scope, member = steps[index]
                self.assertEqual(plan["status"], "review")
                self.assertEqual(plan["review_next"], {"scope": scope, "source": member})
                # Only the fixture advances. The CLI may never submit a control request.
                if scope == "mqtt_inputs":
                    self.status["mqtt"]["inputs"] = [self.live_binding]
                elif scope == "virtual_sensors":
                    self.routes[api.VIRTUAL_SENSORS_PATH]["items"] = [self.item]
                    self.status["virtual_sensors"]["revision"] += 1
                elif scope == "schedule_timezone":
                    self.status["schedule_timezone"] = "Europe/Berlin"
                elif scope == "equipment":
                    self.routes[api.EQUIPMENT_PATH]["configuration"] = {**self.config, "revision": 8}
                    self.status["equipment_revision"] = 8
                else:
                    self.routes[api.DASHBOARD_LAYOUT_PATH] = {**self.layout, "revision": 9}
        self.assertEqual(self.archive.read_bytes(), original)

    def test_pause_and_identity_required_on_both_reads(self):
        self.save(mqtt_inputs=[self.binding])
        variants = [{"rest_mode": {"enabled": False}}, {"schedule_resume_pending": True},
                    {"schedule_run_enabled": True}, {"pause_save_failed": True}, {"pause_save_failed": 0},
                    {"equipment_settings_ok": False}, {"virtual_sensors": {"revision": 4, "settings_ok": False}},
                    {"firmware_elf_sha256": None}, {"firmware_version": ""}, {"fan2": {"current_pct": 1}},
                    {"outputs": STATUS["outputs"]}]
        changes = [{"boot_session_id": "01" * 8}, {"equipment_revision": 9},
                   {"virtual_sensors": {"revision": 5, "settings_ok": True}},
                   {"mqtt": {"inputs_ok": True, "inputs": [self.live_binding]}}]
        for key in ("voltage_setpoint", "percent"):
            rows = deepcopy(self.status["outputs"])
            rows[0][key] = 0.1
            variants.append({"outputs": rows})
        with endpoint(self.routes, self.boot) as (origin, requests):
            for change in variants:
                other = {**self.status, **change}
                with (self.subTest(before=change), patch.object(preview, "get_status", return_value=other),
                      self.assertRaises(ValueError)):
                    preview.preview_configuration(self.archive, origin, restore_plan=True)
                self.assertEqual(requests, [])
            for change in variants + changes:
                other = {**self.status, **change}
                with (self.subTest(after=change), patch.object(preview, "get_status", side_effect=[self.status, other]),
                      self.assertRaises(ValueError)):
                    preview.preview_configuration(self.archive, origin, restore_plan=True)
                requests.clear()

    def test_reject_wrong_equipment_export_and_changed_implicit_mqtt_bindings(self):
        self.save()
        with endpoint(self.routes, self.boot) as (origin, requests):
            live = self.routes[api.EQUIPMENT_PATH]
            for change in ({"configuration": {**self.config, "revision": 8}}, {"firmware_version": "other"},
                           {"password": "private"}, {"configuration": {**self.config, "revision": 7, "unexpected": True}}):
                self.routes[api.EQUIPMENT_PATH] = {**live, **change}
                with self.assertRaises(ValueError):
                    preview.preview_configuration(self.archive, origin, restore_plan=True)
                self.assertFalse(any(r[0] == "POST" for r in requests))
            self.routes[api.EQUIPMENT_PATH] = live
            last = {**self.status, "mqtt": {"inputs_ok": True, "inputs": [self.live_binding]}}
            with (patch.object(preview, "get_status", side_effect=[self.status, last]),
                  self.assertRaisesRegex(ValueError, "MQTT bindings changed")):
                preview.preview_configuration(self.archive, origin, restore_plan=True)

    def test_registry_or_binding_restore_must_not_drop_the_only_rule_dependency(self):
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.routes[api.VIRTUAL_SENSORS_PATH]["items"] = [self.item]
        with endpoint(self.routes, self.boot) as (origin, requests):
            for options in ({"mqtt_inputs": []}, {"mqtt_inputs": [{**self.binding, "signal": "light.lux"}]}, {}):
                self.save(**options)
                result = subprocess.run([sys.executable, preview.__file__, str(self.archive), origin, "--restore-plan"],
                                        capture_output=True, text=True, timeout=15)
                self.assertEqual(result.returncode, int(bool(options)), result.stderr)
                report = json.loads(result.stdout)
                self.assertTrue(report["compatible"])  # Firmware checks the current inputs.
                plan = report["restore_plan"]
                if options:
                    self.assertEqual(plan["status"], "blocked")
                    self.assertIsNone(plan["review_next"])
                    self.assertEqual(plan["blockers"], [{"missing_binding": "mqtt/room",
                                                         "required_signal": "climate.temperature_c"}])
                else:
                    self.assertEqual(plan["review_next"]["scope"], "equipment")
            self.registry["items"] = []
            self.save()
            report = preview.preview_configuration(self.archive, origin, restore_plan=True)
            self.assertTrue(report["compatible"])
            self.assertEqual(report["restore_plan"]["blockers"], [{"missing_definition": self.item["source"]}])
            self.assertIsNone(report["restore_plan"]["review_next"])
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_indirect_dependencies_and_omitted_scopes(self):
        sensor = {"temperature_source": "mqtt/temp", "humidity_source": "mqtt/rh",
                  "margin": {"surface_temperature_source": "mqtt/surface"},
                  "leaf_vpd": {"temperature_source": "mqtt/leaf"},
                  "co2_comparison": {"source": "mqtt/gas", "reference_source": "mqtt/othergas"},
                  "drying_potential": {"pressure_source": "mqtt/localp", "reference_pressure_source": "mqtt/refp"}}
        required = planner.mqtt_sensor_requirements({"items": [sensor]},
                                                   {"temperature_source": "mqtt/temp", "humidity_source": "mqtt/room"})
        self.assertEqual(required, {(key, "climate." + signal)
                                    for keys, signal in (("temp surface leaf", "temperature_c"), ("rh room", "humidity_pct"),
                                                         ("gas othergas", "co2_ppm"), ("localp refp", "pressure_hpa"))
                                    for key in keys.split()})
        self.layout = {"version": 1, "revision": 0, "layout": None}
        self.save()
        del self.routes[api.DASHBOARD_LAYOUT_PATH]
        with endpoint(self.routes, self.boot) as (origin, requests):
            plan = preview.preview_configuration(self.archive, origin, restore_plan=True)["restore_plan"]
            self.assertEqual(plan["differences"], ["virtual_sensors", "equipment"])
            self.assertEqual(plan["status"], "blocked")
            self.assertNotIn(("GET", api.DASHBOARD_LAYOUT_PATH), requests)


if __name__ == "__main__":
    unittest.main()
