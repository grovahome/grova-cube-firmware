"""Check a saved configuration archive against its original Founder's current firmware."""

import argparse
from http.client import HTTPException
import json
from pathlib import Path
from zipfile import BadZipFile

from bench_identity import fixture_identity
from founder_sensor_contract import SENSOR_BOUNDS, check_policy_timing
from firmware_image import valid_elf_fingerprint
from check_ota import (BACKUP_MAX_BYTES, DASHBOARD_LAYOUT_MAX_BYTES, DASHBOARD_LAYOUT_PATH, EQUIPMENT_PATH,
                       RESTORE_PREVIEW_PATH, VIRTUAL_SENSORS_PATH, get_status, request_json)
from configuration_backup import (
    check_receipt, dashboard_layout_digest, read_climate_inputs, read_climate_targets, read_display_geometry,
    read_history_limit, read_hostname_prefix, read_mqtt_inputs, read_rtc_enabled, read_schedule_timezone, read_verified_backup,
    validate_equipment_export, virtual_sensor_digest,
)
from configuration_restore_plan import (mqtt_climate_uses, plan_review, preview_space, require_paused_target,
                                        scope_differences, stage_next, virtual_rule_blockers)
from record_soak import BOOT_SESSION_HEX, FOUNDER_PROFILE, UINT32_MAX, equipment_digest


def checkpoint(status, board_id):
    if (not isinstance(status, dict) or status.get("cube_id") != board_id or
            status.get("hardware_profile") != FOUNDER_PROFILE):
        raise ValueError("Backup and target must identify the same Founder controller")
    boot = status.get("boot_session_id")
    virtual = status.get("virtual_sensors")
    equipment = status.get("equipment_revision")
    sensors = virtual.get("revision") if isinstance(virtual, dict) else None
    if (not isinstance(boot, str) or not BOOT_SESSION_HEX.fullmatch(boot) or
            any(type(value) is not int or not 0 <= value <= UINT32_MAX for value in (equipment, sensors))):
        raise ValueError("Controller must report its boot session and both current revisions")
    # Compare the target with itself. A backup may predate a firmware upgrade.
    identity = fixture_identity(status)
    if "firmware_version" in status:
        version = status["firmware_version"]
        if not isinstance(version, str) or not version.strip():
            raise ValueError("Invalid target firmware version")
        identity["firmware_version"] = version
    if "firmware_elf_sha256" in status:
        fingerprint = status["firmware_elf_sha256"]
        if not valid_elf_fingerprint(fingerprint):
            raise ValueError("Invalid target ELF fingerprint")
        identity["firmware_elf_sha256"] = fingerprint.lower()
    return boot, equipment, sensors, identity


def virtual_rule_inputs(item, signal, items):
    # Match the per-signal locks in founderVirtualSensors. References use the
    # numeric ID inside one registry, but a different token denotes a new source.
    def inputs(row):
        return row["source"], row["temperature_source"], row["humidity_source"]

    option = reference = None
    if signal == "climate.dew_point_margin_k":
        option = item.get("margin")
        if option:
            reference = option["dew_point_source_id"]
    elif signal in ("climate.leaf_vpd_kpa", "climate.leaf_vpd_estimated_kpa"):
        option = item.get("leaf_vpd")
        if option:
            reference = option.get("vapor_pressure_source_id")
    elif signal == "climate.co2_difference_ppm":
        option = item.get("co2_comparison")
    elif signal in ("climate.temperature_difference_k", "climate.humidity_difference_pp"):
        reference = item.get("comparison_reference_id")
    elif signal in ("climate.drying_potential_g_kg", "climate.drying_potential_estimated_g_kg"):
        reference = item.get("comparison_reference_id")
        option = item.get("drying_potential")
    # Both registries have passed virtual_sensor_digest, including reference checks.
    paired = None if reference is None else inputs(next(row for row in items if row["id"] == reference))
    return inputs(item), option, paired


def virtual_rule_requirements(configuration):
    return {
        (rule["source"], rule["signal"])
        for device in configuration["equipment"] + configuration["fan_ports"]
        for rule in device.get("automation", {}).get("rules", [])
        if rule["source"].startswith("virtual/")
    }


