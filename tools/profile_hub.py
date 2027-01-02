"""Build a standalone download page from explicitly approved catalog revisions."""

import argparse
import base64
from html import escape
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from jsonschema import ValidationError

from validate_profiles import ROOT, profile_validator, read_verified_catalog


def profile_card(entry, profile, raw):
    name, version, author, license_name, category, profile_id = (
        escape(profile[key]) for key in ("name", "version", "author", "license", "category", "id"))
    description = escape(profile["description"])
    firmware = escape(profile.get("minimum_firmware_version", ""))
    notes = "".join(f"<li>{escape(note)}</li>" for note in profile["safety_notes"])
    data = base64.b64encode(raw).decode("ascii")
    return f"""<article data-firmware="{firmware}">
<h2>{name}</h2><p>{profile_id} · {version} · {category}</p><p>{description}</p>
<p>{author} · {license_name}</p><p>Firmware: {firmware or "No version specified"}</p>
<details><summary>Review notes and checksum</summary><ul>{notes}</ul>
<code>SHA-256 {entry['sha256']}</code></details>
<a download="{profile_id}-{version}.json" href="data:application/json;base64,{data}">Download JSON</a>
</article>"""


def build(catalog, approved, destination):
    packages = read_verified_catalog(catalog, profile_validator())
    known = {entry["sha256"] for entry, _, _ in packages}
    if not approved or set(approved) - known:
        raise ValueError("Select at least one reviewed SHA-256 from this verified catalog")
    cards = [profile_card(entry, profile, raw) for entry, profile, raw in packages if entry["sha256"] in approved]
    template = Path(__file__).with_name("profile_hub.html").read_text(encoding="utf-8")
    page = template.replace("<!-- profiles -->", "\n".join(cards))
    with TemporaryDirectory(dir=destination.parent) as directory:
        stage = Path(directory) / "catalog.html"
        stage.write_text(page, encoding="utf-8")
        os.link(stage, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="New HTML file")
    parser.add_argument("--catalog", type=Path, default=ROOT / "profiles/catalog.json")
    parser.add_argument("--approve", action="append", required=True, metavar="SHA256")
    args = parser.parse_args()
    try:
        build(args.catalog, args.approve, args.destination)
    except (OSError, ValueError, ValidationError, RecursionError) as error:
        parser.exit(1, f"Could not build the profile page: {error}\n")


if __name__ == "__main__":
    main()
