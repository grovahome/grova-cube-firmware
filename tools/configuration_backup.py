"""Verify a local Founder configuration backup."""

import argparse
import json
import os
from pathlib import Path
import re
import zlib
from tempfile import NamedTemporaryFile
from zipfile import BadZipFile, ZIP_DEFLATED, ZipFile

from equipment_backup_fields import validate_equipment_rows
from firmware_image import valid_elf_fingerprint
from record_soak import (BOOT_SESSION_HEX, EQUIPMENT_EXPORT_MAX, SHA256_HEX, UINT32_MAX,
                         equipment_digest, json_digest, parse_controller_json)

MANIFEST = "manifest.json"
EQUIPMENT = "grova-geraete-regeln.json"
VIRTUAL = "grova-klimasensoren.json"
DASHBOARD = "grova-dashboard-layout.json"
DASHBOARD_LAYOUT_MAX_BYTES = 8 * 1024
RECEIPT_MAX_BYTES = 16 * 1024  # Same bound as installed receipts in select_ota_release.
SCOPE_FIELDS = ("equipment_revision", "virtual_sensors_revision", "dashboard_layout_revision")
DIGEST_FIELDS = ("equipment_sha256", "virtual_sensors_sha256", "dashboard_layout_sha256")
IDENTITY_FIELDS = ("cube_id", "boot_session_id", "firmware_version", "firmware_elf_sha256")
# The manifest version identifies the most recent included scope.
# Earlier additions can still be absent from a newer archive.
OPTIONAL_SCOPES = ("schedule_timezone", "climate_targets", "climate_inputs", "mqtt_inputs",
                   "rtc_enabled", "saved_ota_hostname_prefix", "display_geometry", "history_limit")


def timezone_digest(zone):
    # These IDs are the bounded schedule settings supported by this backup format.
    if zone not in ("UTC", "Europe/Berlin", "Europe/London", "America/New_York", "Asia/Tokyo"):
        raise ValueError("Unsupported schedule timezone in the configuration backup")
    return json_digest({"schedule_timezone": zone})


def read_schedule_timezone(status):
    if not isinstance(status, dict):
        raise ValueError("Expected Founder status with schedule timezone settings")
    zone = status.get("schedule_timezone")
    timezone_digest(zone)
    available = status.get("schedule_timezones")
    if not isinstance(available, list) or zone not in available:
        raise ValueError("Active schedule timezone must be available on the controller")
    return zone


def validate_climate_targets(targets):
    if not isinstance(targets, dict) or set(targets) != {"temperature_c", "humidity_pct"}:
        raise ValueError("Expected the two climate targets")
    for key, minimum, maximum in (("temperature_c", -20, 60), ("humidity_pct", 0, 100)):
        value = targets[key]
        if type(value) not in (int, float) or not minimum <= value <= maximum:
            raise ValueError(f"Invalid climate target: {key}")
    return targets


def read_climate_targets(status):
    checks = status.get("optional_settings_checks")
    if not isinstance(checks, dict) or checks.get("targets") is not True:
        raise ValueError("Climate target settings are unavailable")
    return validate_climate_targets(status.get("targets"))


def source_id(value):
    return isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9@/]{1,39}", value) is not None


def physical_source_id(value):
    return source_id(value) and not value.startswith("virtual/")


def validate_climate_inputs(inputs):
    if inputs == {"mode": "auto"}:
        return inputs
    if (not isinstance(inputs, dict) or set(inputs) != {"mode", "temperature_source", "humidity_source"}
            or inputs["mode"] != "fixed" or not source_id(inputs["temperature_source"])
            or not source_id(inputs["humidity_source"])):
        raise ValueError("Invalid climate input selection")
    return inputs


def read_climate_inputs(status):
    checks = status.get("optional_settings_checks")
    climate = status.get("virtual_climate")
    if not isinstance(checks, dict) or checks.get("climate_inputs") is not True or not isinstance(climate, dict):
        raise ValueError("Climate input settings are unavailable")
    inputs = {"mode": climate.get("input_mode")}
    if inputs["mode"] == "fixed":
        inputs.update(temperature_source=climate.get("temperature_source"), humidity_source=climate.get("humidity_source"))
    return validate_climate_inputs(inputs)


