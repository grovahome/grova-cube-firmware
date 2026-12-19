"""Order a manual same-Core restore review. This module never sends commands."""

import json
import os
from pathlib import Path
from tempfile import NamedTemporaryFile

from check_ota import idle_counters, local_record_evidence
from configuration_backup import DASHBOARD, EQUIPMENT, MANIFEST, VIRTUAL
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, exact_zero_readings, output_ports, reported_analog_setpoints,
                         reports_all_outputs_off)


def require_paused_target(status):
    rest = status.get("rest_mode")
    if (not isinstance(rest, dict) or rest.get("enabled") is not True or
            any(status.get(key) is not False for key in
                ("pause_save_failed", "schedule_resume_pending", "schedule_run_enabled")) or
            not reports_all_outputs_off(status) or
            not exact_zero_readings(reported_analog_setpoints(status), FOUNDER_ANALOG_OUTPUT_IDS)):
        raise ValueError("Restore plan requires saved Pause, seven zero duties and both analog setpoints at zero")
    if (status.get("equipment_settings_ok") is not True or status["virtual_sensors"].get("settings_ok") is not True or
            not status.get("firmware_version") or not status.get("firmware_elf_sha256")):
        raise ValueError("Restore plan requires readable equipment, sensors and firmware identity")
    # Older firmware may omit both groups. Once usage is reported, require
    # all seven ports and the independent timer before staging any scope.
    evidence = {}
    if any("commanded_usage_since_boot" in row for row in output_ports(status).values()):
        evidence["idle_counters"] = idle_counters(status, live=True)
    if "pump_records" in status:
        evidence["pump_records"] = local_record_evidence(status)["pump_records"]
    return evidence


def mqtt_climate_uses(sensors, climate_inputs):
    """Index fixed and named climate inputs by the exact MQTT binding."""
    required = {}

    def add(row, field, signal):
        source = row.get(field, "")
        if source.startswith("mqtt/"):
            required.setdefault((source[5:], "climate." + signal), set()).add(owner)

    for row in [*sensors["items"], climate_inputs or {}]:
        owner = row.get("source", "climate_inputs")
        add(row, "temperature_source", "temperature_c")
        add(row, "humidity_source", "humidity_pct")
        add(row.get("margin", {}), "surface_temperature_source", "temperature_c")
        add(row.get("leaf_vpd", {}), "temperature_source", "temperature_c")
        for field in ("source", "reference_source"):
            add(row.get("co2_comparison", {}), field, "co2_ppm")
        for field in ("pressure_source", "reference_pressure_source"):
            add(row.get("drying_potential", {}), field, "pressure_hpa")
    return required


def mqtt_sensor_requirements(sensors, climate_inputs):
    return set(mqtt_climate_uses(sensors, climate_inputs))


def scope_differences(report, saved, current, sensors, installed, layout, current_layout):
    order = ("mqtt_inputs", "virtual_sensors", "climate_inputs", "climate_targets", "rtc_enabled",
             "schedule_timezone", "equipment", "dashboard_layout", "display_geometry", "saved_ota_hostname_prefix",
             "history_limit")
    changed = {key for key in order if key in report and not report[key]["matches"]}
    # Founder preserves a larger next_id across a restore to avoid reusing identifiers.
    if installed["next_id"] < sensors["next_id"] or installed["items"] != sensors["items"]:
        changed.add("virtual_sensors")
    if any(saved[key] != current[key] for key in ("equipment", "fan_ports")):
        changed.add("equipment")
    if layout is not None and layout != current_layout:
        changed.add("dashboard_layout")
    return [scope for scope in order if scope in changed]


