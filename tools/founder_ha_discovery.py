"""Generate one retained Home Assistant MQTT device discovery document for a Founder."""

import argparse
import json
from pathlib import Path

from founder_mqtt_acl import validate_ids


METRICS = (
    ("temperature_c", "Temperature", "temperature", "\u00b0C"),
    ("humidity_pct", "Humidity", "humidity", "%"),
    ("pressure_hpa", "Pressure", "pressure", "hPa"),
    ("co2_ppm", "CO2", "carbon_dioxide", "ppm"),
    ("lux", "Illuminance", "illuminance", "lx"),
)


def discovery_payload(cube):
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
    return {
        "device": {"identifiers": [cube], "name": cube, "manufacturer": "GROVA", "model": "Founder S3"},
        "origin": {"name": "GROVA Founder discovery"},
        "components": components,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("controller", help="Exact cube_id from Founder status")
    parser.add_argument("output", type=Path, help="Destination JSON file for mosquitto_pub -f")
    args = parser.parse_args()
    try:
        config = discovery_payload(args.controller)
    except ValueError as error:
        parser.error(str(error))
    args.output.write_text(json.dumps(config, indent=2), encoding="utf-8")
    print(f"homeassistant/device/{args.controller}/config")
