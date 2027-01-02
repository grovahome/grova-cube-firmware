"""Exercise the offline TEST-004 comparison with synthetic local status files."""
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from check_ota_test import BOARD, STATUS
import check_sensor_recovery as recovery

SOURCE = "SHT4x@ch3/0x44"
SIGNAL = "climate.temperature_c"


def status(second, age=250):
    usage = {"commanded_usage_since_boot": {"on_ms": 0, "starts": 0}}
    sample = dict(id=SIGNAL, value=21, valid=True, quality="OK", age_ms=age,
                  sampled_at_ms=(second * 1000 - age) % 2**32)
    sensor = dict(source=SOURCE, type="SHT4x", channel=3, address=68, ready=True,
                  valid=True, age_ms=age, signals=[sample])
    return dict(STATUS, uptime_s=second, boot_session_id="12"*8, firmware_ota={"running_slot": "ota_1"},
                chip_revision=2, schedule_resume_pending=False, schedule_run_enabled=False, pause_save_failed=False,
                outputs=[dict(row, voltage_setpoint=0, **deepcopy(usage)) for row in STATUS["outputs"]],
                fan1=dict(current_pct=0, **usage), fan2=dict(current_pct=0, **deepcopy(usage)),
                timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0),
                mux_present=True, devices=[sensor], i2c_root_scan=dict(mux_state="available",
                    completed_count=4, inventory_age_ms=500, scope_failure_count=0, transport_failure_count=1))


def compare(*samples):
    return recovery.compare(*samples, BOARD, SOURCE, SIGNAL)


def descriptor(sample):
    row = sample["devices"][0]["signals"][0]
    reading = dict(signal=row["id"], quality="OK", raw_value=row["value"],
                   sampled_at_ms=row["sampled_at_ms"], age_ms=row["age_ms"] + 50)
    return dict(version=1, cube_id=BOARD, boot_session_id=sample["boot_session_id"], max_sample_age_ms=10000,
                items=[dict(source=SOURCE, serial_hex="12AB4567", replacements_since_boot=1,
                            reference_readings=[reading])])


def check_native_inventory(path, *, bmp=False):
    """Verify every mux address, model, quantity and unit against the host tool."""
    devices = json.loads("{" + path.read_text(encoding="utf-8") + "}")["devices"]
    signal_models = {kind for _, kinds in recovery.PHYSICAL_SIGNALS.values() for kind in kinds}
    assert signal_models == recovery.ADDRESSES.keys(), signal_models ^ recovery.ADDRESSES.keys()
    # Bosch sensors share the same two addresses, so each pass selects one variant.
    excluded = "BME280" if bmp else "BMP280"
    expected_sources = {f"{kind}@ch{channel}/0x{address:02X}"
                        for kind, addresses in recovery.ADDRESSES.items() if kind != excluded
                        for address in addresses for channel in range(8)}
    observed_sources = {row["source"] for row in devices}
    assert len(devices) == len(observed_sources) == len(expected_sources)
    assert observed_sources == expected_sources, observed_sources ^ expected_sources
    capture = dict(devices=devices, uptime_s=4_000_000)  # full_inventory.cpp millis()
    for row in devices:
        expected = {signal: unit for signal, (unit, kinds) in recovery.PHYSICAL_SIGNALS.items()
                    if row["type"] in kinds}
        observed = {s["id"]: s["unit"] for s in row["signals"]}
        assert expected and observed == expected and len(observed) == len(row["signals"]), row["source"]
        for signal in expected:
            assert recovery.reading(capture, row["source"], signal)[0] == "OK", (row["source"], signal)


def check_native(blank, capture, fault):
    """Combine the host's paused status and its three driver inventories."""
    base = json.loads(blank)
    base["firmware_build_env"] = "grova_founder_s3"  # The native executable reports unknown.
    samples = [dict(base, **json.loads(line)) for line in capture.read_text().splitlines()]
    for source, signal in ((SOURCE, SIGNAL), ("SCD41@ch2/0x62", "climate.co2_ppm")):
        report = recovery.compare(*samples, base["cube_id"], source, signal)
        assert report["loss"] == ("STALE" if fault == "stale" else "ABSENT")
        first, lost, _ = report["i2c_root_scan"]
        assert (lost["scope_failure_count"] > first["scope_failure_count"]) == (fault == "mux")


