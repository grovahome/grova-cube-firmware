"""Exercise the offline driver kit and prepare the native TestLux profile."""

import json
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
import generate_driver_kit
import new_sensor
from sensor_inventory import ADDRESSES, MODELS, SIGNAL_MODELS


def example_address():
    # Avoid reserving a real production address for a test-only chip.
    used = {addr for addresses in ADDRESSES.values() for addr in addresses}
    return next(addr for addr in range(0x08, 0x78) if addr not in used and addr not in new_sensor.RESERVED)


def extra_sensor_profile(directory):
    """Apply the real CLI's patch to an isolated tree, never to the working copy."""
    # Generate TestLux in a copy without the test-only override header.
    cli = Path("tools/new_sensor.py")
    for path in (new_sensor.CATALOG, new_sensor.INVENTORY, cli,
                 Path("tools/generate_physical_signals.py"), Path("tools/founder_sensor_contract.py")):
        (directory / path).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / path, directory / path)
    output = directory / "driver.patch"
    subprocess.run([sys.executable, directory / cli, "TestLux", hex(example_address()),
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
    # A real driver using the former example name Trial1 must not break the suite.
    model = next(f"Trial{n}" for n in range(1, len(MODELS) + 2)
                 if f"trial{n}" not in {m.lower() for m in MODELS})

    def test_dashboard_kit_is_current(self):
        saved = generate_driver_kit.OUTPUT.read_text(encoding="utf-8")
        self.assertEqual(saved, generate_driver_kit.dashboard(),
                         "Run python tools/generate_driver_kit.py to refresh driver-kit.js")
        self.assertNotIn("\0", saved)
        self.assertNotIn("</script", saved.lower())

    @unittest.skipUnless(shutil.which("node"), "Node is needed to run the dashboard generator")
    def test_browser_and_cli_generate_identical_patches(self):
        used = {address for addresses in ADDRESSES.values() for address in addresses}
        free = [a for a in range(8, 120) if a not in new_sensor.RESERVED and a not in used]
        cases = [(self.model, addr, signal, ms) for signal in new_sensor.PHYSICAL_SIGNALS
                 for addr, ms in [(free[0], 0), (free[-1], 9999)]]
        kit = generate_driver_kit.OUTPUT
        script = (kit.with_name("physical-signals.js").read_text(encoding="utf-8")
                  + kit.read_text(encoding="utf-8")
                  + f"const patches={json.dumps(cases)}.map(args=>driverPatch(...args));"
                  + "process.stdout.write(JSON.stringify({driverKit,patches}));")
        result = json.loads(subprocess.check_output(["node", "-"], input=script, text=True))
        self.assertIn("testlux", result["driverKit"]["blocked"])
        self.assertEqual(result["driverKit"]["models"], {model: list(addrs) for model, addrs in ADDRESSES.items()})
        self.assertEqual(result["driverKit"]["reserved"], {str(k): v for k, v in new_sensor.RESERVED.items()})
        self.assertEqual(result["patches"], [new_sensor.sensor_patch(*case) for case in cases])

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
            listing = subprocess.check_output([sys.executable, root / "tools/new_sensor.py", "--list", "TestLux"],
                                              cwd=root, text=True)
            self.assertIn("light.lux", listing)
            self.assertIn(f"TestLux  0x{example_address():02X}", listing)

    def test_list_uses_registered_signals_and_distinguishes_chip_limits(self):
        with tempfile.TemporaryDirectory() as temp:
            command = [sys.executable, ROOT / "tools/new_sensor.py", "--list"]
            listing = subprocess.check_output(command, cwd=temp, text=True)
            self.assertIn("No bus scan", listing)
            for signal, spec in new_sensor.PHYSICAL_SIGNALS.items():
                self.assertIn(f"{signal}  (MQTT {spec.minimum}..{spec.maximum} {spec.unit})", listing)
            for model in MODELS:
                self.assertIn(model, listing)
            distance = subprocess.check_output([*command, "mm"], cwd=temp, text=True)
            self.assertIn("distance.mm  (MQTT 0..100000 mm)", distance)
            self.assertIn("VL53L0X  0x29 (30..2000 mm)", distance)
            self.assertNotIn("light.lux", distance)
            self.assertEqual(list(Path(temp).iterdir()), [])

    def test_filters_match_a_single_driver_and_address(self):
        def lookup(query):
            return "\n".join(new_sensor.catalogue_lines(query))

        shared = lookup("0x76")
        self.assertIn("BMP280", shared)
        self.assertIn("BME280", shared)
        self.assertNotIn("0x77", shared)
        self.assertNotIn("BMP280", lookup("humidity 0x76"))
        self.assertIn("BME280", lookup("humidity 0x76"))
        climate = lookup("sHt41 0X44 °C")
        self.assertIn("SHT4x (SHT41)  0x44", climate)
        self.assertIn("climate.temperature_c", climate)
        self.assertNotIn("climate.humidity_pct", climate)
        self.assertNotIn("0x45", climate)
        self.assertIn("climate.co2_ppm", lookup("CO₂"))
        self.assertEqual(lookup("0x44 0x45"), "")
        self.assertEqual(lookup("SHT41 0x76"), "")

    def test_cli_rejects_mixed_modes_and_incomplete_proposals(self):
        with tempfile.TemporaryDirectory() as temp:
            command = [sys.executable, ROOT / "tools/new_sensor.py"]
            proposal = [self.model, hex(example_address()), "light.lux"]
            for options in (["--list", "--output", "draft.patch"], ["--list", "--check"],
                            ["--list", "--conversion-ms", "0"], [*proposal, "--list"],
                            ["--wizard", "--list"], ["--wizard", "--conversion-ms", "0"],
                            [*proposal, "--wizard"], [*proposal, "--conversion-ms", "25"],
                            [*proposal, "--check"], ["--conversion-ms", "25", "--output", "draft.patch"]):
                with self.subTest(options=options):
                    result = subprocess.run([*command, *options], cwd=temp, input="", capture_output=True, text=True)
                    self.assertEqual(result.returncode, 2)
                    self.assertNotIn("Traceback", result.stderr)
            self.assertEqual(list(Path(temp).iterdir()), [])

    def test_wizard_retries_only_the_invalid_field_and_previews_without_writing(self):
        with tempfile.TemporaryDirectory() as temp:
            number = list(new_sensor.PHYSICAL_SIGNALS).index("light.lux") + 1
            answers = ["testLux", "sht4x", self.model, "bad", "0x51", "0x29", str(example_address()),
                       "0", "unknown", str(number), "1.2", "10000", "25"]
            result = subprocess.run([sys.executable, ROOT / "tools/new_sensor.py", "--wizard"],
                                    cwd=temp, input="\n".join(answers), capture_output=True, text=True, check=True)
            for hint in ("testlux_sensor.h", "SHT4x", "RTC", "VL53L0X", "Choose a registered",
                         "0–9999", "light.lux (lx), 25 ms", "No files written"):
                self.assertIn(hint, result.stdout)
            for i, (name, spec) in enumerate(new_sensor.PHYSICAL_SIGNALS.items(), 1):
                self.assertIn(f"{i}. {name} ({spec.unit})", result.stdout)
            self.assertIn(f"{self.model} 0x{example_address():02X} light.lux --conversion-ms 25 "
                          f"--output {self.model.lower()}.patch", result.stdout)
            self.assertEqual(list(Path(temp).iterdir()), [])

    def test_wizard_only_creates_the_requested_patch_and_never_overwrites_it(self):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / "driver.patch"
            cli = [sys.executable, ROOT / "tools/new_sensor.py", "--wizard", "--output", output]
            answers = f"{self.model}\n{hex(example_address())}\ndistance.mm\n0\n"
            expected = new_sensor.sensor_patch(self.model, example_address(), "distance.mm", 0)
            subprocess.run(cli, cwd=temp, input=answers, capture_output=True, text=True, check=True)
            self.assertEqual(output.read_text(), expected)
            result = subprocess.run(cli, cwd=temp, input=answers.replace("distance.mm", "light.lux"),
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(output.read_text(), expected)
            self.assertEqual(list(Path(temp).iterdir()), [output])

    def test_wizard_cancel_and_eof_leave_no_files(self):
        with tempfile.TemporaryDirectory() as temp:
            cli = [sys.executable, ROOT / "tools/new_sensor.py", "--wizard", "--output", "driver.patch"]
            for answers in ("", f"{self.model}\n{example_address()}\n", f"{self.model}\n/cancel\n"):
                with self.subTest(answers=answers):
                    result = subprocess.run(cli, cwd=temp, input=answers, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn("Cancelled", result.stderr)
                    self.assertNotIn("Traceback", result.stderr)
                    self.assertEqual(list(Path(temp).iterdir()), [])

    def test_check_mode_shows_unit_address_and_example_without_a_patch(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            # A previous user extension may already use 0x08. Always exercise
            # leading zero parsing, then choose a free address to test the CLI.
            self.assertEqual([new_sensor.parse_address(value) for value in ["0x08", "08", "8"]], [8] * 3)
            target = f"0x{example_address():02X}"
            command = [sys.executable, ROOT / "tools/new_sensor.py", self.model, target,
                       "light.lux", "--conversion-ms", "25", "--check"]
            result = subprocess.run(command, cwd=temp, check=True, capture_output=True, text=True)
            self.assertIn("local catalogue", result.stdout)
            self.assertIn("light.lux (lx), 25 ms", result.stdout)
            self.assertIn(f"{self.model}@ch0/{target}", result.stdout)
            self.assertIn(str(new_sensor.driver_path(self.model)), result.stdout)
            result = subprocess.run([*command, "--output", "draft.patch"], cwd=temp, capture_output=True)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(list(directory.iterdir()), [])

    def test_cli_conflicts_explain_owners_and_block_preview_and_creation(self):
        with tempfile.TemporaryDirectory() as temp:
            for model, address, issue in [
                ("testLUX", hex(example_address()), "testlux_sensor.h"),
                ("sht4X", hex(example_address()), "SHT4x is already registered at 0x44, 0x45"),
                (self.model, "0x76", "BMP280, BME280"),
                (self.model, "0x51", "RTC"),
                (self.model, "invalid", "35 or 0x23"),
            ]:
                for mode in (["--check"], ["--output", "draft.patch"]):
                    with self.subTest(model=model, address=address, mode=mode):
                        cmd = [sys.executable, ROOT / "tools/new_sensor.py", model, address,
                               "light.lux", "--conversion-ms", "25", *mode]
                        result = subprocess.run(cmd, cwd=temp, capture_output=True, text=True)
                        self.assertEqual(result.returncode, 2)
                        self.assertIn(issue, result.stderr)
                        self.assertNotIn("Traceback", result.stderr)
            self.assertEqual(list(Path(temp).iterdir()), [])

    def test_every_quantity_uses_its_registered_symbol_and_unit(self):
        for name, spec in new_sensor.PHYSICAL_SIGNALS.items():
            with self.subTest(name=name):
                content = new_sensor.sensor_patch(self.model, example_address(), name, 0)
                self.assertIn(f'("{self.model}", {new_sensor.identifier(name)})', content)
                self.assertIn(f"{name} in {spec.unit}", content)

    def test_reject_names_colliding_with_an_existing_source_or_header(self):
        for name in ("", "2Chip", "../Chip", "A" * 29, 'A"\n', "X@ch1", "Té", "SHT4x", "vl53l0X"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                new_sensor.sensor_patch(name, example_address(), "light.lux", 1)
        with tempfile.TemporaryDirectory() as temp:
            conflict = Path(temp) / f"src/controller/{self.model}_Sensor.h"
            conflict.parent.mkdir(parents=True)
            conflict.write_text("manual")
            with self.assertRaisesRegex(ValueError, "already exists"):
                new_sensor.sensor_patch(self.model, example_address(), "light.lux", 1, Path(temp))

    def test_conflicting_addresses_and_invalid_timing_are_rejected(self):
        for address in (True, -1, 0, 7, 0x78, 0x80, 0x100, 0x3C, 0x3D, 0x70, 0x51,
                        *(a for group in ADDRESSES.values() for a in group)):
            with self.subTest(address=address), self.assertRaises(ValueError):
                new_sensor.sensor_patch(self.model, address, "light.lux", 25)
        for delay in (-1, 0.5, True, 10000, 65536):
            with self.subTest(delay=delay), self.assertRaises(ValueError):
                new_sensor.sensor_patch(self.model, example_address(), "light.lux", delay)
        with self.assertRaises(ValueError):
            new_sensor.sensor_patch(self.model, example_address(), "custom.temperature", 25)

    def test_cli_never_clobbers_a_patch_or_writes_on_invalid_input(self):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / "driver.patch"
            for address in ("0x29", hex(example_address())):
                result = subprocess.run([sys.executable, ROOT / "tools/new_sensor.py", self.model, address,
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
