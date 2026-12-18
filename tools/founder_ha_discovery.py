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

# A numeric MQTT sensor treats an empty string as no update. Render None
# explicitly so a missing or ambiguous sample clears the previous reading.
# Subtracting a number from itself gives zero only for finite values.
VPD_TEMPLATE = """\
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
{{- s.value if s.get('quality') == 'OK' and s.get('unit') == 'kPa'
    and s.get('age_ms') is integer and 0 <= s.age_ms < 10000
    and s.get('sampled_at_ms') is integer and 0 <= s.sampled_at_ms <= 4294967295
    and s.get('value') is number and s.value is not boolean and s.value - s.value == 0
    else none -}}"""


def vpd_components(cube, base, selections):
    sources = set()
    components = {}
    for source, quantity in selections:
        match = re.fullmatch(r"virtual/([0-9A-F]{12}|[0-9A-F]{16})/([1-9][0-9]{0,9})", source)
        if not match or int(match[2]) > 0xffffffff or quantity not in VPD:
            raise ValueError("Expected an exact Founder virtual source and VPD quantity")
        token, number = match.groups()
        if (len(token) == 12 and token != cube[-12:]) or token == "0" * 16:
            raise ValueError("Wrong controller suffix or empty virtual token")
        sources.add(source)
        key = f"virtual_{token}_{number}_{quantity.split('.')[1]}"
        if key in components or len(sources) > 8:
            raise ValueError("Choose distinct VPD signals from at most eight named sources")
        components[key] = {
            "platform": "sensor",
            "name": f"{VPD[quantity]} {number}",
            "unique_id": f"{cube}_{key}",
            "state_class": "measurement",
            "unit_of_measurement": "kPa",
            "state_topic": f"{base}/virtual-signals",
            "availability_topic": f"{base}/availability",
            "expire_after": 30,
            "value_template": VPD_TEMPLATE.replace("@SOURCE@", source).replace("@QUANTITY@", quantity),
        }
    return components


def discovery_payload(cube, vpd=()):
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
    components.update(vpd_components(cube, base, vpd))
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
                        help="Add one exact named virtual source and quantity from virtual-signals (repeatable)")
    args = parser.parse_args()
    try:
        config = discovery_payload(args.controller, args.vpd)
    except ValueError as error:
        parser.error(str(error))
    args.output.write_text(json.dumps(config, indent=2), encoding="utf-8")
    print(f"homeassistant/device/{args.controller}/config")
