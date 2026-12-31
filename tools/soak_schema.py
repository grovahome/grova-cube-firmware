"""Shared Founder bench fields and validation for live status and saved observations."""

from datetime import datetime
from typing import Callable, NamedTuple
import json
import math
import re

from firmware_image import valid_elf_fingerprint


OTA_SLOTS = ("ota_0", "ota_1")
SHA256_HEX = re.compile(r"[0-9a-fA-F]{64}")
CUBE_ID = re.compile(r"grova-core-[0-9A-Fa-f]{12}")
BOOT_SESSION_HEX = re.compile(r"[0-9a-f]{16}")
UINT32_MAX = (1 << 32) - 1
FOUNDER_PROFILE = "grova_founder_s3"
EQUIPMENT_EXPORT_MAX = 16 * 1024
STATUS_MAX_BODY = 1024 * 1024
FOUNDER_ANALOG_OUTPUT_IDS = frozenset(("0_10V_OUT_1", "0_10V_OUT_2"))
FOUNDER_AUX_OUTPUT_IDS = FOUNDER_ANALOG_OUTPUT_IDS | {"OUT12_1", "OUT5_1", "OUT12_2"}
FOUNDER_OUTPUT_IDS = FOUNDER_AUX_OUTPUT_IDS | {"FAN1", "FAN2"}
FOUNDER_EQUIPMENT_IDS = frozenset(f"dev{slot}" for slot in range(1, 6))
FOUNDER_PWM_PORTS = 2
FOUNDER_EQUIPMENT_SLOTS = len(FOUNDER_EQUIPMENT_IDS) + FOUNDER_PWM_PORTS
FOUNDER_RULES_PER_SLOT = 6


STATUS_PATH = "/api/v1/status"
HISTORY_PATHS = {
    "live": "/api/v1/history",
    "daily": "/api/v1/history/daily",
    "weekly": "/api/v1/history/weekly",
    "monthly": "/api/v1/history/monthly",
    "summary": "/api/v1/history/summary",
    "sensor_series": "/api/v1/history",
    "system": "/api/v1/history/system",
}
HISTORY_ROUTES = tuple(HISTORY_PATHS)
# Preview counters come from status. Only the GET routes have a workload path.
PREVIEW_ROUTES = (
    "automation_saved", "automation_draft", "profile_bindings", "profile_import", "climate_score",
    "restore", "sensor_redundancy", "history_recipe", "pid",
)
SNAPSHOT_PATHS = {
    "events": "/api/v1/events",
    "signals": "/api/v1/signals",
    "equipment_configuration": "/api/v1/configuration",
    "virtual_sensor_configuration": "/api/v1/virtual-sensors/configuration",
    "dashboard_layout": "/api/v1/dashboard/layout",
    "memory_blocks": "/api/v1/diagnostics/memory",
    "sensor_descriptors": "/api/v1/sensors/descriptors",
}
SNAPSHOT_ROUTES = tuple(SNAPSHOT_PATHS)


MEMORY_FLOORS = {
    "heap_low_water": "heap_low_water_min_bytes",
    "largest_heap_block": "largest_free_block_min_bytes",
    "loop_stack_low_water": "loop_stack_low_water_min_bytes",
    "psram_low_water": "psram_low_water_min_bytes",
    "largest_psram_block": "largest_free_psram_block_min_bytes",
}
MEMORY_SAMPLE_MINIMUMS = {
    "free_heap": "free_heap_min_bytes",
    "minimum_free_heap": "heap_low_water_min_bytes",
    "minimum_free_loop_stack": "loop_stack_low_water_min_bytes",
    "largest_free_heap_block": "largest_free_block_min_bytes",
    "free_psram": "free_psram_min_bytes",
    "minimum_free_psram": "psram_low_water_min_bytes",
    "largest_free_psram_block": "largest_free_psram_block_min_bytes",
}
MEMORY_CHANGE_FIELDS = ("free_heap", "largest_free_heap_block", "free_psram", "largest_free_psram_block")
INVENTORY_MINIMUMS = {
    "valid_sensor_count": "valid_sensors_min",
    "configured_equipment_count": "configured_equipment_min",
    "automatic_rule_count": "automatic_rules_min",
}
INVENTORY_OPTIONS = {
    "min_valid_sensors": "valid_sensor_count",
    "min_configured_equipment": "configured_equipment_count",
    "min_automatic_rules": "automatic_rule_count",
}
SAMPLE_MINIMUMS = {**MEMORY_SAMPLE_MINIMUMS, **INVENTORY_MINIMUMS}


