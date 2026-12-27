"""Run controller Python tests with saved fixtures and loopback HTTP only."""

import argparse
from contextlib import ExitStack
from importlib.util import find_spec
from pathlib import Path
import unittest
from unittest.mock import patch


DIRECTORY = Path(__file__).resolve().parent
REQUIREMENTS = {
    "jsonschema": ("jsonschema==4.25.1", {"cycle_journal", "profile_format"}),
    "paho.mqtt": ("paho-mqtt==2.1.0", {"mqtt_acl"}),
    "cryptography": ("cryptography[ssh]==50.0.0", {"founder_https", "paired_mqtt_command"}),
}


def installed(module):
    try:
        return find_spec(module) is not None
    except ModuleNotFoundError:
        return False  # The parent package of a dotted name is missing.


def main():
    # ha_discovery_test consumes captures from the native application runner.
    suites = sorted(p.name.removesuffix("_test.py") for p in DIRECTORY.glob("*_test.py")
                    if p.name != "ha_discovery_test.py" and p.stem.isidentifier() and p.is_file())
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-v", "--verbose", action="store_true")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--list", action="store_true", help="List suite names without importing tests")
    selection.add_argument("--suite", action="append", choices=suites, metavar="NAME",
                           help="Run a listed suite (repeat for multiple suites, default: all)")
    args = parser.parse_args()
    if args.list:
        print(*suites, sep="\n")
        return 0
    names = args.suite or suites
    if not names or len(set(names)) != len(names):
        parser.error("Choose at least one suite and list each name only once")
    missing = [requirement for module, (requirement, users) in REQUIREMENTS.items()
               if not users.isdisjoint(names) and not installed(module)]
    if missing:
        parser.error("Missing test dependencies " + ", ".join(missing))

    tests = unittest.TestSuite()
    patterns = [f"{name}_test.py" for name in names] if args.suite else ["*_test.py"]
    for pattern in patterns:
        suite = unittest.defaultTestLoader.discover(str(DIRECTORY), pattern=pattern)
        if not suite.countTestCases():
            parser.error(f"No Python tests found in {pattern}")
        tests.addTest(suite)

    # Skip at the dependency boundary, before provisioning disposable accounts
    # or starting a broker. Pure topic, sensor and discovery checks still run.
    with ExitStack() as stack:
        if "mqtt_acl" in names:
            for fixture in ("broker_fixture", "broker"):
                skip = unittest.SkipTest("Offline run excludes Mosquitto integration")
                stack.enter_context(patch(f"mqtt_acl_test.{fixture}", side_effect=skip))
        result = unittest.TextTestRunner(verbosity=2 if args.verbose else 1).run(tests)
    for case, why in result.skipped:
        print(f"Skipped {case.id()} ({why})")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