def validate_hostname_prefix(value):
    if not isinstance(value, str) or not re.fullmatch(r"(?:[a-z0-9](?:[a-z0-9-]{0,22}[a-z0-9])?)?", value):
        raise ValueError("Invalid saved OTA hostname prefix")
    return value


def read_hostname_prefix(status):
    if status.get("ota_hostname_settings_ok") is not True:
        raise ValueError("Healthy OTA hostname settings required")
    return validate_hostname_prefix(status.get("ota_hostname_prefix"))


def validate_history_limit(value):
    if value not in ("live", "daily", "weekly", "monthly"):
        raise ValueError("Invalid history retention limit")
    return value


def read_history_limit(status):
    setting = status.get("history_retention")
    if not isinstance(setting, dict) or setting.get("settings_ok") is not True:
        raise ValueError("History retention setting is unavailable")
    return validate_history_limit(setting.get("limit"))


# Match the status names and oledMaxOffset in include/drivers/ssd1317.h.
DISPLAY_OFFSETS = {"SSD1317": 95, "SSD1306": 63, "SSD1312": 63, "SH1107": 127}


def validate_display_geometry(value):
    if not isinstance(value, dict) or set(value) != {"controller", "rotation", "offset"}:
        raise ValueError("Expected the three display geometry fields")
    controller, rotation, offset = value["controller"], value["rotation"], value["offset"]
    if (not isinstance(controller, str) or controller not in DISPLAY_OFFSETS or
            type(rotation) is not int or not 0 <= rotation <= 3 or
            type(offset) is not int or not 0 <= offset <= DISPLAY_OFFSETS[controller]):
        raise ValueError("Invalid Founder display geometry")
    return value


def read_display_geometry(status):
    display = status.get("display")
    if not isinstance(display, dict):
        raise ValueError("Controller did not report display geometry")
    return validate_display_geometry({key: display.get(key) for key in ("controller", "rotation", "offset")})


def validate_rtc_enabled(value):
    if type(value) is not bool:
        raise ValueError("Expected a boolean RTC calendar setting")
    return value


def read_rtc_enabled(status):
    checks, rtc = status.get("settings_checks"), status.get("rtc")
    if not isinstance(checks, dict) or checks.get("clock") is not True or not isinstance(rtc, dict):
        raise ValueError("Healthy clock settings required to read RTC calendar setting")
    return validate_rtc_enabled(rtc.get("enabled"))


def validate_mqtt_inputs(rows):
    if not isinstance(rows, list) or len(rows) > 4:
        raise ValueError("Expected up to four MQTT input bindings")
    ids = set()
    signals = ("climate.temperature_c", "climate.humidity_pct", "climate.pressure_hpa", "climate.co2_ppm", "light.lux")
    for row in rows:
        if (not isinstance(row, dict) or set(row) != {"id", "signal"} or not isinstance(row["id"], str)
                or not re.fullmatch(r"[a-z0-9]{1,18}", row["id"]) or row["id"] in ids or row["signal"] not in signals):
            raise ValueError("Invalid MQTT input binding")
        ids.add(row["id"])
    return sorted(rows, key=lambda row: row["id"])


def read_mqtt_inputs(status):
    mqtt = status.get("mqtt")
    if not isinstance(mqtt, dict) or mqtt.get("inputs_ok") is not True or not isinstance(mqtt.get("inputs", []), list):
        raise ValueError("MQTT input settings are unavailable")
    rows = []
    for row in mqtt.get("inputs", []):
        if not isinstance(row, dict) or row.get("source") != f"mqtt/{row.get('id')}":
            raise ValueError("Inconsistent MQTT input source")
        rows.append({"id": row.get("id"), "signal": row.get("signal")})
    return validate_mqtt_inputs(rows)


def unsigned_32(value):
    return type(value) is int and 0 <= value <= UINT32_MAX


