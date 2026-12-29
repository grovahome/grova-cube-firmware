"""Build and run an isolated Founder fixture, interactively or as a checked scenario."""

import argparse
import json
from pathlib import Path
import subprocess
import sys

from app_harness import app_command

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from host_build import build_directory

EXAMPLE = Path(__file__).with_name("virtual_core_recovery.jsonl")


def unique_fields(items):
    result = dict(items)
    if len(result) != len(items):
        raise ValueError("duplicate field")
    return result


def read_scenario(path):
    steps = []
    with path.open(encoding="utf-8") as stream:
        for line, raw in enumerate(stream, 1):
            try:
                item = json.loads(raw, object_pairs_hook=unique_fields)
                if not isinstance(item, dict) or set(item) != {"action", "expect"}:
                    raise ValueError("expected action and expect")
                action, expected = item["action"], item["expect"]
                if not isinstance(action, dict) or len(action) != 1 or not isinstance(expected, dict) or not expected:
                    raise ValueError("expected one action and a nonempty expectation")
                if not isinstance(expected.setdefault("ok", True), bool):
                    raise ValueError("expected boolean ok")
                if not expected["ok"] and not isinstance(expected.get("error"), str):
                    raise ValueError("expected an error code with ok=false")
                json.dumps(expected, allow_nan=False)
                wire = json.dumps(action, allow_nan=False, separators=(",", ":"))
                if len(wire) > 1024:
                    raise ValueError("action too long")
                steps.append((wire, expected))
            except (ValueError, RecursionError) as error:
                raise ValueError(f"line {line}: {error}") from error
    if not steps:
        raise ValueError("empty scenario")
    return steps


def compare(expected, actual, location):
    """Match an explicit subset. Missing fields, null, false and zero are distinct."""
    if isinstance(expected, dict) and isinstance(actual, dict):
        if not expected:
            raise ValueError(f"{location}: empty expectation")
        for name, value in expected.items():
            if name not in actual:
                raise ValueError(f"{location}.{name}: missing field")
            compare(value, actual[name], f"{location}.{name}")
        return
    if isinstance(expected, list) or expected != actual or isinstance(expected, bool) != isinstance(actual, bool):
        raise ValueError(f"{location}: expected {expected!r}, got {actual!r}")


def check_scenario(binary, steps):
    result = subprocess.run([binary, "--virtual-core"], cwd=ROOT, text=True, capture_output=True,
                            input="\n".join(wire for wire, _ in steps), check=True, timeout=60)
    replies = result.stdout.splitlines()
    if len(replies) != len(steps):
        raise ValueError(f"expected {len(steps)} responses, got {len(replies)}")
    for line, ((_, expected), raw) in enumerate(zip(steps, replies), 1):
        compare(expected, json.loads(raw, object_pairs_hook=unique_fields), f"line {line}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--zig", action="store_true")
    parser.add_argument("--check", nargs="?", type=Path, const=EXAMPLE, metavar="SCENARIO",
                        help="Check the included recovery example or a custom JSONL scenario")
    parser.add_argument("--harness", type=Path, help="Reuse a trusted native --save-app-harness build")
    args = parser.parse_args()
    try:
        steps = read_scenario(args.check) if args.check else None
        with build_directory("grova-virtual-core-") as directory:
            if args.harness:
                binary = args.harness.resolve(strict=True)
            else:
                if not (ROOT / ".pio/libdeps/grova_founder_s3/ArduinoJson/src/ArduinoJson.h").is_file():
                    parser.error("Missing ArduinoJson for grova_founder_s3. See docs/virtual-core.md.")
                binary = directory / "virtual-core.exe"
                command = app_command(ROOT, directory, binary, args.compiler, args.zig)
                subprocess.run(command, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=sys.stderr, check=True)
            if steps:
                check_scenario(binary, steps)
                print(f"{args.check}: {len(steps)} steps passed")
                return 0
            if sys.stdin.isatty():
                print('Ready. Enter {"status":true} or see docs/virtual-core.md.', file=sys.stderr)
            return subprocess.run([binary, "--virtual-core"], cwd=ROOT).returncode
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Virtual Core: {error}\n")


if __name__ == "__main__":
    sys.exit(main())
