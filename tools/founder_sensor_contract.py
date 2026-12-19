"""Wire identifiers, units and ranges shared by the Founder MQTT sensor adapters."""

import re


SIGNALS = {
    "climate.temperature_c": ("C", -80, 150),
    "climate.humidity_pct": ("%", 0, 100),
    "climate.pressure_hpa": ("hPa", 100, 1300),
    "climate.co2_ppm": ("ppm", 0, 1000000),
    "light.lux": ("lx", 0, 200000),
}


def unique_fields(fields):
    result = dict(fields)
    if len(fields) != len(result):
        raise ValueError("Duplicate telemetry key")
    return result


def node_input_id(node, signal):
    suffix = {"climate.temperature_c": "t", "climate.humidity_pct": "h", "climate.pressure_hpa": "p",
              "climate.co2_ppm": "c", "light.lux": "l"}
    if not re.fullmatch(r"[0-9A-F]{12}", node) or signal not in suffix:
        raise ValueError("Choose a 12-digit uppercase hardware ID and a supported signal")
    return "n" + node.lower() + suffix[signal]
