"""Check nested field boundaries in Founder equipment exports before archiving them."""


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


def automation_fields(automation):
    fields(automation, text="demand_policy", numbers="fallback_percent pulse_ms cooldown_s",
           objects="condition", arrays="rules")
    if "condition" in automation:
        condition_nodes(automation["condition"])
    for rule in rows(automation, "rules", 6):
        fields(rule, text="source signal direction", arrays="curve",
               numbers="target band hysteresis delay_s curve_hysteresis curve_slew_pct_s minimum maximum below_percent above_percent")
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
                fields(device, text="id profile name output mode fan_role power_output", flags="continue_on_clock_loss",
                       numbers="voltage power_voltage max_runtime_ms max_daily_runtime_ms", objects="automation plan")
            else:
                fields(device, text="name mode fan_role", flags="enabled continue_on_clock_loss", objects="automation plan")
            if "automation" in device:
                automation_fields(device["automation"])
            if "plan" in device:
                plan_fields(device["plan"])
