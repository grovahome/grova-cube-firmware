"""Run controller Python tests with saved fixtures and loopback HTTP only."""

import argparse
from importlib.util import find_spec
from pathlib import Path
import unittest
from unittest.mock import patch


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-v", "--verbose", action="store_true")
    args = parser.parse_args()
    requirements = {
        "jsonschema": "jsonschema==4.25.1",
        "paho.mqtt": "paho-mqtt==2.1.0",
        "cryptography": "cryptography[ssh]==50.0.0",
    }
    missing = [requirement for module, requirement in requirements.items()
               if not find_spec(module.partition(".")[0]) or not find_spec(module)]
    if missing:
        parser.error("Missing test dependencies " + ", ".join(missing))

    tests = unittest.defaultTestLoader.discover(str(Path(__file__).resolve().parent), pattern="*_test.py")
    # Skip at the dependency boundary, before provisioning disposable accounts
    # or starting a broker. Pure topic, sensor and discovery checks still run.
    reason = "Offline run excludes Mosquitto integration"
    with patch("mqtt_acl_test.broker_fixture", side_effect=unittest.SkipTest(reason)), \
         patch("mqtt_acl_test.broker", side_effect=unittest.SkipTest(reason)):
        result = unittest.TextTestRunner(verbosity=2 if args.verbose else 1).run(tests)
    for case, why in result.skipped:
        print(f"Skipped {case.id()} ({why})")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