def virtual_rule_conflicts(requirements, sensors, installed):
    current = {row["source"]: row for row in installed["items"]}
    saved = {row["source"]: row for row in sensors["items"]}
    missing = {source for source, _ in requirements} - current.keys()
    changed = []
    for source, signal in sorted(requirements):
        if source in current and source in saved:
            if (virtual_rule_inputs(current[source], signal, installed["items"]) !=
                    virtual_rule_inputs(saved[source], signal, sensors["items"])):
                changed.append({"source": source, "name": saved[source]["name"], "signal": signal})
    return [{"source": source, "name": saved.get(source, {}).get("name")} for source in sorted(missing)], changed


def mqtt_rule_references(configuration):
    references = {}
    devices = [(row.get("id"), row) for row in configuration["equipment"]]
    devices.extend((f"FAN{n}", row) for n, row in enumerate(configuration["fan_ports"], 1))
    for slot, device in devices:
        for priority, rule in enumerate(device.get("automation", {}).get("rules", []), 1):
            if "source_policy" in rule:
                check_policy_timing(rule["source_policy"])
            sources = rule.get("source_policy", {}).get("sources", [rule["source"]])
            for order, source in enumerate(sources, 1):
                bounds = SENSOR_BOUNDS.get(source.partition("@")[0])
                if bounds and bounds[0] == rule["signal"]:
                    values = [rule[k] for k in ("target", "minimum", "maximum") if k in rule]
                    values.extend(point["input"] for point in rule.get("curve", []) if "input" in point)
                    if any(not bounds[1] <= value <= bounds[2] for value in values):
                        raise ValueError(f"{slot} rule {priority} outside sensor range for {source}")
                if source.startswith("mqtt/"):
                    references.setdefault((source[5:], rule["signal"]), []).append(
                        {"slot": slot, "priority": priority, "source_order": order})
    return references


def mqtt_rule_coverage(references, current, archived):
    def lookup(bindings):
        return {row["id"]: row["signal"] for row in bindings} if bindings is not None else None
    actual, saved = lookup(current), lookup(archived)
    rows = []
    for (key, signal), uses in sorted(references.items()):
        row = {"source": f"mqtt/{key}", "required_signal": signal, "rules": uses}
        for field, bindings in (("current", actual), ("archived", saved)):
            if bindings is not None:
                row[field + "_signal"] = bindings.get(key)
                row[field + "_matches"] = bindings.get(key) == signal
        rows.append(row)
    return rows


