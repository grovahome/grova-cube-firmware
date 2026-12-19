"""Generate the firmware's bounded, offline catalog from the checked-in examples."""

import argparse
import json
from pathlib import Path

from validate_profiles import CATALOG_METADATA, ROOT, read_verified_catalog

MAX_BUNDLED_PROFILES = 24
MAX_CATALOG_BYTES = 64 * 1024
HEADER = "grova_profile_catalog.inc"


def generate_catalog(path, destination):
    packages = read_verified_catalog(path)
    entries = []
    for entry, _, raw in packages:
        if entry["path"].startswith("examples/"):
            display = {field: entry[field] for field in CATALOG_METADATA}
            entries.append({**display, "profile": raw.decode("utf-8")})
    if not 0 < len(entries) <= MAX_BUNDLED_PROFILES:
        raise ValueError(f"Bundle must contain 1 to {MAX_BUNDLED_PROFILES} examples")
    catalog = {"format": "grova-bundled-profile-catalog", "schema_version": 1, "profiles": entries}
    encoded = json.dumps(catalog, ensure_ascii=True, separators=(",", ":"))
    if len(encoded) > MAX_CATALOG_BYTES or ')GROVA_PROFILE"' in encoded:
        raise ValueError("Profile catalog exceeds the firmware bundle limits")
    destination.mkdir(parents=True, exist_ok=True)
    header = destination / HEADER
    content = f'R"GROVA_PROFILE({encoded})GROVA_PROFILE"\n'
    if not header.exists() or header.read_text(encoding="ascii") != content:
        header.write_text(content, encoding="ascii", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    generate_catalog(ROOT / "profiles" / "catalog.json", args.destination)
