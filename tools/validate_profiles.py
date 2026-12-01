"""Validate portable GROVA profiles against the versioned exchange contract."""

import argparse
import json
import math
import sys
from pathlib import Path

from jsonschema import Draft202012Validator, ValidationError

ROOT = Path(__file__).resolve().parents[1]
MAX_PROFILE_BYTES = 12 * 1024


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"Duplicate JSON key: {key}")
        result[key] = value
    return result


def finite_float(text):
    value = float(text)
    if not math.isfinite(value):
        raise ValueError(f"Non-finite JSON number: {text}")
    return value


def load_profile(path):
    with path.open("rb") as file:
        raw = file.read(MAX_PROFILE_BYTES + 1)
    if len(raw) > MAX_PROFILE_BYTES:
        raise ValueError(f"Profile exceeds {MAX_PROFILE_BYTES} bytes")
    profile = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_object,
                         parse_float=finite_float, parse_constant=finite_float)
    try:
        json.dumps(profile, ensure_ascii=False).encode("utf-8")
    except UnicodeEncodeError as error:
        raise ValueError("Unpaired Unicode surrogate in profile") from error
    return profile


def validate_profile(profile, validator):
    validator.validate(profile)
    sensors, devices = profile["sensor_roles"], profile["device_roles"]
    if sensors.keys() & devices.keys():
        raise ValueError("Sensor and device role IDs must be distinct")
    for device_role, automation in profile["automation"].items():
        if device_role not in devices:
            raise ValueError(f"Unknown device role: {device_role}")
        capability = devices[device_role]["capability"]
        fallback = automation["fallback_percent"]
        if capability == "timed_pulse":
            if fallback != 0 or not {"pulse_ms", "cooldown_s"} <= automation.keys():
                raise ValueError(f"{device_role}: timed pulse needs a duration, cooldown and zero fallback")
        elif "pulse_ms" in automation or "cooldown_s" in automation:
            raise ValueError(f"{device_role}: pulse settings require timed_pulse")
        elif capability == "switch" and fallback not in (0, 100):
            raise ValueError(f"{device_role}: switch fallback must be 0 or 100")
        for rule in automation["rules"]:
            if rule["sensor_role"] not in sensors:
                raise ValueError(f"{device_role}: unknown sensor role {rule['sensor_role']}")
            if rule["hysteresis"] > rule["band"]:
                raise ValueError(f"{device_role}: hysteresis exceeds the rule band")


def profile_validator():
    schema = json.loads((ROOT / "profiles" / "schema.json").read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    return Draft202012Validator(schema)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path, help="Profile files; defaults to profiles/examples/*.json")
    args = parser.parse_args()
    validator = profile_validator()
    files = args.files or sorted((ROOT / "profiles" / "examples").glob("*.json"))
    failed = False
    for path in files:
        try:
            validate_profile(load_profile(path), validator)
        except ValidationError as error:
            location = ".".join(str(part) for part in error.absolute_path) or "$"
            print(f"{path}: {location}: {error.message}", file=sys.stderr)
            failed = True
        except (ValueError, OSError, RecursionError) as error:
            print(f"{path}: {error}", file=sys.stderr)
            failed = True
        else:
            print(f"{path}: valid")
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