def valid_virtual_option(field, value, version):
    if field == "comparison_reference_id":
        return unsigned_32(value) and value > 0
    if not isinstance(value, dict):
        return False
    if field == "margin":
        return (set(value) == {"surface_temperature_source", "surface_signal", "dew_point_source_id", "dew_point_signal"}
                and physical_source_id(value["surface_temperature_source"])
                and value["surface_signal"] == "climate.temperature_c" and value["dew_point_signal"] == "climate.dew_point_c"
                and unsigned_32(value["dew_point_source_id"]) and value["dew_point_source_id"] > 0)
    if field == "leaf_vpd":
        mode = value.get("mode")
        fields = set(value)
        if mode in ("estimated_named_air", "measured_named_air"):
            source = value.get("vapor_pressure_source_id")
            if (version < 7 or not unsigned_32(source) or not source or
                    value.get("vapor_pressure_signal") != "climate.vapor_pressure_kpa"):
                return False
            fields -= {"vapor_pressure_source_id", "vapor_pressure_signal"}
            mode = mode.removesuffix("_named_air")
        if mode == "estimated":
            return (fields == {"mode", "offset_k"} and type(value["offset_k"]) in (float, int)
                    and -100 <= value["offset_k"] <= 100)
        return (fields == {"mode", "temperature_source", "temperature_signal"} and mode == "measured"
                and physical_source_id(value["temperature_source"]) and value["temperature_signal"] == "climate.temperature_c")
    if field == "co2_comparison":
        return (set(value) == {"source", "reference_source"} and all(physical_source_id(source) for source in value.values())
                and value["source"] != value["reference_source"])
    if field == "drying_potential":
        if value.get("pressure_mode") == "standard":
            return set(value) == {"pressure_mode"}
        return (set(value) == {"pressure_mode", "pressure_source", "reference_pressure_source"}
                and value["pressure_mode"] == "measured" and physical_source_id(value["pressure_source"])
                and physical_source_id(value["reference_pressure_source"]))
    return False


def valid_virtual_item(item, backup):
    required = {"id", "name", "temperature_source", "humidity_source", "source", "token_high", "token_low"}
    introduced = {"margin": 2, "leaf_vpd": 3, "comparison_reference_id": 4, "co2_comparison": 5, "drying_potential": 6}
    if not isinstance(item, dict) or not required.issubset(item):
        return False
    for field in item.keys() - required:
        if (field not in introduced or introduced[field] > backup["version"] or
                not valid_virtual_option(field, item[field], backup["version"])):
            return False
    if not all(unsigned_32(item[key]) for key in ("id", "token_high", "token_low")) or not 0 < item["id"] < backup["next_id"]:
        return False
    token = (f'{item["token_high"]:08X}{item["token_low"]:08X}'
             if item["token_high"] or item["token_low"] else backup["controller"])
    name = item["name"]
    return (item["source"] == f'virtual/{token}/{item["id"]}'
            and all(physical_source_id(item[key]) for key in ("temperature_source", "humidity_source"))
            and isinstance(name, str) and 0 < len(name.encode("utf-8")) < 40 and name == name.strip(" ")
            and all(ord(char) >= 32 and ord(char) != 127 for char in name))


def virtual_sensor_digest(backup, board_id):
    if (not isinstance(backup, dict) or set(backup) != {"format", "version", "controller", "next_id", "items"} or
            backup.get("format") != "grova-virtual-climate" or
            type(backup.get("version")) is not int or not 1 <= backup["version"] <= 7 or
            backup.get("controller") != board_id.removeprefix("grova-core-") or
            type(backup.get("next_id")) is not int or not 0 < backup["next_id"] < 2**32 or
            not isinstance(backup.get("items"), list)):
        raise ValueError("Expected the virtual sensor export for this Founder controller")
    items = backup["items"]
    if (len(items) > 8 or not all(valid_virtual_item(item, backup) for item in items) or
            len({item["id"] for item in items}) != len(items) or len({item["name"] for item in items}) != len(items)):
        raise ValueError("Invalid fields or identity in virtual sensor backup")
    definitions = {item["id"]: item for item in items}

    def check_dependencies(node, depth):
        for option, key in (("margin", "dew_point_source_id"), ("leaf_vpd", "vapor_pressure_source_id")):
            dependency = node.get(option, {}).get(key)
            if dependency is None:
                continue
            if dependency not in definitions or depth >= 3:
                raise ValueError("Invalid climate dependency chain in virtual sensor backup")
            check_dependencies(definitions[dependency], depth + 1)

    for item in items:
        reference = item.get("comparison_reference_id")
        if ((reference is not None and (reference == item["id"] or reference not in definitions)) or
                ("drying_potential" in item and reference is None)):
            raise ValueError("Invalid comparison reference in virtual sensor backup")
        check_dependencies(item, 1)
    return json_digest(backup)


DASHBOARD_IDENTIFIER = re.compile(r"[A-Za-z0-9._@/|-]+")