def unique_bench_fields(pairs):
    fields = {}
    for key, value in pairs:
        if key in fields:
            raise ValueError("Duplicate field in bench JSON")
        fields[key] = value
    return fields


def parse_controller_json(text):
    def finite_number(text):
        value = float(text)
        if not math.isfinite(value):
            raise ValueError("Non-finite number in bench JSON")
        return value

    try:
        return json.loads(text, object_pairs_hook=unique_bench_fields,
                          parse_float=finite_number, parse_constant=finite_number)
    except RecursionError as error:
        raise ValueError("Bench data exceeds JSON nesting limit") from error


def parse_timestamp(value):
    if not isinstance(value, str):
        return None
    try:
        timestamp = datetime.fromisoformat(value)
    except ValueError:
        return None
    return timestamp if timestamp.tzinfo is not None else None


def wall_elapsed(row, started):
    timestamp = parse_timestamp(row.get("at"))
    return (timestamp - started).total_seconds() if timestamp is not None and started is not None else None


def valid_uint32(value):
    return type(value) is int and 0 <= value <= UINT32_MAX


SENSOR_SERIES_LIMIT = 120
SENSOR_FRESH_MS = 10_000


def valid_sensor_series_evidence(evidence):
    """Validate the compact measurements retained for each exact history read."""
    keys = ("capture_count", "measured_samples", "max_age_ms")
    if (not isinstance(evidence, dict) or set(evidence) != set(keys)
            or any(type(evidence[key]) is not int for key in keys)):
        return False
    return (1 <= evidence["measured_samples"] <= evidence["capture_count"] <= SENSOR_SERIES_LIMIT
            and 0 <= evidence["max_age_ms"] < SENSOR_FRESH_MS)


def valid_label(value):
    return isinstance(value, str) and bool(value) and value == value.strip()


def valid_boot_session(value):
    return isinstance(value, str) and BOOT_SESSION_HEX.fullmatch(value) is not None


def uint32_fields(row, fields):
    if not isinstance(row, dict):
        return {}
    return {field: value for field in fields if valid_uint32(value := row.get(field))}


def same_controller_boot(before, after):
    if not isinstance(before, dict) or not isinstance(after, dict):
        return False
    boot = after.get("boot_session_id")
    cube = after.get("cube_id")
    return (valid_boot_session(boot) and before.get("boot_session_id") == boot and
            valid_label(cube) and before.get("cube_id") == cube)


class IdentityField(NamedTuple):
    header: str
    valid: Callable[[object], bool]
    invalid_reason: str
    change_reason: str


# Legacy samples may omit any of these fields. A present value still has
# to be valid, even without an explicit pin or a change between samples.
IDENTITY_FIELDS = {
    "cube_id": IdentityField("expected_cube_id", valid_label,
                             "invalid_controller_identity", "controller_state_changed"),
    "equipment_revision": IdentityField("expected_equipment_revision", valid_uint32,
                                        "equipment_revision_unavailable", "equipment_revision_changed"),
    "firmware_elf_sha256": IdentityField("expected_elf_sha256", valid_elf_fingerprint,
                                         "invalid_firmware_build", "firmware_build_changed"),
    "boot_session_id": IdentityField("expected_boot_session_id", valid_boot_session,
                                     "invalid_boot_session", "boot_session_changed"),
    "running_slot": IdentityField("expected_slot", lambda value: value in OTA_SLOTS,
                                  "invalid_ota_slot", "ota_slot_changed"),
}


class IdentityContinuity:
    """Bind capture and replay to the same first sample, independently of explicit pins."""

    REASONS = {field: rule.change_reason for field, rule in IDENTITY_FIELDS.items()}

    def __init__(self):
        self.baseline = None
        self.changed = set()
        self.missing = set()
        self.invalid = set()
        self.failure_reason = None

    def observe(self, sample):
        if self.baseline is None:
            self.baseline = {field: sample.get(field) for field in self.REASONS}
        for field, initial in self.baseline.items():
            value = sample.get(field)
            rule = IDENTITY_FIELDS[field]
            if value is None:
                self.missing.add(field)
            elif not rule.valid(value):
                self.invalid.add(field)
                if self.failure_reason is None:
                    self.failure_reason = rule.invalid_reason
            # A legacy field absent throughout limits the evidence. Appearing
            # or disappearing mid-recording is a change, as is 0 becoming False.
            if type(value) is not type(initial) or value != initial:
                self.changed.add(field)
                if self.failure_reason is None:
                    self.failure_reason = self.REASONS[field]

    def summary(self):
        missing = self.missing if self.baseline is not None else self.REASONS
        result = {"failure_reason": self.failure_reason, "changed_fields": sorted(self.changed),
                  "missing_fields": sorted(missing), "limited_evidence": bool(missing or self.invalid)}
        if self.invalid:
            result["invalid_fields"] = sorted(self.invalid)
        return result


