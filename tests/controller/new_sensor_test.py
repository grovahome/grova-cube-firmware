"""Exercise the offline driver kit and prepare the native TestLux profile."""

import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import new_sensor
from sensor_inventory import ADDRESSES, MODELS, SIGNAL_MODELS


def example_address():
    # Avoid reserving a real production address for a test-only chip.
    used = {addr for addresses in ADDRESSES.values() for addr in addresses}
    return next(addr for addr in range(0x20, 0x30) if addr not in used)


def extra_sensor_profile(directory):
    """Apply the real CLI's patch to an isolated tree, never to the working copy."""
    for path in (new_sensor.CATALOG, new_sensor.INVENTORY):
        (directory / path).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / path, directory / path)
    output = directory / "driver.patch"
    subprocess.run([sys.executable, ROOT / "tools/new_sensor.py", "TestLux", hex(example_address()),
                    "light.lux", "--conversion-ms", "25", "--output", output], check=True,
                   stdout=subprocess.PIPE)
    # Temporary directories can be inside another checkout.
    subprocess.run(["git", "apply", "--no-index", "--whitespace=error", "driver.patch"],
                   cwd=directory, check=True, env=dict(os.environ, GIT_CEILING_DIRECTORIES=str(directory.parent)))
    inventory = runpy.run_path(str(directory / new_sensor.INVENTORY))
    assert inventory["MODELS"]["TestLux"] == ((example_address(),), ("light.lux",))
    return inventory


def check_extra_inventory(metadata, inventory):
    from sensor_recovery_test import check_native_inventory
    import check_sensor_recovery
    with patch.object(check_sensor_recovery, "ADDRESSES", metadata["ADDRESSES"]), \
         patch.object(check_sensor_recovery, "PHYSICAL_SIGNALS", metadata["SIGNAL_MODELS"]):
        check_native_inventory(inventory)


class SensorKitTest(unittest.TestCase):
    def test_generated_patch_applies_with_no_registered_driver_changes(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            generated = extra_sensor_profile(root)
            self.assertEqual({**MODELS, "TestLux": ((example_address(),), ("light.lux",))}, generated["MODELS"])
            self.assertEqual(generated["SIGNAL_MODELS"]["light.lux"], ("lx", (*SIGNAL_MODELS["light.lux"][1], "TestLux")))
            catalog = (root / new_sensor.CATALOG).read_text()
            self.assertIn(f'SingleConversionSensor<TestLuxProtocol, 0x{example_address():02X}, 25>', catalog)
            self.assertIn('("TestLux", SIGNAL_LIGHT_LUX)', catalog)
            self.assertGreater(catalog.index('"TestLux"'), catalog.index('"VL53L0X"'))
            self.assertIn('return false;', (root / "src/controller/testlux_sensor.h").read_text())
            self.assertNotIn("TestLux", ADDRESSES)
            self.assertNotIn('"TestLux"', (ROOT / new_sensor.CATALOG).read_text())

    def test_every_quantity_uses_its_registered_symbol_and_unit(self):
        for name, spec in new_sensor.PHYSICAL_SIGNALS.items():
            with self.subTest(name=name):
                content = new_sensor.sensor_patch("Trial1", example_address(), name, 0)
                self.assertIn(f'("Trial1", {new_sensor.identifier(name)})', content)
                self.assertIn(f"{name} in {spec.unit}", content)

    def test_reject_names_colliding_with_an_existing_source_or_header(self):
        for name in ("", "2Chip", "../Chip", "A" * 29, 'A"\n', "X@ch1", "Té", "SHT4x", "vl53l0X"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                new_sensor.sensor_patch(name, example_address(), "light.lux", 1)
        with tempfile.TemporaryDirectory() as temp:
            conflict = Path(temp) / "src/controller/trial1_sensor.h"
            conflict.parent.mkdir(parents=True)
            conflict.write_text("manual")
            with self.assertRaisesRegex(ValueError, "already exists"):
                new_sensor.sensor_patch("Trial1", example_address(), "light.lux", 1, Path(temp))

    def test_conflicting_addresses_and_invalid_timing_are_rejected(self):
        for address in (True, -1, 0, 7, 0x78, 0x80, 0x100, 0x3C, 0x3D, 0x70, 0x51,
                        *(a for group in ADDRESSES.values() for a in group)):
            with self.subTest(address=address), self.assertRaises(ValueError):
                new_sensor.sensor_patch("Trial1", address, "light.lux", 25)
        for delay in (-1, 0.5, True, 10000, 65536):
            with self.subTest(delay=delay), self.assertRaises(ValueError):
                new_sensor.sensor_patch("Trial1", example_address(), "light.lux", delay)
        with self.assertRaises(ValueError):
            new_sensor.sensor_patch("Trial1", example_address(), "custom.temperature", 25)

    def test_cli_never_clobbers_a_patch_or_writes_on_invalid_input(self):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / "driver.patch"
            for address in ("0x29", hex(example_address())):
                result = subprocess.run([sys.executable, ROOT / "tools/new_sensor.py", "Trial1", address,
                                         "light.lux", "--conversion-ms", "25", "--output", output],
                                        text=True, capture_output=True)
                self.assertEqual(result.returncode, 2)
                self.assertNotIn("Traceback", result.stderr)
                if address == "0x29":
                    self.assertFalse(output.exists())
                    output.write_text("saved")
                else:
                    self.assertEqual(output.read_text(), "saved")


if __name__ == "__main__":
    unittest.main()