def valid_dashboard_identifier(value, width):
    return isinstance(value, str) and 0 < len(value) <= width and DASHBOARD_IDENTIFIER.fullmatch(value) is not None


def dashboard_layout_digest(record):
    if (not isinstance(record, dict) or set(record) != {"version", "revision", "layout"} or
            type(record["version"]) is not int or record["version"] != 1 or
            type(record["revision"]) is not int or not 0 <= record["revision"] < 2**32):
        raise ValueError("Expected a versioned Founder dashboard layout")
    layout = record["layout"]
    if record["revision"] == 0:
        if layout is not None:
            raise ValueError("An unset dashboard layout must have a null layout")
    else:
        cards = {"hidden": 64, "order": 512, "wide": 512, "sourceCards": 512}
        if (not isinstance(layout, dict) or set(layout) != {*cards, "sources"} or
                any(not isinstance(layout[key], list) or len(layout[key]) > limit or
                    any(not valid_dashboard_identifier(card, 100) for card in layout[key])
                    for key, limit in cards.items()) or
                not isinstance(layout["sources"], list) or len(layout["sources"]) > 64 or
                any(not isinstance(pair, list) or len(pair) != 2 or
                    any(not valid_dashboard_identifier(value, 80) for value in pair) for pair in layout["sources"])):
            raise ValueError("Invalid saved Founder dashboard layout")
    if len(json.dumps(record, separators=(",", ":")).encode("utf-8")) > DASHBOARD_LAYOUT_MAX_BYTES:
        raise ValueError("Saved Founder dashboard layout exceeds 8 KiB including its revision")
    return json_digest(record)


def read_document(archive, name, limit):
    info = archive.getinfo(name)
    if info.file_size > limit:
        raise ValueError(f"{name} exceeds its size limit")
    try:
        with archive.open(info) as stream:
            raw = stream.read(limit + 1)
    except (BadZipFile, EOFError, zlib.error) as error:
        raise ValueError(f"Damaged configuration backup member: {name}") from error
    if not raw or len(raw) != info.file_size:
        raise ValueError(f"Incomplete {name}")
    return parse_controller_json(raw.decode("utf-8"))


def validate_equipment_export(equipment):
    equipment_fields = {"format", "version", "hardware_profile", "firmware_version", "created_at_s", "configuration"}
    if (not isinstance(equipment, dict) or equipment.keys() - equipment_fields or
            not isinstance(equipment.get("configuration"), dict) or
            equipment["configuration"].keys() - {"schema", "revision", "equipment", "fan_ports"}):
        raise ValueError("Unexpected fields in a configuration backup scope")
    created = equipment.get("created_at_s")
    if created is not None and not unsigned_32(created):
        raise ValueError("Invalid equipment export timestamp")
    config = equipment["configuration"]
    if "schema" in config and (type(config["schema"]) is not int or not 1 <= config["schema"] <= 9):
        raise ValueError("Unsupported equipment configuration schema")
    validate_equipment_rows(config)


