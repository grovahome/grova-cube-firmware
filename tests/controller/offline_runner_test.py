"""Check offline suite selection with no site packages or real broker."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


RUNNER = Path(__file__).with_name("run_offline_python.py")


class OfflineRunnerTest(unittest.TestCase):
    def cli(self, *args, runner=RUNNER, status=0):
        result = subprocess.run([sys.executable, "-S", runner, *args], env=dict(os.environ, PYTHONPATH=""),
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, status, result.stderr)
        return result

    def test_inventory_and_selection_without_site_packages(self):
        names = self.cli("--list").stdout.splitlines()
        self.assertEqual(names, sorted(set(names)))
        self.assertIn("history_report", names)
        self.assertIn("cycle_journal", names)
        self.assertNotIn("ha_discovery", names)
        output = self.cli("--suite", "host_build", "--suite", "http_routes", "-v").stderr
        self.assertLess(output.index("host_build_test."), output.index("http_routes_test."))
        self.assertNotIn("mqtt_acl_test.", output)

    def test_unknown_ambiguous_and_empty_selections_fail(self):
        for args in (("--suite", "unknown"), ("--suite", "../host_build"), ("--suite", "host_build.test"),
                     ("--suite", "host_build", "--suite", "host_build"), ("--list", "--suite", "host_build")):
            with self.subTest(args=args):
                self.cli(*args, status=2)
        with tempfile.TemporaryDirectory() as directory:
            runner = Path(shutil.copy(RUNNER, directory))
            runner.with_name("empty_test.py").touch()
            error = self.cli("--suite", "empty", runner=runner, status=2).stderr
            self.assertIn("No Python tests found in empty", error)

    def test_only_selected_requirements_are_checked(self):
        result = self.cli("--suite", "cycle_journal", "--suite", "history_report", status=2)
        self.assertIn("Missing test dependencies jsonschema", result.stderr)
        self.assertNotIn("cryptography", result.stderr)
        self.assertNotIn("paho", result.stderr)
        result = self.cli(status=2)
        for package in ("jsonschema", "paho-mqtt", "cryptography"):
            self.assertIn(package, result.stderr)

    def test_default_and_selected_runs_both_skip_broker_setup_and_startup(self):
        with tempfile.TemporaryDirectory() as directory:
            runner = Path(shutil.copy(RUNNER, directory))
            package = Path(directory) / "paho"
            package.mkdir()
            (package / "__init__.py").touch()
            (package / "mqtt.py").touch()
            runner.with_name("mqtt_acl_test.py").write_text("""
import unittest

def broker_fixture():
    raise AssertionError("Unexpected account provisioning")

def broker():
    raise AssertionError("Unexpected startup")

class Checks(unittest.TestCase):
    def test_setup(self):
        broker_fixture()

    def test_startup(self):
        broker()

    def test_offline(self):
        print("local check")
""")
            for args in ((), ("--suite", "mqtt_acl")):
                result = self.cli(*args, runner=runner)
                self.assertIn("local check", result.stdout)
                self.assertEqual(result.stdout.count("Offline run excludes Mosquitto integration"), 2)


if __name__ == "__main__":
    unittest.main()
