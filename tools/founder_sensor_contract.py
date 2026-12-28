"""Wire identifiers, units and ranges shared by the Founder MQTT sensor adapters."""

import re


# Unit, inclusive bounds and stable suffix used by existing node IDs and ACLs.
_INPUTS = {
    "climate.temperature_c": ("C", -80, 150, "t"),
    "climate.humidity_pct": ("%", 0, 100, "h"),
    "climate.pressure_hpa": ("hPa", 100, 1300, "p"),
    "climate.co2_ppm": ("ppm", 0, 1000000, "c"),
    "light.lux": ("lx", 0, 200000, "l"),
    "light.uv_index": ("index", 0, 100, "u"),
    "distance.mm": ("mm", 0, 100000, "d"),
}
SIGNALS = {name: (unit, low, high) for name, (unit, low, high, _) in _INPUTS.items()}


def unique_fields(fields):
    result = dict(fields)
    if len(fields) != len(result):
        raise ValueError("Duplicate telemetry key")
    return result


def node_input_id(node, signal):
    if not re.fullmatch(r"[0-9A-F]{12}", node) or signal not in _INPUTS:
        raise ValueError("Choose a 12-digit uppercase hardware ID and a supported signal")
    return "n" + node.lower() + _INPUTS[signal][-1]