def read_verified_backup(path):
    if path.stat().st_size > 64 * 1024:
        raise ValueError("Configuration archive exceeds 64 KiB")
    with ZipFile(path) as archive:
        files = archive.namelist()
        if MANIFEST not in files or len(files) != len(set(files)):
            raise ValueError("Missing or duplicate archive member")
        manifest = read_document(archive, MANIFEST, 4096)
        fields = {"format", "version", *IDENTITY_FIELDS, *SCOPE_FIELDS, *DIGEST_FIELDS}
        version = manifest.get("version") if isinstance(manifest, dict) else None
        if type(version) is not int or not 1 <= version <= 1 + len(OPTIONAL_SCOPES):
            raise ValueError("Unexpected configuration backup manifest")
        for introduced, name in enumerate(OPTIONAL_SCOPES, start=2):
            if version == introduced or (version > introduced and name in manifest):
                fields.update((name, name + "_sha256"))
        if (manifest.keys() != fields or
                manifest["format"] != "grova-configuration-backup"):
            raise ValueError("Unexpected configuration backup manifest")
        if (not all(isinstance(manifest[key], str) and 0 < len(manifest[key]) <= 128 for key in IDENTITY_FIELDS) or
                not re.fullmatch(r"grova-core-[0-9A-Fa-f]{12}", manifest["cube_id"]) or
                not BOOT_SESSION_HEX.fullmatch(manifest["boot_session_id"]) or
                not valid_elf_fingerprint(manifest["firmware_elf_sha256"]) or
                not all(isinstance(manifest[key], str) and SHA256_HEX.fullmatch(manifest[key])
                        for key in DIGEST_FIELDS) or
                not all(type(manifest[key]) is int and 0 <= manifest[key] <= UINT32_MAX for key in SCOPE_FIELDS)):
            raise ValueError("Invalid configuration backup identity, digest or revision")
        if "history_limit" in manifest:
            limit = validate_history_limit(manifest["history_limit"])
            if json_digest(limit) != manifest["history_limit_sha256"]:
                raise ValueError("History retention digest mismatch")
        if "display_geometry" in manifest:
            geometry = validate_display_geometry(manifest["display_geometry"])
            if json_digest(geometry) != manifest["display_geometry_sha256"]:
                raise ValueError("Display geometry digest mismatch")
        if "saved_ota_hostname_prefix" in manifest:
            prefix = validate_hostname_prefix(manifest["saved_ota_hostname_prefix"])
            if json_digest(prefix) != manifest["saved_ota_hostname_prefix_sha256"]:
                raise ValueError("OTA hostname prefix digest mismatch")
        if "rtc_enabled" in manifest and json_digest(validate_rtc_enabled(manifest["rtc_enabled"])) != manifest["rtc_enabled_sha256"]:
            raise ValueError("RTC setting digest mismatch")
        if "mqtt_inputs" in manifest and (validate_mqtt_inputs(manifest["mqtt_inputs"]) != manifest["mqtt_inputs"] or
                             json_digest(manifest["mqtt_inputs"]) != manifest["mqtt_inputs_sha256"]):
            raise ValueError("MQTT input digest or order mismatch")
        if "climate_inputs" in manifest and json_digest(validate_climate_inputs(manifest["climate_inputs"])) != manifest["climate_inputs_sha256"]:
            raise ValueError("Climate input digest mismatch")
        if "climate_targets" in manifest and json_digest(validate_climate_targets(manifest["climate_targets"])) != manifest["climate_targets_sha256"]:
            raise ValueError("Climate target digest mismatch")
        if "schedule_timezone" in manifest and timezone_digest(manifest["schedule_timezone"]) != manifest["schedule_timezone_sha256"]:
            raise ValueError("Schedule timezone digest mismatch")
        names = {MANIFEST, EQUIPMENT, VIRTUAL}
        revision = manifest["dashboard_layout_revision"]
        if revision:
            names.add(DASHBOARD)
        if set(files) != names:
            raise ValueError("Configuration backup scopes differ from the manifest")
        equipment = read_document(archive, EQUIPMENT, EQUIPMENT_EXPORT_MAX)
        virtual = read_document(archive, VIRTUAL, EQUIPMENT_EXPORT_MAX)
        validate_equipment_export(equipment)
        layout = None
        if revision:
            backup = read_document(archive, DASHBOARD, 12288)
            if (not isinstance(backup, dict) or set(backup) != {"format", "version", "layout"} or
                    type(backup["version"]) is not int or backup["version"] != 1 or
                    backup["format"] != "grova-dashboard-layout"):
                raise ValueError("Expected a browser-compatible dashboard backup")
            layout = backup["layout"]
        digests = (equipment_digest(equipment, manifest["equipment_revision"], manifest["firmware_version"]),
                   virtual_sensor_digest(virtual, manifest["cube_id"]),
                   dashboard_layout_digest({"version": 1, "revision": revision, "layout": layout}))
        if any(digest != manifest[key] for key, digest in zip(DIGEST_FIELDS, digests)):
            raise ValueError("Configuration backup digest mismatch")
        return manifest, equipment, virtual, layout


def verify(path):
    manifest, _, _, _ = read_verified_backup(path)
    return manifest