def preview_space(space, scope):
    fields = {"record_bytes", "minimum_entries", "free_entries"}
    extra = 0
    if isinstance(space, dict) and "initial_budget_entries" in space:
        extra = space["initial_budget_entries"]
        if scope != "equipment" or type(extra) is not int or extra != 6:
            raise ValueError("Invalid NVS entry count for initial pump budget")
        fields.add("initial_budget_entries")
    if (not isinstance(space, dict) or set(space) != fields or
            any(type(space[key]) is not int or not 0 < space[key] <= 16384
                for key in ("record_bytes", "minimum_entries")) or
            space["minimum_entries"] != 2 + (space["record_bytes"] + 31) // 32 + extra):
        raise ValueError("Invalid NVS record size in restore preview")
    free = space["free_entries"]
    if free is not None and (type(free) is not int or not 0 <= free < 2**32):
        raise ValueError("Invalid NVS entry count in restore preview")
    return space


def virtual_signals(item):
    """Match namedSample for a validated definition, independent of live reading quality."""
    signals = {"climate.air_vpd_kpa", "climate.dew_point_c", "climate.absolute_humidity_g_m3",
               "climate.wet_bulb_estimated_c", "climate.saturation_vapor_pressure_kpa",
               "climate.vapor_pressure_kpa"}
    if "margin" in item:
        signals.add("climate.dew_point_margin_k")
    if "comparison_reference_id" in item:
        signals.update(("climate.temperature_difference_k", "climate.humidity_difference_pp"))
    if "co2_comparison" in item:
        signals.add("climate.co2_difference_ppm")
    if "leaf_vpd" in item:
        measured = item["leaf_vpd"]["mode"] in ("measured", "measured_named_air")
        signals.add("climate.leaf_vpd_kpa" if measured else "climate.leaf_vpd_estimated_kpa")
    if "drying_potential" in item:
        measured = item["drying_potential"]["pressure_mode"] == "measured"
        signals.add("climate.drying_potential_g_kg" if measured else "climate.drying_potential_estimated_g_kg")
    return signals


def virtual_rule_blockers(requirements, sensors):
    # The installed registry may provide a signal that the proposed replacement loses.
    if not requirements:
        return []
    available = {item["source"]: virtual_signals(item) for item in sensors["items"]}
    missing = {source for source, _ in requirements} - available.keys()
    blockers = [{"missing_definition": source} for source in sorted(missing)]
    for source, signal in sorted(requirements):
        if source in available and signal not in available[source]:
            blockers.append({"missing_virtual_signal": source, "required_signal": signal})
    return blockers


def plan_review(differences, virtual_blockers, required_mqtt, bindings, previews=None):
    blockers = list(virtual_blockers)
    available = {row["id"]: row["signal"] for row in bindings or []}
    for key, signal in sorted(required_mqtt):
        if available.get(key) != signal:
            blockers.append({"missing_binding": "mqtt/" + key, "required_signal": signal})
    # Measurements are only meaningful for the next write. A previous
    # step can consume or release entries. Re-read after every change.
    if differences and previews:
        scope = differences[0]
        space = previews.get(scope, {}).get("nvs")
        if space and (space["free_entries"] is None or space["free_entries"] < space["minimum_entries"]):
            blockers.append({"scope": scope, "nvs": "unavailable" if space["free_entries"] is None else "insufficient"})
    plan = {"read_only": True, "differences": differences, "blockers": blockers, "review_next": None}
    if blockers:
        plan["status"] = "blocked"
    elif differences:
        scope = differences[0]
        member = {"virtual_sensors": VIRTUAL, "equipment": EQUIPMENT, "dashboard_layout": DASHBOARD}.get(scope)
        plan["status"] = "review"
        plan["review_next"] = {"scope": scope, "source": member or MANIFEST}
    else:
        plan["status"] = "matches"
    return plan


def stage_next(path, report, manifest, current, equipment, sensors, layout):
    """Expose one reviewed scope, using only the already verified in-memory objects."""
    plan = report["restore_plan"]
    if plan["status"] != "review" or plan["blockers"]:
        raise ValueError("No unblocked restore step is available")
    scope = plan["review_next"]["scope"]
    previews = report["controller_previews"]
    if scope in ("equipment", "virtual_sensors", "dashboard_layout"):
        if "validated_revision" not in previews[scope]:
            raise ValueError("Next restore scope did not pass firmware validation")
        if scope == "equipment":
            config = equipment["configuration"]
            if "schema" not in config or len(config["fan_ports"]) != 2:
                raise ValueError("Dashboard restore requires an equipment schema and both fan ports")
            document, limit = equipment, 16384
        elif scope == "virtual_sensors":
            document, limit = sensors, 8192
        else:
            document, limit = {"format": "grova-dashboard-layout", "version": 1, "layout": layout}, 12288
    elif scope == "mqtt_inputs":
        document = {"format": "grova-mqtt-inputs", "version": 1, "cube_id": report["cube_id"],
                    "inputs": manifest[scope]}
        limit = 2048
    elif scope in ("climate_inputs", "climate_targets", "rtc_enabled", "schedule_timezone",
                   "display_geometry", "saved_ota_hostname_prefix", "history_limit"):
        document = {"format": "grova-restore-setting", "version": 1, "scope": scope,
                    "cube_id": report["cube_id"], "boot_session_id": report["boot_session_id"],
                    "expected_revision": current["equipment_revision"],
                    "expected_dependency_revision": current["virtual_sensors"]["revision"],
                    "expected": report[scope]["current"], "value": manifest[scope]}
        limit = 2048
    else:
        raise ValueError("Unsupported restore scope")
    payload = json.dumps(document, separators=(",", ":"), ensure_ascii=False, allow_nan=False).encode("utf-8")
    if len(payload) > limit:
        raise ValueError("Restore file exceeds the dashboard limit")
    if path.suffix.lower() != ".json":
        raise ValueError("Restore file must use a new .json name")
    pending = None
    try:
        with NamedTemporaryFile(dir=path.parent, prefix=".grova-step-", delete=False) as temporary:
            pending = Path(temporary.name)
            temporary.write(payload)
            temporary.flush()
            os.fsync(temporary.fileno())
        with pending.open("rb") as staged:
            if staged.read(len(payload) + 1) != payload:
                raise ValueError("Restore file readback failed")
        os.link(pending, path)
    finally:
        if pending is not None:
            pending.unlink(missing_ok=True)
    return {"scope": scope, "format": document["format"], "bytes": len(payload)}