class RecoveryTest(unittest.TestCase):
    def setUp(self):
        self.first, self.lost, self.last = status(20), dict(status(24), devices=[]), status(28)

    def test_distance_recovery_requires_a_real_range_on_the_selected_port(self):
        source, signal = "VL53L0X@ch7/0x29", "distance.mm"
        for sample, channel, distance in ((self.first, 7, 30), (self.lost, 6, 78), (self.last, 7, 2000)):
            row = status(sample["uptime_s"])["devices"][0]
            row.update(type="VL53L0X", channel=channel, address=0x29, source=f"VL53L0X@ch{channel}/0x29")
            row["signals"][0].update(id=signal, unit="mm", value=distance)
            sample["devices"].append(row)
        # A live sensor on another channel cannot satisfy the missing one.
        args = self.first, self.lost, self.last, BOARD, source, signal
        self.assertEqual(recovery.compare(*args)["loss"], "ABSENT")
        for invalid in (0, 29, 250.5, 2001, 8191):
            self.last["devices"][-1]["signals"][0]["value"] = invalid
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "VL53L0X"):
                recovery.compare(*args)

    def test_absence_and_reappearance_across_timer_wrap(self):
        for start in (20, 4294967 - 5):
            lost = dict(status(start+4), devices=[])
            lost["i2c_root_scan"]["transport_failure_count"] += 1
            last = status(start+8)
            last["i2c_root_scan"]["transport_failure_count"] += 1
            report = compare(status(start), lost, last)
            self.assertEqual(report["loss"], "ABSENT")
            self.assertEqual(report["uptime_s"], [start, start+4, start+8])
            self.assertTrue(report["idle_counters_unchanged"])
            self.assertEqual(report["i2c_root_scan"][1]["transport_failure_count"], 2)

    def test_loss_to_sample_limit_includes_the_entire_loss_second(self):
        args = self.first, self.lost, self.last, BOARD, SOURCE, SIGNAL
        self.assertNotIn("loss_to_sample_ms", recovery.compare(*args))
        # Loss at 24.000-24.999 s, new measurement at 27.750 s, read at 28 s.
        report = recovery.compare(*args, max_loss_to_sample_ms=3750)
        self.assertEqual(report["loss_to_sample_ms"], dict(min=2751, max=3750, limit=3750))
        for limit, reason in ((3749, "Cannot confirm"), (2751, "Cannot confirm"), (2750, "Exceeded")):
            with self.subTest(limit=limit), self.assertRaisesRegex(ValueError, rf"2751\.\.3750 ms.*{reason}"):
                recovery.compare(*args, max_loss_to_sample_ms=limit)

    def test_loss_to_sample_limit_uses_unwrapped_measurement_and_subsecond_offset(self):
        # The 32-bit timer wraps within the loss second. At the final status
        # the controller clock is 400 ms into its reported uptime second.
        start = 4294967
        first, lost, last = status(start-4), dict(status(start), devices=[]), status(start+4)
        last["devices"][0]["signals"][0]["sampled_at_ms"] += 400
        args = first, lost, last, BOARD, SOURCE, SIGNAL
        report = recovery.compare(*args, max_loss_to_sample_ms=4150,
                                  descriptors=(descriptor(first), descriptor(last)))
        self.assertTrue(report["serial_identity_matched"])
        self.assertEqual(report["loss_to_sample_ms"], dict(min=3151, max=4150, limit=4150))
        with self.assertRaisesRegex(ValueError, "Cannot confirm"):
            recovery.compare(*args, max_loss_to_sample_ms=4149)

    def test_loss_to_sample_limit_rejects_bad_values(self):
        args = self.first, self.lost, self.last, BOARD, SOURCE, SIGNAL
        for limit in (True, False, 0, -1, 2**32, 5000.0, "5000"):
            with self.subTest(limit=limit), self.assertRaisesRegex(ValueError, "max-loss-to-sample-ms"):
                recovery.compare(*args, max_loss_to_sample_ms=limit)

    def test_present_signal_stale_invalid_or_missing(self):
        for quality, age in (("STALE", 10000), ("INVALID", 800), ("MISSING", None)):
            first = status(14, 0)
            middle = status(24, age or 0)
            row = middle["devices"][0]
            row.update(valid=False, age_ms=age)
            signal = row["signals"][0]
            signal.update(quality=quality, value=None, valid=False, age_ms=age)
            if age is None:
                signal["sampled_at_ms"] = None
            self.assertEqual(compare(first, middle, self.last)["loss"], quality)
            # A retained stale sample is not the time of the loss observation.
            report = recovery.compare(first, middle, self.last, BOARD, SOURCE, SIGNAL, max_loss_to_sample_ms=3750)
            self.assertEqual(report["loss_to_sample_ms"], dict(min=2751, max=3750, limit=3750))
            signal["value"] = 0
            with self.assertRaises(ValueError):
                compare(first, middle, self.last)

    def test_loss_cannot_rewind_the_last_sample(self):
        for start in (20, 4294960):
            first = status(start, 250)
            last = status(start + 14)
            for age in (10249, 10250, 10251):
                lost = status(start + 10, age)
                row = lost["devices"][0]
                row["valid"] = False
                row["signals"][0].update(quality="STALE", value=None, valid=False)
                with self.subTest(start=start, age=age):
                    if age > 10250:
                        with self.assertRaisesRegex(ValueError, "predates"):
                            compare(first, lost, last)
                    else:
                        report = compare(first, lost, last)
                        self.assertEqual(report["recovered_sample_ms"], (1000 * (start + 14) - 250) % 2**32)
        with self.assertRaisesRegex(ValueError, "boot"):
            compare(status(1, 1001), self.lost, self.last)

    def test_cache_age_and_time_order(self):
        for last in (status(24), status(23), status(28, 3001), status(28, 10000), status(28, 4000)):
            with self.subTest(last=last["uptime_s"]), self.assertRaises(ValueError):
                compare(self.first, self.lost, last)
        compare(self.first, self.lost, status(28, 3000))
        for changes in (dict(value=True), dict(quality="STALE"), dict(sampled_at_ms=100),
                        dict(age_ms=False), dict(value=float("nan")), dict(valid=1)):
            last = status(28)
            last["devices"][0]["signals"][0].update(changes)
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                compare(self.first, self.lost, last)

    def test_unconfirmed_neighbor_keeps_its_address_but_cannot_supply_a_reading(self):
        missing = dict(id=SIGNAL, valid=False, quality="MISSING", value=None, age_ms=None, sampled_at_ms=None)
        neighbor = dict(type="SHT4x", channel=0, address=68, source="", ready=False, valid=False,
                        age_ms=None, signals=[missing])
        expected = recovery.reading(self.first, SOURCE, SIGNAL)
        other = self.first["devices"][0]
        for devices in ([neighbor, other], [other, neighbor]):
            self.assertEqual(recovery.reading(dict(self.first, devices=devices), SOURCE, SIGNAL), expected)
        self.assertEqual(recovery.reading(dict(self.first, devices=[neighbor]), SOURCE, SIGNAL), ("ABSENT", None))
        with self.assertRaisesRegex(ValueError, "unconfirmed"):
            recovery.reading(dict(self.first, devices=[dict(neighbor, channel=3)]), SOURCE, SIGNAL)
        with self.assertRaises(ValueError):
            recovery.reading(dict(self.first, devices=[neighbor]), "", SIGNAL)
        for change in (dict(ready=True), dict(valid=True), dict(age_ms=0), dict(channel=True), dict(address=42),
                       dict(channel=3), dict(signals=[dict(missing, value=0)]), dict(signals=[dict(missing, valid=True)])):
            with self.subTest(change=change), self.assertRaises(ValueError):
                recovery.reading(dict(self.first, devices=[other, dict(neighbor, **change)]), SOURCE, SIGNAL)

    def test_sensor_identity_and_missing_loss(self):
        for change in (dict(channel=1), dict(address=69), dict(source="SHT4x@ch2/0x44"), dict(type="SCD41"),
                       dict(ready=False), dict(signals=[])):
            last = status(28)
            last["devices"][0].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                compare(self.first, self.lost, last)
        for middle in (status(24), dict(self.lost, devices=None),
                       dict(self.lost, devices=self.first["devices"]*2)):
            with self.assertRaises(ValueError):
                compare(self.first, middle, self.last)

    def test_recovery_requires_a_supported_signal_and_matching_units(self):
        for entry in (self.first, self.last):
            entry["devices"][0]["signals"][0].update(id="climate.co2_ppm", unit="ppm")
        with self.assertRaisesRegex(ValueError, "signal"):
            recovery.compare(self.first, self.lost, self.last, BOARD, SOURCE, "climate.co2_ppm")

    def test_bmp280_supports_pressure_but_not_humidity(self):
        source = "BMP280@ch3/0x76"
        for entry in (self.first, self.last):
            row = entry["devices"][0]
            row.update(source=source, address=0x76, type="BMP280")
            row["signals"][0].update(id="climate.pressure_hpa", unit="hPa", value=1013)
        args = self.first, self.lost, self.last, BOARD, source
        self.assertEqual(recovery.compare(*args, "climate.pressure_hpa")["loss"], "ABSENT")
        for entry in (self.first, self.last):
            entry["devices"][0]["signals"][0].update(id="climate.humidity_pct", unit="%", value=60)
        with self.assertRaisesRegex(ValueError, "signal"):
            recovery.compare(*args, "climate.humidity_pct")

    def test_explicit_unit_conflicts_fail_even_during_loss(self):
        missing = status(24)
        row = missing["devices"][0]
        row.update(valid=False, age_ms=None)
        row["signals"][0].update(valid=False, age_ms=None, sampled_at_ms=None, value=None, quality="MISSING")
        samples = self.first, missing, self.last
        for sample in samples:
            sample["devices"][0]["signals"][0]["unit"] = "C"
        self.assertEqual(compare(*samples)["loss"], "MISSING")
        for index, sample in enumerate(samples):
            signal = sample["devices"][0]["signals"][0]
            for unit in ("F", "%", None):
                signal["unit"] = unit
                with self.subTest(index=index, unit=unit), self.assertRaisesRegex(ValueError, "unit"):
                    compare(*samples)
            signal["unit"] = "C"

    def test_physical_root_identity_and_unknown_address(self):
        for entry in (self.first, self.lost, self.last):
            entry["mux_present"] = False
            entry["i2c_root_scan"]["mux_state"] = "absent"
        for address in (68, 70):
            source = f"SHT4x@root0/0x{address:02X}"
            for entry in (self.first, self.last):
                entry["devices"][0].update(source=source, address=address, channel=-1)
            args = self.first, self.lost, self.last, BOARD, source, SIGNAL
            if address == 68:
                self.assertEqual(recovery.compare(*args)["loss"], "ABSENT")
            else:
                with self.assertRaises(ValueError):
                    recovery.compare(*args)

    def test_identity_pause_and_bus_counter_continuity(self):
        for change in (dict(cube_id="other"), dict(boot_session_id="ab"*8), dict(equipment_revision=5),
                       dict(firmware_ota={"running_slot": "ota_0"}), dict(chip_revision=0), dict(rest_mode={}),
                       dict(firmware_elf_sha256="ab"*32), dict(schedule_run_enabled=True), dict(pause_save_failed=True),
                       dict(i2c_root_scan=None), dict(i2c_root_scan=dict(self.lost["i2c_root_scan"], completed_count=3)),
                       dict(i2c_root_scan=dict(self.lost["i2c_root_scan"], transport_failure_count=2)),
                       dict(i2c_root_scan=dict(self.lost["i2c_root_scan"], mux_state=[]))):
            with self.subTest(change=change), self.assertRaises(ValueError):
                compare(self.first, dict(self.lost, **change), self.last)
        with self.assertRaises(ValueError):
            compare(self.first, self.lost, dict(self.last, mux_present=False))

    def test_zero_setpoints_and_unchanged_activity(self):
        for changes in (dict(percent=100), dict(voltage_setpoint=1),
                        dict(commanded_usage_since_boot=dict(starts=1, on_ms=0))):
            lost = deepcopy(self.lost)
            port = next(row for row in lost["outputs"] if row["id"] == "0_10V_OUT_1")
            port.update(changes)
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                compare(self.first, lost, self.last)

    def test_descriptor_pair_binds_readings_across_wrap_and_excludes_replacement(self):
        for start in (20, 4294964):
            first, lost, last = status(start), dict(status(start+4), devices=[]), status(start+8)
            before, after = descriptor(first), descriptor(last)
            def grade():
                return recovery.compare(first, lost, last, BOARD, SOURCE, SIGNAL, descriptors=(before, after))

            self.assertTrue(grade()["serial_identity_matched"])
            self.assertNotIn("12AB4567", json.dumps(grade()))
            for item in (before["items"][0], after["items"][0]):
                for key, value in (("serial_hex", "13AB4567"), ("replacements_since_boot", 2),
                                   ("replacements_since_boot", True), ("serial_hex", "1234")):
                    with self.subTest(key=key, value=value), patch.dict(item, {key: value}), self.assertRaises(ValueError):
                        grade()

    def test_descriptor_must_match_boot_lane_and_fresh_raw_sample(self):
        before = descriptor(self.first)
        def reject(after):
            with self.assertRaises(ValueError):
                recovery.compare(self.first, self.lost, self.last, BOARD, SOURCE, SIGNAL,
                                 descriptors=(before, after))

        for field, value in (("cube_id", "other"), ("boot_session_id", "ab"*8), ("items", []),
                             ("max_sample_age_ms", 20000)):
            reject(dict(descriptor(self.last), **{field: value}))
        for field, value in (("signal", "climate.humidity_pct"), ("quality", "STALE"),
                             ("raw_value", 20), ("sampled_at_ms", 10), ("age_ms", 249), ("age_ms", 10000)):
            after = descriptor(self.last)
            after["items"][0]["reference_readings"][0][field] = value
            reject(after)
        for field, value in (("source", "SHT4x@ch4/0x44"), ("reference_readings", []),
                             ("reference_readings", descriptor(self.last)["items"][0]["reference_readings"] * 2)):
            after = descriptor(self.last)
            after["items"][0][field] = value
            reject(after)
        reject(before)
        before["items"][0]["reference_readings"][0]["age_ms"] = 4250
        reject(descriptor(self.last))

    def test_cli_reports_only_selected_evidence(self):
        with tempfile.TemporaryDirectory() as temp:
            paths = [Path(temp) / f"{i}.json" for i in range(3)]
            for path, sample in zip(paths, [self.first, self.lost, self.last]):
                path.write_text(json.dumps(sample))
            command = [sys.executable, recovery.__file__, *paths, "--board-id", BOARD,
                       "--source", SOURCE, "--signal", SIGNAL]
            result = subprocess.run(command, capture_output=True, text=True, check=True)
            self.assertEqual(json.loads(result.stdout)["source"], SOURCE)
            self.assertNotIn("serial_identity_matched", json.loads(result.stdout))
            self.assertNotIn("loss_to_sample_ms", json.loads(result.stdout))
            self.assertNotIn(STATUS["ip"], result.stdout)
            timed = [*command, "--max-loss-to-sample-ms"]
            result = subprocess.run([*timed, "4000"], capture_output=True, text=True, check=True)
            self.assertEqual(json.loads(result.stdout)["loss_to_sample_ms"], dict(min=2751, max=3750, limit=4000))
            for value, reason in (("3749", "Cannot confirm"), ("1000", "Exceeded"),
                                  ("0", "max-loss-to-sample-ms"), ("4000.5", "max-loss-to-sample-ms")):
                refused = subprocess.run([*timed, value], capture_output=True, text=True)
                with self.subTest(value=value):
                    self.assertEqual((refused.returncode, refused.stdout), (2, ""))
                    self.assertIn(reason, refused.stderr)
                    self.assertNotIn("Traceback", refused.stderr)
            descriptors = [Path(temp) / name for name in ("before.json", "after.json")]
            for dest, sample in zip(descriptors, (self.first, self.last)):
                dest.write_text(json.dumps(descriptor(sample)))
            strict = [*command, "--descriptors", *descriptors]
            matched = subprocess.run(strict, capture_output=True, text=True, check=True)
            self.assertTrue(json.loads(matched.stdout)["serial_identity_matched"])
            self.assertNotIn("12AB4567", matched.stdout)
            descriptors[1].write_text(descriptors[0].read_text())
            refused = subprocess.run(strict, capture_output=True, text=True)
            self.assertEqual((refused.returncode, refused.stdout), (2, ""))
            self.assertNotIn("Traceback", refused.stderr)
            paths[1].write_text('{"devices":[],"devices":[]}')
            bad = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual((bad.returncode, bad.stdout), (2, ""))
            self.assertNotIn("Traceback", bad.stderr)


if __name__ == "__main__":
    unittest.main()