def preview_configuration(archive, origin, *, capture_receipt=None, restore_plan=False, stage_path=None):
    if stage_path is not None and not restore_plan:
        raise ValueError("--stage-next requires --restore-plan")
    manifest, equipment, sensors, layout = read_verified_backup(archive)
    if capture_receipt is not None:
        check_receipt(manifest, capture_receipt)
    board_id = manifest["cube_id"]
    first_status = get_status(origin)
    initial = checkpoint(first_status, board_id)
    if restore_plan:
        paused_evidence = require_paused_target(first_status)
    if "display_geometry" in manifest:
        geometry = read_display_geometry(first_status)
    if "history_limit" in manifest:
        current_limit = read_history_limit(first_status)
    if "saved_ota_hostname_prefix" in manifest:
        current_prefix = read_hostname_prefix(first_status)
    if "rtc_enabled" in manifest:
        current_rtc = read_rtc_enabled(first_status)
    archived_targets = manifest.get("climate_targets")
    if archived_targets is not None:
        current_targets = read_climate_targets(first_status)
    archived_mqtt = manifest.get("mqtt_inputs")
    config = equipment["configuration"]
    virtual_requirements = virtual_rule_requirements(config)
    references = mqtt_rule_references(config)
    required_mqtt = set(references)
    archived_inputs = manifest.get("climate_inputs")
    # A ZIP may replace MQTT assignments without replacing fixed climate
    # inputs. In that case the target's existing selections must still work.
    current_inputs = None
    if archived_inputs is not None or (restore_plan and archived_mqtt is not None):
        current_inputs = read_climate_inputs(first_status)
    if restore_plan:
        climate_uses = mqtt_climate_uses(sensors, archived_inputs or current_inputs)
        required_mqtt.update(climate_uses)
    current_mqtt = None

    def observed_bindings(status):
        mqtt = status.get("mqtt")
        if archived_mqtt is None and (not isinstance(mqtt, dict) or mqtt.get("inputs_ok") is not True):
            return None
        return read_mqtt_inputs(status)

    if archived_mqtt is not None or required_mqtt:
        current_mqtt = observed_bindings(first_status)
    zone = manifest.get("schedule_timezone")
    if zone is not None:
        active_zone = read_schedule_timezone(first_status)
        if zone not in first_status["schedule_timezones"]:
            raise ValueError("Archived schedule timezone is unavailable on the target")
    boot, equipment_revision, sensor_revision, _ = initial
    scopes = [("virtual_sensors", sensor_revision, sensors), ("equipment", equipment_revision, equipment)]
    if layout is not None:
        current = request_json(origin, DASHBOARD_LAYOUT_PATH, DASHBOARD_LAYOUT_MAX_BYTES)
        layout_digest = dashboard_layout_digest(current)
        scopes.append(("dashboard_layout", current["revision"],
                       {"format": "grova-dashboard-layout", "version": 1, "layout": layout}))
    if restore_plan:
        current_equipment = request_json(origin, EQUIPMENT_PATH, BACKUP_MAX_BYTES)
        validate_equipment_export(current_equipment)
        equipment_digest(current_equipment, equipment_revision, first_status["firmware_version"])
    result = {}
    missing, changed = [], []
    for scope, revision, backup in scopes:
        if scope == "equipment" and (virtual_requirements or restore_plan):
            installed = request_json(origin, VIRTUAL_SENSORS_PATH, BACKUP_MAX_BYTES)
            virtual_sensor_digest(installed, board_id)
            missing, changed = virtual_rule_conflicts(virtual_requirements, sensors, installed)
            if missing or changed:
                result[scope] = {"status": "blocked", "checked_revision": revision}
                if missing:
                    result[scope]["missing_virtual_sensors"] = missing
                if changed:
                    result[scope]["changed_virtual_sensors"] = changed
                continue
        reply = request_json(origin, RESTORE_PREVIEW_PATH, 1024,
                             preview={"expected_revision": revision, "backup": backup})
        if (not isinstance(reply, dict) or reply.get("valid") is not True or reply.get("scope") != scope or
                type(reply.get("expected_revision")) is not int or reply["expected_revision"] != revision or
                reply.get("boot_session_id") != boot):
            raise ValueError(f"Unexpected controller preview evidence for {scope}")
        result[scope] = {"validated_revision": revision}
        if "nvs" in reply:
            result[scope]["nvs"] = preview_space(reply["nvs"], scope)
    if layout is not None:
        current = request_json(origin, DASHBOARD_LAYOUT_PATH, DASHBOARD_LAYOUT_MAX_BYTES)
        if dashboard_layout_digest(current) != layout_digest:
            raise ValueError("Controller dashboard changed during preview")
    last_status = get_status(origin)
    if checkpoint(last_status, board_id) != initial:
        raise ValueError("Controller identity, boot or configuration changed during preview")
    if restore_plan and require_paused_target(last_status) != paused_evidence:
        raise ValueError("Output counters or pump records changed during restore preview")
    if "display_geometry" in manifest and read_display_geometry(last_status) != geometry:
        raise ValueError("Display geometry changed during preview")
    if "history_limit" in manifest and read_history_limit(last_status) != current_limit:
        raise ValueError("History retention changed during preview")
    if zone is not None and (read_schedule_timezone(last_status) != active_zone or zone not in last_status["schedule_timezones"]):
        raise ValueError("Schedule timezone or available choices changed during preview")
    if archived_targets is not None and read_climate_targets(last_status) != current_targets:
        raise ValueError("Climate targets changed during preview")
    if (archived_mqtt is not None or required_mqtt) and observed_bindings(last_status) != current_mqtt:
        raise ValueError("MQTT bindings changed during preview")
    if "saved_ota_hostname_prefix" in manifest and read_hostname_prefix(last_status) != current_prefix:
        raise ValueError("Saved OTA hostname prefix changed during preview")
    if "rtc_enabled" in manifest and read_rtc_enabled(last_status) != current_rtc:
        raise ValueError("RTC setting changed during preview")
    if current_inputs is not None and read_climate_inputs(last_status) != current_inputs:
        raise ValueError("Climate inputs changed during preview")
    report = {"archive_valid": True, "compatible": not (missing or changed),
              "cube_id": board_id, "boot_session_id": boot, "controller_previews": result,
              "archive_dashboard": "previewed" if layout is not None else "unset"}
    virtual_blockers = virtual_rule_blockers(virtual_requirements, sensors)
    if (missing or changed) and not restore_plan:
        external = [item["source"] for item in missing if item["name"] is None]
        instruction = "Restore the virtual sensors first, then rerun the equipment and rules preview."
        if changed:
            instruction = "Review the changed virtual sensor inputs against the archive. " + instruction
        if external:
            instruction = ("Obtain a same-Core sensor backup covering all required sources. "
                           f"This ZIP lacks definitions for {', '.join(external)}. " + instruction)
        if any("missing_virtual_signal" in issue for issue in virtual_blockers):
            report["virtual_rule_blockers"] = virtual_blockers
            instruction = "Obtain a same-Core sensor backup providing all listed rule inputs before restoring."
        report["next_step"] = instruction
    if "display_geometry" in manifest:
        archived = manifest["display_geometry"]
        report["display_geometry"] = {"current": geometry, "archived": archived, "matches": geometry == archived}
    if "history_limit" in manifest:
        archived = manifest["history_limit"]
        report["history_limit"] = {"current": current_limit, "archived": archived, "matches": current_limit == archived}
    if archived_targets is not None:
        report["climate_targets"] = {"current": current_targets, "archived": archived_targets,
                                    "matches": archived_targets == current_targets}
    if zone is not None:
        report["schedule_timezone"] = {"current": active_zone, "archived": zone, "matches": active_zone == zone}
    if archived_inputs is not None:
        report["climate_inputs"] = {"current": current_inputs, "archived": archived_inputs,
                                   "matches": current_inputs == archived_inputs}
    if "saved_ota_hostname_prefix" in manifest:
        archived = manifest["saved_ota_hostname_prefix"]
        report["saved_ota_hostname_prefix"] = {"current": current_prefix, "archived": archived, "matches": current_prefix == archived}
    if "rtc_enabled" in manifest:
        report["rtc_enabled"] = {"current": current_rtc, "archived": manifest["rtc_enabled"],
                                 "matches": current_rtc == manifest["rtc_enabled"]}
    if references:
        report["mqtt_rule_dependencies"] = mqtt_rule_coverage(references, current_mqtt, archived_mqtt)
    if archived_mqtt is not None:
        report["mqtt_inputs"] = {"current": current_mqtt, "archived": archived_mqtt, "matches": current_mqtt == archived_mqtt}
    if restore_plan:
        differences = scope_differences(report, config, current_equipment["configuration"], sensors, installed,
                                        layout, current["layout"] if layout is not None else None)
        bindings = archived_mqtt if archived_mqtt is not None else current_mqtt
        plan = plan_review(differences, virtual_blockers, required_mqtt, bindings, result)
        if climate_uses:
            # Structural compatibility does not establish that a climate pair can be evaluated.
            plan["mqtt_climate_timing"] = {
                "timestamp_resolution_ms": 1000,
                "warning": "Founder climate calculations require exact sample times. "
                           "MQTT v1 supplies whole seconds. Use local inputs for these calculations.",
                "inputs": [{"source": "mqtt/" + key, "signal": signal, "used_by": sorted(owners)}
                           for (key, signal), owners in sorted(climate_uses.items())],
            }
        plan.update({key + "_unchanged": True for key in paused_evidence})
        report["restore_plan"] = plan
        if plan["status"] == "blocked":
            report["next_step"] = "Resolve the listed blockers and rerun the preview before restoring any scope."
        elif plan["status"] == "review":
            report["next_step"] = "Review only the indicated scope in Pause. Rerun this plan after any change."
        if stage_path is not None:
            report["staged"] = (stage_next(stage_path, report, manifest, last_status, equipment, sensors, layout)
                                if plan["status"] == "review" else None)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("origin", help="HTTP origin of the controller identified by the archive")
    parser.add_argument("--capture-receipt", type=Path, help="Match the archive to its original receipt before contacting the controller")
    parser.add_argument("--restore-plan", action="store_true",
                        help="Compare installed scopes in saved Pause and order manual review without applying changes")
    parser.add_argument("--stage-next", type=Path, metavar="NEW.json",
                        help="With --restore-plan, create only the next reviewed scope for dashboard import")
    args = parser.parse_args()
    try:
        report = preview_configuration(args.archive, args.origin, capture_receipt=args.capture_receipt,
                                       restore_plan=args.restore_plan, stage_path=args.stage_next)
        print(json.dumps(report, indent=2))
        if not report["compatible"] or report.get("restore_plan", {}).get("status") == "blocked":
            parser.exit(1)
    except (BadZipFile, HTTPException, OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