def manifest_from_receipt(receipt):
    if not isinstance(receipt, dict):
        raise ValueError("Expected a configuration capture receipt")
    missing = [key for key in (*IDENTITY_FIELDS, *SCOPE_FIELDS, *DIGEST_FIELDS) if receipt.get(key) is None]
    if missing:
        raise ValueError("Backup requires a complete controller identity and all three scopes")
    manifest = {"format": "grova-configuration-backup", "version": 1}
    manifest.update((key, receipt[key]) for key in (*IDENTITY_FIELDS, *SCOPE_FIELDS, *DIGEST_FIELDS))
    if "schedule_timezone" in receipt:
        zone = receipt["schedule_timezone"]
        manifest.update(version=2, schedule_timezone=zone, schedule_timezone_sha256=timezone_digest(zone))
    if "climate_targets" in receipt:
        targets = validate_climate_targets(receipt["climate_targets"])
        manifest.update(version=3, climate_targets=targets, climate_targets_sha256=json_digest(targets))
    if "climate_inputs" in receipt:
        inputs = validate_climate_inputs(receipt["climate_inputs"])
        manifest.update(version=4, climate_inputs=inputs, climate_inputs_sha256=json_digest(inputs))
    if "mqtt_inputs" in receipt:
        bindings = validate_mqtt_inputs(receipt["mqtt_inputs"])
        manifest.update(version=5, mqtt_inputs=bindings, mqtt_inputs_sha256=json_digest(bindings))
    if "rtc_enabled" in receipt:
        enabled = validate_rtc_enabled(receipt["rtc_enabled"])
        manifest.update(version=6, rtc_enabled=enabled, rtc_enabled_sha256=json_digest(enabled))
    if "saved_ota_hostname_prefix" in receipt:
        prefix = validate_hostname_prefix(receipt["saved_ota_hostname_prefix"])
        manifest.update(version=7, saved_ota_hostname_prefix=prefix, saved_ota_hostname_prefix_sha256=json_digest(prefix))
    if "display_geometry" in receipt:
        geometry = validate_display_geometry(receipt["display_geometry"])
        manifest.update(version=8, display_geometry=geometry, display_geometry_sha256=json_digest(geometry))
    if "history_limit" in receipt:
        limit = validate_history_limit(receipt["history_limit"])
        manifest.update(version=9, history_limit=limit, history_limit_sha256=json_digest(limit))
    return manifest


def read_receipt(path):
    with path.open("rb") as source:
        raw = source.read(RECEIPT_MAX_BYTES + 1)
    if len(raw) > RECEIPT_MAX_BYTES:
        raise ValueError("Controller receipt exceeds 16 KiB")
    return parse_controller_json(raw.decode("utf-8-sig"))


def check_receipt(manifest, path):
    return match_capture(manifest, read_receipt(path))


def match_capture(manifest, receipt):
    expected = manifest_from_receipt(receipt)
    if manifest["cube_id"] != expected["cube_id"]:
        raise ValueError("Archive differs from capture receipt at cube_id: the receipt belongs to another Core")
    for key in sorted(manifest.keys() | expected.keys()):
        if key not in manifest or key not in expected or json_digest(manifest[key]) != json_digest(expected[key]):
            raise ValueError(f"Archive differs from capture receipt at {key}")
    return receipt


def write_backup(path, receipt, equipment, virtual, dashboard):
    manifest = manifest_from_receipt(receipt)
    documents = {MANIFEST: manifest, EQUIPMENT: equipment, VIRTUAL: virtual}
    if dashboard["revision"]:
        documents[DASHBOARD] = {"format": "grova-dashboard-layout", "version": 1, "layout": dashboard["layout"]}
    with NamedTemporaryFile(dir=path.parent, prefix=".grova-backup-", delete=False) as temp:
        temporary = Path(temp.name)
    try:
        with ZipFile(temporary, "w", compression=ZIP_DEFLATED) as archive:
            for name, document in documents.items():
                archive.writestr(name, json.dumps(document, ensure_ascii=False, separators=(",", ":"), allow_nan=False))
        verify(temporary)
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--mqtt-inputs-only", action="store_true",
                        help="Emit the same-Core browser restore file for the verified MQTT input scope")
    parser.add_argument("--capture-receipt", type=Path, help="Match the archive to the original check_ota.py capture receipt")
    args = parser.parse_args()
    try:
        manifest = verify(args.archive)
        if args.capture_receipt is not None:
            check_receipt(manifest, args.capture_receipt)
        if args.mqtt_inputs_only:
            if "mqtt_inputs" not in manifest:
                raise ValueError("The verified archive has no MQTT input scope")
            manifest = {"format": "grova-mqtt-inputs", "version": 1, "cube_id": manifest["cube_id"],
                        "inputs": manifest["mqtt_inputs"]}
        print(json.dumps(manifest, indent=2))
    except (BadZipFile, OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
