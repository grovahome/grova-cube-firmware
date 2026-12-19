"""Validate portable GROVA profiles against the versioned exchange contract."""

import argparse
import hashlib
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAX_PROFILE_BYTES = 12 * 1024
CATALOG_METADATA = ("id", "version", "name", "category", "author", "license")
CATALOG_FOLDERS = ("examples", "library")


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


def read_profile_bytes(path):
    with path.open("rb") as file:
        raw = file.read(MAX_PROFILE_BYTES + 1)
    if len(raw) > MAX_PROFILE_BYTES:
        raise ValueError(f"Profile exceeds {MAX_PROFILE_BYTES} bytes")
    return raw


def decode_profile(raw):
    profile = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_object,
                         parse_float=finite_float, parse_constant=finite_float)
    try:
        json.dumps(profile, ensure_ascii=False).encode("utf-8")
    except UnicodeEncodeError as error:
        raise ValueError("Unpaired Unicode surrogate in profile") from error
    return profile


def load_profile(path):
    return decode_profile(read_profile_bytes(path))


def validate_profile(profile, validator, firmware_version=None):
    validator.validate(profile)
    if (firmware_version is not None and "minimum_firmware_version" in profile and
            profile["minimum_firmware_version"] != firmware_version):
        raise ValueError("Profile firmware requirement does not match the target")
    phases = profile.get("phases", [])
    if len({phase["id"] for phase in phases}) != len(phases):
        raise ValueError("Phase IDs must be distinct")
    sensors, devices = profile["sensor_roles"], profile["device_roles"]
    if sensors.keys() & devices.keys():
        raise ValueError("Sensor and device role IDs must be distinct")
    if "zones" in profile:
        assigned = set()
        for zone in profile["zones"].values():
            members, inputs = set(zone["devices"]), set(zone["sensors"])
            if members & assigned or members - devices.keys() or inputs - sensors.keys():
                raise ValueError("Unknown zone member or device role assigned more than once")
            assigned.update(members)
            for member in members:
                for rule in profile["automation"].get(member, {}).get("rules", []):
                    if rule["sensor_role"] not in inputs:
                        raise ValueError("Rule uses a sensor role outside the device zone")
        if assigned != devices.keys():
            raise ValueError("Every device role needs one owner zone")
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
    from jsonschema import Draft202012Validator

    schema = json.loads((ROOT / "profiles" / "schema.json").read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    return Draft202012Validator(schema)


def read_verified_catalog(path, validator=None):
    catalog = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
    if (not isinstance(catalog, dict) or catalog.keys() != {"format", "schema_version", "profiles"} or
            catalog["format"] != "grova-profile-catalog" or type(catalog["schema_version"]) is not int or
            catalog["schema_version"] != 1 or not isinstance(catalog["profiles"], list) or
            not catalog["profiles"]):
        raise ValueError("Expected a non-empty profile catalog with schema version 1")

    directory = path.parent.resolve()
    expected = {file.relative_to(directory).as_posix() for folder in CATALOG_FOLDERS
                for file in (directory / folder).glob("*.json")}
    paths, versions = set(), set()
    packages = []
    for entry in catalog["profiles"]:
        if (not isinstance(entry, dict) or entry.keys() != {*CATALOG_METADATA, "path", "sha256"} or
                any(not isinstance(value, str) for value in entry.values())):
            raise ValueError("Profile catalog entries require metadata, path and SHA-256")
        relative_path = entry["path"]
        if relative_path not in expected:
            raise ValueError(f"Unknown catalog profile path: {relative_path!r}")
        if relative_path in paths:
            raise ValueError(f"Duplicate catalog path: {relative_path}")
        if (entry["id"], entry["version"]) in versions:
            raise ValueError(f"Duplicate catalog profile version: {entry['id']} {entry['version']}")
        file = directory / relative_path
        if file.resolve() != file or not file.is_file():
            raise ValueError(f"Catalog profile must be a regular file: {relative_path}")
        raw = read_profile_bytes(file)
        if not re.fullmatch(r"[0-9a-f]{64}", entry["sha256"]) or hashlib.sha256(raw).hexdigest() != entry["sha256"]:
            raise ValueError(f"SHA-256 mismatch for {relative_path}")
        profile = decode_profile(raw)
        if validator is not None:
            validate_profile(profile, validator)
        if not isinstance(profile, dict) or any(entry[field] != profile.get(field) for field in CATALOG_METADATA):
            raise ValueError(f"Catalog metadata mismatch for {relative_path}")
        if not profile["license"].strip() or not profile["category"].strip():
            raise ValueError(f"Catalog profile needs a license and category: {relative_path}")
        profile_id, version = profile["id"], profile["version"]
        if relative_path not in (f"examples/{profile_id}.json", f"library/{profile_id}-{version}.json"):
            raise ValueError(f"Catalog profile path must match its identity: {relative_path}")
        paths.add(relative_path)
        versions.add((profile_id, version))
        packages.append((entry, profile, raw))
    missing = expected - paths
    if missing:
        raise ValueError(f"Unindexed profiles: {', '.join(sorted(missing))}")
    return packages


def validate_catalog(path, validator):
    return len(read_verified_catalog(path, validator))


def compare_profiles(base, candidate, validator, firmware_version=None):
    for profile in (base, candidate):
        validate_profile(profile, validator, firmware_version)
    if base["id"] != candidate["id"]:
        raise ValueError("Profile revisions must have the same ID")

    role_sections = ("sensor_roles", "device_roles", "automation")
    sections = {}
    for key in role_sections:
        previous, current = base[key], candidate[key]
        sections[key] = {
            "added": sorted(current.keys() - previous.keys()),
            "removed": sorted(previous.keys() - current.keys()),
            "changed": sorted(role for role in previous.keys() & current.keys()
                              if previous[role] != current[role]),
        }
    metadata = (base.keys() | candidate.keys()) - {*role_sections, "id", "version"}
    return {
        "profile_id": base["id"], "base_version": base["version"], "candidate_version": candidate["version"],
        "changed_fields": sorted(key for key in metadata if base.get(key) != candidate.get(key)),
        "roles": sections,
    }


def validation_failure(error):
    from jsonschema import ValidationError

    # Exception messages and instance paths can both contain supplied profile data.
    if isinstance(error, ValidationError):
        return f"Schema check failed ({error.validator})"
    if isinstance(error, json.JSONDecodeError):
        return f"Invalid JSON at line {error.lineno}, column {error.colno}"
    if isinstance(error, OSError):
        return "Could not read input"
    return "Invalid profile or catalog data"


def main():
    from jsonschema import ValidationError

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path, help="Profile files; defaults to profiles/examples/*.json")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--catalog", action="store_true", help="Verify the checked-in profile catalog")
    mode.add_argument("--compare", nargs=2, type=Path, metavar=("BASE", "CANDIDATE"),
                      help="Compare two validated revisions of the same portable profile")
    parser.add_argument("--firmware-version", help="Check individual profiles against this exact target version")
    args = parser.parse_args()
    validator = profile_validator()
    if args.catalog:
        if args.files or args.firmware_version is not None:
            parser.error("--catalog does not take profile file or target firmware arguments")
        index = ROOT / "profiles" / "catalog.json"
        try:
            count = validate_catalog(index, validator)
        except (ValidationError, ValueError, OSError, RuntimeError) as error:
            print(f"Catalog: {validation_failure(error)}", file=sys.stderr)
            return 1
        print(f"{index}: {count} profiles verified")
        return 0
    if args.compare:
        if args.files:
            parser.error("--compare takes exactly two profile files")
        try:
            base, candidate = (load_profile(path) for path in args.compare)
            report = compare_profiles(base, candidate, validator, args.firmware_version)
        except (ValidationError, ValueError, OSError, RecursionError) as error:
            print(f"Profile comparison: {validation_failure(error)}", file=sys.stderr)
            return 1
        print(json.dumps(report, indent=2))
        return 0
    files = args.files or sorted((ROOT / "profiles" / "examples").glob("*.json"))
    failed = False
    for position, path in enumerate(files, start=1):
        try:
            validate_profile(load_profile(path), validator, args.firmware_version)
        except (ValidationError, ValueError, OSError, RecursionError) as error:
            print(f"Input {position}: {validation_failure(error)}", file=sys.stderr)
            failed = True
        else:
            print(f"{path}: valid")
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
