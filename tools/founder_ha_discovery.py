"""Generate one retained Home Assistant MQTT device discovery document for a Founder."""

import argparse
import json
import re
from pathlib import Path

from founder_mqtt_acl import validate_ids


METRICS = (
    ("temperature_c", "Temperature", "temperature", "\u00b0C"),
    ("humidity_pct", "Humidity", "humidity", "%"),
    ("pressure_hpa", "Pressure", "pressure", "hPa"),
    ("co2_ppm", "CO2", "carbon_dioxide", "ppm"),
    ("lux", "Illuminance", "illuminance", "lx"),
)


VPD = {
    "climate.air_vpd_kpa": "Air VPD (calculated)",
    "climate.leaf_vpd_kpa": "Leaf VPD (measured leaf temperature)",
    "climate.leaf_vpd_estimated_kpa": "Leaf VPD (estimated leaf temperature)",
}

# Wire units must match founderVirtualSensors::quantityInfo exactly.
VIRTUAL_SIGNALS = {
    **{signal: (name, "kPa") for signal, name in VPD.items()},
    "climate.dew_point_c": ("Dew point (calculated)", "C"),
    "climate.absolute_humidity_g_m3": ("Absolute humidity (calculated)", "g/m³"),
    "climate.wet_bulb_estimated_c": ("Wet bulb temperature (estimated)", "C"),
    "climate.temperature_difference_k": ("Temperature difference", "K"),
    "climate.humidity_difference_pp": ("Relative humidity difference", "pp"),
    "climate.co2_difference_ppm": ("CO₂ difference", "ppm"),
    "climate.drying_potential_g_kg": ("Drying potential (measured pressure)", "g/kg"),
    "climate.drying_potential_estimated_g_kg": ("Drying potential (estimated pressure)", "g/kg"),
    "climate.dew_point_margin_k": ("Dew point margin", "K"),
    "climate.saturation_vapor_pressure_kpa": ("Saturation vapor pressure (calculated)", "kPa"),
    "climate.vapor_pressure_kpa": ("Vapor pressure (calculated)", "kPa"),
}

# A numeric MQTT sensor treats an empty string as no update. Render None
# explicitly so a missing or ambiguous sample clears the previous reading.
# Subtracting a number from itself gives zero only for finite values.
VIRTUAL_TEMPLATE = """\
{%- set p = value_json | default({}) -%}
{%- set rows = p['items'] if p is mapping and p.get('version') is integer and p.version == 1
    and p.get('settings_ok') is sameas true and p.get('items') is sequence
    and p['items'] is not mapping and p['items'] is not string else [] -%}
{%- set matches = rows | select('mapping') | selectattr('source','defined')
    | selectattr('source','eq','@SOURCE@') | list -%}
{%- set signals = matches[0].get('signals') if matches | length == 1 else [] -%}
{%- set readings = signals | select('mapping') | selectattr('id','defined')
    | selectattr('id','eq','@QUANTITY@') | list
    if signals is sequence and signals is not mapping and signals is not string else [] -%}
{%- set s = readings[0] if readings | length == 1 else {} -%}
{{- s.value if s.get('quality') == 'OK' and s.get('unit') == '@UNIT@'
    and s.get('age_ms') is integer and 0 <= s.age_ms < 10000
    and s.get('sampled_at_ms') is integer and 0 <= s.sampled_at_ms <= 4294967295
    and s.get('value') is number and s.value is not boolean and s.value - s.value == 0
    else none -}}"""


def virtual_components(cube, base, selections):
    sources = set()
    components = {}
    for source, quantity in selections:
        match = re.fullmatch(r"virtual/([0-9A-F]{12}|[0-9A-F]{16})/([1-9][0-9]{0,9})", source)
        if not match or int(match[2]) > 0xffffffff or quantity not in VIRTUAL_SIGNALS:
            raise ValueError("Expected an exact Founder virtual source and supported climate quantity")
        token, number = match.groups()
        if (len(token) == 12 and token != cube[-12:]) or token == "0" * 16:
            raise ValueError("Wrong controller suffix or empty virtual token")
        sources.add(source)
        key = f"virtual_{token}_{number}_{quantity.split('.')[1]}"
        if key in components or len(sources) > 8:
            raise ValueError("Choose distinct signals from at most eight named sources")
        name, unit = VIRTUAL_SIGNALS[quantity]
        components[key] = {
            "platform": "sensor",
            "name": f"{name} {number}",
            "unique_id": f"{cube}_{key}",
            "state_class": "measurement",
            "unit_of_measurement": "°C" if unit == "C" else unit,
            "state_topic": f"{base}/virtual-signals",
            "availability_topic": f"{base}/availability",
            "expire_after": 30,
            "value_template": (VIRTUAL_TEMPLATE.replace("@SOURCE@", source)
                               .replace("@QUANTITY@", quantity).replace("@UNIT@", unit)),
        }
    return components


def discovery_payload(cube, vpd=(), *, virtual_signals=()):
    validate_ids([cube])
    base = f"grova/v1/cubes/{cube}"
    components = {}
    for key, name, device_class, unit in METRICS:
        components[key] = {
            "platform": "sensor",
            "name": name,
            "unique_id": f"{cube}_{key}",
            "device_class": device_class,
            "state_class": "measurement",
            "unit_of_measurement": unit,
            "state_topic": f"{base}/telemetry",
            "availability_topic": f"{base}/availability",
            "expire_after": 60,
            "value_template": "{{ value_json.get('environment', {}).get('" + key + "') }}",
        }
    vpd = list(vpd)
    if any(quantity not in VPD for _, quantity in vpd):
        raise ValueError("Use --virtual-signal for quantities other than VPD")
    components.update(virtual_components(cube, base, [*vpd, *virtual_signals]))
    return {
        "device": {"identifiers": [cube], "name": cube, "manufacturer": "GROVA", "model": "Founder S3"},
        "origin": {"name": "GROVA Founder discovery"},
        "components": components,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("controller", help="Exact cube_id from Founder status")
    parser.add_argument("output", type=Path, help="Destination JSON file for mosquitto_pub -f")
    parser.add_argument("--vpd", nargs=2, action="append", default=[], metavar=("SOURCE", "QUANTITY"),
                        help="Add a named VPD quantity (repeatable)")
    parser.add_argument("--virtual-signal", nargs=2, action="append", default=[], metavar=("SOURCE", "QUANTITY"),
                        help="Add one exact source and signal ID from virtual-signals (repeatable)")
    args = parser.parse_args()
    try:
        config = discovery_payload(args.controller, args.vpd, virtual_signals=args.virtual_signal)
    except ValueError as error:
        parser.error(str(error))
    args.output.write_text(json.dumps(config, indent=2), encoding="utf-8")
    print(f"homeassistant/device/{args.controller}/config")
