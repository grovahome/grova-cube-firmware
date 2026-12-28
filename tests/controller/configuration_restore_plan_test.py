"""Exercise the read-only restore planner against local Founder fixtures."""

from copy import deepcopy
import json
import os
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
                           optional_settings_checks={"climate_inputs": True}, virtual_climate={"input_mode": "auto"},
                           mqtt={"inputs_ok": True, "inputs": []})
        for output in self.status["outputs"]:
            if output["id"].startswith("0_10V"):
                output["voltage_setpoint"] = 0
        self.item = {**VIRTUAL_ITEM, "temperature_source": "mqtt/room"}
        self.registry = {"format": "grova-virtual-climate", "version": 1, "controller": BOARD.removeprefix("grova-core-"),
                         "next_id": 2, "items": [self.item]}
        rule = {"source": self.item["source"], "signal": "climate.air_vpd_kpa", "direction": "lower",
                "target": 1.5, "band": 1, "delay_s": 0}
        self.config = {"schema": 8, "revision": 3, "equipment": [], "fan_ports": [{"enabled": False, "name": "Unused"},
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

    def test_restore_checks_timing_and_each_possible_distance_source(self):
        source = "mqtt/yard"
        policy = dict(quorum=1, sources=[source, "VL53L0X@ch0/0x29"])
        rule = dict(source=source, signal="distance.mm", source_policy=policy, target=2000)
        config = dict(equipment=[], fan_ports=[dict(automation=dict(rules=[rule]))])
        self.assertIn(("yard", "distance.mm"), preview.mqtt_rule_references(config))
        policy["quorum"] = 2
        with self.assertRaisesRegex(ValueError, "known sample times"):
            preview.mqtt_rule_references(config)
        policy["quorum"] = 1
        rule["curve"] = [{"input": 29}]
        with self.assertRaisesRegex(ValueError, "outside sensor range"):
            preview.mqtt_rule_references(config)

    def test_distance_and_uv_input_bindings_survive_backup(self):
        bindings = [{"id": "range", "signal": "distance.mm"}, self.binding, {"id": "uv", "signal": "light.uv_index"}]
        live = [{"source": "mqtt/" + row["id"], **row} for row in reversed(bindings)]
        self.save(mqtt_inputs=bundles.read_mqtt_inputs({"mqtt": {"inputs_ok": True, "inputs": live}}))
        manifest, *_ = bundles.read_verified_backup(self.archive)
        self.assertEqual(manifest["mqtt_inputs"], bindings)
        for wrong in ("distance.cm", "light.uv", [], None):
            with self.subTest(wrong=wrong), self.assertRaises(ValueError):
                bundles.validate_mqtt_inputs([dict(id="range", signal=wrong)])

    def test_named_leaf_air_checks_both_edges_and_parent_identity(self):
        def zone(number, **extra):
            return {**VIRTUAL_ITEM, "id": number, "source": f"virtual/001122AABBCC/{number}",
                    "name": f"Zone {number}", **extra}

        def margin(parent):
            return {"surface_temperature_source": VIRTUAL_ITEM["temperature_source"],
                    "surface_signal": "climate.temperature_c", "dew_point_source_id": parent,
                    "dew_point_signal": "climate.dew_point_c"}

        air = {"mode": "estimated_named_air", "offset_k": -1, "vapor_pressure_source_id": 1,
               "vapor_pressure_signal": "climate.vapor_pressure_kpa"}
        linked = zone(2, leaf_vpd=air)
        registry = {**self.registry, "version": 7, "next_id": 5,
                    "items": [zone(3, margin=margin(2), leaf_vpd=air), linked, zone(1)]}
        self.assertTrue(bundles.virtual_sensor_digest(registry, BOARD))
        for rows in ([linked], [zone(1, margin=margin(2)), linked], [*registry["items"], zone(4, margin=margin(3))],
                     [zone(1), zone(2, leaf_vpd={**air, "vapor_pressure_signal": "climate.air_vpd_kpa"})],
                     [zone(1), zone(2, leaf_vpd={**air, "vapor_pressure_source_id": True})]):
            with self.assertRaises(ValueError):
                bundles.virtual_sensor_digest({**registry, "items": rows}, BOARD)
        requirements = {(linked["source"], "climate.leaf_vpd_estimated_kpa")}
        for change in ({"humidity_source": "SHT4x@ch5/0x44"},
                       {"token_low": 15, "source": "virtual/000000000000000F/1"}):
            altered = deepcopy(registry)
            altered["items"][2].update(change)
            self.assertTrue(bundles.virtual_sensor_digest(altered, BOARD))
            missing, changed = preview.virtual_rule_conflicts(requirements, registry, altered)
            self.assertFalse(missing)
            self.assertEqual([row["source"] for row in changed], [linked["source"]])

    def test_restore_plan_checks_live_nvs_only_for_a_pending_write(self):
        self.save()
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.status["boot_nvs"] = dict(total_entries=630, used_entries=1, free_entries=629, namespace_count=1)
        path = self.archive.with_name("step.json")
        space = dict(record_bytes=8206, minimum_entries=259, free_entries=258)
        stats = {"dashboard_layout": space}
        self.routes[api.VIRTUAL_SENSORS_PATH] = self.registry
        self.routes[api.EQUIPMENT_PATH]["configuration"] = {**self.config, "revision": 7}
        with endpoint(self.routes, self.boot, preview_stats=stats) as (origin, _):
            def plan():
                return preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)
            for free in (258, 0, None):
                space["free_entries"] = free
                report = plan()
                self.assertEqual(report["restore_plan"]["status"], "blocked")
                self.assertEqual(report["restore_plan"]["blockers"][0]["scope"], "dashboard_layout")
                self.assertIsNone(report["staged"])
                self.assertFalse(path.exists())
            for field, value in (("free_entries", False), ("minimum_entries", 258), ("record_bytes", -1),
                                 ("record_bytes", 0), ("record_bytes", 2**32), ("free_entries", -1),
                                 ("extra", "private")):
                stats["dashboard_layout"] = {**space, field: value}
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, "NVS"):
                    plan()
                self.assertFalse(path.exists())
            space["free_entries"] = 259
            stats["dashboard_layout"] = space
            stats["equipment"] = {**space, "free_entries": 0}
            staged = plan()
            self.assertEqual(staged["staged"]["scope"], "dashboard_layout")
            self.assertEqual(staged["controller_previews"]["dashboard_layout"]["nvs"], space)
            self.assertTrue(path.exists())

    def test_first_budget_requires_both_additional_blobs(self):
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.routes[api.VIRTUAL_SENSORS_PATH] = self.registry
        self.save()
        space = dict(record_bytes=320, minimum_entries=18, initial_budget_entries=6, free_entries=17)
        stats = {"equipment": space}
        path = self.archive.with_name("step.json")
        with endpoint(self.routes, self.boot, preview_stats=stats) as (origin, _):
            def plan():
                return preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)
            self.assertEqual(plan()["restore_plan"]["blockers"], [{"scope": "equipment", "nvs": "insufficient"}])
            self.assertFalse(path.exists())
            for bad in (0, 3, 6.0, True, None):
                with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "NVS"):
                    planner.preview_space(dict(space, initial_budget_entries=bad), "equipment")
            with self.assertRaisesRegex(ValueError, "NVS"):
                planner.preview_space(space, "virtual_sensors")
            space["free_entries"] += 1
            self.assertEqual(plan()["staged"]["scope"], "equipment")

    def test_cli_follows_one_scope_at_a_time_without_replaying_commands(self):
        self.save(mqtt_inputs=[self.binding], schedule_timezone="Europe/Berlin")
        original = self.archive.read_bytes()
        steps = [("mqtt_inputs", bundles.MANIFEST), ("virtual_sensors", bundles.VIRTUAL),
                 ("schedule_timezone", bundles.MANIFEST), ("equipment", bundles.EQUIPMENT),
                 ("dashboard_layout", bundles.DASHBOARD)]
        with endpoint(self.routes, self.boot) as (origin, requests):
            for index in range(len(steps) + 1):
                path = self.archive.with_name(f"step-{index}.json")
                result = subprocess.run([sys.executable, preview.__file__, str(self.archive), origin, "--restore-plan",
                                         "--stage-next", str(path)],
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
                    self.assertIsNone(report["staged"])
                    self.assertFalse(path.exists())
                    break
                scope, member = steps[index]
                self.assertEqual(plan["status"], "review")
                self.assertEqual(plan["review_next"], {"scope": scope, "source": member})
                expected = {
                    "mqtt_inputs": dict(format="grova-mqtt-inputs", version=1, cube_id=BOARD, inputs=[self.binding]),
                    "virtual_sensors": self.registry,
                    "schedule_timezone": dict(format="grova-restore-setting", version=1, scope=scope, cube_id=BOARD,
                                              boot_session_id=self.boot, expected_revision=7, expected_dependency_revision=5,
                                              expected="UTC", value="Europe/Berlin"),
                    "equipment": self.equipment,
                    "dashboard_layout": dict(format="grova-dashboard-layout", version=1, layout=self.layout["layout"]),
                }[scope]
                self.assertEqual(json.loads(path.read_bytes()), expected)
                self.assertEqual(report["staged"], dict(scope=scope, format=expected["format"], bytes=path.stat().st_size))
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

    def test_each_system_scope_stages_only_its_own_precondition_and_value(self):
        self.routes[api.EQUIPMENT_PATH]["configuration"] = {**self.config, "revision": 7}
        self.routes[api.VIRTUAL_SENSORS_PATH]["items"] = [self.item]
        self.routes[api.DASHBOARD_LAYOUT_PATH] = self.layout
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.status["optional_settings_checks"]["targets"] = True
        self.status.update(targets={"temperature_c": 22, "humidity_pct": 60},
                           settings_checks={"clock": True}, rtc={"enabled": False},
                           ota_hostname_settings_ok=True, ota_hostname_prefix="",
                           display={"controller": "SSD1306", "rotation": 2, "offset": 0},
                           history_retention={"settings_ok": True, "limit": "live"})
        cases = {
            "climate_inputs": ({"mode": "auto"}, {"mode": "fixed", "temperature_source": "mqtt/room",
                                                   "humidity_source": self.item["humidity_source"]}),
            "climate_targets": (self.status["targets"], {"temperature_c": 21.5, "humidity_pct": 59}),
            "schedule_timezone": ("UTC", "Europe/Berlin"),
            "rtc_enabled": (False, True),
            "saved_ota_hostname_prefix": ("", "lab"),
            "display_geometry": (self.status["display"], {"controller": "SH1107", "rotation": 0, "offset": 1}),
            "history_limit": ("live", "monthly"),
        }
        with endpoint(self.routes, self.boot) as (origin, requests):
            for scope, (before, after) in cases.items():
                with self.subTest(scope=scope):
                    self.save(**{scope: after})
                    path = self.archive.with_name(scope + ".json")
                    report = preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)
                    self.assertEqual(report["restore_plan"]["differences"], [scope])
                    self.assertEqual(json.loads(path.read_bytes()), {
                        "format": "grova-restore-setting", "version": 1, "scope": scope, "cube_id": BOARD,
                        "boot_session_id": self.boot, "expected_revision": 7, "expected_dependency_revision": 4,
                        "expected": before, "value": after})
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_same_length_corruption_is_not_published(self):
        path = self.archive.with_suffix(".json")
        self.save(mqtt_inputs=[self.binding])
        sync = os.fsync

        def damaged_write(fd):
            os.lseek(fd, 0, os.SEEK_SET)
            os.write(fd, b"[")
            sync(fd)

        with endpoint(self.routes, self.boot) as (origin, _):
            with patch.object(planner.os, "fsync", side_effect=damaged_write), self.assertRaisesRegex(
                    ValueError, "readback"):
                preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)
        self.assertFalse(path.exists())
        self.assertFalse(list(path.parent.glob(".grova-step-*")))

    def test_staging_never_replaces_files_or_publishes_blocked_or_interrupted_steps(self):
        path = self.archive.with_suffix(".json")
        self.save(mqtt_inputs=[])
        with endpoint(self.routes, self.boot) as (origin, requests):
            def stage():
                return preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)

            with self.assertRaisesRegex(ValueError, "restore-plan"):
                preview.preview_configuration(self.archive, origin, stage_path=path)
            self.assertFalse(requests)
            self.assertIsNone(stage()["staged"])
            self.assertFalse(path.exists())
            self.save(mqtt_inputs=[self.binding])
            with patch.object(planner.os, "fsync", side_effect=OSError("disk full")), self.assertRaises(OSError):
                stage()
            self.assertFalse(path.exists())
            path.write_bytes(b"existing")
            with self.assertRaises(FileExistsError):
                stage()
            self.assertEqual(path.read_bytes(), b"existing")
            self.assertFalse(list(path.parent.glob(".grova-step-*")))
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_staging_checks_for_activity_between_paused_reads(self):
        self.save(mqtt_inputs=[self.binding])
        path = self.archive.with_name("review.json")
        before = deepcopy(self.status)
        before["pump_records"] = dict(manual_events=[1, 123], scheduled_runs=[3, 4], pump_budget=[1, 8])
        before["timed_digital_cutoff"] = dict(deadline_count=0, last_lag_us=0, max_lag_us=0)
        for row in [*before["outputs"], before["fan1"], before["fan2"]]:
            row["commanded_usage_since_boot"] = dict(starts=1, on_ms=100)

        with endpoint(self.routes, self.boot) as (origin, requests):
            def plan(after):
                with patch.object(preview, "get_status", side_effect=[before, after]):
                    return preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=path)

            started = deepcopy(before)
            next(row for row in started["outputs"] if row["id"] == "OUT5_1")["commanded_usage_since_boot"]["starts"] += 1
            missing = deepcopy(before)
            del missing["fan1"]["commanded_usage_since_boot"]
            expired = deepcopy(before)
            timing = dict(deadline_count=1, last_lag_us=0, max_lag_us=0)
            expired["timed_digital_cutoff"] = dict(timing, outputs={"OUT5_1": timing})
            for other in (started, missing, expired, self.status, {k: v for k, v in before.items() if k != "pump_records"},
                          dict(before, pump_records=dict(before["pump_records"], manual_events=[1, 124])),
                          dict(before, pump_records=dict(before["pump_records"], pump_budget=None))):
                with self.assertRaises(ValueError):
                    plan(other)
                self.assertFalse(path.exists())
            report = plan(deepcopy(before))
            self.assertTrue(path.is_file())
            self.assertTrue(report["restore_plan"]["idle_counters_unchanged"])
            self.assertTrue(report["restore_plan"]["pump_records_unchanged"])
            legacy = preview.preview_configuration(self.archive, origin, restore_plan=True)
            self.assertNotIn("idle_counters_unchanged", legacy["restore_plan"])
            self.assertNotIn("pump_records_unchanged", legacy["restore_plan"])
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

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

    def test_registry_restore_must_preserve_the_archived_rule_quantity(self):
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.registry["version"] = 7
        measured = {"mode": "measured", "temperature_source": "SHT4x@ch2/0x44",
                    "temperature_signal": "climate.temperature_c"}
        self.routes[api.VIRTUAL_SENSORS_PATH].update(version=7, items=[dict(self.item, leaf_vpd=measured)])
        rule = self.config["fan_ports"][1]["automation"]["rules"][0]
        rule["signal"] = "climate.leaf_vpd_kpa"
        staged = self.archive.with_name("sensor-step.json")
        with endpoint(self.routes, self.boot) as (origin, requests):
            # The source ID is identical but the archived rule requires measured leaf temperature.
            self.item["leaf_vpd"] = {"mode": "estimated", "offset_k": -1}
            self.save()
            review = preview.preview_configuration(self.archive, origin)
            self.assertFalse(review["compatible"])
            self.assertIn("Obtain a same-Core sensor backup", review["next_step"])
            report = preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=staged)
            plan = report["restore_plan"]
            self.assertEqual(plan["status"], "blocked")
            self.assertEqual(plan["blockers"], [{"missing_virtual_signal": rule["source"],
                                                 "required_signal": rule["signal"]}])
            self.assertEqual(review["virtual_rule_blockers"], plan["blockers"])
            self.assertIsNone(plan["review_next"])
            self.assertIsNone(report["staged"])
            self.assertFalse(staged.exists())
            rule["signal"] = "climate.leaf_vpd_estimated_kpa"
            self.save()
            report = preview.preview_configuration(self.archive, origin, restore_plan=True, stage_path=staged)
            self.assertEqual(report["restore_plan"]["review_next"]["scope"], "virtual_sensors")
            self.assertEqual(json.loads(staged.read_text(encoding="utf-8")), self.registry)
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_rule_quantities_follow_the_archived_sensor_options(self):
        source = self.item["source"]
        base = {"climate.air_vpd_kpa", "climate.dew_point_c", "climate.absolute_humidity_g_m3",
                "climate.wet_bulb_estimated_c", "climate.vapor_pressure_kpa", "climate.saturation_vapor_pressure_kpa"}
        options = [
            ({"margin": {}}, {"climate.dew_point_margin_k"}),
            ({"comparison_reference_id": 2}, {"climate.temperature_difference_k", "climate.humidity_difference_pp"}),
            ({"co2_comparison": {}}, {"climate.co2_difference_ppm"}),
            ({"drying_potential": {"pressure_mode": "standard"}}, {"climate.drying_potential_estimated_g_kg"}),
            ({"drying_potential": {"pressure_mode": "measured"}}, {"climate.drying_potential_g_kg"}),
            ({"leaf_vpd": {"mode": "estimated"}}, {"climate.leaf_vpd_estimated_kpa"}),
            ({"leaf_vpd": {"mode": "estimated_named_air"}}, {"climate.leaf_vpd_estimated_kpa"}),
            ({"leaf_vpd": {"mode": "measured"}}, {"climate.leaf_vpd_kpa"}),
            ({"leaf_vpd": {"mode": "measured_named_air"}}, {"climate.leaf_vpd_kpa"}),
        ]
        signals = base.union(*(extra for _, extra in options))
        self.assertEqual(len(signals), 14)
        requirements = {(source, signal) for signal in signals}
        for fields, extra in [({}, set()), *options]:
            with self.subTest(fields=fields):
                registry = {"items": [{**self.item, **fields}]}
                blockers = planner.virtual_rule_blockers(requirements, registry)
                self.assertEqual([row["required_signal"] for row in blockers], sorted(signals - base - extra))
        self.assertEqual(planner.virtual_rule_blockers(requirements, {"items": []}), [{"missing_definition": source}])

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

    def test_climate_timing_warnings_do_not_change_direct_mqtt_rule_compatibility(self):
        self.status["mqtt"]["inputs"] = [self.live_binding]
        self.routes[api.VIRTUAL_SENSORS_PATH]["items"] = [self.item]
        self.save()
        with endpoint(self.routes, self.boot) as (origin, requests):
            report = preview.preview_configuration(self.archive, origin, restore_plan=True)
            plan = report["restore_plan"]
            self.assertTrue(report["compatible"])
            self.assertEqual(plan["status"], "review")
            self.assertEqual(plan["blockers"], [])
            self.assertEqual(plan["mqtt_climate_timing"]["inputs"], [
                {"source": "mqtt/room", "signal": "climate.temperature_c", "used_by": [self.item["source"]]}])
            self.assertEqual(plan["mqtt_climate_timing"]["timestamp_resolution_ms"], 1000)
            self.assertIn("exact sample times", plan["mqtt_climate_timing"]["warning"])
            self.item["temperature_source"] = VIRTUAL_ITEM["temperature_source"]
            rule = self.config["fan_ports"][1]["automation"]["rules"][0]
            rule.update(source="mqtt/room", signal="climate.temperature_c")
            self.save()
            direct = preview.preview_configuration(self.archive, origin, restore_plan=True)
            self.assertTrue(direct["compatible"])
            self.assertNotIn("mqtt_climate_timing", direct["restore_plan"])
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_mqtt_replacement_must_preserve_climate_sources_omitted_from_the_zip(self):
        self.status["mqtt"]["inputs"] = [self.live_binding, {
            "id": "rh", "source": "mqtt/rh", "signal": "climate.humidity_pct"}]
        self.status["virtual_climate"] = {"input_mode": "fixed", "temperature_source": "mqtt/room",
                                          "humidity_source": "mqtt/rh"}
        self.save(mqtt_inputs=[self.binding])
        with endpoint(self.routes, self.boot) as (origin, requests):
            report = preview.preview_configuration(self.archive, origin, restore_plan=True)
            plan = report["restore_plan"]
            self.assertEqual(plan["status"], "blocked")
            self.assertIsNone(plan["review_next"])
            self.assertEqual(plan["blockers"], [{"missing_binding": "mqtt/rh", "required_signal": "climate.humidity_pct"}])
            self.assertEqual(plan["mqtt_climate_timing"]["inputs"], [
                {"source": "mqtt/rh", "signal": "climate.humidity_pct", "used_by": ["climate_inputs"]},
                {"source": "mqtt/room", "signal": "climate.temperature_c",
                 "used_by": ["climate_inputs", self.item["source"]]}])
            self.assertNotIn("climate_inputs", report)
            last = {**self.status, "virtual_climate": {"input_mode": "auto"}}
            with (patch.object(preview, "get_status", side_effect=[self.status, last]),
                  self.assertRaisesRegex(ValueError, "Climate inputs changed")):
                preview.preview_configuration(self.archive, origin, restore_plan=True)
            self.status["optional_settings_checks"]["climate_inputs"] = False
            with self.assertRaisesRegex(ValueError, "Climate input settings"):
                preview.preview_configuration(self.archive, origin, restore_plan=True)
            # Ordinary preview remains compatible with older firmware.
            preview.preview_configuration(self.archive, origin)
            self.status["optional_settings_checks"]["climate_inputs"] = True
            self.save(mqtt_inputs=[self.binding], climate_inputs={"mode": "auto"})
            plan = preview.preview_configuration(self.archive, origin, restore_plan=True)["restore_plan"]
            self.assertEqual(plan["status"], "review")
            self.assertEqual(plan["blockers"], [])
            self.assertTrue(all(r[0] == "GET" or r[1] == api.RESTORE_PREVIEW_PATH for r in requests))

    def test_history_limit_restore_plan_requires_stable_policy(self):
        self.save(history_limit="weekly", schedule_timezone="UTC")
        self.status["history_retention"] = {"limit": "live", "settings_ok": True}
        self.status["mqtt"]["inputs"] = [self.live_binding]
        with endpoint(self.routes, self.boot) as (origin, requests):
            report = preview.preview_configuration(self.archive, origin, restore_plan=True)
            self.assertEqual(report["history_limit"], {"current": "live", "archived": "weekly", "matches": False})
            self.assertEqual(report["restore_plan"]["differences"],
                             ["virtual_sensors", "equipment", "dashboard_layout", "history_limit"])
            last = dict(self.status, history_retention={"limit": "weekly", "settings_ok": True})
            with (patch.object(preview, "get_status", side_effect=[self.status, last]),
                  self.assertRaisesRegex(ValueError, "retention changed")):
                preview.preview_configuration(self.archive, origin)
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
