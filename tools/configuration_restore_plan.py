"""Order a manual same-Core restore review. This module never sends commands."""

from configuration_backup import DASHBOARD, EQUIPMENT, MANIFEST, VIRTUAL
from record_soak import (FOUNDER_ANALOG_OUTPUT_IDS, exact_zero_readings, reported_analog_setpoints,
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


def mqtt_sensor_requirements(sensors, climate_inputs):
    """Include indirect MQTT inputs even if a rule refers only to a virtual ID."""
    required = set()

    def add(row, field, signal):
        source = row.get(field, "")
        if source.startswith("mqtt/"):
            required.add((source[5:], "climate." + signal))

    for row in [*sensors["items"], climate_inputs or {}]:
        add(row, "temperature_source", "temperature_c")
        add(row, "humidity_source", "humidity_pct")
        add(row.get("margin", {}), "surface_temperature_source", "temperature_c")
        add(row.get("leaf_vpd", {}), "temperature_source", "temperature_c")
        for field in ("source", "reference_source"):
            add(row.get("co2_comparison", {}), field, "co2_ppm")
        for field in ("pressure_source", "reference_pressure_source"):
            add(row.get("drying_potential", {}), field, "pressure_hpa")
    return required


def scope_differences(report, saved, current, sensors, installed, layout, current_layout):
    order = ("mqtt_inputs", "virtual_sensors", "climate_inputs", "climate_targets", "rtc_enabled",
             "schedule_timezone", "equipment", "dashboard_layout", "display_geometry", "saved_ota_hostname_prefix")
    changed = {key for key in order if key in report and not report[key]["matches"]}
    # Founder preserves a larger next_id across a restore to avoid reusing identifiers.
    if installed["next_id"] < sensors["next_id"] or installed["items"] != sensors["items"]:
        changed.add("virtual_sensors")
    if any(saved[key] != current[key] for key in ("equipment", "fan_ports")):
        changed.add("equipment")
    if layout is not None and layout != current_layout:
        changed.add("dashboard_layout")
    return [scope for scope in order if scope in changed]


def plan_review(differences, missing_definitions, required_mqtt, bindings):
    # Check what would remain AFTER the proposed scopes. Restoring a whole registry
    # can drop the only existing definition of a source used by an archived rule.
    blockers = [{"missing_definition": source} for source in sorted(missing_definitions)]
    available = {row["id"]: row["signal"] for row in bindings or []}
    for key, signal in sorted(required_mqtt):
        if available.get(key) != signal:
            blockers.append({"missing_binding": "mqtt/" + key, "required_signal": signal})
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
