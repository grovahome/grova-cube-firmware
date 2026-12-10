"""Clone, archive or recover portable profile files without contacting a controller."""

import argparse
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from jsonschema import ValidationError

from validate_profiles import (
    MAX_PROFILE_BYTES, decode_profile, profile_validator, read_profile_bytes, validate_profile,
    validation_failure,
)


def read_validated(path, validator):
    try:
        raw = read_profile_bytes(path)
        profile = decode_profile(raw)
        validate_profile(profile, validator)
    except (ValidationError, ValueError, RecursionError) as error:
        raise ValueError(validation_failure(error)) from error
    return profile, raw


def write_new(destination, raw):
    if len(raw) > MAX_PROFILE_BYTES:
        raise ValueError(f"Profile exceeds {MAX_PROFILE_BYTES} bytes")
    destination.parent.mkdir(parents=True, exist_ok=True)
    # Publish the complete file using an exclusive hard link on the same filesystem.
    with TemporaryDirectory(dir=destination.parent) as staged:
        temporary = Path(staged) / "profile.json"
        temporary.write_bytes(raw)
        os.link(temporary, destination)


def version_file(library, profile_id, version, validator):
    id_schema = validator.schema["properties"]["id"]
    version_schema = validator.schema["$defs"]["version"]
    if (not validator.evolve(schema=id_schema).is_valid(profile_id) or
            not validator.evolve(schema=version_schema).is_valid(version)):
        raise ValueError("Invalid profile ID or version")
    directory = library.resolve()
    destination = directory / f"profile-{profile_id}" / f"{version}.json"
    if destination.resolve() != destination:
        raise ValueError("Archive path resolves through a link")
    return destination


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    clone = commands.add_parser("clone", help="Save a validated profile with a new ID and version")
    clone.add_argument("source", type=Path)
    clone.add_argument("destination", type=Path)
    clone.add_argument("--id", required=True)
    clone.add_argument("--version", required=True)
    archive = commands.add_parser("archive", help="Store immutable profile bytes by ID and version")
    archive.add_argument("source", type=Path)
    archive.add_argument("--library", type=Path, required=True)
    restore = commands.add_parser("restore", help="Recover a validated archived profile to a new file")
    restore.add_argument("id")
    restore.add_argument("version")
    restore.add_argument("destination", type=Path)
    restore.add_argument("--library", type=Path, required=True)
    args = parser.parse_args()
    validator = profile_validator()

    try:
        if args.command == "restore":
            source = version_file(args.library, args.id, args.version, validator)
            profile, raw = read_validated(source, validator)
            if profile["id"] != args.id or profile["version"] != args.version:
                raise ValueError("Archived profile identity does not match the requested revision")
            destination = args.destination
        else:
            profile, raw = read_validated(args.source, validator)
            if args.command == "clone":
                if profile["id"] == args.id:
                    raise ValueError("A clone requires a different profile ID")
                profile.update(id=args.id, version=args.version)
                validate_profile(profile, validator)
                raw = (json.dumps(profile, ensure_ascii=False, separators=(",", ":")) + "\n").encode("utf-8")
                destination = args.destination
            else:
                destination = version_file(args.library, profile["id"], profile["version"], validator)
        write_new(destination, raw)
    except ValidationError as error:
        print(validation_failure(error), file=sys.stderr)
        return 1
    except FileExistsError:
        print("Destination already exists", file=sys.stderr)
        return 1
    except (OSError, RuntimeError):
        print("Could not access profile storage", file=sys.stderr)
        return 1
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    print(destination)
    return 0


if __name__ == "__main__":
    sys.exit(main())