def replay_identity_requirements(start, expected_identity):
    requirements = dict(expected_identity or {})
    for field, rule in IDENTITY_FIELDS.items():
        header = rule.header
        pin = start.get(header)
        if pin is None:
            continue
        if isinstance(pin, str) and field in ("boot_session_id", "firmware_elf_sha256"):
            pin = pin.lower()
        if not rule.valid(pin):
            raise ValueError(f"Invalid recorded identity in {header}")
        if field in requirements:
            expected = requirements[field]
            if type(expected) is not type(pin) or expected != pin:
                raise ValueError(f"Recording and replay identity requirements disagree for {field}")
        requirements[field] = pin
    return requirements


def output_ports(status):
    try:
        auxiliary = status["outputs"]
        if (not isinstance(auxiliary, list) or len(auxiliary) != len(FOUNDER_AUX_OUTPUT_IDS) or
                {output["id"] for output in auxiliary} != FOUNDER_AUX_OUTPUT_IDS):
            return None
        ports = {output["id"]: output for output in auxiliary}
        ports.update(FAN1=status["fan1"], FAN2=status["fan2"])
        return ports
    except (KeyError, TypeError):
        return None


def reported_output_duties(status):
    ports = output_ports(status)
    if ports is None:
        return None
    try:
        return {port: row["percent" if port in FOUNDER_AUX_OUTPUT_IDS else "current_pct"]
                for port, row in ports.items()}
    except (KeyError, TypeError):
        return None


def command_usage(row):
    if not isinstance(row, dict):
        return None
    on_ms, starts = row.get("on_ms"), row.get("starts")
    if type(on_ms) is not int or not 0 <= on_ms < 2**64 or not valid_uint32(starts):
        return None
    return {"on_ms": on_ms, "starts": starts}


def reported_output_usage(status):
    ports = output_ports(status) or {}
    return {port: usage for port, row in ports.items()
            if isinstance(row, dict) and (usage := command_usage(row.get("commanded_usage_since_boot"))) is not None}


def reported_analog_setpoints(status):
    outputs = status.get("outputs")
    if not isinstance(outputs, list):
        return None
    setpoints = {}
    for output in outputs:
        if not isinstance(output, dict) or not isinstance(output.get("id"), str):
            return None
        port = output["id"]
        if port in FOUNDER_ANALOG_OUTPUT_IDS:
            value = output.get("voltage_setpoint")
            if port in setpoints or type(value) not in (int, float) or not 0 <= value <= 10:
                return None
            setpoints[port] = value
    return setpoints if setpoints.keys() == FOUNDER_ANALOG_OUTPUT_IDS else None


def exact_zero_readings(readings, ids):
    return (isinstance(readings, dict) and readings.keys() == ids and
            all(type(value) in (int, float) and value == 0 for value in readings.values()))


def all_output_duties_zero(duties):
    return exact_zero_readings(duties, FOUNDER_OUTPUT_IDS)


def reports_all_outputs_off(status):
    return all_output_duties_zero(reported_output_duties(status))


def equipment_inventory(status):
    rows = status.get("equipment")
    fans = status.get("fan_ports")
    if (status.get("equipment_settings_ok") is not True or not isinstance(rows, list) or
            not isinstance(fans, list) or len(fans) != FOUNDER_PWM_PORTS or
            any(not isinstance(fan, dict) or type(fan.get("enabled")) is not bool for fan in fans)):
        return None, None
    ids = set()
    for row in rows:
        slot = row.get("id") if isinstance(row, dict) else None
        if not isinstance(slot, str) or slot not in FOUNDER_EQUIPMENT_IDS or slot in ids:
            return None, None
        ids.add(slot)
    configured = rows + [fan for fan in fans if fan["enabled"]]
    rule_count = 0
    for row in configured:
        mode = row.get("mode")
        if mode not in ("automatic", "manual", "scheduled"):
            return len(configured), None
        if mode == "automatic":
            automation = row.get("automation")
            rules = automation.get("rules") if isinstance(automation, dict) else None
            if (not isinstance(rules, list) or len(rules) > FOUNDER_RULES_PER_SLOT or
                    any(not isinstance(rule, dict) for rule in rules)):
                return len(configured), None
            rule_count += len(rules)
    return len(configured), rule_count
