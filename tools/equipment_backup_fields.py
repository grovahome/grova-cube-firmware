"""Check nested field boundaries in Founder equipment exports before archiving them."""

import re
import sys


def fields(row, *, text="", numbers="", flags="", objects="", arrays=""):
    if not isinstance(row, dict):
        raise ValueError("Expected an equipment backup object")
    permitted = {}
    for names, types in ((text, (str,)), (numbers, (int, float)), (flags, (bool,)),
                         (objects, (dict,)), (arrays, (list,))):
        permitted.update(dict.fromkeys(names.split(), types))
    if any(type(value) not in permitted.get(key, ()) for key, value in row.items()):
        raise ValueError("Unsupported field or type in equipment backup")


def rows(parent, key, limit):
    values = parent.get(key, [])
    if not isinstance(values, list) or len(values) > limit:
        raise ValueError("Invalid equipment backup list")
    return values


def condition_nodes(node, depth=1):
    if depth > 4:
        raise ValueError("Equipment backup condition is too deep")
    fields(node, text="op", arrays="args",
           numbers="rule right_rule right_target_rule lookback_minutes offset value median_samples lower upper "
                   "minutes per_minute start_minute end_minute weekdays start_date end_date")
    count = 1 + sum(condition_nodes(child, depth + 1) for child in rows(node, "args", 15))
    if count > 15:
        raise ValueError("Too many equipment backup condition nodes")
    return count


def validate_source_policy(rule):
    policy = rule["source_policy"]
    if set(policy) != {"signal", "sources", "quorum", "max_spread"}:
        raise ValueError("Unexpected source policy fields")
    sources = policy["sources"]
    quorum = policy["quorum"]
    spread = policy["max_spread"]
    if (not isinstance(sources, list) or not 2 <= len(sources) <= 8 or
            any(not isinstance(s, str) or not re.fullmatch(r"[a-zA-Z0-9@/]{1,39}", s) for s in sources) or
            len(set(sources)) != len(sources) or sources[0] != rule.get("source") or
            not isinstance(policy["signal"], str) or policy["signal"] != rule.get("signal") or
            type(quorum) is not int or not 1 <= quorum <= len(sources) or
            type(spread) not in (int, float) or not 0 <= spread <= sys.float_info.max):
        raise ValueError("Invalid source policy in equipment backup")


def automation_fields(automation, schema):
    fields(automation, text="demand_policy", numbers="fallback_percent pulse_ms cooldown_s then_percent else_percent",
           objects="condition", arrays="rules")
    if automation.get("demand_policy") == "branches":
        actions = [automation.get(key) for key in ("then_percent", "else_percent", "fallback_percent")]
        if (schema != 10 or "condition" not in automation or not automation.get("rules") or
                any(type(level) is not int or not 0 <= level <= 100 for level in actions) or
                actions[0] == actions[1]):
            raise ValueError("Invalid equipment branch actions or schema")
    elif {"then_percent", "else_percent"} & automation.keys():
        raise ValueError("Unexpected equipment branch actions")
    if "condition" in automation:
        condition_nodes(automation["condition"])
    for rule in rows(automation, "rules", 6):
        fields(rule, text="source signal direction", arrays="curve", objects="source_policy",
               numbers="target band hysteresis delay_s curve_hysteresis curve_slew_pct_s minimum maximum below_percent above_percent")
        # Restore and the offline dependency preview both require this pair.
        # Founder stores the source in a 40-byte, NUL-terminated buffer.
        source, signal = rule.get("source"), rule.get("signal")
        if (not source or not signal or len(source.encode("utf-8")) >= 40 or
                any(ord(char) < 32 for char in source + signal)):
            raise ValueError("Missing or invalid equipment rule source or signal")
        if "source_policy" in rule:
            validate_source_policy(rule)
        for point in rows(rule, "curve", 6):
            fields(point, numbers="input percent")


def plan_fields(plan):
    fields(plan, flags="enabled", numbers="catch_up_minutes", objects="interval", arrays="slots")
    if "interval" in plan:
        fields(plan["interval"], numbers="anchor_minute every_minutes runtime_ms duration_minutes percent")
    for slot in rows(plan, "slots", 8):
        fields(slot, numbers="start_minute end_minute percent runtime_ms")


def validate_equipment_rows(config):
    for scope, limit in (("equipment", 5), ("fan_ports", 2)):
        for device in rows(config, scope, limit):
            if scope == "equipment":
                fields(device, text="id profile name output mode fan_role power_output zone", flags="continue_on_clock_loss",
                       numbers="voltage power_voltage max_runtime_ms max_daily_runtime_ms", objects="automation plan")
            else:
                fields(device, text="name mode fan_role zone", flags="enabled continue_on_clock_loss", objects="automation plan")
            if "zone" in device and (config.get("schema") not in (9, 10) or device.get("mode") != "automatic" or
                                     (scope == "fan_ports" and device.get("enabled") is not True) or
                                     not re.fullmatch(r"[a-z][a-z0-9-]{0,47}", device["zone"])):
                raise ValueError("Invalid equipment zone")
            if "automation" in device:
                automation_fields(device["automation"], config.get("schema"))
            if "plan" in device:
                plan_fields(device["plan"])
